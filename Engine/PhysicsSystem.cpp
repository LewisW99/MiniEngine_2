#include "pch.h"
#include "PhysicsSystem.h"

#include "Components/ColliderComponent.h"
#include "Components/TagComponent.h"
#include "TransformSystem.h"

#include <glm/glm.hpp>
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <string>
#include "TransformSystem.h"
#include "Components/Physics/PhysicsComponent.h"

static constexpr float Gravity = -9.81f;
static constexpr float RayEpsilon = 0.00001f;

static Vec3 ScaledHalfExtents(const ColliderComponent& collider, const TransformComponent& transform)
{
    return {
        std::abs(transform.scale.x) * collider.halfExtents.x,
        std::abs(transform.scale.y) * collider.halfExtents.y,
        std::abs(transform.scale.z) * collider.halfExtents.z
    };
}

static bool PassesQueryFilter(
    const Entity entity,
    const ColliderComponent& collider,
    const PhysicsQueryFilter& filter)
{
    if (entity == filter.ignoredEntity || collider.mode == CollisionMode::None)
    {
        return false;
    }

    if (!filter.includeTriggers && collider.mode == CollisionMode::Trigger)
    {
        return false;
    }

    return (collider.layer & filter.layerMask) != 0u;
}

static bool AABBOverlap(
    const Vec3& aPos,
    const Vec3& aHalf,
    const Vec3& bPos,
    const Vec3& bHalf)
{
    return
        std::abs(aPos.x - bPos.x) <= (aHalf.x + bHalf.x) &&
        std::abs(aPos.y - bPos.y) <= (aHalf.y + bHalf.y) &&
        std::abs(aPos.z - bPos.z) <= (aHalf.z + bHalf.z);
}

static bool CanCollide(const ColliderComponent& a, const ColliderComponent& b)
{
    return (a.mask & b.layer) != 0u && (b.mask & a.layer) != 0u;
}

static bool RayIntersectsAabb(
    const glm::vec3& origin,
    const glm::vec3& direction,
    const glm::vec3& boxMin,
    const glm::vec3& boxMax,
    const float maxDistance,
    float& outDistance,
    glm::vec3& outNormal)
{
    float tMin = 0.0f;
    float tMax = maxDistance;
    glm::vec3 hitNormal{ 0.0f, 0.0f, 0.0f };

    for (int axis = 0; axis < 3; ++axis)
    {
        if (std::abs(direction[axis]) < RayEpsilon)
        {
            if (origin[axis] < boxMin[axis] || origin[axis] > boxMax[axis])
            {
                return false;
            }
            continue;
        }

        const float invDirection = 1.0f / direction[axis];
        float t1 = (boxMin[axis] - origin[axis]) * invDirection;
        float t2 = (boxMax[axis] - origin[axis]) * invDirection;
        float normalSign = -1.0f;

        if (t1 > t2)
        {
            std::swap(t1, t2);
            normalSign = 1.0f;
        }

        if (t1 > tMin)
        {
            tMin = t1;
            hitNormal = glm::vec3{ 0.0f, 0.0f, 0.0f };
            hitNormal[axis] = normalSign;
        }

        tMax = std::min(tMax, t2);
        if (tMin > tMax)
        {
            return false;
        }
    }

    outDistance = tMin;
    outNormal = hitNormal;
    return tMin <= maxDistance;
}

static void RecordOverlap(
    ComponentManager& comps,
    const Entity entity,
    const Entity other,
    const bool isTriggerPair)
{
    if (!comps.HasComponent<PhysicsComponent>(entity))
    {
        return;
    }

    auto& physics = comps.GetComponent<PhysicsComponent>(entity);
    physics.overlappingEntities.push_back(other.id);

    if (comps.HasComponent<TagComponent>(other))
    {
        const auto& tag = comps.GetComponent<TagComponent>(other);
        if (!tag.tag.empty())
        {
            physics.overlappingTags.push_back(tag.tag);
            if (isTriggerPair)
            {
                physics.triggerTags.push_back(tag.tag);
            }
        }
    }

    if (isTriggerPair)
    {
        physics.triggerEntities.push_back(other.id);
    }
}

void PhysicsSystem::Update(
    EntityManager& entities,
    ComponentManager& comps,
    float dt
)
{
    const uint32_t maxEntities = entities.GetMaxEntities();

    for (uint32_t id = 0; id < maxEntities; ++id)
    {
        Entity e = entities.GetEntity(id);

        if (!entities.IsAlive(e))
            continue;

        if (!comps.HasComponent<PhysicsComponent>(e) ||
            !comps.HasComponent<TransformComponent>(e))
            continue;

        auto& physics =
            comps.GetComponent<PhysicsComponent>(e);

        physics.overlappingEntities.clear();
        physics.overlappingTags.clear();
        physics.triggerEntities.clear();
        physics.triggerTags.clear();

        auto& transform =
            comps.GetComponent<TransformComponent>(e);

        if (!physics.enabled)
            continue;

        // ------------------------------------------------------------
        // APPLY GRAVITY
        // ------------------------------------------------------------
        if (physics.useGravity && !physics.grounded)
            physics.velocity.y += Gravity * dt;

        // ------------------------------------------------------------
        // INTEGRATE VELOCITY
        // ------------------------------------------------------------
        transform.position.x += physics.velocity.x * dt;
        transform.position.y += physics.velocity.y * dt;
        transform.position.z += physics.velocity.z * dt;

        // ------------------------------------------------------------
        // GROUND CLAMP
        // ------------------------------------------------------------
        if (transform.position.y <= physics.groundHeight)
        {
            transform.position.y = physics.groundHeight;
            physics.velocity.y = 0.0f;
            physics.grounded = true;
        }
        else
        {
            physics.grounded = false;
        }

        // ------------------------------------------------------------
        // COLLISIONS
        // ------------------------------------------------------------
        if (!comps.HasComponent<ColliderComponent>(e))
            continue;

        auto& colA =
            comps.GetComponent<ColliderComponent>(e);

        if (colA.isStatic || colA.mode == CollisionMode::None)
            continue;

        for (uint32_t otherID = 0; otherID < maxEntities; ++otherID)
        {
            if (otherID == id)
                continue;

            Entity other = entities.GetEntity(otherID);

            if (!entities.IsAlive(other))
                continue;

            if (!comps.HasComponent<ColliderComponent>(other) ||
                !comps.HasComponent<TransformComponent>(other))
                continue;

            auto& colB =
                comps.GetComponent<ColliderComponent>(other);

            if (colB.mode == CollisionMode::None)
                continue;

            if (!CanCollide(colA, colB))
                continue;

            if (!colB.isStatic && otherID < id)
                continue;

            auto& otherTransform =
                comps.GetComponent<TransformComponent>(other);

            const Vec3 halfA = ScaledHalfExtents(colA, transform);
            const Vec3 halfB = ScaledHalfExtents(colB, otherTransform);

            if (!AABBOverlap(
                transform.position, halfA,
                otherTransform.position, halfB))
                continue;

            const bool isTriggerPair =
                colA.mode == CollisionMode::Trigger ||
                colB.mode == CollisionMode::Trigger;
            const bool isBlockingPair =
                colA.mode == CollisionMode::Blocking &&
                colB.mode == CollisionMode::Blocking;

            RecordOverlap(comps, e, other, isTriggerPair);
            RecordOverlap(comps, other, e, isTriggerPair);

            if (!isBlockingPair || isTriggerPair)
                continue;

            // --------------------------------------------------------
            // PENETRATION DEPTH (component-wise)
            // --------------------------------------------------------
            float dx = transform.position.x - otherTransform.position.x;
            float px = (halfA.x + halfB.x) - std::abs(dx);

            float dy = transform.position.y - otherTransform.position.y;
            float py = (halfA.y + halfB.y) - std::abs(dy);

            float dz = transform.position.z - otherTransform.position.z;
            float pz = (halfA.z + halfB.z) - std::abs(dz);

            // Resolve smallest penetration axis
            if (px < py && px < pz)
            {
                transform.position.x += (dx < 0.0f ? -px : px);
                physics.velocity.x = 0.0f;
            }
            else if (py < pz)
            {
                transform.position.y += (dy < 0.0f ? -py : py);
                physics.velocity.y = 0.0f;

                if (dy > 0.0f)
                    physics.grounded = true;
            }
            else
            {
                transform.position.z += (dz < 0.0f ? -pz : pz);
                physics.velocity.z = 0.0f;
            }
        }
    }
}

PhysicsRaycastHit PhysicsSystem::Raycast(
    const EntityManager& entities,
    ComponentManager& comps,
    const Vec3& origin,
    const Vec3& direction,
    const float maxDistance,
    const PhysicsQueryFilter& filter)
{
    PhysicsRaycastHit closest{};
    float closestDistance = maxDistance;
    const glm::vec3 rayOrigin{ origin.x, origin.y, origin.z };
    glm::vec3 rayDirection{ direction.x, direction.y, direction.z };
    const float length = glm::length(rayDirection);
    if (length <= RayEpsilon || maxDistance <= 0.0f)
    {
        return closest;
    }
    rayDirection /= length;

    for (EntityID id = 0; id < entities.GetMaxEntities(); ++id)
    {
        const Entity entity = entities.GetEntity(id);
        if (!entities.IsAlive(entity) ||
            !comps.HasComponent<TransformComponent>(entity) ||
            !comps.HasComponent<ColliderComponent>(entity))
        {
            continue;
        }

        const auto& collider = comps.GetComponent<ColliderComponent>(entity);
        if (!PassesQueryFilter(entity, collider, filter))
        {
            continue;
        }

        const auto& transform = comps.GetComponent<TransformComponent>(entity);
        const Vec3 half = ScaledHalfExtents(collider, transform);
        const glm::vec3 center{ transform.position.x, transform.position.y, transform.position.z };
        const glm::vec3 extents{ half.x, half.y, half.z };

        float distance = 0.0f;
        glm::vec3 normal{ 0.0f, 0.0f, 0.0f };
        if (!RayIntersectsAabb(
            rayOrigin,
            rayDirection,
            center - extents,
            center + extents,
            closestDistance,
            distance,
            normal))
        {
            continue;
        }

        closest.hit = true;
        closest.entity = entity;
        closest.distance = distance;
        const glm::vec3 point = rayOrigin + rayDirection * distance;
        closest.point = { point.x, point.y, point.z };
        closest.normal = { normal.x, normal.y, normal.z };
        closestDistance = distance;
    }

    return closest;
}

std::vector<Entity> PhysicsSystem::OverlapBox(
    const EntityManager& entities,
    ComponentManager& comps,
    const Vec3& center,
    const Vec3& halfExtents,
    const PhysicsQueryFilter& filter)
{
    std::vector<Entity> overlaps;
    for (EntityID id = 0; id < entities.GetMaxEntities(); ++id)
    {
        const Entity entity = entities.GetEntity(id);
        if (!entities.IsAlive(entity) ||
            !comps.HasComponent<TransformComponent>(entity) ||
            !comps.HasComponent<ColliderComponent>(entity))
        {
            continue;
        }

        const auto& collider = comps.GetComponent<ColliderComponent>(entity);
        if (!PassesQueryFilter(entity, collider, filter))
        {
            continue;
        }

        const auto& transform = comps.GetComponent<TransformComponent>(entity);
        if (AABBOverlap(center, halfExtents, transform.position, ScaledHalfExtents(collider, transform)))
        {
            overlaps.push_back(entity);
        }
    }

    return overlaps;
}

bool PhysicsSystem::HasLineOfSight(
    const EntityManager& entities,
    ComponentManager& comps,
    const Vec3& from,
    const Vec3& to,
    const PhysicsQueryFilter& filter)
{
    const Vec3 delta{ to.x - from.x, to.y - from.y, to.z - from.z };
    const float distance = std::sqrt(delta.x * delta.x + delta.y * delta.y + delta.z * delta.z);
    if (distance <= RayEpsilon)
    {
        return true;
    }

    return !Raycast(entities, comps, from, delta, distance, filter).hit;
}
