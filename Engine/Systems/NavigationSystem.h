#pragma once

#include <algorithm>
#include <cmath>
#include <queue>
#include <unordered_map>
#include <vector>
#include "../Components/NavAgentComponent.h"
#include "../Components/NavWaypointComponent.h"
#include "../ECS/ComponentManager.h"
#include "../ECS/EntityManager.h"
#include "../TransformSystem.h"
#include "../Navigation/NavMesh.h"

class NavigationSystem
{
public:
    static void SetNavMesh(const NavMesh* navMesh) { s_NavMesh = navMesh; }
    static std::vector<Entity> FindPath(
        const EntityManager& entities,
        ComponentManager& components,
        const Entity start,
        const Entity goal)
    {
        if (!IsWaypoint(entities, components, start) ||
            !IsWaypoint(entities, components, goal))
        {
            return {};
        }

        std::queue<Entity> frontier;
        std::unordered_map<Entity, Entity> cameFrom;
        frontier.push(start);
        cameFrom[start] = {};

        while (!frontier.empty())
        {
            const Entity current = frontier.front();
            frontier.pop();

            if (current == goal)
            {
                break;
            }

            const auto& waypoint = components.GetComponent<NavWaypointComponent>(current);
            for (const Entity next : waypoint.links)
            {
                if (!IsWaypoint(entities, components, next) ||
                    cameFrom.find(next) != cameFrom.end())
                {
                    continue;
                }

                frontier.push(next);
                cameFrom[next] = current;
            }
        }

        if (cameFrom.find(goal) == cameFrom.end())
        {
            return {};
        }

        std::vector<Entity> path;
        for (Entity current = goal; current; current = cameFrom[current])
        {
            path.push_back(current);
        }
        std::reverse(path.begin(), path.end());
        return path;
    }

    static Entity FindNearestWaypoint(
        const EntityManager& entities,
        ComponentManager& components,
        const Vec3& position,
        const float maxDistance = 100000.0f)
    {
        Entity nearest{};
        float nearestDistanceSq = maxDistance * maxDistance;

        for (EntityID id = 0; id < entities.GetMaxEntities(); ++id)
        {
            const Entity entity = entities.GetEntity(id);
            if (!IsWaypoint(entities, components, entity) ||
                !components.HasComponent<TransformComponent>(entity))
            {
                continue;
            }

            const auto& transform = components.GetComponent<TransformComponent>(entity);
            const float dx = transform.position.x - position.x;
            const float dy = transform.position.y - position.y;
            const float dz = transform.position.z - position.z;
            const float distanceSq = dx * dx + dy * dy + dz * dz;
            if (distanceSq < nearestDistanceSq)
            {
                nearestDistanceSq = distanceSq;
                nearest = entity;
            }
        }

        return nearest;
    }

    static bool AssignPath(NavAgentComponent& agent, const std::vector<Entity>& path)
    {
        if (path.empty())
        {
            return false;
        }

        agent.waypointEntities = path;
        agent.currentWaypointIndex = 0;
        agent.mode = NavAgentMode::Patrol;
        return true;
    }

    static void Update(const EntityManager& entities, ComponentManager& components, const float dt)
    {
        for (uint32_t id = 0; id < entities.GetMaxEntities(); ++id)
        {
            const Entity entity = entities.GetEntity(id);
            if (!entities.IsAlive(entity) ||
                !components.HasComponent<NavAgentComponent>(entity) ||
                !components.HasComponent<TransformComponent>(entity))
            {
                continue;
            }

            auto& agent = components.GetComponent<NavAgentComponent>(entity);
            if (!agent.active)
            {
                continue;
            }

            auto& transform = components.GetComponent<TransformComponent>(entity);
            agent.repathTimer -= dt;
            if (s_NavMesh != nullptr && s_NavMesh->IsReady() && agent.repathTimer <= 0.0f &&
                (agent.mode == NavAgentMode::Follow || agent.mode == NavAgentMode::Chase) && agent.targetEntity &&
                entities.IsAlive(agent.targetEntity) && components.HasComponent<TransformComponent>(agent.targetEntity))
            {
                const auto& destination = components.GetComponent<TransformComponent>(agent.targetEntity).position;
                agent.pathPoints = s_NavMesh->FindPath(transform.position, destination);
                agent.currentPathPoint = agent.pathPoints.size() > 1 ? 1u : 0u;
                agent.repathTimer = std::max(agent.repathInterval, 0.05f);
            }

            Vec3* target = ResolveTarget(agent, entities, components);
            if (target == nullptr)
            {
                continue;
            }

            const Vec3 delta{ target->x - transform.position.x, target->y - transform.position.y, target->z - transform.position.z };
            const float distance = std::sqrt(delta.x * delta.x + delta.y * delta.y + delta.z * delta.z);
            if (distance <= agent.stoppingDistance)
            {
                if (!agent.pathPoints.empty())
            {
                if (agent.currentPathPoint + 1 < agent.pathPoints.size()) ++agent.currentPathPoint;
                else agent.pathPoints.clear();
            }
            else AdvanceWaypoint(agent);
                continue;
            }

            const float invDistance = distance > 0.0f ? 1.0f / distance : 0.0f;
            const float moveDistance = std::min(agent.speed * dt, distance);
            transform.position.x += delta.x * invDistance * moveDistance;
            transform.position.y += delta.y * invDistance * moveDistance;
            transform.position.z += delta.z * invDistance * moveDistance;
        }
    }

private:
    inline static const NavMesh* s_NavMesh = nullptr;

    static bool IsWaypoint(const EntityManager& entities, ComponentManager& components, const Entity entity)
    {
        return entities.IsAlive(entity) &&
            components.HasComponent<NavWaypointComponent>(entity);
    }

    static Vec3* ResolveTarget(NavAgentComponent& agent, const EntityManager& entities, ComponentManager& components)
    {
        if (!agent.pathPoints.empty())
        {
            if (agent.currentPathPoint >= agent.pathPoints.size()) agent.currentPathPoint = static_cast<uint32_t>(agent.pathPoints.size() - 1);
            return &agent.pathPoints[agent.currentPathPoint];
        }

        if ((agent.mode == NavAgentMode::Follow || agent.mode == NavAgentMode::Chase) &&
            agent.targetEntity &&
            entities.IsAlive(agent.targetEntity) &&
            components.HasComponent<TransformComponent>(agent.targetEntity))
        {
            return &components.GetComponent<TransformComponent>(agent.targetEntity).position;
        }

        if (agent.waypointEntities.empty())
        {
            return nullptr;
        }

        if (agent.currentWaypointIndex >= agent.waypointEntities.size())
        {
            agent.currentWaypointIndex = 0;
        }

        const Entity waypoint = agent.waypointEntities[agent.currentWaypointIndex];
        if (!entities.IsAlive(waypoint) || !components.HasComponent<TransformComponent>(waypoint))
        {
            return nullptr;
        }

        return &components.GetComponent<TransformComponent>(waypoint).position;
    }

    static void AdvanceWaypoint(NavAgentComponent& agent)
    {
        if (agent.waypointEntities.empty())
        {
            return;
        }

        ++agent.currentWaypointIndex;
        if (agent.currentWaypointIndex >= agent.waypointEntities.size())
        {
            agent.currentWaypointIndex = agent.loop ? 0U : static_cast<uint32_t>(agent.waypointEntities.size() - 1);
        }
    }
};
