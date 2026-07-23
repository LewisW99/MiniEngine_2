#include "pch.h"
#include "LightmapBaker.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <nlohmann/json.hpp>
#include "../Components/EnvironmentComponent.h"
#include "../Components/LightComponent.h"
#include "../Components/MeshComponent.h"
#include "../Components/StaticSceneComponent.h"
#include "../ECS/ComponentManager.h"
#include "../ECS/EntityManager.h"
#include "../ECS/EntityMeta.h"
#include "../TransformSystem.h"

using json = nlohmann::json;

namespace
{
    struct BakeLight
    {
        LightComponent light;
        glm::vec3 position{ 0.0f, 0.0f, 0.0f };
    };

    struct BakeObject
    {
        Entity entity{};
        std::string name;
        glm::vec3 position{ 0.0f, 0.0f, 0.0f };
        int requestedSize = 64;
    };

    glm::vec3 ClampColor(const glm::vec3& value)
    {
        return glm::clamp(value, glm::vec3(0.0f), glm::vec3(1.0f));
    }

    std::uint8_t ToByte(const float value)
    {
        return static_cast<std::uint8_t>(std::clamp(value, 0.0f, 1.0f) * 255.0f + 0.5f);
    }

    std::string SanitizeFileStem(std::string value)
    {
        if (value.empty())
        {
            value = "Scene";
        }

        for (char& ch : value)
        {
            const bool valid = std::isalnum(static_cast<unsigned char>(ch)) || ch == '-' || ch == '_';
            if (!valid)
            {
                ch = '_';
            }
        }
        return value;
    }

    glm::vec3 ReadPosition(const ComponentManager& components, const Entity entity)
    {
        if (!components.HasComponent<TransformComponent>(entity))
        {
            return {};
        }

        const auto& transform = components.GetComponent<TransformComponent>(entity);
        return { transform.position.x, transform.position.y, transform.position.z };
    }

    std::vector<BakeLight> CollectBakeLights(const EntityManager& entities, const ComponentManager& components)
    {
        std::vector<BakeLight> lights;
        for (EntityID id = 0; id < entities.GetMaxEntities(); ++id)
        {
            const Entity entity = entities.GetEntity(id);
            if (!entities.IsAlive(entity) || !components.HasComponent<LightComponent>(entity))
            {
                continue;
            }

            const auto& light = components.GetComponent<LightComponent>(entity);
            if (!light.enabled || (!light.includeInBake && light.mode == LightMode::Realtime))
            {
                continue;
            }

            lights.push_back({ light, ReadPosition(components, entity) });
        }
        return lights;
    }

    std::vector<BakeObject> CollectBakeObjects(
        const EntityManager& entities,
        const ComponentManager& components,
        EntityMeta& meta,
        const LightmapBakeSettings& settings)
    {
        std::vector<BakeObject> objects;
        for (EntityID id = 0; id < entities.GetMaxEntities(); ++id)
        {
            const Entity entity = entities.GetEntity(id);
            if (!entities.IsAlive(entity) ||
                !components.HasComponent<StaticSceneComponent>(entity) ||
                !components.HasComponent<TransformComponent>(entity))
            {
                continue;
            }

            const auto& staticScene = components.GetComponent<StaticSceneComponent>(entity);
            if (!staticScene.isStatic || !staticScene.includeInLightBake || !staticScene.receiveLightmap)
            {
                continue;
            }

            const int requestedSize = std::clamp(
                staticScene.lightmapSize,
                settings.minTileSize,
                settings.maxTileSize);

            objects.push_back({
                entity,
                meta.GetName(entity).empty() ? ("Entity_" + std::to_string(entity.id)) : meta.GetName(entity),
                ReadPosition(components, entity),
                requestedSize
                });
        }
        return objects;
    }

    glm::vec3 ResolveAmbient(const EntityManager& entities, const ComponentManager& components)
    {
        for (EntityID id = 0; id < entities.GetMaxEntities(); ++id)
        {
            const Entity entity = entities.GetEntity(id);
            if (entities.IsAlive(entity) && components.HasComponent<EnvironmentComponent>(entity))
            {
                const auto& environment = components.GetComponent<EnvironmentComponent>(entity);
                return ClampColor(environment.ambientColor * environment.exposure);
            }
        }

        return { 0.08f, 0.09f, 0.11f };
    }

    glm::vec3 EvaluateLightAtObject(const BakeLight& bakeLight, const glm::vec3& objectPosition)
    {
        const auto& light = bakeLight.light;
        const glm::vec3 base = light.color * std::max(light.intensity, 0.0f);

        switch (light.type)
        {
        case LightType::Directional:
        {
            const glm::vec3 direction = glm::length(light.direction) > 0.0001f
                ? glm::normalize(light.direction)
                : glm::vec3{ 0.0f, -1.0f, 0.0f };
            const float facing = std::clamp(glm::dot(-direction, glm::vec3(0.25f, 0.85f, 0.2f)), 0.12f, 1.0f);
            return base * facing;
        }
        case LightType::Ambient:
            return base * 0.35f;
        case LightType::Point:
        case LightType::Spot:
        case LightType::Area:
        {
            const float range = std::max(light.range, 0.001f);
            const float distance = glm::length(objectPosition - bakeLight.position);
            float attenuation = std::clamp(1.0f - (distance / range), 0.0f, 1.0f);
            attenuation *= attenuation;
            if (light.type == LightType::Spot)
            {
                attenuation *= std::clamp(light.spotAngle / 90.0f, 0.15f, 1.0f);
            }
            if (light.type == LightType::Area)
            {
                attenuation *= std::clamp((light.areaWidth + light.areaHeight) * 0.25f, 0.25f, 2.0f);
            }
            return base * attenuation;
        }
        default:
            return {};
        }
    }

    glm::vec3 EvaluateBakedColor(
        const BakeObject& object,
        const std::vector<BakeLight>& lights,
        const glm::vec3& ambient,
        const ComponentManager& components)
    {
        glm::vec3 direct = ambient;
        float averageBounce = 0.0f;
        float ao = 0.0f;

        for (const BakeLight& light : lights)
        {
            const glm::vec3 contribution = EvaluateLightAtObject(light, object.position);
            direct += contribution;
            averageBounce += (contribution.r + contribution.g + contribution.b) / 3.0f * static_cast<float>(std::max(light.light.bounceCount, 0));
            ao = std::max(ao, light.light.ambientOcclusion);
        }

        const bool contributesGi = components.HasComponent<StaticSceneComponent>(object.entity) &&
            components.GetComponent<StaticSceneComponent>(object.entity).contributeGI;
        const glm::vec3 bounce = contributesGi
            ? glm::vec3(std::clamp(averageBounce * 0.035f, 0.0f, 0.35f))
            : glm::vec3(0.0f);
        const float occlusion = std::clamp(1.0f - ao * 0.35f, 0.4f, 1.0f);
        return ClampColor((direct + bounce) * occlusion);
    }

    bool WritePpm(
        const std::filesystem::path& path,
        const int width,
        const int height,
        const std::vector<std::uint8_t>& pixels)
    {
        if (width <= 0 || height <= 0 || pixels.size() != static_cast<std::size_t>(width * height * 3))
        {
            return false;
        }

        std::ofstream file(path, std::ios::binary);
        if (!file.is_open())
        {
            return false;
        }

        file << "P6\n" << width << " " << height << "\n255\n";
        file.write(reinterpret_cast<const char*>(pixels.data()), static_cast<std::streamsize>(pixels.size()));
        return file.good();
    }

    int NextPowerOfTwo(const int value)
    {
        int result = 1;
        while (result < value)
        {
            result *= 2;
        }
        return result;
    }
}

LightmapBakeResult LightmapBaker::BakeScene(
    const EntityManager& entities,
    ComponentManager& components,
    EntityMeta& meta,
    const LightmapBakeSettings& settings)
{
    LightmapBakeResult result;
    const std::vector<BakeObject> objects = CollectBakeObjects(entities, components, meta, settings);
    const std::vector<BakeLight> lights = CollectBakeLights(entities, components);
    result.staticObjectCount = static_cast<int>(objects.size());
    result.lightCount = static_cast<int>(lights.size());

    if (objects.empty())
    {
        result.message = "No static lightmap receivers were found.";
        return result;
    }

    if (lights.empty())
    {
        result.message = "No baked or mixed lights were found.";
        return result;
    }

    std::error_code ec;
    std::filesystem::create_directories(settings.outputDirectory, ec);
    if (ec)
    {
        result.message = "Failed to create lightmap output directory: " + ec.message();
        return result;
    }

    int tileSize = settings.minTileSize;
    for (const BakeObject& object : objects)
    {
        tileSize = std::max(tileSize, object.requestedSize);
    }
    tileSize = std::clamp(tileSize, settings.minTileSize, settings.maxTileSize);

    const int columns = std::max(1, static_cast<int>(std::ceil(std::sqrt(static_cast<float>(objects.size())))));
    const int rows = std::max(1, static_cast<int>(std::ceil(static_cast<float>(objects.size()) / static_cast<float>(columns))));
    result.atlasWidth = std::min(NextPowerOfTwo(columns * tileSize), std::max(settings.maxAtlasSize, tileSize));
    result.atlasHeight = std::min(NextPowerOfTwo(rows * tileSize), std::max(settings.maxAtlasSize, tileSize));

    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(result.atlasWidth * result.atlasHeight * 3), 12);
    const glm::vec3 ambient = ResolveAmbient(entities, components);
    result.objects.reserve(objects.size());

    for (std::size_t index = 0; index < objects.size(); ++index)
    {
        const BakeObject& object = objects[index];
        const int column = static_cast<int>(index) % columns;
        const int row = static_cast<int>(index) / columns;
        const int x = column * tileSize;
        const int y = row * tileSize;
        const glm::vec3 bakedColor = EvaluateBakedColor(object, lights, ambient, components);

        for (int py = 0; py < tileSize && y + py < result.atlasHeight; ++py)
        {
            for (int px = 0; px < tileSize && x + px < result.atlasWidth; ++px)
            {
                const float u = static_cast<float>(px) / static_cast<float>(std::max(tileSize - 1, 1));
                const float v = static_cast<float>(py) / static_cast<float>(std::max(tileSize - 1, 1));
                const float chartShade = 0.82f + 0.18f * std::sin((u + v + static_cast<float>(index) * 0.173f) * 6.2831853f);
                const glm::vec3 finalColor = ClampColor(bakedColor * chartShade);
                const std::size_t pixelIndex = static_cast<std::size_t>(((y + py) * result.atlasWidth + (x + px)) * 3);
                pixels[pixelIndex + 0] = ToByte(finalColor.r);
                pixels[pixelIndex + 1] = ToByte(finalColor.g);
                pixels[pixelIndex + 2] = ToByte(finalColor.b);
            }
        }

        LightmapBakeObjectResult objectResult;
        objectResult.entity = object.entity;
        objectResult.name = object.name;
        objectResult.x = x;
        objectResult.y = y;
        objectResult.width = std::min(tileSize, result.atlasWidth - x);
        objectResult.height = std::min(tileSize, result.atlasHeight - y);
        objectResult.uvScale = {
            static_cast<float>(objectResult.width) / static_cast<float>(result.atlasWidth),
            static_cast<float>(objectResult.height) / static_cast<float>(result.atlasHeight)
        };
        objectResult.uvOffset = {
            static_cast<float>(objectResult.x) / static_cast<float>(result.atlasWidth),
            static_cast<float>(objectResult.y) / static_cast<float>(result.atlasHeight)
        };
        objectResult.bakedColor = bakedColor;
        result.objects.push_back(objectResult);
    }

    const std::string fileStem = SanitizeFileStem(settings.sceneName) + "_lightmap";
    result.atlasPath = settings.outputDirectory / (fileStem + ".ppm");
    result.manifestPath = settings.outputDirectory / (fileStem + ".json");
    if (!WritePpm(result.atlasPath, result.atlasWidth, result.atlasHeight, pixels))
    {
        result.message = "Failed to write lightmap atlas: " + result.atlasPath.generic_string();
        return result;
    }

    json objectEntries = json::array();
    for (const auto& object : result.objects)
    {
        objectEntries.push_back({
            { "entityId", object.entity.id },
            { "entityGeneration", object.entity.generation },
            { "name", object.name },
            { "x", object.x },
            { "y", object.y },
            { "width", object.width },
            { "height", object.height },
            { "uvScale", { object.uvScale.x, object.uvScale.y } },
            { "uvOffset", { object.uvOffset.x, object.uvOffset.y } },
            { "bakedColor", { object.bakedColor.r, object.bakedColor.g, object.bakedColor.b } }
            });

        if (components.HasComponent<StaticSceneComponent>(object.entity))
        {
            auto& staticScene = components.GetComponent<StaticSceneComponent>(object.entity);
            staticScene.lightmapPath = result.atlasPath.generic_string();
            staticScene.lightmapUvScale = object.uvScale;
            staticScene.lightmapUvOffset = object.uvOffset;
            staticScene.bakedLighting = object.bakedColor;
        }
    }

    for (EntityID id = 0; id < entities.GetMaxEntities(); ++id)
    {
        const Entity entity = entities.GetEntity(id);
        if (!entities.IsAlive(entity) || !components.HasComponent<LightComponent>(entity))
        {
            continue;
        }

        auto& light = components.GetComponent<LightComponent>(entity);
        if (light.includeInBake || light.mode == LightMode::Baked || light.mode == LightMode::Mixed)
        {
            light.baked = true;
            light.lightmapPath = result.atlasPath.generic_string();
        }
    }

    const json manifest = {
        { "format", "MiniEngineLightmapBake" },
        { "version", 1 },
        { "scene", settings.sceneName },
        { "atlasPath", result.atlasPath.generic_string() },
        { "atlasWidth", result.atlasWidth },
        { "atlasHeight", result.atlasHeight },
        { "staticObjectCount", result.staticObjectCount },
        { "lightCount", result.lightCount },
        { "objects", objectEntries }
    };

    std::ofstream manifestFile(result.manifestPath);
    if (!manifestFile.is_open())
    {
        result.message = "Lightmap atlas was written, but manifest failed: " + result.manifestPath.generic_string();
        return result;
    }
    manifestFile << manifest.dump(4);

    std::ostringstream message;
    message << "Baked " << result.staticObjectCount << " object(s) using "
        << result.lightCount << " light(s) into " << result.atlasWidth << "x" << result.atlasHeight << " atlas.";
    result.message = message.str();
    result.success = true;
    return result;
}
