#include "pch.h"
#include "RuntimeLighting.h"

#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>
#include "../Components/EnvironmentComponent.h"
#include "../ECS/ComponentManager.h"
#include "../ECS/EntityManager.h"
#include "../TransformSystem.h"

namespace
{
    glm::vec3 ToGlm(const Vec3& value) { return { value.x, value.y, value.z }; }

    bool StableLightOrder(const RuntimeLight& lhs, const RuntimeLight& rhs)
    {
        if (std::abs(lhs.importance - rhs.importance) > 0.00001f)
        {
            return lhs.importance > rhs.importance;
        }
        if (lhs.type != rhs.type)
        {
            return static_cast<int>(lhs.type) < static_cast<int>(rhs.type);
        }
        if (lhs.entity.id != rhs.entity.id)
        {
            return lhs.entity.id < rhs.entity.id;
        }
        return lhs.entity.generation < rhs.entity.generation;
    }
}

glm::vec3 RuntimeLighting::DirectionFromTransform(const glm::vec3& authoredDirection,
    const glm::vec3& eulerDegrees)
{
    glm::vec3 direction = glm::length(authoredDirection) > 0.0001f
        ? glm::normalize(authoredDirection)
        : glm::vec3(0.0f, -1.0f, 0.0f);
    glm::mat4 rotation(1.0f);
    rotation = glm::rotate(rotation, glm::radians(eulerDegrees.x), glm::vec3(1.0f, 0.0f, 0.0f));
    rotation = glm::rotate(rotation, glm::radians(eulerDegrees.y), glm::vec3(0.0f, 1.0f, 0.0f));
    rotation = glm::rotate(rotation, glm::radians(eulerDegrees.z), glm::vec3(0.0f, 0.0f, 1.0f));
    return glm::normalize(glm::vec3(rotation * glm::vec4(direction, 0.0f)));
}

float RuntimeLighting::DistanceAttenuation(const float distance, const float range)
{
    if (range <= 0.0f || distance >= range)
    {
        return 0.0f;
    }
    const float normalized = std::max(distance, 0.0f) / range;
    const float smooth = std::max(1.0f - normalized * normalized, 0.0f);
    return (smooth * smooth) / std::max(1.0f + distance * distance, 1.0f);
}

float RuntimeLighting::SpotAttenuation(const glm::vec3& lightToPoint,
    const glm::vec3& direction,
    const float innerCos,
    const float outerCos)
{
    if (glm::length(lightToPoint) <= 0.0001f)
    {
        return 1.0f;
    }
    const float alignment = glm::dot(glm::normalize(lightToPoint), glm::normalize(direction));
    return glm::smoothstep(std::min(outerCos, innerCos), std::max(outerCos, innerCos), alignment);
}

int RuntimeLighting::ClampShadowResolution(const int requested, const int profileLimit, const int deviceLimit)
{
    const int hardLimit = std::max(0, std::min(profileLimit, deviceLimit));
    if (hardLimit < 64)
    {
        return 0;
    }
    int value = 64;
    while (value <= hardLimit / 2 && value < requested)
    {
        value *= 2;
    }
    return std::min(value, hardLimit);
}

RuntimeLightingFrame RuntimeLighting::BuildFrame(const EntityManager& entities,
    const ComponentManager& components,
    const glm::vec3& cameraPosition,
    const glm::vec3& cameraForward,
    const float cameraVerticalFovDegrees,
    const float cameraAspect,
    const float cameraFarPlane,
    const int lightLimit,
    const int shadowCascades,
    const int profileShadowResolution,
    const int maximumTextureSize)
{
    RuntimeLightingFrame frame;
    const int profileTile = ClampShadowResolution(profileShadowResolution, profileShadowResolution, maximumTextureSize);
    frame.shadowAtlasSize = profileTile > 0 ? std::min(profileTile * 4, maximumTextureSize) : 0;
    std::vector<RuntimeLight> candidates;
    for (EntityID id = 0; id < entities.GetMaxEntities(); ++id)
    {
        const Entity entity = entities.GetEntity(id);
        if (!entities.IsAlive(entity)) continue;
        if (components.HasComponent<EnvironmentComponent>(entity))
        {
            const auto& environment = components.GetComponent<EnvironmentComponent>(entity);
            frame.ambient += glm::max(environment.ambientColor * std::max(environment.exposure, 0.0f), glm::vec3(0.0f));
        }
        if (!components.HasComponent<LightComponent>(entity)) continue;
        const auto& source = components.GetComponent<LightComponent>(entity);
        if (!source.enabled || source.mode == LightMode::Baked) continue;
        ++frame.considered;

        RuntimeLight light;
        light.entity = entity;
        light.type = source.type;
        light.color = glm::max(source.color, glm::vec3(0.0f));
        light.intensity = std::max(source.intensity, 0.0f);
        light.range = std::max(source.range, 0.001f);
        light.layerMask = source.layerMask;
        light.castsShadows = source.castShadows && source.shadowMode != ShadowMode::None;
        light.shadowMode = source.shadowMode;
        light.shadowBias = std::clamp(source.shadowBias, 0.0f, 0.05f);
        light.shadowNormalBias = std::clamp(source.shadowNormalBias, 0.0f, 0.25f);
        light.shadowResolution = ClampShadowResolution(source.shadowResolution, profileShadowResolution, maximumTextureSize);
        light.staticShadowCache = source.staticShadowCache && source.mode != LightMode::Realtime;
        glm::vec3 rotation{ 0.0f };
        if (components.HasComponent<TransformComponent>(entity))
        {
            const auto& transform = components.GetComponent<TransformComponent>(entity);
            light.position = ToGlm(transform.position);
            rotation = ToGlm(transform.rotation);
        }
        light.direction = DirectionFromTransform(source.direction, rotation);
        const float inner = std::clamp(source.spotInnerAngle, 0.1f, 179.0f);
        const float outer = std::clamp(std::max(source.spotAngle, inner + 0.1f), inner + 0.1f, 179.5f);
        light.innerCos = std::cos(glm::radians(inner * 0.5f));
        light.outerCos = std::cos(glm::radians(outer * 0.5f));

        if (source.type == LightType::Ambient)
        {
            frame.ambient += light.color * light.intensity;
            continue;
        }
        const float distance = glm::length(light.position - cameraPosition);
        if (source.type != LightType::Directional && distance - light.range > cameraFarPlane)
        {
            ++frame.culledByRange;
            continue;
        }
        if (source.type != LightType::Directional && distance > light.range && distance > 0.0001f)
        {
            const glm::vec3 forward = glm::length(cameraForward) > 0.0001f ? glm::normalize(cameraForward) : glm::vec3(0.0f,0.0f,-1.0f);
            const float halfVertical = glm::radians(std::clamp(cameraVerticalFovDegrees, 1.0f, 179.0f) * 0.5f);
            const float halfHorizontal = std::atan(std::tan(halfVertical) * std::max(cameraAspect, 0.1f));
            const float sphereMargin = std::asin(std::clamp(light.range / distance, 0.0f, 1.0f));
            const float angle = std::acos(std::clamp(glm::dot(glm::normalize(light.position - cameraPosition), forward), -1.0f, 1.0f));
            if (angle > std::max(halfVertical, halfHorizontal) + sphereMargin)
            {
                ++frame.culledByFrustum;
                continue;
            }
        }
        const float luminance = glm::dot(light.color, glm::vec3(0.2126f, 0.7152f, 0.0722f));
        const float typePriority = source.type == LightType::Directional ? 100000.0f : source.type == LightType::Spot ? 100.0f : 10.0f;
        light.importance = typePriority + luminance * light.intensity * 100.0f +
            (source.type == LightType::Directional ? 0.0f : RuntimeLighting::DistanceAttenuation(distance, light.range) * 1000.0f);
        candidates.push_back(light);
    }

    std::stable_sort(candidates.begin(), candidates.end(), StableLightOrder);
    const std::size_t budget = static_cast<std::size_t>(std::clamp(lightLimit, 0,
        static_cast<int>(RuntimeLightingFrame::ShaderLightLimit)));
    if (candidates.size() > budget) frame.culledByBudget = candidates.size() - budget;
    candidates.resize(std::min(candidates.size(), budget));
    frame.lights = std::move(candidates);

    int tileIndex = 0;
    const int atlas = frame.shadowAtlasSize;
    const int tile = profileTile;
    const int columns = tile > 0 ? std::max(atlas / tile, 1) : 0;
    const int maxTiles = columns * columns;
    for (const RuntimeLight& light : frame.lights)
    {
        if (!light.castsShadows || light.shadowResolution == 0) continue;
        const int requestedSlices = shadowCascades <= 0 ? 0 : light.type == LightType::Directional
            ? std::clamp(shadowCascades, 1, 3)
            : light.type == LightType::Spot ? 1 : 0;
        if (requestedSlices == 0)
        {
            frame.warnings.push_back("Point and area shadows are disabled for this RC quality path.");
            continue;
        }
        for (int cascade = 0; cascade < requestedSlices; ++cascade)
        {
            if (tileIndex >= maxTiles)
            {
                frame.warnings.push_back("Shadow atlas budget exhausted; lower-priority shadows were skipped.");
                break;
            }
            frame.shadowAtlas.push_back({ light.entity, (tileIndex % columns) * tile,
                (tileIndex / columns) * tile, tile, cascade, light.shadowMode, light.staticShadowCache });
            ++tileIndex;
        }
    }
    if (frame.ambient == glm::vec3(0.0f)) frame.ambient = glm::vec3(0.08f, 0.09f, 0.11f);
    return frame;
}
