#pragma once

#include <vector>
#include "../ECS/Entity.h"
#include "../Math/MathTypes.h"

enum class NavAgentMode
{
    Patrol = 0,
    Follow,
    Chase
};

struct NavAgentComponent
{
    NavAgentMode mode = NavAgentMode::Patrol;
    std::vector<Entity> waypointEntities;
    Entity targetEntity{};
    float speed = 2.0f;
    float stoppingDistance = 0.1f;
    float radius = 0.35f;
    float height = 1.8f;
    float maxSlopeDegrees = 45.0f;
    float stepHeight = 0.3f;
    float repathInterval = 0.5f;
    float repathTimer = 0.0f;
    std::vector<Vec3> pathPoints;
    uint32_t currentPathPoint = 0;
    uint32_t currentWaypointIndex = 0;
    bool loop = true;
    bool active = true;
};
