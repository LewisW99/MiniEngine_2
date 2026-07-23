#pragma once

#include <string>

enum class AudioBus
{
    Master = 0,
    Music,
    SFX,
    UI,
    Ambience
};

struct AudioSourceComponent
{
    std::string path;
    bool loop = false;
    bool playOnStart = true;
    float volume = 1.0f;
    float pitch = 1.0f;
    bool spatial = false;
    float minDistance = 1.0f;
    float maxDistance = 30.0f;
    AudioBus bus = AudioBus::SFX;
    bool enabled = true;
    bool playing = false;
    bool paused = false;
    bool started = false;
    bool requestPlay = false;
    bool requestPause = false;
    bool requestStop = false;
};
