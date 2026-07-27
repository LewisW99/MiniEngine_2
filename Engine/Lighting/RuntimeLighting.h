#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
#include <glm/glm.hpp>
#include "../Components/LightComponent.h"
#include "../ECS/Entity.h"

class ComponentManager;
class EntityManager;

struct RuntimeLight
{
    Entity entity{};
    LightType type = LightType::Directional;
    glm::vec3 position{ 0.0f };
    glm::vec3 direction{ 0.0f, -1.0f, 0.0f };
    glm::vec3 color{ 1.0f };
    float intensity = 1.0f;
    float range = 10.0f;
    float innerCos = 0.8660254f;
    float outerCos = 0.7071067f;
    std::uint32_t layerMask = 0xffffffffu;
    bool castsShadows = false;
    ShadowMode shadowMode = ShadowMode::None;
    float shadowBias = 0.0015f;
    float shadowNormalBias = 0.02f;
    int shadowResolution = 0;
    bool staticShadowCache = false;
    float importance = 0.0f;
};

struct ShadowAtlasEntry
{
    Entity light{};
    int x = 0;
    int y = 0;
    int size = 0;
    int cascade = 0;
    ShadowMode filtering = ShadowMode::None;
    bool cached = false;
};

struct RuntimeLightingFrame
{
    static constexpr std::size_t ShaderLightLimit = 16;
    std::vector<RuntimeLight> lights;
    std::vector<ShadowAtlasEntry> shadowAtlas;
    glm::vec3 ambient{ 0.0f };
    std::size_t considered = 0;
    std::size_t culledByRange = 0;
    std::size_t culledByFrustum = 0;
    std::size_t culledByBudget = 0;
    int shadowAtlasSize = 0;
    std::vector<std::string> warnings;
};

class RuntimeLighting
{
public:
    static RuntimeLightingFrame BuildFrame(const EntityManager& entities,
        const ComponentManager& components,
        const glm::vec3& cameraPosition,
        const glm::vec3& cameraForward,
        float cameraVerticalFovDegrees,
        float cameraAspect,
        float cameraFarPlane,
        int lightLimit,
        int shadowCascades,
        int profileShadowResolution,
        int maximumTextureSize);

    static glm::vec3 DirectionFromTransform(const glm::vec3& authoredDirection,
        const glm::vec3& eulerDegrees);
    static float DistanceAttenuation(float distance, float range);
    static float SpotAttenuation(const glm::vec3& lightToPoint,
        const glm::vec3& direction,
        float innerCos,
        float outerCos);
    static int ClampShadowResolution(int requested, int profileLimit, int deviceLimit);
};
