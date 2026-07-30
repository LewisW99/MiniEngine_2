#include "pch.h"
#include "PhysicsSystem.h"

#include "Components/ColliderComponent.h"
#include "Components/TagComponent.h"
#include "EventBus.h"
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
static constexpr float FixedTimeStep = 1.0f / 60.0f;
static constexpr int MaximumFixedSteps = 8;
static float gPhysicsAccumulator = 0.0f;

static Vec3 ScaledHalfExtents(const ColliderComponent& collider, const TransformComponent& transform)
{
    const float sx = std::abs(transform.scale.x), sy = std::abs(transform.scale.y), sz = std::abs(transform.scale.z);
    if (collider.shape == ColliderShape::Sphere)
    {
        const float radius = collider.radius * std::max({sx, sy, sz});
        return {radius, radius, radius};
    }
    if (collider.shape == ColliderShape::Capsule)
    {
        return {collider.radius * sx, (collider.capsuleHalfHeight + collider.radius) * sy, collider.radius * sz};
    }
    return {sx * collider.halfExtents.x, sy * collider.halfExtents.y, sz * collider.halfExtents.z};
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
    else
    {
        physics.collisionEntities.push_back(other.id);
    }
}

static void FixedUpdate(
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
        physics.collisionEntities.clear();
        physics.overlappingTags.clear();
        physics.triggerEntities.clear();
        physics.triggerTags.clear();

        auto& transform =
            comps.GetComponent<TransformComponent>(e);

        if (!physics.enabled)
            continue;

        const ColliderComponent* bodyCollider = comps.HasComponent<ColliderComponent>(e)
            ? &comps.GetComponent<ColliderComponent>(e) : nullptr;
        const PhysicsBodyType bodyType = bodyCollider == nullptr
            ? PhysicsBodyType::Dynamic
            : (bodyCollider->isStatic ? PhysicsBodyType::Static : bodyCollider->bodyType);
        if (bodyType == PhysicsBodyType::Static)
        {
            physics.velocity = {};
            physics.accumulatedForce = {};
            continue;
        }

        physics.previousPosition = glm::vec3{ transform.position.x, transform.position.y, transform.position.z };
        if (bodyType == PhysicsBodyType::Dynamic)
        {
            const float inverseMass = physics.mass > 0.0001f ? 1.0f / physics.mass : 0.0f;
            physics.velocity += physics.accumulatedForce * inverseMass * dt;
            physics.accumulatedForce = {};
        }

        // ------------------------------------------------------------
        // APPLY GRAVITY
        // ------------------------------------------------------------
        if (bodyType == PhysicsBodyType::Dynamic && physics.useGravity && !physics.grounded)
            physics.velocity.y += Gravity * dt;

        // ------------------------------------------------------------
        // INTEGRATE VELOCITY
        // ------------------------------------------------------------
        transform.position.x += physics.velocity.x * dt;
        transform.position.y += physics.velocity.y * dt;
        transform.position.z += physics.velocity.z * dt;
        const float damping = std::clamp(1.0f - physics.linearDamping * dt, 0.0f, 1.0f);
        physics.velocity *= damping;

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

        if (colA.isStatic || colA.bodyType == PhysicsBodyType::Static || colA.mode == CollisionMode::None)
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

            if (!colB.isStatic && colB.bodyType != PhysicsBodyType::Static && otherID < id)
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
            const std::string eventName = isTriggerPair ? "PhysicsTrigger" : "PhysicsContact";
            EventBus::Publish({eventName, e.id, e.generation, "overlap", std::to_string(other.id) + ":" + std::to_string(other.generation)});
            EventBus::Publish({eventName, other.id, other.generation, "overlap", std::to_string(e.id) + ":" + std::to_string(e.generation)});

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

PhysicsRaycastHit PhysicsSystem::SweepSphere(
    const EntityManager& entities, ComponentManager& comps, const Vec3& origin,
    const float radius, const Vec3& direction, const float maxDistance, const PhysicsQueryFilter& filter)
{
    PhysicsRaycastHit closest{};
    float closestDistance = maxDistance;
    glm::vec3 rayDirection{ direction.x, direction.y, direction.z };
    const float directionLength = glm::length(rayDirection);
    if (directionLength <= RayEpsilon || radius < 0.0f || maxDistance <= 0.0f) return closest;
    rayDirection /= directionLength;
    const glm::vec3 rayOrigin{ origin.x, origin.y, origin.z };
    for (EntityID id = 0; id < entities.GetMaxEntities(); ++id)
    {
        const Entity entity = entities.GetEntity(id);
        if (!entities.IsAlive(entity) || !comps.HasComponent<TransformComponent>(entity) || !comps.HasComponent<ColliderComponent>(entity)) continue;
        const auto& collider = comps.GetComponent<ColliderComponent>(entity);
        if (!PassesQueryFilter(entity, collider, filter)) continue;
        const auto& transform = comps.GetComponent<TransformComponent>(entity);
        const Vec3 half = ScaledHalfExtents(collider, transform);
        const glm::vec3 center{ transform.position.x, transform.position.y, transform.position.z };
        const glm::vec3 extents{ half.x + radius, half.y + radius, half.z + radius };
        float distance = 0.0f; glm::vec3 normal{};
        if (!RayIntersectsAabb(rayOrigin, rayDirection, center - extents, center + extents, closestDistance, distance, normal)) continue;
        closest.hit = true; closest.entity = entity; closest.distance = distance;
        const glm::vec3 point = rayOrigin + rayDirection * distance;
        closest.point = { point.x, point.y, point.z }; closest.normal = { normal.x, normal.y, normal.z }; closestDistance = distance;
    }
    return closest;
}

std::vector<Entity> PhysicsSystem::OverlapSphere(
    const EntityManager& entities, ComponentManager& comps, const Vec3& center,
    const float radius, const PhysicsQueryFilter& filter)
{
    std::vector<Entity> overlaps;
    const glm::vec3 sphereCenter{ center.x, center.y, center.z };
    for (EntityID id = 0; id < entities.GetMaxEntities(); ++id)
    {
        const Entity entity = entities.GetEntity(id);
        if (!entities.IsAlive(entity) || !comps.HasComponent<TransformComponent>(entity) || !comps.HasComponent<ColliderComponent>(entity)) continue;
        const auto& collider = comps.GetComponent<ColliderComponent>(entity);
        if (!PassesQueryFilter(entity, collider, filter)) continue;
        const auto& transform = comps.GetComponent<TransformComponent>(entity);
        const Vec3 half = ScaledHalfExtents(collider, transform);
        const glm::vec3 boxCenter{ transform.position.x, transform.position.y, transform.position.z };
        const glm::vec3 boxHalf{ half.x, half.y, half.z };
        const glm::vec3 closest = glm::clamp(sphereCenter, boxCenter - boxHalf, boxCenter + boxHalf);
        if (glm::dot(sphereCenter - closest, sphereCenter - closest) <= radius * radius) overlaps.push_back(entity);
    }
    return overlaps;
}

void PhysicsSystem::AddForce(ComponentManager& comps, const Entity entity, const Vec3& force)
{
    if (!comps.HasComponent<PhysicsComponent>(entity)) return;
    comps.GetComponent<PhysicsComponent>(entity).accumulatedForce += glm::vec3{ force.x, force.y, force.z };
}

void PhysicsSystem::AddImpulse(ComponentManager& comps, const Entity entity, const Vec3& impulse)
{
    if (!comps.HasComponent<PhysicsComponent>(entity)) return;
    auto& physics = comps.GetComponent<PhysicsComponent>(entity);
    if (physics.mass <= 0.0001f) return;
    physics.velocity += glm::vec3{ impulse.x, impulse.y, impulse.z } / physics.mass;
}

bool PhysicsSystem::MoveCharacter(
    const EntityManager& entities, ComponentManager& comps, const Entity entity,
    const Vec3& displacement, const PhysicsQueryFilter& sourceFilter)
{
    if (!entities.IsAlive(entity) || !comps.HasComponent<TransformComponent>(entity) || !comps.HasComponent<ColliderComponent>(entity)) return false;
    auto filter = sourceFilter; filter.ignoredEntity = entity;
    const auto& collider = comps.GetComponent<ColliderComponent>(entity);
    const float radius = collider.shape == ColliderShape::Capsule ? collider.radius : std::max(0.01f, std::min({ collider.halfExtents.x, collider.halfExtents.y, collider.halfExtents.z }));
    const float distance = std::sqrt(displacement.x * displacement.x + displacement.y * displacement.y + displacement.z * displacement.z);
    auto& transform = comps.GetComponent<TransformComponent>(entity);
    if (distance <= RayEpsilon) return true;
    const auto hit = SweepSphere(entities, comps, transform.position, radius, displacement, distance, filter);
    const float allowed = hit.hit ? std::max(0.0f, hit.distance - 0.001f) : distance;
    const float inverse = 1.0f / distance;
    transform.position.x += displacement.x * inverse * allowed;
    transform.position.y += displacement.y * inverse * allowed;
    transform.position.z += displacement.z * inverse * allowed;
    return !hit.hit;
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

PhysicsBackendKind PhysicsSystem::GetBackendKind() { return PhysicsBackendKind::BuiltInDeterministic; }
const char* PhysicsSystem::GetBackendName() { return "MiniPhysics deterministic fallback"; }
PhysicsBackendCapabilities PhysicsSystem::GetBackendCapabilities() { return {}; }
ColliderHandle PhysicsSystem::GetColliderHandle(const Entity entity)
{
    return entity ? ColliderHandle{ entity.id, entity.generation } : ColliderHandle{};
}
bool PhysicsSystem::IsColliderHandleValid(const EntityManager& entities, const ColliderHandle handle)
{
    return handle && entities.IsAlive({ handle.slot, handle.generation });
}
float PhysicsSystem::GetFixedTimeStep() { return FixedTimeStep; }
int PhysicsSystem::GetMaximumFixedSteps() { return MaximumFixedSteps; }

void PhysicsSystem::Reset()
{
    gPhysicsAccumulator = 0.0f;
}

PhysicsSystem::StepStats PhysicsSystem::Update(EntityManager& entities, ComponentManager& comps, const float dt)
{
    StepStats stats;
    gPhysicsAccumulator = std::min(gPhysicsAccumulator + std::clamp(dt, 0.0f, 0.25f), FixedTimeStep * MaximumFixedSteps);
    while (gPhysicsAccumulator >= FixedTimeStep && stats.fixedSteps < MaximumFixedSteps)
    {
        FixedUpdate(entities, comps, FixedTimeStep);
        gPhysicsAccumulator -= FixedTimeStep;
        ++stats.fixedSteps;
    }
    stats.interpolationAlpha = std::clamp(gPhysicsAccumulator / FixedTimeStep, 0.0f, 1.0f);
    for (EntityID id = 0; id < entities.GetMaxEntities(); ++id)
    {
        const Entity entity = entities.GetEntity(id);
        if (!entities.IsAlive(entity) || !comps.HasComponent<PhysicsComponent>(entity) || !comps.HasComponent<TransformComponent>(entity)) continue;
        auto& physics = comps.GetComponent<PhysicsComponent>(entity);
        const auto& transform = comps.GetComponent<TransformComponent>(entity);
        const glm::vec3 current{ transform.position.x, transform.position.y, transform.position.z };
        physics.interpolatedPosition = glm::mix(physics.previousPosition, current, stats.interpolationAlpha);
    }
    return stats;
}
