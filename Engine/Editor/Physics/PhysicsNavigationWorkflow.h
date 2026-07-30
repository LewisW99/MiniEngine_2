#pragma once

#include "../../Components/ColliderComponent.h"
#include "../../Components/Physics/PhysicsComponent.h"
#include "../../Navigation/NavMesh.h"
#include "../../Physics/PhysicsContracts.h"
#include "../../PhysicsSystem.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace MiniEngine
{
    struct CollisionLayerModel
    {
        std::array<std::string, 32> names{};
        std::array<std::uint32_t, 32> masks{};

        CollisionLayerModel();
        void SetPair(std::uint32_t first, std::uint32_t second, bool enabled);
        [[nodiscard]] bool PairEnabled(std::uint32_t first, std::uint32_t second) const;
    };

    struct ColliderDebugItem
    {
        ColliderHandle handle{};
        Entity entity{};
        ColliderShape shape = ColliderShape::Box;
        CollisionMode mode = CollisionMode::None;
        std::uint32_t layer = 0;
        std::uint32_t mask = 0;
        std::size_t contacts = 0;
        std::size_t triggers = 0;
    };

    struct PhysicsQueryDebugView
    {
        std::string queryType;
        Vec3 origin{};
        Vec3 destination{};
        std::uint32_t layerMask = 0;
        bool includeTriggers = false;
        PhysicsRaycastHit hit{};
        std::string explanation;
    };

    struct FixedStepDebugView
    {
        int fixedSteps = 0;
        int maximumFixedSteps = 0;
        float fixedStepSeconds = 0.0f;
        float interpolationAlpha = 0.0f;
        float simulatedMilliseconds = 0.0f;
        bool saturated = false;
    };

    struct NavSourcePreview
    {
        std::string id;
        Vec3 minimum{};
        Vec3 maximum{};
        bool included = true;
        std::string diagnostic;
    };

    struct NavTilePreview
    {
        int x = 0;
        int z = 0;
        int walkableCells = 0;
        int blockedCells = 0;
    };

    struct NavBakePreview
    {
        bool valid = false;
        Vec3 minimum{};
        Vec3 maximum{};
        NavMeshBuildSettings settings{};
        std::vector<NavSourcePreview> sources;
        std::vector<NavTilePreview> tiles;
        std::vector<std::string> diagnostics;
    };

    struct NavPathPreview
    {
        std::vector<Vec3> points;
        float agentRadius = 0.0f;
        float agentHeight = 0.0f;
        std::string blockedExplanation;
    };

    class PhysicsNavigationWorkflow
    {
    public:
        [[nodiscard]] static std::vector<ColliderDebugItem> CaptureColliders(
            const EntityManager& entities, const ComponentManager& components);
        [[nodiscard]] static PhysicsQueryDebugView PreviewRaycast(
            const EntityManager& entities, ComponentManager& components,
            const Vec3& origin, const Vec3& direction, float distance,
            const PhysicsQueryFilter& filter);
        [[nodiscard]] static FixedStepDebugView InspectFixedStep(const PhysicsSystem::StepStats& stats);
        [[nodiscard]] static NavBakePreview PreviewNavBake(
            const Vec3& minimum, const Vec3& maximum,
            const std::vector<NavSourcePreview>& sources,
            const std::vector<NavMeshObstacle>& obstacles,
            const NavMeshBuildSettings& settings, int tileCells = 32);
        [[nodiscard]] static NavPathPreview PreviewPath(
            const NavMesh& mesh, const Vec3& start, const Vec3& destination,
            float agentRadius, float agentHeight);
        [[nodiscard]] static bool PreviewIsReadOnly();
    };
}

