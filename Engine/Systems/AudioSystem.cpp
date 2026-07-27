#include "pch.h"
#include "AudioSystem.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <iostream>
#include "../AssetDatabase/AssetImporter.h"
#include "../TransformSystem.h"
#include "../ProjectContext.h"
#include "../EventBus.h"
#include <nlohmann/json.hpp>

namespace
{
    std::string ResolveAudioPath(const std::string& path)
    {
        if (path.empty())
        {
            return {};
        }

        const std::filesystem::path source(path);
        if (source.is_absolute())
        {
            return source.string();
        }

        return ProjectContext::ResolveAssetPath(source).string();
    }
}

AudioSystem::~AudioSystem()
{
    Shutdown();
}

bool AudioSystem::Init()
{
    if (!AssetImporter::EnsureAudioEngine()) { m_DeviceReady = false; return false; }
    m_DeviceReady = true;
    if (m_VisualHostSubscription == 0)
    {
        m_VisualHostSubscription = EventBus::Subscribe("VisualHostCall", [this](const EngineEvent& event)
        {
            const auto input = nlohmann::json::parse(event.payload, nullptr, false);
            if (!input.is_object()) return;
            if (event.message == "Audio.Play") PlayOneShot(input.value("clip", input.value("path", std::string{})));
            else if (event.message == "Audio.Stop") Stop({ event.entityId, event.entityGeneration });
            else if (event.message == "Audio.Parameter")
            {
                const int bus = std::clamp(input.value("bus", static_cast<int>(AudioBus::Master)), 0, static_cast<int>(AudioBus::Voice));
                SetBusVolume(static_cast<AudioBus>(bus), input.value("value", 1.0f));
            }
        });
    }
    return true;
}

void AudioSystem::Shutdown()
{
    if (m_VisualHostSubscription != 0) { EventBus::Unsubscribe(m_VisualHostSubscription); m_VisualHostSubscription = 0; }
    for (auto& entry : m_Sounds)
    {
        auto& state = entry.second;
        if (state.initialized)
        {
            ma_sound_uninit(&state.sound);
        }
    }

    m_Sounds.clear();
    m_DeviceReady = false;
}

void AudioSystem::Update(const EntityManager& entities, ComponentManager& components)
{
    RefreshDevice();
    UpdateListener(entities, components);

    for (auto it = m_Sounds.begin(); it != m_Sounds.end(); )
    {
        if (!entities.IsAlive(it->first) || !components.HasComponent<AudioSourceComponent>(it->first))
        {
            if (it->second.initialized)
            {
                ma_sound_uninit(&it->second.sound);
            }
            it = m_Sounds.erase(it);
            continue;
        }

        ++it;
    }

    for (EntityID id = 0; id < entities.GetMaxEntities(); ++id)
    {
        const Entity entity = entities.GetEntity(id);
        if (!entities.IsAlive(entity) || !components.HasComponent<AudioSourceComponent>(entity))
        {
            continue;
        }

        auto& source = components.GetComponent<AudioSourceComponent>(entity);
        if (!source.enabled || source.path.empty())
        {
            Stop(entity);
            source.started = false;
            source.playing = false;
            source.paused = false;
            source.requestPlay = false;
            source.requestPause = false;
            source.requestStop = false;
            continue;
        }

        if (!MakeVoiceAvailable(entity, source.priority, &components) || !EnsureSoundLoaded(entity, source.path, source.streaming))
        {
            continue;
        }

        auto& state = m_Sounds[entity];
        state.priority = source.priority;
        ApplySourceSettings(entity, source, state, components);

        if (source.requestStop)
        {
            Stop(entity);
            source.playing = false;
            source.paused = false;
            source.started = false;
            source.requestStop = false;
            source.requestPause = false;
            source.requestPlay = false;
            continue;
        }

        if (source.requestPause)
        {
            Pause(entity);
            source.playing = false;
            source.paused = true;
            source.requestPause = false;
            source.requestPlay = false;
        }

        if (source.requestPlay)
        {
            if (source.paused)
            {
                Resume(entity, source);
            }
            else
            {
                Play(entity, source);
            }
            source.started = true;
            source.requestPlay = false;
        }

        if (source.playOnStart && !source.started)
        {
            Play(entity, source);
            source.started = true;
        }

        source.playing = state.initialized && ma_sound_is_playing(&state.sound) == MA_TRUE;
        source.paused = source.started && !source.playing && source.paused;
    }
}

void AudioSystem::Play(Entity entity, AudioSourceComponent& source)
{
    if (!EnsureSoundLoaded(entity, source.path, source.streaming))
    {
        return;
    }

    auto& state = m_Sounds[entity];
    ma_sound_set_looping(&state.sound, source.loop ? MA_TRUE : MA_FALSE);
    ma_sound_set_volume(&state.sound, source.volume * EffectiveBusGain(source.bus));
    ma_sound_set_pitch(&state.sound, std::max(source.pitch, 0.01f));
    ma_sound_set_spatialization_enabled(&state.sound, source.spatial ? MA_TRUE : MA_FALSE);
    ma_sound_set_min_distance(&state.sound, std::max(source.minDistance, 0.01f));
    ma_sound_set_max_distance(&state.sound, std::max(source.maxDistance, source.minDistance));
    ma_sound_seek_to_pcm_frame(&state.sound, 0);
    ma_sound_start(&state.sound);
    source.playing = true;
    source.paused = false;
}

void AudioSystem::Pause(Entity entity)
{
    if (const auto it = m_Sounds.find(entity); it != m_Sounds.end() && it->second.initialized)
    {
        ma_sound_stop(&it->second.sound);
    }
}

void AudioSystem::Resume(Entity entity, AudioSourceComponent& source)
{
    if (!EnsureSoundLoaded(entity, source.path, source.streaming))
    {
        return;
    }

    auto& state = m_Sounds[entity];
    ma_sound_start(&state.sound);
    source.playing = true;
    source.paused = false;
}

void AudioSystem::Stop(Entity entity)
{
    if (const auto it = m_Sounds.find(entity); it != m_Sounds.end() && it->second.initialized)
    {
        ma_sound_stop(&it->second.sound);
        ma_sound_seek_to_pcm_frame(&it->second.sound, 0);
    }
}

void AudioSystem::PlayOneShot(const std::string& path)
{
    if (!AssetImporter::EnsureAudioEngine())
    {
        return;
    }

    const std::string resolvedPath = ResolveAudioPath(path);
    if (resolvedPath.empty())
    {
        return;
    }

    if (ma_engine* engine = AssetImporter::GetAudioEngine())
    {
        if (ma_engine_play_sound(engine, resolvedPath.c_str(), nullptr) != MA_SUCCESS)
        {
            std::cerr << "[AudioSystem] Failed to play one-shot audio: " << resolvedPath << "\n";
        }
    }
}

bool AudioSystem::RefreshDevice()
{
    if (!AssetImporter::EnsureAudioEngine()) { m_DeviceReady = false; return false; }
    ma_engine* engine = AssetImporter::GetAudioEngine();
    ma_device* device = engine != nullptr ? ma_engine_get_device(engine) : nullptr;
    if (device == nullptr) { m_DeviceReady = false; return false; }
    const ma_device_state state = ma_device_get_state(device);
    if (state == ma_device_state_started) { m_DeviceReady = true; return true; }
    m_DeviceReady = ma_device_start(device) == MA_SUCCESS;
    if (m_DeviceReady) ++m_DeviceRestarts;
    return m_DeviceReady;
}

bool AudioSystem::EnsureSoundLoaded(Entity entity, const std::string& path, const bool streaming)
{
    if (!AssetImporter::EnsureAudioEngine())
    {
        return false;
    }

    const std::string resolvedPath = ResolveAudioPath(path);
    if (resolvedPath.empty())
    {
        return false;
    }

    auto& state = m_Sounds[entity];
    if (state.initialized && state.loadedPath == resolvedPath && state.streaming == streaming)
    {
        return true;
    }

    if (state.initialized)
    {
        ma_sound_uninit(&state.sound);
        state.initialized = false;
        state.loadedPath.clear();
    }

    ma_engine* engine = AssetImporter::GetAudioEngine();
    if (engine == nullptr)
    {
        return false;
    }

    if (ma_sound_init_from_file(engine, resolvedPath.c_str(), streaming ? MA_SOUND_FLAG_STREAM : 0, nullptr, nullptr, &state.sound) != MA_SUCCESS)
    {
        std::cerr << "[AudioSystem] Failed to load audio: " << resolvedPath << "\n";
        ++m_LoadFailures;
        return false;
    }

    state.loadedPath = resolvedPath;
    state.streaming = streaming;
    state.initialized = true;
    return true;
}

bool AudioSystem::MakeVoiceAvailable(const Entity requestingEntity, const int priority, const ComponentManager* components)
{
    if (m_Sounds.contains(requestingEntity)) return true;
    const std::size_t active=static_cast<std::size_t>(std::count_if(m_Sounds.begin(),m_Sounds.end(),[](const auto& item){return item.second.initialized;}));
    if(active<m_VoiceLimit) return true;
    auto victim=m_Sounds.end();
    for(auto it=m_Sounds.begin();it!=m_Sounds.end();++it)
    {
        int existing=it->second.priority;
        if(components!=nullptr && components->HasComponent<AudioSourceComponent>(it->first)) existing=components->GetComponent<AudioSourceComponent>(it->first).priority;
        if(existing>priority) continue;
        if(victim==m_Sounds.end() || existing<victim->second.priority) victim=it;
    }
    if(victim==m_Sounds.end()) return false;
    if(victim->second.initialized) ma_sound_uninit(&victim->second.sound);
    m_Sounds.erase(victim); ++m_StolenVoices; return true;
}

void AudioSystem::ReleaseSound(Entity entity)
{
    if (const auto it = m_Sounds.find(entity); it != m_Sounds.end())
    {
        if (it->second.initialized)
        {
            ma_sound_uninit(&it->second.sound);
        }
        m_Sounds.erase(it);
    }
}

void AudioSystem::SetBusVolume(const AudioBus bus, const float volume)
{
    const std::size_t index = static_cast<std::size_t>(bus);
    if (index >= m_BusVolumes.size())
    {
        return;
    }

    m_BusVolumes[index] = std::clamp(volume, 0.0f, 1.0f);
}

float AudioSystem::GetBusVolume(const AudioBus bus) const
{
    const std::size_t index = static_cast<std::size_t>(bus);
    return index < m_BusVolumes.size() ? m_BusVolumes[index] : 1.0f;
}

void AudioSystem::UpdateListener(const EntityManager& entities, ComponentManager& components)
{
    ma_engine* engine = AssetImporter::GetAudioEngine();
    if (engine == nullptr)
    {
        return;
    }

    for (EntityID id = 0; id < entities.GetMaxEntities(); ++id)
    {
        const Entity entity = entities.GetEntity(id);
        if (!entities.IsAlive(entity) ||
            !components.HasComponent<AudioListenerComponent>(entity) ||
            !components.HasComponent<TransformComponent>(entity))
        {
            continue;
        }

        const auto& listener = components.GetComponent<AudioListenerComponent>(entity);
        if (!listener.active)
        {
            continue;
        }

        const auto& transform = components.GetComponent<TransformComponent>(entity);
        ma_engine_set_volume(engine, std::clamp(listener.gain, 0.0f, 1.0f));
        ma_engine_listener_set_position(engine, 0, transform.position.x, transform.position.y, transform.position.z);

        const float yaw = transform.rotation.y * 0.0174532925f;
        const float pitch = transform.rotation.x * 0.0174532925f;
        const float cp = std::cos(pitch);
        ma_engine_listener_set_direction(
            engine,
            0,
            std::sin(yaw) * cp,
            std::sin(pitch),
            std::cos(yaw) * cp);
        ma_engine_listener_set_world_up(engine, 0, 0.0f, 1.0f, 0.0f);
        return;
    }
}

void AudioSystem::ApplySourceSettings(
    const Entity entity,
    AudioSourceComponent& source,
    SoundState& state,
    ComponentManager& components)
{
    ma_sound_set_looping(&state.sound, source.loop ? MA_TRUE : MA_FALSE);
    ma_sound_set_volume(&state.sound, source.volume * EffectiveBusGain(source.bus));
    ma_sound_set_pitch(&state.sound, std::max(source.pitch, 0.01f));
    ma_sound_set_spatialization_enabled(&state.sound, source.spatial ? MA_TRUE : MA_FALSE);
    ma_sound_set_min_distance(&state.sound, std::max(source.minDistance, 0.01f));
    ma_sound_set_max_distance(&state.sound, std::max(source.maxDistance, source.minDistance));

    if (source.spatial && components.HasComponent<TransformComponent>(entity))
    {
        const auto& transform = components.GetComponent<TransformComponent>(entity);
        ma_sound_set_position(&state.sound, transform.position.x, transform.position.y, transform.position.z);
    }
}

float AudioSystem::ResolveBusVolume(const AudioBus bus) const
{
    return EffectiveBusGain(bus);
}

void AudioSystem::SetBusMuted(const AudioBus bus, const bool muted)
{
    const auto index=static_cast<std::size_t>(bus); if(index<m_BusMuted.size()) m_BusMuted[index]=muted;
}

void AudioSystem::SetBusPaused(const AudioBus bus, const bool paused)
{
    const auto index=static_cast<std::size_t>(bus); if(index<m_BusPaused.size()) m_BusPaused[index]=paused;
}

void AudioSystem::SetDucking(const AudioBus source, const AudioBus target, const float amount)
{
    const auto sourceIndex=static_cast<std::size_t>(source), targetIndex=static_cast<std::size_t>(target);
    if(sourceIndex<m_BusPaused.size() && targetIndex<m_BusDuck.size()) m_BusDuck[targetIndex]=m_BusPaused[sourceIndex]?std::clamp(1.0f-amount,0.0f,1.0f):1.0f;
}

float AudioSystem::EffectiveBusGain(const AudioBus bus) const
{
    const auto index=static_cast<std::size_t>(bus); if(index>=m_BusVolumes.size()) return 0.0f;
    const auto masterIndex=static_cast<std::size_t>(AudioBus::Master);
    if(m_BusMuted[masterIndex] || m_BusMuted[index] || m_BusPaused[index]) return 0.0f;
    const float master=m_BusVolumes[masterIndex]*m_BusDuck[masterIndex];
    return bus==AudioBus::Master?master:master*m_BusVolumes[index]*m_BusDuck[index];
}

void AudioSystem::SetVoiceLimit(const std::size_t limit) { m_VoiceLimit=std::max<std::size_t>(1,limit); }

AudioSystem::Counters AudioSystem::GetCounters() const
{
    return {m_Sounds.size(),m_VoiceLimit,m_StolenVoices,m_LoadFailures,m_DeviceReady,m_DeviceRestarts};
}
