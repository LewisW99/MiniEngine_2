#pragma once

#include <string>
#include <glm/glm.hpp>

struct StaticSceneComponent
{
    bool isStatic = true;
    bool includeInLightBake = true;
    bool contributeGI = true;
    bool receiveLightmap = true;
    bool castBakedShadows = true;
    int lightmapSize = 512;
    std::string lightmapPath;
    glm::vec2 lightmapUvScale{ 1.0f, 1.0f };
    glm::vec2 lightmapUvOffset{ 0.0f, 0.0f };
    glm::vec3 bakedLighting{ 1.0f, 1.0f, 1.0f };
};
