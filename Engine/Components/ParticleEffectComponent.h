#pragma once

#include <glm/glm.hpp>
#include <string>

struct ParticleEffectComponent
{
    bool enabled = true;
    bool looping = true;
    bool playOnStart = true;
    float duration = 2.0f;
    float elapsedPreview = 0.0f;
    float emissionRate = 24.0f;
    float startSize = 0.2f;
    float endSize = 0.05f;
    glm::vec4 startColor{ 1.0f, 0.78f, 0.28f, 1.0f };
    glm::vec4 endColor{ 1.0f, 0.18f, 0.08f, 0.0f };
    float speed = 1.0f;
    float spreadAngle = 30.0f;
    bool previewPlaying = false;
    std::string texturePath;
};
