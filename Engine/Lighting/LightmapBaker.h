#pragma once

#include <filesystem>
#include <string>
#include <vector>
#include <glm/glm.hpp>
#include "../ECS/Entity.h"

class ComponentManager;
class EntityManager;
class EntityMeta;

struct LightmapBakeSettings
{
    std::filesystem::path outputDirectory;
    std::string sceneName = "Scene";
    int maxAtlasSize = 2048;
    int minTileSize = 32;
    int maxTileSize = 256;
};

struct LightmapBakeObjectResult
{
    Entity entity{};
    std::string name;
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    glm::vec2 uvScale{ 1.0f, 1.0f };
    glm::vec2 uvOffset{ 0.0f, 0.0f };
    glm::vec3 bakedColor{ 0.0f, 0.0f, 0.0f };
};

struct LightmapBakeResult
{
    bool success = false;
    std::string message;
    std::filesystem::path atlasPath;
    std::filesystem::path manifestPath;
    int atlasWidth = 0;
    int atlasHeight = 0;
    int staticObjectCount = 0;
    int lightCount = 0;
    std::vector<LightmapBakeObjectResult> objects;
};

class LightmapBaker
{
public:
    static LightmapBakeResult BakeScene(
        const EntityManager& entities,
        ComponentManager& components,
        EntityMeta& meta,
        const LightmapBakeSettings& settings);
};
