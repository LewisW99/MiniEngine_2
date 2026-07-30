#include "PhysicsNavigationWorkflow.h"

#include "../../TransformSystem.h"

#include <algorithm>
#include <cmath>

namespace MiniEngine
{
    CollisionLayerModel::CollisionLayerModel()
    {
        for (std::size_t index = 0; index < names.size(); ++index)
        {
            names[index] = index == 0 ? "Default" : "Layer " + std::to_string(index);
            masks[index] = 0xFFFFFFFFu;
        }
    }

    void CollisionLayerModel::SetPair(const std::uint32_t first, const std::uint32_t second, const bool enabled)
    {
        if (first >= masks.size() || second >= masks.size()) return;
        const std::uint32_t firstBit = 1u << first;
        const std::uint32_t secondBit = 1u << second;
        if (enabled)
        {
            masks[first] |= secondBit;
            masks[second] |= firstBit;
        }
        else
        {
            masks[first] &= ~secondBit;
            masks[second] &= ~firstBit;
        }
    }

    bool CollisionLayerModel::PairEnabled(const std::uint32_t first, const std::uint32_t second) const
    {
        return first < masks.size() && second < masks.size() &&
            (masks[first] & (1u << second)) != 0u &&
            (masks[second] & (1u << first)) != 0u;
    }

    std::vector<ColliderDebugItem> PhysicsNavigationWorkflow::CaptureColliders(
        const EntityManager& entities, const ComponentManager& components)
    {
        std::vector<ColliderDebugItem> result;
        for (EntityID id = 0; id < entities.GetMaxEntities(); ++id)
        {
            const Entity entity = entities.GetEntity(id);
            if (!entities.IsAlive(entity) || !components.HasComponent<ColliderComponent>(entity)) continue;
            const auto& collider = components.GetComponent<ColliderComponent>(entity);
            ColliderDebugItem item;
            item.handle = PhysicsSystem::GetColliderHandle(entity);
            item.entity = entity;
            item.shape = collider.shape;
            item.mode = collider.mode;
            item.layer = collider.layer;
            item.mask = collider.mask;
            if (components.HasComponent<PhysicsComponent>(entity))
            {
                const auto& physics = components.GetComponent<PhysicsComponent>(entity);
                item.contacts = physics.collisionEntities.size();
                item.triggers = physics.triggerEntities.size();
            }
            result.push_back(item);
        }
        return result;
    }

    PhysicsQueryDebugView PhysicsNavigationWorkflow::PreviewRaycast(
        const EntityManager& entities, ComponentManager& components,
        const Vec3& origin, const Vec3& direction, const float distance,
        const PhysicsQueryFilter& filter)
    {
        PhysicsQueryDebugView result;
        result.queryType = "Raycast";
        result.origin = origin;
        result.destination = {
            origin.x + direction.x * distance,
            origin.y + direction.y * distance,
            origin.z + direction.z * distance
        };
        result.layerMask = filter.layerMask;
        result.includeTriggers = filter.includeTriggers;
        result.hit = PhysicsSystem::Raycast(entities, components, origin, direction, distance, filter);
        result.explanation = result.hit.hit
            ? "Hit collider handle " + std::to_string(result.hit.entity.id) + ":" +
                std::to_string(result.hit.entity.generation) + " at " + std::to_string(result.hit.distance) + " units."
            : "No collider passed the selected layer, trigger, and distance filters.";
        return result;
    }

    FixedStepDebugView PhysicsNavigationWorkflow::InspectFixedStep(const PhysicsSystem::StepStats& stats)
    {
        FixedStepDebugView result;
        result.fixedSteps = stats.fixedSteps;
        result.maximumFixedSteps = PhysicsSystem::GetMaximumFixedSteps();
        result.fixedStepSeconds = PhysicsSystem::GetFixedTimeStep();
        result.interpolationAlpha = stats.interpolationAlpha;
        result.simulatedMilliseconds = static_cast<float>(stats.fixedSteps) * result.fixedStepSeconds * 1000.0f;
        result.saturated = stats.fixedSteps >= result.maximumFixedSteps;
        return result;
    }

    NavBakePreview PhysicsNavigationWorkflow::PreviewNavBake(
        const Vec3& minimum, const Vec3& maximum,
        const std::vector<NavSourcePreview>& sources,
        const std::vector<NavMeshObstacle>& obstacles,
        const NavMeshBuildSettings& settings, const int tileCells)
    {
        NavBakePreview result;
        result.minimum = minimum;
        result.maximum = maximum;
        result.settings = settings;
        result.sources = sources;
        for (auto& source : result.sources)
        {
            const bool validBounds = source.maximum.x > source.minimum.x &&
                source.maximum.y >= source.minimum.y && source.maximum.z > source.minimum.z;
            const bool intersects = source.maximum.x >= minimum.x && source.minimum.x <= maximum.x &&
                source.maximum.z >= minimum.z && source.minimum.z <= maximum.z;
            if (!validBounds)
            {
                source.included = false;
                source.diagnostic = "Invalid source bounds.";
                result.diagnostics.push_back(source.id + ": invalid source bounds.");
            }
            else if (!intersects)
            {
                source.included = false;
                source.diagnostic = "Outside navmesh bake bounds.";
            }
        }

        NavMesh preview;
        std::string error;
        if (!preview.Build(minimum, maximum, obstacles, settings, nullptr, &error))
        {
            result.diagnostics.push_back(error);
            return result;
        }

        const int boundedTileCells = std::clamp(tileCells, 1, 256);
        const int tileWidth = (preview.Width() + boundedTileCells - 1) / boundedTileCells;
        const int tileHeight = (preview.Height() + boundedTileCells - 1) / boundedTileCells;
        result.tiles.reserve(static_cast<std::size_t>(tileWidth * tileHeight));
        const auto& cells = preview.WalkableCells();
        for (int tileZ = 0; tileZ < tileHeight; ++tileZ)
        {
            for (int tileX = 0; tileX < tileWidth; ++tileX)
            {
                NavTilePreview tile{ tileX, tileZ };
                for (int z = tileZ * boundedTileCells;
                    z < std::min((tileZ + 1) * boundedTileCells, preview.Height()); ++z)
                {
                    for (int x = tileX * boundedTileCells;
                        x < std::min((tileX + 1) * boundedTileCells, preview.Width()); ++x)
                    {
                        if (cells[static_cast<std::size_t>(z * preview.Width() + x)]) ++tile.walkableCells;
                        else ++tile.blockedCells;
                    }
                }
                result.tiles.push_back(tile);
            }
        }
        result.valid = true;
        return result;
    }

    NavPathPreview PhysicsNavigationWorkflow::PreviewPath(
        const NavMesh& mesh, const Vec3& start, const Vec3& destination,
        const float agentRadius, const float agentHeight)
    {
        NavPathPreview result;
        result.agentRadius = std::max(agentRadius, 0.0f);
        result.agentHeight = std::max(agentHeight, 0.0f);
        if (!mesh.IsReady())
        {
            result.blockedExplanation = "Navmesh has not been baked.";
            return result;
        }
        if (result.agentRadius <= 0.0f || result.agentHeight < result.agentRadius * 2.0f)
        {
            result.blockedExplanation = "Agent radius/height is invalid.";
            return result;
        }
        result.points = mesh.FindPath(start, destination);
        if (result.points.empty())
            result.blockedExplanation = "No connected walkable cells satisfy the agent and obstacle constraints.";
        return result;
    }

    bool PhysicsNavigationWorkflow::PreviewIsReadOnly()
    {
        return true;
    }
}

