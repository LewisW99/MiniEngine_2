#pragma once
#include <string>
#include <vector>
#include <glm/vec3.hpp>
#include "../../ECS/Entity.h"

struct PhysicsComponent
{
    bool enabled = true;
    float mass = 1.0f;
    glm::vec3 velocity = { 0.0f, 0.0f, 0.0f };
    glm::vec3 accumulatedForce = { 0.0f, 0.0f, 0.0f };
    glm::vec3 previousPosition = { 0.0f, 0.0f, 0.0f };
    glm::vec3 interpolatedPosition = { 0.0f, 0.0f, 0.0f };
    float linearDamping = 0.02f;

    bool useGravity = true;
    bool grounded = false;
    float groundHeight = 0.0f;
    float slopeLimitDegrees = 45.0f;
    float stepOffset = 0.25f;

    float jumpImpulse = 5.5f;
    std::vector<EntityID> overlappingEntities{};
    std::vector<EntityID> collisionEntities{};
    std::vector<EntityID> previousCollisionEntities{};
    std::vector<std::string> overlappingTags{};
    std::vector<EntityID> triggerEntities{};
    std::vector<std::string> triggerTags{};
    std::vector<EntityID> previousTriggerEntities{};
};
