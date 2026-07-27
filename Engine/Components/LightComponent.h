#pragma once

#include <glm/glm.hpp>
#include <cstdint>
#include <string>

enum class LightType
{
    Directional = 0,
    Point,
    Spot,
    Area,
    Ambient
};

enum class LightMode
{
    Realtime = 0,
    Baked,
    Mixed
};

enum class ShadowMode
{
    None = 0,
    Hard,
    Soft
};

struct LightComponent
{
    glm::vec3 direction{ 0.0f, -1.0f, 0.0f };
    glm::vec3 color{ 1.0f, 1.0f, 1.0f };
    float intensity = 1.0f;
    bool enabled = true;
    LightType type = LightType::Directional;
    LightMode mode = LightMode::Realtime;
    ShadowMode shadowMode = ShadowMode::None;
    bool castShadows = false;
    float range = 10.0f;
    float spotInnerAngle = 30.0f;
    float spotAngle = 45.0f;
    std::uint32_t layerMask = 0xffffffffu;
    float shadowBias = 0.0015f;
    float shadowNormalBias = 0.02f;
    int shadowResolution = 1024;
    bool staticShadowCache = true;
    float areaWidth = 2.0f;
    float areaHeight = 2.0f;
    int lightmapSize = 512;
    int bounceCount = 2;
    float ambientOcclusion = 0.25f;
    float fogContribution = 1.0f;
    bool includeInBake = false;
    bool baked = false;
    std::string lightmapPath;
};
