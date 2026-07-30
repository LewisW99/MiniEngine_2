#pragma once
#include "../Engine/ECS/EntityManager.h"
#include "../Engine/ECS/ComponentManager.h"
#include "../Engine/Math/MathTypes.h"
#include "../Engine/Physics/PhysicsContracts.h"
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

enum class PhysicsBackendKind { BuiltInDeterministic = 0 };

namespace PhysicsSystem
{
    PhysicsBackendKind GetBackendKind();
    const char* GetBackendName();
    PhysicsBackendCapabilities GetBackendCapabilities();
    ColliderHandle GetColliderHandle(Entity entity);
    bool IsColliderHandleValid(const EntityManager& entities, ColliderHandle handle);
    float GetFixedTimeStep();
    int GetMaximumFixedSteps();
    struct StepStats
    {
        int fixedSteps = 0;
        float interpolationAlpha = 0.0f;
    };

    void Reset();
    StepStats Update(EntityManager& entities, ComponentManager& comps, float dt);
    PhysicsRaycastHit Raycast(
        const EntityManager& entities,
        ComponentManager& comps,
        const Vec3& origin,
        const Vec3& direction,
        float maxDistance,
        const PhysicsQueryFilter& filter = PhysicsQueryFilter{});
    PhysicsRaycastHit SweepSphere(
        const EntityManager& entities, ComponentManager& comps,
        const Vec3& origin, float radius, const Vec3& direction, float maxDistance,
        const PhysicsQueryFilter& filter = PhysicsQueryFilter{});
    std::vector<Entity> OverlapSphere(
        const EntityManager& entities, ComponentManager& comps,
        const Vec3& center, float radius,
        const PhysicsQueryFilter& filter = PhysicsQueryFilter{});
    std::vector<Entity> OverlapBox(
        const EntityManager& entities,
        ComponentManager& comps,
        const Vec3& center,
        const Vec3& halfExtents,
        const PhysicsQueryFilter& filter = PhysicsQueryFilter{});
    void AddForce(ComponentManager& comps, Entity entity, const Vec3& force);
    void AddImpulse(ComponentManager& comps, Entity entity, const Vec3& impulse);
    bool MoveCharacter(
        const EntityManager& entities, ComponentManager& comps, Entity entity,
        const Vec3& displacement, const PhysicsQueryFilter& filter = PhysicsQueryFilter{});
    bool HasLineOfSight(
        const EntityManager& entities,
        ComponentManager& comps,
        const Vec3& from,
        const Vec3& to,
        const PhysicsQueryFilter& filter = PhysicsQueryFilter{});
}
