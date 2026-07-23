#pragma once

#include <glm/glm.hpp>
#include <string>

struct EnvironmentComponent
{
    glm::vec3 ambientColor{ 0.18f, 0.20f, 0.24f };
    glm::vec3 skyColor{ 0.38f, 0.48f, 0.68f };
    std::string skyboxPath;
    bool globalFog = false;
    glm::vec3 fogColor{ 0.18f, 0.18f, 0.20f };
    float fogStart = 12.0f;
    float fogEnd = 45.0f;
    float fogDensity = 0.02f;
    float exposure = 1.0f;
    float timeOfDay = 12.0f;
    bool timeOfDayEnabled = false;
    bool globalIllumination = false;
    int bounceCount = 2;
    float bounceIntensity = 0.5f;
};
