#pragma once

#include <algorithm>
#include <cmath>
#include "../Components/PopulationComponent.h"
#include "../ECS/ComponentManager.h"
#include "../ECS/EntityManager.h"
#include "../TransformSystem.h"

class PopulationSystem
{
public:
    static void Update(const EntityManager& entities, ComponentManager& components, const float dt)
    {
        for (EntityID id = 0; id < entities.GetMaxEntities(); ++id)
        {
            const Entity entity = entities.GetEntity(id);
            if (!entities.IsAlive(entity) ||
                !components.HasComponent<PopulationComponent>(entity) ||
                !components.HasComponent<TransformComponent>(entity))
            {
                continue;
            }

            auto& population = components.GetComponent<PopulationComponent>(entity);
            auto& transform = components.GetComponent<TransformComponent>(entity);

            if (!population.initialized)
            {
                population.spawnPoint = transform.position;
                population.currentTarget = transform.position;
                population.retargetTimer = 0.0f;
                population.initialized = true;
            }

            if (!population.active)
            {
                continue;
            }

            if (population.despawnDistance > 0.0f &&
                Distance(transform.position, population.spawnPoint) > population.despawnDistance)
            {
                population.active = false;
                continue;
            }

            if (population.behavior != PopulationBehavior::Wander)
            {
                continue;
            }

            population.retargetTimer -= dt;
            if (population.retargetTimer <= 0.0f ||
                Distance(transform.position, population.currentTarget) <= 0.15f)
            {
                ++population.retargetCount;
                population.currentTarget = PickWanderTarget(population.spawnPoint, entity, population.wanderRadius, population.retargetCount);
                population.retargetTimer = std::max(population.retargetSeconds, 0.1f);
            }

            MoveTowards(transform.position, population.currentTarget, population.moveSpeed * dt);
        }
    }

private:
    static float Distance(const Vec3& a, const Vec3& b)
    {
        const float dx = a.x - b.x;
        const float dy = a.y - b.y;
        const float dz = a.z - b.z;
        return std::sqrt(dx * dx + dy * dy + dz * dz);
    }

    static Vec3 PickWanderTarget(const Vec3& origin, const Entity entity, const float wanderRadius, const std::uint32_t phase)
    {
        const float seed = static_cast<float>((entity.id + 1U) * 37U + entity.generation * 17U);
        const float angle = std::fmod(seed + static_cast<float>(phase) * 97.0f, 360.0f) * 0.0174532925f;
        const float radius = std::max(wanderRadius, 0.0f) * (0.25f + std::fmod(seed, 75.0f) / 100.0f);
        return Vec3{
            origin.x + std::cos(angle) * radius,
            origin.y,
            origin.z + std::sin(angle) * radius
        };
    }

    static void MoveTowards(Vec3& position, const Vec3& target, const float maxDistance)
    {
        const float dx = target.x - position.x;
        const float dy = target.y - position.y;
        const float dz = target.z - position.z;
        const float distance = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (distance <= 0.0001f)
        {
            return;
        }

        const float step = std::min(maxDistance, distance);
        const float invDistance = 1.0f / distance;
        position.x += dx * invDistance * step;
        position.y += dy * invDistance * step;
        position.z += dz * invDistance * step;
    }
};
