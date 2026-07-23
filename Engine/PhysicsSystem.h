#pragma once
#include "../Engine/ECS/EntityManager.h"
#include "../Engine/ECS/ComponentManager.h"
#include "../Engine/Math/MathTypes.h"
#include <cstdint>
#include <vector>

struct PhysicsQueryFilter
{
    std::uint32_t layerMask = 0xFFFFFFFFu;
    bool includeTriggers = false;
    Entity ignoredEntity{};
};

struct PhysicsRaycastHit
{
    bool hit = false;
    Entity entity{};
    Vec3 point{};
    Vec3 normal{};
    float distance = 0.0f;
};

namespace PhysicsSystem
{
    void Update(EntityManager& entities, ComponentManager& comps, float dt);
    PhysicsRaycastHit Raycast(
        const EntityManager& entities,
        ComponentManager& comps,
        const Vec3& origin,
        const Vec3& direction,
        float maxDistance,
        const PhysicsQueryFilter& filter = PhysicsQueryFilter{});
    std::vector<Entity> OverlapBox(
        const EntityManager& entities,
        ComponentManager& comps,
        const Vec3& center,
        const Vec3& halfExtents,
        const PhysicsQueryFilter& filter = PhysicsQueryFilter{});
    bool HasLineOfSight(
        const EntityManager& entities,
        ComponentManager& comps,
        const Vec3& from,
        const Vec3& to,
        const PhysicsQueryFilter& filter = PhysicsQueryFilter{});
}
