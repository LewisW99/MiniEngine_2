#pragma once

#include <string>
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

private:
    struct SoundState
    {
        ma_sound sound{};
        std::string loadedPath;
        bool initialized = false;
    };

    std::unordered_map<Entity, SoundState> m_Sounds;
    std::array<float, 5> m_BusVolumes{ 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
    bool EnsureSoundLoaded(Entity entity, const std::string& path);
    void ReleaseSound(Entity entity);
    void UpdateListener(const EntityManager& entities, ComponentManager& components);
    void ApplySourceSettings(Entity entity, AudioSourceComponent& source, SoundState& state, ComponentManager& components);
    float ResolveBusVolume(AudioBus bus) const;
};
