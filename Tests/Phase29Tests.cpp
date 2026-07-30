#include "Phase29Tests.h"
#include "MiniTest.h"

#include "../Engine/Editor/Physics/PhysicsNavigationWorkflow.h"
#include "../Engine/TransformSystem.h"

#include <algorithm>

bool RunPhase29PhysicsNavigationWorkflowTests()
{
    MiniTestSuite tests;
    tests.Add("Collider handles preserve entity generations and reject stale slots", [] {
        EntityManager entities(4);
        const Entity first = entities.CreateEntity();
        const ColliderHandle handle = PhysicsSystem::GetColliderHandle(first);
        MiniRequire(PhysicsSystem::IsColliderHandleValid(entities, handle), "live collider handle was rejected");
        entities.DestroyEntity(first);
        const Entity replacement = entities.CreateEntity();
        MiniRequire(replacement.id != first.id || replacement.generation != first.generation,
            "replacement unexpectedly received the destroyed live handle");
        MiniRequire(!PhysicsSystem::IsColliderHandleValid(entities, handle),
            "stale collider handle accessed a reused entity slot");
        const auto capabilities = PhysicsSystem::GetBackendCapabilities();
        MiniRequire(capabilities.deterministic && capabilities.supportsTriggers &&
            capabilities.supportsSweeps && !capabilities.supportsJoints,
            "fallback backend capability contract changed unexpectedly");
    });
    tests.Add("Collision layer matrix edits symmetric mask pairs", [] {
        MiniEngine::CollisionLayerModel layers;
        layers.SetPair(2, 7, false);
        MiniRequire(!layers.PairEnabled(2, 7), "disabled collision-layer pair remained enabled");
        layers.SetPair(7, 2, true);
        MiniRequire(layers.PairEnabled(2, 7), "collision-layer pair was not restored symmetrically");
    });
    tests.Add("Physics preview captures contacts and queries without mutating play state", [] {
        EntityManager entities(8);
        ComponentManager components;
        components.RegisterComponent<TransformComponent>("TransformComponent");
        components.RegisterComponent<ColliderComponent>("ColliderComponent");
        components.RegisterComponent<PhysicsComponent>("PhysicsComponent");
        const Entity body = entities.CreateEntity();
        TransformComponent transform;
        transform.position = { 2.0f, 0.0f, 0.0f };
        components.AddComponent(body, transform);
        components.AddComponent(body, ColliderComponent{});
        PhysicsComponent physics;
        physics.collisionEntities = { 4, 5 };
        physics.triggerEntities = { 6 };
        components.AddComponent(body, physics);
        const auto before = components.GetComponent<TransformComponent>(body).position;
        const auto colliders = MiniEngine::PhysicsNavigationWorkflow::CaptureColliders(entities, components);
        const auto query = MiniEngine::PhysicsNavigationWorkflow::PreviewRaycast(
            entities, components, { 0, 0, 0 }, { 1, 0, 0 }, 10.0f, {});
        const auto after = components.GetComponent<TransformComponent>(body).position;
        MiniRequire(colliders.size() == 1 && colliders.front().contacts == 2 &&
            colliders.front().triggers == 1 && query.hit.hit,
            "physics authoring snapshot omitted collider/query state");
        MiniRequire(before.x == after.x && before.y == after.y && before.z == after.z &&
            MiniEngine::PhysicsNavigationWorkflow::PreviewIsReadOnly(),
            "editor physics preview mutated play state");
    });
    tests.Add("Physics material and controller assets validate and round-trip", [] {
        PhysicsMaterialAsset material;
        material.id = "ice";
        material.staticFriction = 0.05f;
        material.dynamicFriction = 0.02f;
        PhysicsMaterialAsset loadedMaterial;
        std::string error;
        MiniRequire(PhysicsMaterialAsset::FromJson(material.ToJson(), loadedMaterial, error) &&
            loadedMaterial.id == "ice", "physics material did not round-trip");
        CharacterControllerPreset controller;
        controller.id = "compact";
        controller.radius = 0.3f;
        controller.height = 1.4f;
        CharacterControllerPreset loadedController;
        MiniRequire(CharacterControllerPreset::FromJson(controller.ToJson(), loadedController, error) &&
            loadedController.height == 1.4f, "controller preset did not round-trip");
        material.restitution = 2.0f;
        MiniRequire(!material.Validate().empty(), "invalid restitution was accepted");
    });
    tests.Add("Fixed-step inspector exposes saturation and interpolation", [] {
        PhysicsSystem::StepStats stats;
        stats.fixedSteps = PhysicsSystem::GetMaximumFixedSteps();
        stats.interpolationAlpha = 0.5f;
        const auto view = MiniEngine::PhysicsNavigationWorkflow::InspectFixedStep(stats);
        MiniRequire(view.saturated && view.fixedStepSeconds > 0.0f &&
            view.simulatedMilliseconds > 0.0f && view.interpolationAlpha == 0.5f,
            "fixed-step timing view omitted saturation or interpolation");
    });
    tests.Add("Navmesh preview explains invalid sources and visualizes tiles and agent paths", [] {
        MiniEngine::NavSourcePreview valid{ "Floor", { 0, 0, 0 }, { 8, 1, 8 } };
        MiniEngine::NavSourcePreview invalid{ "Broken", { 4, 0, 4 }, { 2, 0, 2 } };
        NavMeshBuildSettings settings;
        settings.cellSize = 0.5f;
        const std::vector<NavMeshObstacle> obstacles{ { { 3, 0, 3 }, { 5, 2, 5 } } };
        const auto bake = MiniEngine::PhysicsNavigationWorkflow::PreviewNavBake(
            { 0, 0, 0 }, { 8, 2, 8 }, { valid, invalid }, obstacles, settings, 4);
        MiniRequire(bake.valid && !bake.tiles.empty() && !bake.diagnostics.empty() &&
            !bake.sources[1].included, "navmesh bake preview omitted tiles or invalid-region diagnostics");
        NavMesh mesh;
        std::string error;
        MiniRequire(mesh.Build({ 0, 0, 0 }, { 8, 2, 8 }, obstacles, settings, nullptr, &error),
            "navmesh fixture failed to build");
        const auto path = MiniEngine::PhysicsNavigationWorkflow::PreviewPath(
            mesh, { 1, 0, 1 }, { 7, 0, 7 }, 0.35f, 1.8f);
        MiniRequire(!path.points.empty() && path.blockedExplanation.empty(),
            "valid navmesh path preview was blocked");
        const auto blocked = MiniEngine::PhysicsNavigationWorkflow::PreviewPath(
            mesh, { 1, 0, 1 }, { 7, 0, 7 }, 1.0f, 1.0f);
        MiniRequire(blocked.points.empty() && !blocked.blockedExplanation.empty(),
            "invalid agent dimensions lacked a blocked-link explanation");
    });
    return tests.Run();
}

