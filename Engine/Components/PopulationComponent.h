#pragma once

#include <cstdint>
#include "../Math/MathTypes.h"

enum class PopulationBehavior
{
    Idle = 0,
    Wander
};

struct PopulationComponent
{
    bool active = true;
    PopulationBehavior behavior = PopulationBehavior::Idle;
    float moveSpeed = 1.0f;
    float wanderRadius = 3.0f;
    float retargetSeconds = 2.0f;
    float despawnDistance = 0.0f;
    Vec3 spawnPoint{};
    Vec3 currentTarget{};
    float retargetTimer = 0.0f;
    uint32_t retargetCount = 0;
    bool initialized = false;
};
