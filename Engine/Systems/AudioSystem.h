#pragma once

#include <string>
#include <cstdint>
#include <unordered_map>
#include <array>
#include <miniaudio.h>
#include "../Components/AudioListenerComponent.h"
#include "../Components/AudioSourceComponent.h"
#include "../ECS/ComponentManager.h"
#include "../ECS/EntityManager.h"

class AudioSystem
{
public:
    struct Counters
    {
        std::size_t activeVoices = 0;
        std::size_t voiceLimit = 32;
        std::size_t stolenVoices = 0;
        std::size_t loadFailures = 0;
        bool deviceReady = false;
        std::size_t deviceRestarts = 0;
    };
    ~AudioSystem();

    bool Init();
    void Shutdown();
    void Update(const EntityManager& entities, ComponentManager& components);
    void Play(Entity entity, AudioSourceComponent& source);
    void Pause(Entity entity);
    void Resume(Entity entity, AudioSourceComponent& source);
    void Stop(Entity entity);
    void PlayOneShot(const std::string& path);
    void SetBusVolume(AudioBus bus, float volume);
    float GetBusVolume(AudioBus bus) const;
    void SetBusMuted(AudioBus bus, bool muted);
    void SetBusPaused(AudioBus bus, bool paused);
    void SetDucking(AudioBus source, AudioBus target, float amount);
    float EffectiveBusGain(AudioBus bus) const;
    void SetVoiceLimit(std::size_t limit);
    Counters GetCounters() const;

private:
    struct SoundState
    {
        ma_sound sound{};
        std::string loadedPath;
        bool initialized = false;
        bool streaming = false;
        int priority = 50;
    };

    std::unordered_map<Entity, SoundState> m_Sounds;
    std::array<float, 6> m_BusVolumes{ 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
    std::array<bool, 6> m_BusMuted{};
    std::array<bool, 6> m_BusPaused{};
    std::array<float, 6> m_BusDuck{ 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
    std::size_t m_VoiceLimit = 32;
    std::size_t m_StolenVoices = 0;
    std::size_t m_LoadFailures = 0;
    std::size_t m_DeviceRestarts = 0;
    bool m_DeviceReady = false;
    std::uint64_t m_VisualHostSubscription = 0;
    bool RefreshDevice();
    bool EnsureSoundLoaded(Entity entity, const std::string& path, bool streaming);
    bool MakeVoiceAvailable(Entity requestingEntity, int priority, const ComponentManager* components);
    void ReleaseSound(Entity entity);
    void UpdateListener(const EntityManager& entities, ComponentManager& components);
    void ApplySourceSettings(Entity entity, AudioSourceComponent& source, SoundState& state, ComponentManager& components);
    float ResolveBusVolume(AudioBus bus) const;
};
