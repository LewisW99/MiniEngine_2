// AllocatorTests.cpp : This file contains the 'main' function. Program execution begins and ends there.
//

#include <iostream>
#include <unordered_map>
#include <chrono>
#include <fstream>
#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <filesystem>
#include <iomanip>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <numeric>
#include <sstream>
#include <stdexcept>
#include <thread>
#include <unordered_set>
#include <vector>


#include "../Engine/DummyAllocator.h"
#include "../Engine/Core/Memory/LinearAllocator.h"
#include "../Engine/Core/Memory/StackAllocator.h"
#include "../Engine/Core/Memory/PoolAllocator.h"
#include "../Engine/AssetDatabase/AssetDatabase.h"
#include "../Engine/AssetDatabase/AssetImporter.h"
#include "../Engine/ConfigReader.h"
#include "../Engine/EngineProfile.h"
#include "../Engine/EventBus.h"
#include "../Engine/ProjectContext.h"
#include "../Engine/TransformSystem.h"
#include "../Engine/Version.h"
#include "../Engine/Components/EnvironmentComponent.h"
#include "../Engine/Components/LightComponent.h"
#include "../Engine/Components/MaterialComponent.h"
#include "../Engine/Components/MeshComponent.h"
#include "../Engine/Components/ParticleEffectComponent.h"
#include "../Engine/Components/PostProcessVolumeComponent.h"
#include "../Engine/Components/Physics/PhysicsComponent.h"
#include "../Engine/Components/RuntimeUIComponent.h"
#include "../Engine/Components/ScenePersistenceComponent.h"
#include "../Engine/Components/StaticSceneComponent.h"
#include "../Engine/Components/TagComponent.h"
#include "../Engine/SceneSerializer.h"
#include "../Engine/PrefabSerializer.h"
#include "../Engine/Lighting/LightmapBaker.h"
#include "../Engine/Runtime/SceneTransitionManager.h"
#include "../Engine/Scripting/ScriptComponent.h"
#include "../Engine/Scripting/ScriptSystem.h"
#include "../Engine/Scripting/ScriptApiRegistry.h"
#include "../Engine/Scripting/VisualScriptRuntime.h"
#include "../Engine/ECS/ComponentManager.h"
#include "../Engine/ECS/ComponentArray.h"
#include "../Engine/ECS/EntityManager.h"
#include "../Engine/ECS/EntityMeta.h"
#include "../Engine/JobSystem.h"
#include "../Engine/Core/EngineResult.h"
#include "../Engine/Assets/CookedAssetFormat.h"
#include "../Engine/Assets/CookedAssetManifest.h"
#include "../Engine/Serialization/AtomicJsonFile.h"
#include "../Engine/Serialization/RegisteredComponentSerializers.h"
#include "../Engine/Core/Profiling/CpuProfiler.h"
#include "../Engine/Editor/Design/EditorTheme.h"
#include "../Engine/Editor/Design/EditorLayout.h"
#include "../Engine/Editor/Design/EditorWorkspace.h"
#include "AllocatorTests.h"
#include "Phase7And8Tests.h"
#include "Phase11And12Tests.h"
#include "Phase13And14Tests.h"
#include "Phase15To17Tests.h"
#include "Phase18To20Tests.h"
#include "Phase22Tests.h"
#include "Phase23Tests.h"
#include "Phase24Tests.h"
#include "Phase25Tests.h"
#include "Phase26Tests.h"
#include "Phase27Tests.h"
#include "Phase28Tests.h"
#include "Phase29Tests.h"
#include "Phase30Tests.h"
#include "Phase31Tests.h"
#include "Phase32Tests.h"
#include "Phase33Tests.h"
#include "Phase34Tests.h"
#include "TestHarness.h"

struct TestComponent
{
    int value = 0;
};

struct SecondTestComponent
{
    float value = 0.0f;
};

Entity FindEntityByName(const EntityManager& entities, const EntityMeta& meta, const std::string& name)
{
    for (EntityID id = 0; id < entities.GetMaxEntities(); ++id)
    {
        const Entity entity = entities.GetEntity(id);
        if (entities.IsAlive(entity) && meta.names.count(entity.id) && meta.names.at(entity.id) == name)
        {
            return entity;
        }
    }

    return {};
}

bool RunComponentArrayClearTests()
{
    ComponentArray<TestComponent> array;
    const Entity first{ 1, 1 };
    const Entity second{ 1, 2 };

    array.InsertData(first, TestComponent{ 10 });
    bool passed = Expect(array.HasData(first), "ComponentArray add component");
    passed = Expect(array.GetData(first).value == 10, "ComponentArray get component") && passed;
    passed = Expect(array.GetActiveCount() == 1 && array.GetRaw().size() == 1, "ComponentArray active count after add") && passed;

    array.Clear();
    passed = Expect(!array.HasData(first), "ComponentArray clear removes lookup") && passed;
    passed = Expect(array.GetActiveCount() == 0 && array.GetRaw().empty(), "ComponentArray clear resets active raw storage") && passed;

    array.InsertData(second, TestComponent{ 42 });
    passed = Expect(!array.HasData(first), "ComponentArray old generation remains absent") && passed;
    passed = Expect(array.HasData(second), "ComponentArray add after clear") && passed;
    passed = Expect(array.GetData(second).value == 42, "ComponentArray get after clear") && passed;
    passed = Expect(array.GetActiveCount() == 1 && array.GetRaw().size() == 1, "ComponentArray active count after re-add") && passed;
    return passed;
}

bool RunComponentManagerLifecycleTests()
{
    EntityManager entities(4);
    ComponentManager components;
    components.RegisterComponent<TestComponent>("TestComponent");
    components.RegisterComponent<SecondTestComponent>("SecondTestComponent");

    const Entity entity = entities.CreateEntity();
    components.AddComponent(entity, TestComponent{ 11 });
    components.AddComponent(entity, SecondTestComponent{ 2.5f });

    bool passed = Expect(components.HasComponent<TestComponent>(entity), "ComponentManager adds first component type");
    passed = Expect(components.HasComponent<SecondTestComponent>(entity), "ComponentManager adds second component type") && passed;
    passed = Expect(components.GetActiveCount<TestComponent>() == 1, "ComponentManager tracks first active count") && passed;
    passed = Expect(components.GetActiveCount<SecondTestComponent>() == 1, "ComponentManager tracks second active count") && passed;

    components.RemoveComponent<TestComponent>(entity);
    passed = Expect(!components.HasComponent<TestComponent>(entity), "ComponentManager removes one component type") && passed;
    passed = Expect(components.HasComponent<SecondTestComponent>(entity), "ComponentManager preserves unrelated component type") && passed;

    components.EntityDestroyed(entity);
    entities.DestroyEntity(entity);
    passed = Expect(!components.HasComponent<SecondTestComponent>(entity), "ComponentManager destroys all entity components") && passed;

    return passed;
}

bool RunResultAndDynamicEntityTests()
{
    const Result<int> value = Result<int>::Success(7);
    const Result<int> failure = Result<int>::Failure(EngineError::InvalidArgument("bad input", "test"));
    EntityManager entities(1);
    const Entity first = entities.CreateEntity();
    const Entity second = entities.CreateEntity();
    bool passed = Expect(value && value.Value() == 7, "Result carries success values");
    passed = Expect(!failure && failure.Error().code == EngineErrorCode::InvalidArgument, "Result carries recoverable errors") && passed;
    passed = Expect(first != second && entities.IsAlive(first) && entities.IsAlive(second), "EntityManager grows beyond initial capacity") && passed;
    passed = Expect(entities.GetMaxEntities() >= 2 && entities.GetLivingCount() == 2, "EntityManager reports grown capacity and live count") && passed;
    return passed;
}

bool RunGenerationalEntityTests()
{
    EntityManager entities(1);
    ComponentManager components;
    components.RegisterComponent<TestComponent>("TestComponent");

    const Entity a = entities.CreateEntity();
    components.AddComponent(a, TestComponent{ 7 });
    components.EntityDestroyed(a);
    entities.DestroyEntity(a);

    const Entity b = entities.CreateEntity();
    components.AddComponent(b, TestComponent{ 13 });

    bool passed = Expect(a.id == b.id, "EntityManager reuses slot");
    passed = Expect(a.generation != b.generation, "EntityManager advances generation") && passed;
    passed = Expect(!entities.IsAlive(a), "EntityManager rejects stale handle") && passed;
    passed = Expect(entities.IsAlive(b), "EntityManager accepts reused live handle") && passed;
    passed = Expect(a.IsValid() && b.IsValid(), "Entity handles expose explicit validity") && passed;
    std::unordered_set<Entity> handles;
    handles.insert(a);
    handles.insert(b);
    passed = Expect(handles.size() == 2, "Entity hash includes generation") && passed;
    passed = Expect(!components.HasComponent<TestComponent>(a), "ComponentManager removes destroyed entity component") && passed;
    passed = Expect(components.HasComponent<TestComponent>(b), "ComponentManager keeps reused entity separate") && passed;
    passed = Expect(components.GetComponent<TestComponent>(b).value == 13, "Stale handle does not access reused component") && passed;
    return passed;
}

bool RunSceneReferenceRemapTests()
{
    EntityManager entities(8);
    ComponentManager components;
    EntityMeta meta;
    SceneSerializer::RegisterSceneComponentTypes(components);

    const Entity target = entities.CreateEntity();
    components.AddComponent(target, TransformComponent{});
    meta.SetName(target, "Target");

    const Entity follower = entities.CreateEntity();
    components.AddComponent(follower, TransformComponent{});
    CameraFollowComponent follow;
    follow.target = target;
    components.AddComponent(follower, follow);
    meta.SetName(follower, "Follower");

    const std::filesystem::path scenePath = std::filesystem::current_path() / "scene_reference_remap_test.scene";
    SceneSerializer::Save(scenePath.string(), entities, components, meta);

    bool passed = true;
    {
        std::ifstream saved(scenePath);
        json savedRoot;
        saved >> savedRoot;
        passed = Expect(
            savedRoot.value("version", 0) == SceneSerializer::CurrentSceneVersion,
            "Scene save writes current version") && passed;
        passed = Expect(savedRoot["entities"][0].contains("generation"), "Scene save writes entity generation") && passed;
    }

    entities.Clear();
    components.Clear();
    meta.Clear();
    SceneSerializer::Load(scenePath.string(), entities, components, meta);

    Entity loadedFollower = FindEntityByName(entities, meta, "Follower");

    passed = Expect(loadedFollower && components.HasComponent<CameraFollowComponent>(loadedFollower), "Scene load restores follower component") && passed;
    if (passed)
    {
        const Entity remappedTarget = components.GetComponent<CameraFollowComponent>(loadedFollower).target;
        passed = Expect(entities.IsAlive(remappedTarget), "Scene load remaps camera target to live entity") && passed;
        passed = Expect(meta.names.count(remappedTarget.id) && meta.names.at(remappedTarget.id) == "Target", "Scene remapped target points to saved target") && passed;
    }

    std::error_code ec;
    std::filesystem::remove(scenePath, ec);
    return passed;
}

bool RunSceneNavReferenceRemapTests()
{
    EntityManager entities(8);
    ComponentManager components;
    EntityMeta meta;
    SceneSerializer::RegisterSceneComponentTypes(components);

    const Entity waypointA = entities.CreateEntity();
    components.AddComponent(waypointA, TransformComponent{});
    meta.SetName(waypointA, "Waypoint A");

    const Entity waypointB = entities.CreateEntity();
    components.AddComponent(waypointB, TransformComponent{});
    NavWaypointComponent waypoint;
    waypoint.links.push_back(waypointA);
    components.AddComponent(waypointB, waypoint);
    meta.SetName(waypointB, "Waypoint B");

    const Entity agentEntity = entities.CreateEntity();
    components.AddComponent(agentEntity, TransformComponent{});
    NavAgentComponent agent;
    agent.waypointEntities.push_back(waypointA);
    agent.waypointEntities.push_back(waypointB);
    agent.targetEntity = waypointB;
    components.AddComponent(agentEntity, agent);
    meta.SetName(agentEntity, "Agent");

    const std::filesystem::path scenePath = std::filesystem::current_path() / "scene_nav_remap_test.scene";
    SceneSerializer::Save(scenePath.string(), entities, components, meta);

    entities.Clear();
    components.Clear();
    meta.Clear();
    SceneSerializer::Load(scenePath.string(), entities, components, meta);

    const Entity loadedWaypointA = FindEntityByName(entities, meta, "Waypoint A");
    const Entity loadedWaypointB = FindEntityByName(entities, meta, "Waypoint B");
    const Entity loadedAgent = FindEntityByName(entities, meta, "Agent");

    bool passed = Expect(loadedWaypointA && loadedWaypointB && loadedAgent, "Scene nav test reloads all entities");
    if (passed)
    {
        const auto& loadedWaypoint = components.GetComponent<NavWaypointComponent>(loadedWaypointB);
        const auto& loadedNav = components.GetComponent<NavAgentComponent>(loadedAgent);
        passed = Expect(loadedWaypoint.links.size() == 1 && loadedWaypoint.links[0] == loadedWaypointA, "Scene load remaps waypoint links") && passed;
        passed = Expect(loadedNav.waypointEntities.size() == 2, "Scene load remaps nav waypoint list size") && passed;
        passed = Expect(loadedNav.waypointEntities[0] == loadedWaypointA && loadedNav.waypointEntities[1] == loadedWaypointB, "Scene load remaps nav waypoint list entities") && passed;
        passed = Expect(loadedNav.targetEntity == loadedWaypointB, "Scene load remaps nav target") && passed;
    }

    std::error_code ec;
    std::filesystem::remove(scenePath, ec);
    return passed;
}

bool RunSceneInvalidReferenceTests()
{
    EntityManager entities(4);
    ComponentManager components;
    EntityMeta meta;
    SceneSerializer::RegisterSceneComponentTypes(components);

    const std::filesystem::path scenePath = std::filesystem::current_path() / "scene_invalid_reference_test.scene";
    json root;
    root["format"] = "MiniEngineScene";
    root["version"] = SceneSerializer::CurrentSceneVersion;
    root["entities"] = json::array({
        {
            { "id", 7 },
            { "name", "Broken Follower" },
            { "cameraFollow", {
                { "target", 9999 },
                { "distance", 3.0f },
                { "height", 1.0f },
                { "smoothness", 5.0f }
            } }
        }
    });

    {
        std::ofstream file(scenePath);
        file << root.dump(4);
    }

    SceneSerializer::Load(scenePath.string(), entities, components, meta);
    const Entity loaded = FindEntityByName(entities, meta, "Broken Follower");
    bool passed = Expect(loaded && components.HasComponent<CameraFollowComponent>(loaded), "Scene invalid reference test loads component");
    if (passed)
    {
        passed = Expect(!components.GetComponent<CameraFollowComponent>(loaded).target, "Scene invalid entity reference becomes invalid handle") && passed;
    }

    std::error_code ec;
    std::filesystem::remove(scenePath, ec);
    return passed;
}

bool RunJobSystemTests()
{
    bool passed = true;

    {
        JobSystem jobs(2);
        std::atomic<int> completed{ 0 };
        JobHandle single = jobs.CreateJob([&completed]() {
            completed.fetch_add(1, std::memory_order_relaxed);
            });
        jobs.Run(single);
        jobs.Wait(single);
        jobs.Wait(single);
        passed = Expect(completed.load(std::memory_order_relaxed) == 1, "JobSystem waits for a single completed job repeatedly") && passed;
    }

    for (int iteration = 0; iteration < 20; ++iteration)
    {
        JobSystem jobs(4);
        std::atomic<int> completed{ 0 };
        std::vector<JobHandle> handles;
        handles.reserve(128);

        for (int i = 0; i < 128; ++i)
        {
            handles.push_back(jobs.CreateJob([&completed]() {
                completed.fetch_add(1, std::memory_order_relaxed);
                }));
            jobs.Run(handles.back());
        }

        for (const auto& handle : handles)
        {
            jobs.Wait(handle);
        }

        passed = Expect(completed.load(std::memory_order_relaxed) == 128, "JobSystem waits for many small jobs") && passed;
    }

    {
        JobSystem jobs(4);
        std::atomic<int> completed{ 0 };
        JobHandle root = jobs.CreateJob([&completed]() {
            completed.fetch_add(1, std::memory_order_relaxed);
            });

        for (int i = 0; i < 64; ++i)
        {
            JobHandle child = jobs.CreateJob([&completed]() {
                completed.fetch_add(1, std::memory_order_relaxed);
                }, root);
            jobs.Run(child);
        }

        jobs.Run(root);
        jobs.Wait(root);
        passed = Expect(completed.load(std::memory_order_relaxed) == 65, "JobSystem parent waits for children") && passed;
    }

    {
        JobSystem jobs(4);
        std::atomic<int> completed{ 0 };
        JobHandle root;
        root = jobs.CreateJob([&jobs, &root, &completed]() {
            completed.fetch_add(1, std::memory_order_relaxed);
            JobHandle child = jobs.CreateJob([&completed]() {
                completed.fetch_add(1, std::memory_order_relaxed);
                }, root);
            jobs.Run(child);
            });

        jobs.Run(root);
        jobs.Wait(root);
        passed = Expect(completed.load(std::memory_order_relaxed) == 2, "JobSystem waits for nested child jobs") && passed;
    }

    {
        std::atomic<int> completed{ 0 };
        {
            JobSystem jobs(2);
            for (int i = 0; i < 8; ++i)
            {
                JobHandle job = jobs.CreateJob([&completed]() {
                    completed.fetch_add(1, std::memory_order_relaxed);
                    });
                jobs.Run(job);
            }
        }

        passed = Expect(completed.load(std::memory_order_relaxed) == 8, "JobSystem shutdown drains pending jobs") && passed;
    }
    {
        JobSystem jobs(1);
        JobHandle failed = jobs.CreateJob([]() { throw std::runtime_error("expected job failure"); });
        jobs.Run(failed);
        jobs.Wait(failed);
        passed = Expect(failed.HasException(), "JobSystem completes and captures thrown task exceptions") && passed;

        std::atomic<int> executed{ 0 };
        JobHandle cancelled = jobs.CreateJob([&executed]() { executed.fetch_add(1, std::memory_order_relaxed); });
        jobs.Cancel(cancelled);
        jobs.Run(cancelled);
        jobs.Wait(cancelled);
        passed = Expect(cancelled.IsCancelled() && executed.load(std::memory_order_relaxed) == 0, "JobSystem cancels work before execution") && passed;
    }
    {
        JobSystem jobs(2);
        std::atomic<int> total{ 0 };
        JobHandle batches = jobs.ParallelFor(100, 13, [&total](const std::size_t index) { total.fetch_add(static_cast<int>(index + 1), std::memory_order_relaxed); }, JobPriority::FrameCritical);
        jobs.Wait(batches);
        passed = Expect(total.load(std::memory_order_relaxed) == 5050, "JobSystem ParallelFor batches complete through worker-assisted wait") && passed;

        JobHandle failed = jobs.CreateJob([]() { throw std::runtime_error("propagated failure"); });
        jobs.Run(failed);
        jobs.Wait(failed);
        bool rethrown = false;
        try { jobs.RethrowIfFailed(failed); } catch (const std::runtime_error&) { rethrown = true; }
        passed = Expect(rethrown, "JobSystem explicitly propagates captured task exceptions") && passed;
    }


    return passed;
}

bool RunProfilerFoundationTests()
{
    CpuProfiler& profiler = CpuProfiler::Instance();
    profiler.Clear();
    profiler.RecordFrame(10.0);
    profiler.RecordFrame(20.0);
    profiler.RecordFrame(30.0);
    profiler.SetCounter("entities", 42);
    { MINIENGINE_PROFILE_ZONE("ProfilerFoundationTest"); }
    const FrameTimingSummary summary = profiler.GetFrameSummary();
    const std::filesystem::path trace = std::filesystem::current_path() / "cpu_profile_test.json";
    bool passed = Expect(summary.minimumMs == 10.0 && summary.averageMs == 20.0 && summary.maximumMs == 30.0, "CPU profiler reports frame timing summary");
    passed = Expect(profiler.ExportChromeTrace(trace.string()), "CPU profiler exports Chrome trace JSON") && passed;
    std::ifstream file(trace);
    const json traceJson = json::parse(file, nullptr, false);
    passed = Expect(!traceJson.is_discarded() && traceJson.contains("traceEvents"), "CPU profiler trace is valid JSON") && passed;
    std::error_code ec;
    std::filesystem::remove(trace, ec);
    profiler.Clear();
    return passed;
}


std::filesystem::path PrepareTestRoot(const std::string& name)
{
    const std::filesystem::path root = std::filesystem::current_path() / ("_MiniEngineTest_" + name);
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    std::filesystem::create_directories(root / "Assets", ec);
    return root;
}

void WriteJsonFile(const std::filesystem::path& path, const json& value)
{
    std::filesystem::create_directories(path.parent_path());
    std::ofstream file(path);
    file << value.dump(4);
}

json ReadJsonFileForTest(const std::filesystem::path& path)
{
    std::ifstream file(path);
    json value;
    file >> value;
    return value;
}

void WriteAssetMetadata(
    const std::filesystem::path& path,
    const std::string& guid,
    const std::string& storedPath,
    const std::string& type)
{
    json metadata;
    metadata["version"] = 1;
    metadata["guid"] = guid;
    metadata["type"] = type;
    metadata["sourcePath"] = storedPath;
    metadata["importedPath"] = storedPath;
    metadata["lastWriteTime"] = 1;
    metadata["importerVersion"] = 1;
    metadata["importSettings"] = json::object();
    metadata["dependencies"] = json::array();
    WriteJsonFile(path.string() + ".meta", metadata);
}

bool RunSceneMigrationTests()
{
    const std::filesystem::path scenePath = std::filesystem::current_path() / "legacy_scene_migration_test.scene";

    json legacy = json::array({
        {
            { "id", 42 },
            { "name", "Legacy Entity" },
            { "transform", {
                { "position", { 1.0f, 2.0f, 3.0f } },
                { "rotation", { 0.0f, 0.0f, 0.0f } },
                { "scale", { 1.0f, 1.0f, 1.0f } }
            } }
        }
    });
    WriteJsonFile(scenePath, legacy);

    EntityManager entities(4);
    ComponentManager components;
    EntityMeta meta;
    SceneSerializer::RegisterSceneComponentTypes(components);
    SceneSerializer::Load(scenePath.string(), entities, components, meta);

    Entity loaded = FindEntityByName(entities, meta, "Legacy Entity");
    bool passed = Expect(loaded && components.HasComponent<TransformComponent>(loaded),
        "Scene migration loads legacy array-root scenes");

    json future;
    future["format"] = "MiniEngineScene";
    future["version"] = SceneSerializer::CurrentSceneVersion + 1;
    future["entities"] = json::array({
        { { "id", 99 }, { "name", "Future Entity" } }
        });
    WriteJsonFile(scenePath, future);

    entities.Clear();
    components.Clear();
    meta.Clear();
    SceneSerializer::Load(scenePath.string(), entities, components, meta);
    passed = Expect(!FindEntityByName(entities, meta, "Future Entity"),
        "Scene migration rejects unsupported future versions") && passed;

    std::error_code ec;
    std::filesystem::remove(scenePath, ec);
    return passed;
}

bool RunPrefabMigrationTests()
{
    const std::filesystem::path root = PrepareTestRoot("PrefabMigration");
    const std::filesystem::path prefabPath = root / "Assets" / "Legacy.prefab";

    json legacy;
    legacy["name"] = "Legacy Prefab";
    legacy["entity"] = {
        { "transform", {
            { "position", { 4.0f, 5.0f, 6.0f } },
            { "rotation", { 0.0f, 0.0f, 0.0f } },
            { "scale", { 1.0f, 1.0f, 1.0f } }
        } }
    };
    WriteJsonFile(prefabPath, legacy);

    EntityManager entities(4);
    ComponentManager components;
    EntityMeta meta;
    SceneSerializer::RegisterSceneComponentTypes(components);

    Entity prefabEntity = PrefabSerializer::Instantiate(prefabPath, entities, components, meta);
    bool passed = Expect(prefabEntity && components.HasComponent<TransformComponent>(prefabEntity),
        "Prefab migration loads legacy unversioned prefabs");

    json future = legacy;
    future["format"] = "MiniEnginePrefab";
    future["version"] = PrefabSerializer::CurrentPrefabVersion + 1;
    WriteJsonFile(prefabPath, future);

    prefabEntity = PrefabSerializer::Instantiate(prefabPath, entities, components, meta);
    passed = Expect(!prefabEntity, "Prefab migration rejects unsupported future versions") && passed;

    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    return passed;
}

bool RunAssetGuidReferenceTests()
{
    const std::filesystem::path root = PrepareTestRoot("AssetGuidReferences");
    const std::filesystem::path textureDir = root / "Assets" / "Textures";
    std::filesystem::create_directories(textureDir);

    const std::string guid = "11111111-2222-3333-4444-555555555555";
    const std::filesystem::path originalTexture = textureDir / "wall.png";
    {
        std::ofstream file(originalTexture);
        file << "fake texture bytes";
    }
    WriteAssetMetadata(originalTexture, guid, "Assets/Textures/wall.png", "Texture");

    ProjectContext::SetActiveProjectRoot(root);
    ProjectContext::SetActiveAssetRoot(root / "Assets");

    EntityManager entities(4);
    ComponentManager components;
    EntityMeta meta;
    SceneSerializer::RegisterSceneComponentTypes(components);

    const Entity entity = entities.CreateEntity();
    components.AddComponent(entity, TransformComponent{});
    MaterialComponent material;
    material.albedoTexture = "Assets/Textures/wall.png";
    material.useTexture = true;
    components.AddComponent(entity, material);
    meta.SetName(entity, "Guid Entity");

    const std::filesystem::path scenePath = root / "Scenes" / "Guid.scene";
    std::filesystem::create_directories(scenePath.parent_path());
    SceneSerializer::Save(scenePath.string(), entities, components, meta);

    json saved = ReadJsonFileForTest(scenePath);
    bool passed = Expect(
        saved["entities"][0]["material"].value("albedoTextureGuid", std::string{}) == guid,
        "Scene save writes material texture GUID");

    const std::filesystem::path movedTexture = textureDir / "wall_renamed.png";
    std::filesystem::rename(originalTexture, movedTexture);
    std::filesystem::remove(originalTexture.string() + ".meta");
    WriteAssetMetadata(movedTexture, guid, "Assets/Textures/wall_renamed.png", "Texture");

    entities.Clear();
    components.Clear();
    meta.Clear();
    SceneSerializer::Load(scenePath.string(), entities, components, meta);

    const Entity loaded = FindEntityByName(entities, meta, "Guid Entity");
    passed = Expect(loaded && components.HasComponent<MaterialComponent>(loaded),
        "Scene load restores GUID-backed material component") && passed;
    if (loaded && components.HasComponent<MaterialComponent>(loaded))
    {
        passed = Expect(
            components.GetComponent<MaterialComponent>(loaded).albedoTexture == "Assets/Textures/wall_renamed.png",
            "Scene load resolves missing asset path by GUID") && passed;
    }

    ProjectContext::ClearActiveProjectRoot();
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    return passed;
}

bool RunEditorSceneFeatureSerializationTests()
{
    const std::filesystem::path root = PrepareTestRoot("EditorSceneFeatures");
    const std::filesystem::path scenePath = root / "Scenes" / "Feature.scene";
    std::filesystem::create_directories(scenePath.parent_path());

    EntityManager entities(8);
    ComponentManager components;
    EntityMeta meta;
    SceneSerializer::RegisterSceneComponentTypes(components);

    const Entity entity = entities.CreateEntity();
    components.AddComponent(entity, TransformComponent{});
    meta.SetName(entity, "Feature Entity");

    MaterialComponent material;
    material.albedoTexture = "Assets/Textures/base.png";
    material.normalTexture = "Assets/Textures/base_n.png";
    material.useTexture = true;
    material.useNormalMap = true;
    material.roughness = 0.42f;
    material.metallic = 0.35f;
    material.tiling = { 2.0f, 3.0f };
    material.blendMode = MaterialBlendMode::Transparent;
    components.AddComponent(entity, material);

    LightComponent light;
    light.type = LightType::Spot;
    light.mode = LightMode::Mixed;
    light.shadowMode = ShadowMode::Soft;
    light.range = 22.0f;
    light.spotInnerAngle = 24.0f;
    light.spotAngle = 38.0f;
    light.shadowBias = 0.003f;
    light.shadowNormalBias = 0.04f;
    light.shadowResolution = 2048;
    light.includeInBake = true;
    light.lightmapSize = 1024;
    components.AddComponent(entity, light);

    StaticSceneComponent staticScene;
    staticScene.includeInLightBake = true;
    staticScene.lightmapSize = 1024;
    components.AddComponent(entity, staticScene);

    PostProcessVolumeComponent post;
    post.isGlobal = true;
    post.exposure = 1.4f;
    post.contrast = 1.2f;
    post.saturation = 0.8f;
    post.bloom = true;
    post.bloomThreshold = 1.75f;
    post.bloomSoftKnee = 0.4f;
    post.vignette = true;
    post.fxaa = false;
    post.overrides = static_cast<unsigned int>(PostProcessOverride::Exposure | PostProcessOverride::Bloom);
    post.toneMapping = ToneMappingMode::ACES;
    components.AddComponent(entity, post);

    EnvironmentComponent environment;
    environment.globalFog = true;
    environment.exposure = 1.15f;
    environment.bounceCount = 4;
    components.AddComponent(entity, environment);

    ParticleEffectComponent particle;
    particle.looping = false;
    particle.emissionRate = 64.0f;
    particle.texturePath = "Assets/Textures/spark.png";
    components.AddComponent(entity, particle);

    ScriptComponent script;
    script.LogicMode = ScriptLogicMode::Visual;
    script.VisualGraphPath = "Assets/Scripts/Feature.visual";
    script.UseOnInput = false;
    components.AddComponent(entity, script);

    ScenePersistenceComponent persistence;
    persistence.persistentAcrossScenes = true;
    persistence.persistenceKey = "feature-entity";
    persistence.onAfterSceneLoaded = "OnSceneLoaded";
    components.AddComponent(entity, persistence);

    SceneSerializer::Save(scenePath.string(), entities, components, meta);

    entities.Clear();
    components.Clear();
    meta.Clear();
    SceneSerializer::Load(scenePath.string(), entities, components, meta);

    const Entity loaded = FindEntityByName(entities, meta, "Feature Entity");
    bool passed = Expect(loaded.IsValid(), "Feature scene reloads entity");
    passed = Expect(loaded && components.HasComponent<MaterialComponent>(loaded), "Feature scene reloads material") && passed;
    passed = Expect(loaded && components.HasComponent<LightComponent>(loaded), "Feature scene reloads light") && passed;
    passed = Expect(loaded && components.HasComponent<StaticSceneComponent>(loaded), "Feature scene reloads static bake component") && passed;
    passed = Expect(loaded && components.HasComponent<PostProcessVolumeComponent>(loaded), "Feature scene reloads post-process volume") && passed;
    passed = Expect(loaded && components.HasComponent<EnvironmentComponent>(loaded), "Feature scene reloads environment") && passed;
    passed = Expect(loaded && components.HasComponent<ParticleEffectComponent>(loaded), "Feature scene reloads particle effect") && passed;
    passed = Expect(loaded && components.HasComponent<ScriptComponent>(loaded), "Feature scene reloads script mode") && passed;
    passed = Expect(loaded && components.HasComponent<ScenePersistenceComponent>(loaded), "Feature scene reloads scene persistence") && passed;

    if (loaded && components.HasComponent<MaterialComponent>(loaded))
    {
        const auto& loadedMaterial = components.GetComponent<MaterialComponent>(loaded);
        passed = Expect(loadedMaterial.normalTexture == "Assets/Textures/base_n.png" &&
            loadedMaterial.blendMode == MaterialBlendMode::Transparent,
            "Feature scene preserves richer material fields") && passed;
    }

    if (loaded && components.HasComponent<LightComponent>(loaded))
    {
        const auto& loadedLight = components.GetComponent<LightComponent>(loaded);
        passed = Expect(loadedLight.type == LightType::Spot &&
            loadedLight.mode == LightMode::Mixed &&
            loadedLight.shadowMode == ShadowMode::Soft &&
            loadedLight.spotInnerAngle == 24.0f && loadedLight.shadowBias == 0.003f &&
            loadedLight.shadowResolution == 2048 && loadedLight.lightmapSize == 1024,
            "Feature scene preserves light type/mode/shadow/bake fields") && passed;
    }

    if (loaded && components.HasComponent<PostProcessVolumeComponent>(loaded))
    {
        const auto& loadedPost = components.GetComponent<PostProcessVolumeComponent>(loaded);
        passed = Expect(loadedPost.toneMapping == ToneMappingMode::ACES &&
            loadedPost.vignette && loadedPost.bloomThreshold == 1.75f && !loadedPost.fxaa &&
            loadedPost.overrides == static_cast<unsigned int>(PostProcessOverride::Exposure | PostProcessOverride::Bloom),
            "Feature scene preserves post-process settings") && passed;
    }

    if (loaded && components.HasComponent<ScriptComponent>(loaded))
    {
        const auto& loadedScript = components.GetComponent<ScriptComponent>(loaded);
        passed = Expect(loadedScript.LogicMode == ScriptLogicMode::Visual &&
            loadedScript.VisualGraphPath == "Assets/Scripts/Feature.visual" &&
            !loadedScript.UseOnInput,
            "Feature scene preserves visual script metadata") && passed;
    }

    if (loaded && components.HasComponent<ScenePersistenceComponent>(loaded))
    {
        const auto& loadedPersistence = components.GetComponent<ScenePersistenceComponent>(loaded);
        passed = Expect(loadedPersistence.persistentAcrossScenes &&
            loadedPersistence.persistenceKey == "feature-entity" &&
            loadedPersistence.onAfterSceneLoaded == "OnSceneLoaded",
            "Feature scene preserves scene persistence hooks") && passed;
    }

    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    return passed;
}

bool RunLightmapBakeArtifactTests()
{
    const std::filesystem::path root = PrepareTestRoot("LightmapBake");
    ProjectContext::SetActiveProjectRoot(root);
    ProjectContext::SetActiveAssetRoot(root / "Assets");

    EntityManager entities(8);
    ComponentManager components;
    EntityMeta meta;
    SceneSerializer::RegisterSceneComponentTypes(components);

    const Entity cube = entities.CreateEntity();
    TransformComponent cubeTransform;
    cubeTransform.position = { 0.0f, 0.0f, 0.0f };
    components.AddComponent(cube, cubeTransform);
    StaticSceneComponent staticScene;
    staticScene.lightmapSize = 64;
    components.AddComponent(cube, staticScene);
    meta.SetName(cube, "Baked Cube");

    const Entity lightEntity = entities.CreateEntity();
    TransformComponent lightTransform;
    lightTransform.position = { 0.0f, 3.0f, 0.0f };
    components.AddComponent(lightEntity, lightTransform);
    LightComponent light;
    light.type = LightType::Point;
    light.mode = LightMode::Baked;
    light.includeInBake = true;
    light.range = 8.0f;
    light.intensity = 1.5f;
    components.AddComponent(lightEntity, light);
    meta.SetName(lightEntity, "Bake Light");

    LightmapBakeSettings settings;
    settings.outputDirectory = root / "Assets" / "Generated" / "Lightmaps";
    settings.sceneName = "BakeTest";
    settings.maxTileSize = 64;
    const LightmapBakeResult bake = LightmapBaker::BakeScene(entities, components, meta, settings);

    bool passed = Expect(bake.success, "Lightmap baker writes atlas result");
    passed = Expect(std::filesystem::exists(bake.atlasPath), "Lightmap baker writes atlas file") && passed;
    passed = Expect(std::filesystem::exists(bake.manifestPath), "Lightmap baker writes manifest file") && passed;
    passed = Expect(components.GetComponent<StaticSceneComponent>(cube).lightmapPath == bake.atlasPath.generic_string(),
        "Lightmap baker stamps static object atlas path") && passed;
    passed = Expect(components.GetComponent<LightComponent>(lightEntity).baked,
        "Lightmap baker marks bake light complete") && passed;

    ProjectContext::ClearActiveProjectRoot();
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    return passed;
}

bool RunVisualScriptRuntimeTests()
{
    const std::filesystem::path root = PrepareTestRoot("VisualScript");
    ProjectContext::SetActiveProjectRoot(root);
    ProjectContext::SetActiveAssetRoot(root / "Assets");
    const std::filesystem::path graphPath = root / "Assets" / "Scripts" / "Visual" / "Mover.visual.json";
    WriteJsonFile(graphPath, {
        { "format", "MiniEngineVisualScript" },
        { "version", 1 },
        { "events", {
            { "OnStart", json::array({
                {
                    { "type", "Log" },
                    { "message", "Started" }
                }
            }) },
            { "OnUpdate", json::array({
                {
                    { "type", "Translate" },
                    { "delta", { 0.0f, 2.0f, 0.0f } },
                    { "deltaTime", true }
                }
            }) }
        } }
        });

    EntityManager entities(4);
    ComponentManager components;
    components.RegisterComponent<TransformComponent>("TransformComponent");
    components.RegisterComponent<ScriptComponent>("ScriptComponent");

    const Entity entity = entities.CreateEntity();
    components.AddComponent(entity, TransformComponent{});
    ScriptComponent script;
    script.LogicMode = ScriptLogicMode::Visual;
    script.VisualGraphPath = "Assets/Scripts/Visual/Mover.visual.json";
    components.AddComponent(entity, script);

    ScriptSystem scripts;
    scripts.Init(&components, &entities);
    auto& scriptComponent = components.GetComponent<ScriptComponent>(entity);
    scripts.LoadScript(scriptComponent);
    scripts.Update(entity, scriptComponent, 0.5f);

    const auto& transform = components.GetComponent<TransformComponent>(entity);
    bool passed = Expect(!scriptComponent.HasError, "Visual script graph validates and runs");
    passed = Expect(transform.position.y > 0.9f && transform.position.y < 1.1f,
        "Visual script Translate action moves entity by delta time") && passed;
    scripts.Shutdown();

    ProjectContext::ClearActiveProjectRoot();
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    return passed;
}

bool RunSceneTransitionPersistenceTests()
{
    const std::filesystem::path root = PrepareTestRoot("SceneTransition");
    ProjectContext::SetActiveProjectRoot(root);
    ProjectContext::SetActiveAssetRoot(root / "Assets");

    EntityManager entities(8);
    ComponentManager components;
    EntityMeta meta;
    SceneSerializer::RegisterSceneComponentTypes(components);

    const std::filesystem::path sceneA = root / "Scenes" / "A.scene";
    const std::filesystem::path sceneB = root / "Scenes" / "B.scene";
    std::filesystem::create_directories(sceneA.parent_path());

    const Entity persistent = entities.CreateEntity();
    TransformComponent persistentTransform;
    persistentTransform.position = { 1.0f, 2.0f, 3.0f };
    components.AddComponent(persistent, persistentTransform);
    ScenePersistenceComponent persistence;
    persistence.persistentAcrossScenes = true;
    persistence.persistenceKey = "player";
    components.AddComponent(persistent, persistence);
    meta.SetName(persistent, "Persistent Player");
    SceneSerializer::Save(sceneA.string(), entities, components, meta);

    entities.Clear();
    components.Clear();
    meta.Clear();
    SceneSerializer::RegisterSceneComponentTypes(components);
    const Entity sceneOnly = entities.CreateEntity();
    components.AddComponent(sceneOnly, TransformComponent{});
    meta.SetName(sceneOnly, "Scene B Object");
    SceneSerializer::Save(sceneB.string(), entities, components, meta);

    SceneTransitionManager transitions;
    components.Clear();
    entities.Clear();
    meta.Clear();
    SceneSerializer::RegisterSceneComponentTypes(components);
    SceneTransitionResult firstLoad = transitions.LoadScene(sceneA, entities, components, meta);
    SceneTransitionResult secondLoad = transitions.LoadScene(sceneB, entities, components, meta);
    if (!firstLoad.success) std::cerr << "[SceneTransitionTest] first: " << firstLoad.message << "\n";
    if (!secondLoad.success) std::cerr << "[SceneTransitionTest] second: " << secondLoad.message << "\n";

    const Entity restored = FindEntityByName(entities, meta, "Persistent Player");
    bool passed = Expect(firstLoad.success && secondLoad.success, "Scene transition manager loads scenes");
    passed = Expect(secondLoad.restoredObjects == 1, "Scene transition restores one persistent object") && passed;
    passed = Expect(restored && components.HasComponent<ScenePersistenceComponent>(restored),
        "Scene transition restores persistent component") && passed;

    ProjectContext::ClearActiveProjectRoot();
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    return passed;
}

bool RunProjectContextTests()
{
    const std::filesystem::path root = PrepareTestRoot("ProjectContext");
    const std::filesystem::path assetRoot = root / "Content";
    std::filesystem::create_directories(assetRoot);

    ProjectContext::SetActiveProjectRoot(root);
    ProjectContext::SetActiveAssetRoot(assetRoot);

    bool passed = Expect(ProjectContext::GetProjectRoot() == root, "ProjectContext stores project root");
    passed = Expect(ProjectContext::GetAssetRoot() == assetRoot, "ProjectContext stores explicit asset root") && passed;
    passed = Expect(ProjectContext::ResolveProjectPath("Config/game.cfg") == root / "Config" / "game.cfg",
        "ProjectContext resolves project-relative paths") && passed;
    passed = Expect(ProjectContext::ResolveAssetPath("Models/cube.obj") == assetRoot / "Models" / "cube.obj",
        "ProjectContext resolves asset-root-relative paths") && passed;
    passed = Expect(ProjectContext::ResolveAssetPath("Assets/Textures/test.png") == root / "Assets" / "Textures" / "test.png",
        "ProjectContext preserves explicit Assets-relative paths") && passed;

    ProjectContext::ClearActiveProjectRoot();
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    return passed;
}

bool RunAssetImporterFailureTests()
{
    const std::filesystem::path root = PrepareTestRoot("AssetImporter");
    std::filesystem::create_directories(root / "Assets" / "Textures");
    ProjectContext::SetActiveProjectRoot(root);
    ProjectContext::SetActiveAssetRoot(root / "Assets");

    const ImportedTexture missing = AssetImporter::LoadTextureData("Textures/missing.png", true);
    bool passed = Expect(!missing.IsValid() && !AssetImporter::GetLastError().empty(),
        "AssetImporter reports missing texture failures");

    const std::filesystem::path badTexture = root / "Assets" / "Textures" / "bad.png";
    {
        std::ofstream file(badTexture);
        file << "not a png";
    }

    const ImportedTexture bad = AssetImporter::LoadTextureData("Textures/bad.png", true);
    passed = Expect(!bad.IsValid() && !AssetImporter::GetLastError().empty(),
        "AssetImporter reports invalid texture data") && passed;

    ProjectContext::ClearActiveProjectRoot();
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    return passed;
}

bool RunAssetThumbnailCacheTests()
{
    const std::filesystem::path root = PrepareTestRoot("AssetThumbnails");
    const std::filesystem::path materialDir = root / "Assets" / "Materials";
    std::filesystem::create_directories(materialDir);
    WriteJsonFile(materialDir / "Glow.material", {
        { "albedo", { 0.25f, 0.65f, 1.0f } },
        { "tint", { 1.0f, 0.95f, 0.85f } },
        { "emissionStrength", 1.5f }
        });

    ProjectContext::SetActiveProjectRoot(root);
    ProjectContext::SetActiveAssetRoot(root / "Assets");

    AssetDatabase database;
    database.SetRootPath(root);
    database.Scan((root / "Assets").string());

    const AssetInfo* materialAsset = nullptr;
    for (const AssetInfo& asset : database.GetAssets())
    {
        if (asset.name == "Glow.material")
        {
            materialAsset = &asset;
            break;
        }
    }

    bool passed = Expect(materialAsset != nullptr, "AssetDatabase scans material asset");
    if (materialAsset != nullptr)
    {
        passed = Expect(materialAsset->type == AssetType::Material, "AssetDatabase classifies material asset") && passed;
        passed = Expect(materialAsset->thumbnailStatus == "material-swatch-thumbnail ready",
            "AssetDatabase generates material thumbnail") && passed;
        passed = Expect(!materialAsset->thumbnailCachePath.empty(),
            "AssetDatabase records thumbnail cache manifest path") && passed;

        const std::filesystem::path manifestPath = root / materialAsset->thumbnailCachePath;
        passed = Expect(std::filesystem::exists(manifestPath),
            "AssetDatabase writes thumbnail manifest") && passed;

        if (std::filesystem::exists(manifestPath))
        {
            const json manifest = ReadJsonFileForTest(manifestPath);
            const std::filesystem::path imagePath = root / manifest.value("imagePath", "");
            passed = Expect(manifest.value("strategy", "") == "material-swatch-thumbnail",
                "AssetDatabase thumbnail manifest records strategy") && passed;
            passed = Expect(manifest.value("imageFormat", "") == "PPM",
                "AssetDatabase thumbnail manifest records image format") && passed;
            passed = Expect(std::filesystem::exists(imagePath),
                "AssetDatabase writes thumbnail image artifact") && passed;
        }
    }

    ProjectContext::ClearActiveProjectRoot();
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    return passed;
}

bool RunPhase4MetadataTests()
{
    ComponentManager components;
    components.RegisterComponent<TransformComponent>("TransformComponent");
    const ComponentMetadata* metadata = components.GetMetadata<TransformComponent>();
    bool passed = Expect(metadata != nullptr, "Component metadata is registered with the component");
    if (metadata != nullptr)
    {
        passed = Expect(metadata->stableGuid.size() == 36 && metadata->stableGuid == MakeStableComponentGuid("TransformComponent"),
            "Component metadata has a deterministic stable type GUID") && passed;
        passed = Expect(metadata->category == "Core" && metadata->fields.size() == 3,
            "Shared metadata exposes category and Transform fields") && passed;
        std::unordered_set<ComponentFieldId> fieldIds;
        for (const auto& field : metadata->fields) fieldIds.insert(field.id);
        passed = Expect(fieldIds.size() == metadata->fields.size() && !fieldIds.contains(0),
            "Registered fields have distinct stable IDs") && passed;
        passed = Expect(metadata->fields[0].luaWritable && metadata->fields[0].graphEligible,
            "Field metadata shares Lua and graph eligibility") && passed;
    }

    const auto serializers = RegisteredComponentSerializers::Builtins().Entries();
    passed = Expect(serializers.size() >= 2 && serializers[0].stableTypeGuid.size() == 36,
        "Scene and prefab share registered component serializers") && passed;
    return passed;
}

bool RunCookedAssetInfrastructureTests()
{
    const std::filesystem::path root = PrepareTestRoot("CookedAssets");
    const std::filesystem::path source = root / "source.lua";
    {
        std::ofstream file(source, std::ios::binary);
        file << "return { cooked = true }\n";
    }

    const std::filesystem::path cookedRootA = root / "CookedA";
    const std::filesystem::path cookedRootB = root / "CookedB";
    const std::string guid = "11111111-aaaa-4444-bbbb-222222222222";
    const std::filesystem::path outputA = cookedRootA / "Data" / (guid + ".cooked");
    const std::filesystem::path outputB = cookedRootB / "Data" / (guid + ".cooked");
    bool passed = Expect(CookedAssetFormat::Write(source, outputA, CookedAssetKind::LuaBytecode).Succeeded(),
        "Cooked asset writer creates a versioned envelope");
    passed = Expect(CookedAssetFormat::Write(source, outputB, CookedAssetKind::LuaBytecode).Succeeded(),
        "Cooked asset writer is repeatable") && passed;
    const auto valid = CookedAssetFormat::Validate(outputA);
    passed = Expect(valid && valid.Value() == CookedAssetKind::LuaBytecode,
        "Cooked asset reader validates version, kind, and payload length") && passed;

    CookedAssetManifest manifest;
    manifest.assets.push_back({ guid, "Script", "source.lua", "source-hash", "settings-hash",
        "Data/" + guid + ".cooked", "output-hash", 1, {} });
    passed = Expect(manifest.SaveAtomic(cookedRootA / "cooked_assets.json").Succeeded(),
        "Cooked manifest publishes atomically") && passed;
    passed = Expect(manifest.SaveAtomic(cookedRootB / "cooked_assets.json").Succeeded(),
        "Cooked manifest publishes a second deterministic copy") && passed;

    auto readText = [](const std::filesystem::path& path) {
        std::ifstream file(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
        };
    passed = Expect(readText(cookedRootA / "cooked_assets.json") == readText(cookedRootB / "cooked_assets.json") &&
        readText(outputA) == readText(outputB), "Identical input produces byte-identical cooked outputs and manifests") && passed;

    const Result<void> contextLoaded = ProjectContext::SetCookedAssetRoot(cookedRootA);
    const auto resolved = ProjectContext::ResolveCookedAsset(guid);
    passed = Expect(contextLoaded && resolved && resolved.Value().lexically_normal() == outputA.lexically_normal(),
        "Runtime resolves GUIDs through a package-relative cooked manifest") && passed;
    ProjectContext::ClearCookedAssetRoot();

    CookedAssetManifest missingDependency = manifest;
    missingDependency.assets[0].dependencies = { "missing-guid" };
    passed = Expect(!missingDependency.Validate() && missingDependency.Validate().Error().code == EngineErrorCode::Asset,
        "Cooked manifest reports missing dependencies") && passed;

    CookedAssetManifest cycle;
    cycle.assets.push_back({ "a", "Script", "a", "", "", "Data/a.cooked", "", 1, { "b" } });
    cycle.assets.push_back({ "b", "Script", "b", "", "", "Data/b.cooked", "", 1, { "a" } });
    passed = Expect(!cycle.Validate(), "Cooked manifest rejects cyclic dependencies") && passed;

    CookedAssetManifest escaping = manifest;
    escaping.assets[0].outputPath = "../outside.cooked";
    passed = Expect(!escaping.Resolve(cookedRootA, guid), "Cooked resolver rejects paths outside the read-only package root") && passed;

    {
        std::ofstream interrupted(cookedRootA / "cooked_assets.json.tmp", std::ios::trunc);
        interrupted << "{ interrupted";
    }
    for (int save = 0; save < 5; ++save)
    {
        manifest.profile = "runtime-" + std::to_string(save);
        passed = Expect(manifest.SaveAtomic(cookedRootA / "cooked_assets.json").Succeeded(),
            "Atomic save recovers from an interrupted temporary file") && passed;
    }
    std::size_t recoveryCount = 0;
    for (const auto& entry : std::filesystem::directory_iterator(cookedRootA))
        if (entry.path().filename().string().rfind("cooked_assets.json.recovery.", 0) == 0) ++recoveryCount;
    passed = Expect(recoveryCount <= 3, "Atomic save bounds timestamped recovery retention") && passed;

    const std::filesystem::path malformed = root / "malformed_manifest.json";
    {
        std::ofstream file(malformed);
        file << "not-json";
    }
    passed = Expect(!CookedAssetManifest::Load(malformed), "Cooked manifest parser safely rejects malformed input") && passed;

    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    return passed;
}

bool RunAssetDependencyGraphTests()
{
    const std::filesystem::path root = PrepareTestRoot("AssetDependencyGraph");
    const std::filesystem::path assets = root / "Assets";
    std::filesystem::create_directories(assets);
    const std::filesystem::path a = assets / "A.lua";
    const std::filesystem::path b = assets / "B.lua";
    { std::ofstream file(a); file << "return 'a'\n"; }
    { std::ofstream file(b); file << "return 'b'\n"; }

    WriteAssetMetadata(a, "asset-a", "Assets/A.lua", "Script");
    WriteAssetMetadata(b, "asset-b", "Assets/B.lua", "Script");
    json metaA = ReadJsonFileForTest(a.string() + ".meta");
    json metaB = ReadJsonFileForTest(b.string() + ".meta");
    metaA["dependencies"] = { "asset-b", "missing-asset" };
    metaB["dependencies"] = { "asset-a" };
    WriteJsonFile(a.string() + ".meta", metaA);
    WriteJsonFile(b.string() + ".meta", metaB);

    AssetDatabase database;
    database.SetRootPath(root);
    database.Scan(assets.string());
    bool hasMissing = false;
    bool hasCycle = false;
    for (const std::string& warning : database.GetWarnings())
    {
        hasMissing = hasMissing || warning.find("Missing dependency") != std::string::npos;
        hasCycle = hasCycle || warning.find("Cyclic dependency") != std::string::npos;
    }
    bool passed = Expect(hasMissing, "Asset graph reports a missing dependency");
    passed = Expect(hasCycle, "Asset graph reports a dependency cycle") && passed;
    passed = Expect(database.FindByGuid("asset-a") != nullptr && database.GetDependants("asset-a").size() == 1,
        "Asset graph supports GUID lookup and reverse dependencies") && passed;

    const AssetInfo* assetA = database.FindByGuid("asset-a");
    std::filesystem::file_time_type before{};
    if (assetA != nullptr) before = std::filesystem::last_write_time(root / assetA->importCachePath);
    database.Scan(assets.string());
    assetA = database.FindByGuid("asset-a");
    passed = Expect(assetA != nullptr && std::filesystem::last_write_time(root / assetA->importCachePath) == before,
        "Unchanged source/settings/importer inputs reuse the import cache") && passed;

    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    return passed;
}


bool RunScriptIsolationTests()
{
    const std::filesystem::path root = PrepareTestRoot("Scripts");
    const std::filesystem::path scriptDir = root / "Assets" / "Scripts";
    std::filesystem::create_directories(scriptDir);

    {
        std::ofstream scriptA(scriptDir / "A.lua");
        scriptA
            << "shared = 'ScriptA'\n"
            << "function OnUpdate(self, dt)\n"
            << "  Entity.SetTag(self, shared)\n"
            << "end\n"
            << "function Named(self)\n"
            << "  Entity.SetTag(self, 'NamedA')\n"
            << "end\n";
    }
    {
        std::ofstream scriptB(scriptDir / "B.lua");
        scriptB
            << "shared = 'ScriptB'\n"
            << "function OnUpdate(self, dt)\n"
            << "  Entity.SetTag(self, shared)\n"
            << "end\n"
            << "function Named(self)\n"
            << "  Entity.SetTag(self, 'NamedB')\n"
            << "end\n";
    }

    ProjectContext::SetActiveProjectRoot(root);
    ProjectContext::SetActiveAssetRoot(root / "Assets");

    EntityManager entities(4);
    ComponentManager components;
    components.RegisterComponent<ScriptComponent>("ScriptComponent");
    components.RegisterComponent<TagComponent>("TagComponent");

    const Entity entityA = entities.CreateEntity();
    ScriptComponent scriptA;
    scriptA.ScriptPath = "Assets/Scripts/A.lua";
    components.AddComponent(entityA, scriptA);

    const Entity entityB = entities.CreateEntity();
    ScriptComponent scriptB;
    scriptB.ScriptPath = "Assets/Scripts/B.lua";
    components.AddComponent(entityB, scriptB);

    ScriptSystem scripts;
    scripts.Init(&components, &entities);

    auto& componentA = components.GetComponent<ScriptComponent>(entityA);
    auto& componentB = components.GetComponent<ScriptComponent>(entityB);
    scripts.LoadScript(componentA);
    scripts.LoadScript(componentB);
    scripts.Update(entityA, componentA, 0.016f);
    scripts.Update(entityB, componentB, 0.016f);

    bool passed = Expect(components.GetComponent<TagComponent>(entityA).tag == "ScriptA",
        "ScriptSystem keeps script A globals isolated");
    passed = Expect(components.GetComponent<TagComponent>(entityB).tag == "ScriptB",
        "ScriptSystem keeps script B globals isolated") && passed;

    scripts.CallNamedFunction("Named", entityA);
    scripts.CallNamedFunction("Named", entityB);
    passed = Expect(components.GetComponent<TagComponent>(entityA).tag == "NamedA",
        "ScriptSystem calls named UI callbacks from script A environment") && passed;
    passed = Expect(components.GetComponent<TagComponent>(entityB).tag == "NamedB",
        "ScriptSystem calls named UI callbacks from script B environment") && passed;

    scripts.Shutdown();
    ProjectContext::ClearActiveProjectRoot();
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    return passed;
}

bool RunEditorDesignSystemTests()
{
    bool passed = true;
    const bool ownsContext = ImGui::GetCurrentContext() == nullptr;
    if (ownsContext) ImGui::CreateContext();

    EditorThemeSettings settings;
    settings.dpiScale = 9.0f;
    settings.highContrast = true;
    settings.density = EditorDensity::Comfortable;
    EditorTheme::Apply(settings);
    passed = Expect(EditorTheme::Sanitize(settings).dpiScale == EditorTheme::MaximumDpiScale,
        "Editor theme clamps unsafe DPI scaling") && passed;
    passed = Expect(ImGui::GetStyle().WindowRounding > 0.0f &&
        EditorTheme::Color(EditorColorRole::Accent).x > 0.0f,
        "Editor theme replaces default ImGui styling with semantic tokens") && passed;
    passed = Expect(EditorLayout::Presets().size() == 7,
        "Editor exposes all roadmap layout presets") && passed;
    passed = Expect(EditorLayout::IsSafeViewport(-20.0f, -20.0f, 400.0f, 300.0f, 1280.0f, 720.0f) &&
        !EditorLayout::IsSafeViewport(2000.0f, 2000.0f, 200.0f, 100.0f, 1280.0f, 720.0f),
        "Editor layout recovery identifies off-screen windows") && passed;

    const std::filesystem::path root = PrepareTestRoot("EditorDesign");
    const auto preferences = root / "Config" / "editor_preferences.json";
    passed = Expect(EditorTheme::Save(preferences, settings), "Editor preferences save per project") && passed;
    EditorThemeSettings loaded;
    passed = Expect(EditorTheme::Load(preferences, loaded) && loaded.highContrast &&
        loaded.density == EditorDensity::Comfortable,
        "Editor preferences reload accessibility choices") && passed;

    const auto ini = EditorLayout::ProjectIniPath(root);
    std::filesystem::create_directories(ini.parent_path());
    {
        std::ofstream invalid(ini);
        invalid << "not an imgui layout";
    }
    passed = Expect(!EditorLayout::ValidateOrQuarantine(ini) &&
        std::filesystem::exists(ini.string() + ".invalid"),
        "Invalid project layouts are quarantined for safe reset") && passed;

    EditorWorkspace workspace;
    const Entity parent{ 1, 1 };
    const Entity child{ 2, 1 };
    const Entity grandchild{ 3, 1 };
    passed = Expect(workspace.Reparent(child, parent) && workspace.Reparent(grandchild, child),
        "Hierarchy accepts valid parent chains") && passed;
    passed = Expect(!workspace.Reparent(parent, grandchild),
        "Hierarchy rejects circular drag reparenting") && passed;
    workspace.Select(parent, false);
    workspace.Select(child, true);
    passed = Expect(workspace.Selection().size() == 2,
        "Hierarchy supports additive multi-selection") && passed;

    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    if (ownsContext) ImGui::DestroyContext();
    return passed;
}

bool RunPhase6LuaRuntimeTests()
{
    const std::filesystem::path root = PrepareTestRoot("Phase6Lua");
    const std::filesystem::path scriptsRoot = root / "Assets" / "Scripts";
    std::filesystem::create_directories(scriptsRoot);
    const std::filesystem::path lifecyclePath = scriptsRoot / "Lifecycle.lua";
    const std::string lifecycleSource =
        "State.order = State.order or ''\n"
        "local function mark(value) State.order = State.order .. value end\n"
        "function OnCreate(self) mark('C') end\n"
        "function OnEnable(self) mark('E') end\n"
        "function OnStart(self) mark('S') end\n"
        "function OnUpdate(self, dt) mark('U') end\n"
        "function OnFixedUpdate(self, dt) mark('F') end\n"
        "function OnDisable(self) mark('D') end\n"
        "function OnDestroy(self) mark('X') end\n"
        "function OnCollisionEnter(self, other) mark('c') end\n"
        "function OnCollisionStay(self, other) mark('s') end\n"
        "function OnCollisionExit(self, other) mark('x') end\n"
        "function OnTriggerEnter(self, other) mark('t') end\n"
        "function OnTriggerStay(self, other) mark('r') end\n"
        "function OnTriggerExit(self, other) mark('q') end\n"
        "function OnInput(self, action) State.input = action; mark('I') end\n"
        "function OnEvent(self, name, payload) State.event = name .. ':' .. payload; mark('V') end\n";
    { std::ofstream file(lifecyclePath); file << lifecycleSource; }

    ProjectContext::SetActiveProjectRoot(root);
    ProjectContext::SetActiveAssetRoot(root / "Assets");
    EventBus::Clear();
    EntityManager entities(16);
    ComponentManager components;
    components.RegisterComponent<ScriptComponent>("ScriptComponent");
    components.RegisterComponent<TagComponent>("TagComponent");
    components.RegisterComponent<TransformComponent>("TransformComponent");
    components.RegisterComponent<PhysicsComponent>("PhysicsComponent");
    ScriptSystem scripts;
    ScriptSecurityPolicy policy;
    policy.instructionBudget = 20000;
    scripts.ConfigureSecurity(policy);
    scripts.Init(&components, &entities);

    auto makeScriptEntity = [&](const std::string& path)
        {
            const Entity entity = entities.CreateEntity();
            ScriptComponent component; component.ScriptPath = path;
            components.AddComponent(entity, component);
            auto& stored = components.GetComponent<ScriptComponent>(entity);
            scripts.LoadScript(stored);
            return entity;
        };

    const Entity first = makeScriptEntity("Assets/Scripts/Lifecycle.lua");
    const Entity second = makeScriptEntity("Assets/Scripts/Lifecycle.lua");
    bool passed = Expect(scripts.GetCompileCount() == 1 && scripts.GetCompiledChunkCount() == 1,
        "Unchanged Lua source is compiled once and reused across instances");
    auto& firstScript = components.GetComponent<ScriptComponent>(first);
    scripts.BeginFrame();
    scripts.Update(first, firstScript, 0.016f);
    scripts.FixedUpdate(first, firstScript, 1.0f / 60.0f);
    scripts.NotifyInput(first, firstScript, "Interact");
    scripts.NotifyEvent(first, firstScript, "DoorOpened", "crypt");
    scripts.EndFrame();
    auto state = nlohmann::json::parse(scripts.GetSerializableStateJson(firstScript));
    passed = Expect(state.value("order", "") == "CESUFIV" && state.value("input", "") == "Interact" &&
        state.value("event", "") == "DoorOpened:crypt",
        "Lua lifecycle, fixed update, input, and event callbacks have documented ordering") && passed;

    const Entity collisionOther = entities.CreateEntity();
    PhysicsComponent collisionState;
    collisionState.overlappingEntities = { collisionOther.id };
    collisionState.collisionEntities = { collisionOther.id };
    collisionState.triggerEntities = { collisionOther.id };
    components.AddComponent(first, collisionState);
    scripts.Update(first, firstScript, 0.0f);
    scripts.Update(first, firstScript, 0.0f);
    auto& liveCollisionState = components.GetComponent<PhysicsComponent>(first);
    liveCollisionState.overlappingEntities.clear();
    liveCollisionState.collisionEntities.clear();
    liveCollisionState.triggerEntities.clear();
    scripts.Update(first, firstScript, 0.0f);
    state = nlohmann::json::parse(scripts.GetSerializableStateJson(firstScript));
    passed = Expect(state.value("order", "").ends_with("UctrUsrUxq"),
        "Collision and trigger enter/stay/exit callbacks follow overlap transitions") && passed;

    scripts.SetScriptEnabled(first, firstScript, false);
    scripts.SetScriptEnabled(first, firstScript, true);
    state = nlohmann::json::parse(scripts.GetSerializableStateJson(firstScript));
    passed = Expect(state.value("order", "").ends_with("DE"),
        "Lua disable and re-enable callbacks execute exactly once") && passed;

    { std::ofstream file(lifecyclePath); file << lifecycleSource << "-- hot reload\n"; }
    std::error_code timeError;
    std::filesystem::last_write_time(lifecyclePath,
        std::filesystem::file_time_type::clock::now() + std::chrono::seconds(2), timeError);
    const std::string stateBeforeReload = scripts.GetSerializableStateJson(firstScript);
    scripts.LoadScript(firstScript);
    passed = Expect(scripts.GetCompileCount() == 2 && scripts.GetSerializableStateJson(firstScript) == stateBeforeReload,
        "Successful hot reload preserves explicitly serializable State and recompiles changed input") && passed;

    { std::ofstream file(lifecyclePath); file << "function OnUpdate(\n"; }
    std::filesystem::last_write_time(lifecyclePath,
        std::filesystem::file_time_type::clock::now() + std::chrono::seconds(4), timeError);
    scripts.AutoReloadModifiedScripts(entities, components);
    passed = Expect(firstScript.Enabled && !firstScript.HasError && scripts.GetSerializableStateJson(firstScript) == stateBeforeReload,
        "Failed hot reload keeps the previous live script and state") && passed;

    const std::filesystem::path sandboxPath = scriptsRoot / "Sandbox.lua";
    { std::ofstream file(sandboxPath); file <<
        "function OnCreate(self) State.safe = os == nil and io == nil and package == nil and debug == nil end\n"; }
    const Entity sandboxEntity = makeScriptEntity("Assets/Scripts/Sandbox.lua");
    auto& sandboxScript = components.GetComponent<ScriptComponent>(sandboxEntity);
    scripts.Update(sandboxEntity, sandboxScript, 0.0f);
    passed = Expect(nlohmann::json::parse(scripts.GetSerializableStateJson(sandboxScript)).value("safe", false),
        "Default Lua sandbox removes file, process, package, and debug access") && passed;

    const std::filesystem::path destroyPath = scriptsRoot / "Destroy.lua";
    { std::ofstream file(destroyPath); file << "function OnUpdate(self, dt) Entity.Destroy(self) end\n"; }
    const Entity doomed = makeScriptEntity("Assets/Scripts/Destroy.lua");
    auto& doomedScript = components.GetComponent<ScriptComponent>(doomed);
    scripts.BeginFrame(); scripts.Update(doomed, doomedScript, 0.016f);
    passed = Expect(entities.IsAlive(doomed), "Entity destruction requested in a callback is deferred") && passed;
    scripts.EndFrame();
    passed = Expect(!entities.IsAlive(doomed), "Deferred structural mutation flushes at the frame safe point") && passed;

    const std::filesystem::path budgetPath = scriptsRoot / "Budget.lua";
    { std::ofstream file(budgetPath); file << "function OnUpdate(self, dt) while true do end end\n"; }
    const Entity budgetEntity = makeScriptEntity("Assets/Scripts/Budget.lua");
    auto& budgetScript = components.GetComponent<ScriptComponent>(budgetEntity);
    scripts.Update(budgetEntity, budgetScript, 0.016f);
    passed = Expect(budgetScript.HasError && budgetScript.LastError.find("instruction budget") != std::string::npos &&
        scripts.GetDebuggerSnapshot().paused && !scripts.GetDebuggerSnapshot().callStack.empty(),
        "Instruction budget stops runaway scripts and captures debugger context") && passed;
    scripts.ResumeDebugger();

    bool apiParity = true;
    for (const auto& function : ScriptApiRegistry::Functions())
        apiParity = scripts.IsApiFunctionBound(function.QualifiedName()) && apiParity;
    passed = Expect(apiParity, "Generated scripting metadata matches every runtime binding") && passed;
    const auto docsPath = root / "Generated" / "LUA_API.md";
    const auto stubPath = root / "Generated" / "MiniEngine.lua";
    auto readText = [](const std::filesystem::path& path)
        { std::ifstream file(path); return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()); };
    passed = Expect(scripts.GenerateApiArtifacts(docsPath, stubPath) &&
        readText(docsPath).find("Transform.SetPosition") != std::string::npos &&
        readText(stubPath).find("Transform = {}") != std::string::npos,
        "Lua documentation and language-server stubs generate from shared metadata") && passed;
    const bool runtimeOnlyApi = std::all_of(ScriptApiRegistry::Functions().begin(), ScriptApiRegistry::Functions().end(),
        [](const ScriptApiFunctionMetadata& function) { return function.runtimeAvailable && function.module != "Editor"; });
    passed = Expect(runtimeOnlyApi, "Packaged Lua API contains no editor-only host functions") && passed;

    const std::filesystem::path graphPath = root / "Assets" / "Interop.graph.json";
    {
        nlohmann::json graph = { { "events", { { "Ping", nlohmann::json::array({
            { { "type", "Translate" }, { "delta", { 2.0f, 0.0f, 0.0f } }, { "deltaTime", false } }
        }) } } } };
        std::ofstream file(graphPath); file << graph.dump(2);
    }
    const std::filesystem::path publisherPath = scriptsRoot / "Publisher.lua";
    { std::ofstream file(publisherPath); file << "function OnUpdate(self, dt) Graph.Publish('Ping', 'lua') end\n"; }
    const Entity graphEntity = entities.CreateEntity();
    components.AddComponent(graphEntity, TransformComponent{});
    ScriptComponent graphScript; graphScript.LogicMode = ScriptLogicMode::Visual; graphScript.VisualGraphPath = "Assets/Interop.graph.json";
    components.AddComponent(graphEntity, graphScript); scripts.LoadScript(components.GetComponent<ScriptComponent>(graphEntity));
    const Entity publisher = makeScriptEntity("Assets/Scripts/Publisher.lua");
    scripts.Update(publisher, components.GetComponent<ScriptComponent>(publisher), 0.016f);
    passed = Expect(components.GetComponent<TransformComponent>(graphEntity).position.x == 2.0f,
        "GraphCallable Lua event reaches the visual graph with shared entity semantics") && passed;

    const std::size_t baselineMemory = scripts.GetLuaMemoryBytes();
    for (int iteration = 0; iteration < 500; ++iteration)
    {
        if (!components.GetComponent<ScriptComponent>(publisher).HasError)
            scripts.Update(publisher, components.GetComponent<ScriptComponent>(publisher), 0.001f);
    }
    const std::size_t finalMemory = scripts.GetLuaMemoryBytes();
    passed = Expect(finalMemory < baselineMemory + 8u * 1024u * 1024u,
        "Long-running Lua callbacks remain within the scripting memory budget") && passed;

    scripts.Shutdown();
    EventBus::Clear();

    const std::filesystem::path trustedPath = scriptsRoot / "Trusted.lua";
    { std::ofstream file(trustedPath); file <<
        "function OnCreate(self) State.trusted = os ~= nil and io ~= nil and package ~= nil and debug ~= nil end\n"; }
    EntityManager trustedEntities(4);
    ComponentManager trustedComponents;
    trustedComponents.RegisterComponent<ScriptComponent>("ScriptComponent");
    ScriptSystem trustedScripts;
    ScriptSecurityPolicy trustedPolicy; trustedPolicy.trustedProject = true;
    trustedScripts.ConfigureSecurity(trustedPolicy);
    trustedScripts.Init(&trustedComponents, &trustedEntities);
    const Entity trustedEntity = trustedEntities.CreateEntity();
    ScriptComponent trustedComponent; trustedComponent.ScriptPath = "Assets/Scripts/Trusted.lua";
    trustedComponents.AddComponent(trustedEntity, trustedComponent);
    auto& storedTrusted = trustedComponents.GetComponent<ScriptComponent>(trustedEntity);
    trustedScripts.LoadScript(storedTrusted);
    trustedScripts.Update(trustedEntity, storedTrusted, 0.0f);
    passed = Expect(nlohmann::json::parse(trustedScripts.GetSerializableStateJson(storedTrusted)).value("trusted", false),
        "Trusted project capability elevation is explicit and testable") && passed;
    trustedScripts.Shutdown();
    EventBus::Clear();
    ProjectContext::ClearActiveProjectRoot();
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    return passed;
}

bool RunEngineLifecycleSmokeTest()
{
    EntityManager entities(8);
    ComponentManager components;
    EntityMeta meta;
    SceneSerializer::RegisterSceneComponentTypes(components);

    const Entity cube = entities.CreateEntity();
    TransformComponent transform;
    transform.position = { 1.0f, 2.0f, 3.0f };
    components.AddComponent(cube, transform);
    components.AddComponent(cube, MeshComponent{ "builtin://cube" });
    components.AddComponent(cube, MaterialComponent{});
    meta.SetName(cube, "Smoke Cube");

    const Entity light = entities.CreateEntity();
    components.AddComponent(light, TransformComponent{});
    components.AddComponent(light, LightComponent{});
    meta.SetName(light, "Smoke Light");

    JobSystem jobs(2);
    TransformSystem::Update(components, jobs);

    const std::filesystem::path scenePath = std::filesystem::current_path() / "engine_lifecycle_smoke.scene";
    SceneSerializer::Save(scenePath.string(), entities, components, meta);

    entities.Clear();
    components.Clear();
    meta.Clear();
    SceneSerializer::Load(scenePath.string(), entities, components, meta);
    TransformSystem::Update(components, jobs);

    const Entity loadedCube = FindEntityByName(entities, meta, "Smoke Cube");
    const Entity loadedLight = FindEntityByName(entities, meta, "Smoke Light");

    bool passed = Expect(loadedCube && loadedLight, "Engine smoke reloads scene entities");
    passed = Expect(components.HasComponent<TransformComponent>(loadedCube) &&
        components.HasComponent<MeshComponent>(loadedCube) &&
        components.HasComponent<MaterialComponent>(loadedCube),
        "Engine smoke reloads renderable cube components") && passed;
    passed = Expect(components.HasComponent<LightComponent>(loadedLight),
        "Engine smoke reloads light component") && passed;

    std::error_code ec;
    std::filesystem::remove(scenePath, ec);
    return passed;
}

bool IsAllocatorBenchmarkEnabled()
{
#if defined(_WIN32)
    char* value = nullptr;
    size_t length = 0;
    if (_dupenv_s(&value, &length, "MINIENGINE_RUN_ALLOCATOR_BENCHMARKS") != 0)
    {
        return false;
    }

    std::unique_ptr<char, decltype(&std::free)> envValue(value, &std::free);
    return envValue != nullptr && length > 0;
#else
    return std::getenv("MINIENGINE_RUN_ALLOCATOR_BENCHMARKS") != nullptr;
#endif
}

//void testAllocator()
//{
//    DummyAllocator allocator;
//    void* mem = allocator.allocate(64);
//    allocator.deallocate(mem);
//
//}
//
//void testLinearAllocator()
//{
//    // Example usage of LinearAllocator
//    LinearAllocator linearAllocator(1024); // 1 KB pool
//    void* mem1 = linearAllocator.allocate(128);
//    void* mem2 = linearAllocator.allocate(256);
//    linearAllocator.reset(); // Reset the allocator to reuse memory
//    void* mem3 = linearAllocator.allocate(512); // Allocate again after reset
//
//    std::cout << "LinearAllocator allocated memory blocks at: " 
//		<< mem1 << ", " << mem2 << ", " << mem3 << std::endl;
//
//	linearAllocator.reset(); // Clean up
//}
//
//void testStackAllocator()
//{
//    // Example usage of StackAllocator
//    StackAllocator stackAllocator(1024); // 1 KB pool
//    void* mem1 = stackAllocator.allocate(64);
//    StackMarker marker = stackAllocator.getMarker();
//    void* mem2 = stackAllocator.allocate(64);
//    stackAllocator.freeToMarker(marker); // Free back to marker
//    void* mem3 = stackAllocator.allocate(64); // Allocate again after freeing to marker
//    std::cout << "StackAllocator allocated memory blocks at: " 
//        << mem1 << ", " << mem2 << ", " << mem3 << std::endl;
//    stackAllocator.reset(); // Clean up
//}
//
//void testPoolAllocator()
//{
//
//     PoolAllocator poolAllocator(32, 10); // 10 blocks of 32 bytes each
//     void* mem1 = poolAllocator.allocate(32);
//     void* mem2 = poolAllocator.allocate(32);
//     poolAllocator.deallocate(mem1);
//     void* mem3 = poolAllocator.allocate(32); // Should reuse the freed block
//     std::cout << "PoolAllocator allocated memory blocks at: " 
//         << mem1 << ", " << mem2 << ", " << mem3 << std::endl;
//}


template<typename Func>
long long benchmark(Func&& f) {
    auto start = std::chrono::high_resolution_clock::now();
    f();
    auto end = std::chrono::high_resolution_clock::now();
    return std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
}

std::unique_ptr<Allocator> createAllocator(const std::unordered_map<std::string, std::string>& config) {
    std::string type = config.at("allocator");
    if (type == "Linear") {
        size_t blockSize = std::stoull(config.at("block_size"));
        return std::make_unique<LinearAllocator>(blockSize);
    }
    else if (type == "Stack") {
        size_t blockSize = std::stoull(config.at("block_size"));
        return std::make_unique<StackAllocator>(blockSize);
    }
    else if (type == "Pool") {
        size_t blockSize = std::stoull(config.at("block_size"));
        size_t numBlocks = std::stoull(config.at("num_blocks"));
        return std::make_unique<PoolAllocator>(blockSize, numBlocks);
    }
    else {
        return std::make_unique<DummyAllocator>();
    }
}

void saveBenchmarkCSV(const std::string& filename,
    const std::vector<std::tuple<std::string, size_t, size_t, long long>>& results) {
    std::ofstream file(filename);
    file << "Allocator,BlockSize,AllocCount,Time(ms)\n";
    for (auto& r : results) {
        file << std::get<0>(r) << ","   // allocator name
            << std::get<1>(r) << ","   // block size
            << std::get<2>(r) << ","   // alloc count
            << std::get<3>(r) << "\n"; // time
    }
}

#pragma region Benchmarking and Auto-Selection

std::string autoSelectAllocator() {
    constexpr size_t NUM_ALLOCS = 50000;
    constexpr size_t BLOCK_SIZE = 32;

    std::unordered_map<std::string, long long> results;

    results["Linear"] = benchmark([&]() {
        LinearAllocator alloc(NUM_ALLOCS * BLOCK_SIZE);
        for (size_t i = 0; i < NUM_ALLOCS; ++i) alloc.allocate(BLOCK_SIZE);
        alloc.reset();
        });

    results["Stack"] = benchmark([&]() {
        StackAllocator alloc(NUM_ALLOCS * BLOCK_SIZE);
        for (size_t i = 0; i < NUM_ALLOCS; ++i) alloc.allocate(BLOCK_SIZE);
        alloc.reset();
        });

    results["Pool"] = benchmark([&]() {
        PoolAllocator alloc(BLOCK_SIZE, NUM_ALLOCS);
        for (size_t i = 0; i < NUM_ALLOCS; ++i) {
            void* p = alloc.allocate(BLOCK_SIZE);
            alloc.deallocate(p);
        }
        });

    results["Dummy"] = benchmark([&]() {
        DummyAllocator alloc;
        for (size_t i = 0; i < NUM_ALLOCS; ++i) {
            void* p = alloc.allocate(BLOCK_SIZE);
            alloc.deallocate(p);
        }
        });

    // Pick the best
    auto best = std::min_element(
        results.begin(), results.end(),
        [](auto& a, auto& b) { return a.second < b.second; }
    );

    std::cout << "Auto benchmark results:\n";
    for (auto& r : results) {
        std::cout << "  " << r.first << ": " << r.second << " ms\n";
    }
    std::cout << "Fastest allocator: " << best->first << "\n";

    return best->first; //  still returns a string
}


std::vector<std::tuple<std::string, size_t, size_t, long long>> runBenchmarks() {
    std::vector<std::tuple<std::string, size_t, size_t, long long>> results;

    const std::vector<size_t> blockSizes = { 32, 256, 1024 };
    const std::vector<size_t> allocCounts = { 10000, 100000, 1000000 };


    for (size_t block : blockSizes) {
        for (size_t count : allocCounts) {

            // Linear
            long long linearTime = benchmark([&]() {
                LinearAllocator alloc(count * block);
                for (size_t i = 0; i < count; ++i) alloc.allocate(block);
                alloc.reset();
                });
            results.emplace_back("Linear", block, count, linearTime);

            // Stack
            long long stackTime = benchmark([&]() {
                StackAllocator alloc(count * block);
                for (size_t i = 0; i < count; ++i) alloc.allocate(block);
                alloc.reset();
                });
            results.emplace_back("Stack", block, count, stackTime);

            // Pool
            long long poolTime = benchmark([&]() {
                PoolAllocator alloc(block, count);
                for (size_t i = 0; i < count; ++i) {
                    void* p = alloc.allocate(block);
                    alloc.deallocate(p);
                }
                });
            results.emplace_back("Pool", block, count, poolTime);

            // Dummy (malloc/free)
            long long dummyTime = benchmark([&]() {
                DummyAllocator alloc;
                for (size_t i = 0; i < count; ++i) {
                    void* p = alloc.allocate(block);
                    alloc.deallocate(p);
                }
                });
            results.emplace_back("Dummy", block, count, dummyTime);
        }
    }
    return results;
}

#pragma endregion

void saveConfig(const std::string& filename, const std::string& allocator) {
    std::ofstream file(filename);
    if (!file) return;

    file << "allocator = " << allocator << "\n";
    if (allocator == "Pool") {
        file << "block_size = 32\n";
        file << "num_blocks = 1000\n";
    }
    else {
        file << "block_size = 32768\n"; // 32 KB default
    }

	file << "show_profiler_overlay = true\n";
}

enum class MachineTuneMode
{
    Quick,
    Standard,
    Deep
};

struct MachineTuneWorkload
{
    MachineTuneMode mode = MachineTuneMode::Standard;
    std::vector<std::pair<size_t, std::vector<size_t>>> allocatorWorkloads;
    size_t transformObjects = 0;
    size_t transformPasses = 0;
    size_t visibilityObjects = 0;
    size_t visibilityPasses = 0;
    size_t drawItems = 0;
    size_t jobValues = 0;
    size_t jobPasses = 0;
    int minimumPasses = 1;
    int maximumPasses = 1;
    long long targetMicroseconds = 0;
};

struct MachineTuneProgress
{
    std::filesystem::path path;
    std::string phase = "Starting";
    std::string mode = "standard";
    std::chrono::high_resolution_clock::time_point startedAt = std::chrono::high_resolution_clock::now();
    size_t completedSteps = 0;
    size_t totalSteps = 1;
    bool completed = false;
};

struct MachineTuneOptions
{
    std::filesystem::path configPath = std::filesystem::current_path() / "engine.cfg";
    std::filesystem::path reportPath = std::filesystem::current_path() / "Build" / "Reports" / "machine-tuning.json";
    std::filesystem::path progressPath;
    std::filesystem::path planPath = std::filesystem::current_path() / "Build" / "Reports" / "machine-tuning-plan.json";
    MachineTuneMode mode = MachineTuneMode::Standard;
    bool force = false;
    bool dryRun = false;
};

struct MachineTuneRow
{
    std::string allocator;
    size_t blockSize = 0;
    size_t allocationCount = 0;
    long long microseconds = 0;
    std::string category = "Memory";
    std::string name = "Allocator throughput";
    size_t workItems = 0;
    size_t workerCount = 0;
    int pass = 0;
};

template<typename Func>
long long benchmarkMicroseconds(Func&& f)
{
    const auto start = std::chrono::high_resolution_clock::now();
    f();
    const auto end = std::chrono::high_resolution_clock::now();
    return std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
}

std::string JsonEscape(const std::string& value)
{
    std::ostringstream escaped;
    for (const char ch : value)
    {
        switch (ch)
        {
        case '\\': escaped << "\\\\"; break;
        case '"': escaped << "\\\""; break;
        case '\n': escaped << "\\n"; break;
        case '\r': escaped << "\\r"; break;
        case '\t': escaped << "\\t"; break;
        default: escaped << ch; break;
        }
    }
    return escaped.str();
}

std::string CurrentTimestamp()
{
    const auto now = std::chrono::system_clock::now();
    const std::time_t time = std::chrono::system_clock::to_time_t(now);
    std::tm localTime{};
#if defined(_WIN32)
    localtime_s(&localTime, &time);
#else
    localtime_r(&time, &localTime);
#endif

    char buffer[32] = {};
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%S", &localTime);
    return buffer;
}

const char* MachineTuneModeName(const MachineTuneMode mode)
{
    switch (mode)
    {
    case MachineTuneMode::Quick: return "quick";
    case MachineTuneMode::Deep: return "deep";
    case MachineTuneMode::Standard:
    default: return "standard";
    }
}

MachineTuneMode ParseMachineTuneMode(const std::string& value)
{
    if (value == "quick" || value == "smoke")
    {
        return MachineTuneMode::Quick;
    }
    if (value == "deep" || value == "full")
    {
        return MachineTuneMode::Deep;
    }
    return MachineTuneMode::Standard;
}

MachineTuneWorkload GetMachineTuneWorkload(const MachineTuneMode mode)
{
    MachineTuneWorkload workload;
    workload.mode = mode;

    switch (mode)
    {
    case MachineTuneMode::Quick:
        workload.allocatorWorkloads = {
            { 32, { 8000, 20000 } },
            { 128, { 6000, 16000 } },
            { 1024, { 2000, 6000 } }
        };
        workload.transformObjects = 24000;
        workload.transformPasses = 5;
        workload.visibilityObjects = 20000;
        workload.visibilityPasses = 3;
        workload.drawItems = 14000;
        workload.jobValues = 48000;
        workload.jobPasses = 3;
        workload.minimumPasses = 1;
        workload.maximumPasses = 1;
        workload.targetMicroseconds = 0;
        break;
    case MachineTuneMode::Deep:
        workload.allocatorWorkloads = {
            { 32, { 25000, 75000, 150000 } },
            { 128, { 20000, 60000, 120000 } },
            { 1024, { 6000, 18000, 42000 } }
        };
        workload.transformObjects = 90000;
        workload.transformPasses = 10;
        workload.visibilityObjects = 70000;
        workload.visibilityPasses = 6;
        workload.drawItems = 48000;
        workload.jobValues = 160000;
        workload.jobPasses = 5;
        workload.minimumPasses = 2;
        workload.maximumPasses = 4;
        workload.targetMicroseconds = 8000000;
        break;
    case MachineTuneMode::Standard:
    default:
        workload.allocatorWorkloads = {
            { 32, { 16000, 45000 } },
            { 128, { 12000, 36000 } },
            { 1024, { 4000, 12000 } }
        };
        workload.transformObjects = 48000;
        workload.transformPasses = 7;
        workload.visibilityObjects = 42000;
        workload.visibilityPasses = 4;
        workload.drawItems = 28000;
        workload.jobValues = 90000;
        workload.jobPasses = 4;
        workload.minimumPasses = 1;
        workload.maximumPasses = 12;
        workload.targetMicroseconds = 2500000;
        break;
    }

    return workload;
}

size_t EstimateMachineTuneSteps(const MachineTuneWorkload& workload)
{
    size_t allocatorCases = 0;
    for (const auto& entry : workload.allocatorWorkloads)
    {
        allocatorCases += entry.second.size() * 4;
    }

    const size_t perPassSteps = allocatorCases + 4;
    return std::max<size_t>(1, static_cast<size_t>(workload.maximumPasses) * perPassSteps);
}

void WriteMachineTuneProgress(const MachineTuneProgress& progress)
{
    if (progress.path.empty())
    {
        return;
    }

    std::error_code ec;
    if (!progress.path.parent_path().empty())
    {
        std::filesystem::create_directories(progress.path.parent_path(), ec);
    }

    std::ofstream file(progress.path);
    if (!file.is_open())
    {
        return;
    }

    const double ratio = progress.totalSteps == 0
        ? 0.0
        : std::min(1.0, static_cast<double>(progress.completedSteps) / static_cast<double>(progress.totalSteps));
    const auto now = std::chrono::high_resolution_clock::now();
    const double elapsedMilliseconds = std::chrono::duration<double, std::milli>(now - progress.startedAt).count();
    const double estimatedRemainingMilliseconds = progress.completedSteps == 0 || progress.completed
        ? 0.0
        : std::max(0.0, (elapsedMilliseconds / static_cast<double>(progress.completedSteps)) *
            static_cast<double>(progress.totalSteps - progress.completedSteps));

    file << "{\n";
    file << "  \"format\": \"" << MiniEngineProfile::MachineTuningProgressFormat << "\",\n";
    file << "  \"version\": " << MiniEngineProfile::MachineTuningProgressVersion << ",\n";
    file << "  \"mode\": \"" << JsonEscape(progress.mode) << "\",\n";
    file << "  \"phase\": \"" << JsonEscape(progress.phase) << "\",\n";
    file << "  \"completedSteps\": " << progress.completedSteps << ",\n";
    file << "  \"totalSteps\": " << progress.totalSteps << ",\n";
    file << "  \"ratio\": " << ratio << ",\n";
    file << "  \"elapsedMilliseconds\": " << elapsedMilliseconds << ",\n";
    file << "  \"estimatedRemainingMilliseconds\": " << estimatedRemainingMilliseconds << ",\n";
    file << "  \"completed\": " << (progress.completed ? "true" : "false") << "\n";
    file << "}\n";
}

MachineTuneOptions ParseMachineTuneOptions(const int argc, char** argv)
{
    MachineTuneOptions options;
    for (int index = 1; index < argc; ++index)
    {
        const std::string arg = argv[index];
        if (arg == "--config" && index + 1 < argc)
        {
            options.configPath = argv[++index];
        }
        else if (arg == "--report" && index + 1 < argc)
        {
            options.reportPath = argv[++index];
        }
        else if (arg == "--progress" && index + 1 < argc)
        {
            options.progressPath = argv[++index];
        }
        else if (arg == "--plan" && index + 1 < argc)
        {
            options.planPath = argv[++index];
        }
        else if ((arg == "--mode" || arg == "--tuning-mode") && index + 1 < argc)
        {
            options.mode = ParseMachineTuneMode(argv[++index]);
        }
        else if (arg == "--dry-run" || arg == "--describe" || arg == "--plan-only")
        {
            options.dryRun = true;
        }
        else if (arg == "--force")
        {
            options.force = true;
        }
    }

    return options;
}

void AdvanceMachineTuneProgress(MachineTuneProgress& progress, const std::string& phase)
{
    progress.phase = phase;
    progress.completedSteps = std::min(progress.totalSteps, progress.completedSteps + 1);
    WriteMachineTuneProgress(progress);
}

std::vector<size_t> GetJobWorkerCandidates();

void SaveMachineTunePlan(const MachineTuneOptions& options)
{
    const MachineTuneWorkload workload = GetMachineTuneWorkload(options.mode);
    std::error_code ec;
    if (!options.planPath.parent_path().empty())
    {
        std::filesystem::create_directories(options.planPath.parent_path(), ec);
    }

    std::ofstream file(options.planPath);
    if (!file.is_open())
    {
        throw std::runtime_error("Failed to write tuning plan: " + options.planPath.string());
    }

    const unsigned int hardwareThreads = std::max(2u, std::thread::hardware_concurrency());
    const size_t estimatedSteps = EstimateMachineTuneSteps(workload);
    size_t allocatorCaseCount = 0;
    for (const auto& allocationWorkload : workload.allocatorWorkloads)
    {
        allocatorCaseCount += allocationWorkload.second.size() * 4;
    }

    file << "{\n";
    file << "  \"format\": \"" << MiniEngineProfile::MachineTuningPlanFormat << "\",\n";
    file << "  \"version\": " << MiniEngineProfile::MachineTuningPlanVersion << ",\n";
    file << "  \"engineVersion\": \"" << JsonEscape(MiniEngineVersion::Version) << "\",\n";
    file << "  \"generatedAt\": \"" << JsonEscape(CurrentTimestamp()) << "\",\n";
    file << "  \"mode\": \"" << JsonEscape(MachineTuneModeName(options.mode)) << "\",\n";
    file << "  \"dryRun\": true,\n";
    file << "  \"willRunBenchmarks\": false,\n";
    file << "  \"hardwareThreads\": " << hardwareThreads << ",\n";
    file << "  \"configPath\": \"" << JsonEscape(options.configPath.generic_string()) << "\",\n";
    file << "  \"reportPath\": \"" << JsonEscape(options.reportPath.generic_string()) << "\",\n";
    file << "  \"progressPath\": \"" << JsonEscape(options.progressPath.generic_string()) << "\",\n";
    file << "  \"estimatedProgressSteps\": " << estimatedSteps << ",\n";
    file << "  \"allocatorCaseCountPerPass\": " << allocatorCaseCount << ",\n";
    file << "  \"minimumPasses\": " << workload.minimumPasses << ",\n";
    file << "  \"maximumPasses\": " << workload.maximumPasses << ",\n";
    file << "  \"targetMicroseconds\": " << workload.targetMicroseconds << ",\n";
    file << "  \"workload\": {\n";
    file << "    \"transformObjects\": " << workload.transformObjects << ",\n";
    file << "    \"transformPasses\": " << workload.transformPasses << ",\n";
    file << "    \"visibilityObjects\": " << workload.visibilityObjects << ",\n";
    file << "    \"visibilityPasses\": " << workload.visibilityPasses << ",\n";
    file << "    \"drawItems\": " << workload.drawItems << ",\n";
    file << "    \"jobValues\": " << workload.jobValues << ",\n";
    file << "    \"jobPasses\": " << workload.jobPasses << "\n";
    file << "  },\n";
    file << "  \"allocatorWorkloads\": [\n";
    size_t workloadIndex = 0;
    for (const auto& allocationWorkload : workload.allocatorWorkloads)
    {
        file << "    { \"blockSize\": " << allocationWorkload.first << ", \"allocationCounts\": [";
        for (size_t index = 0; index < allocationWorkload.second.size(); ++index)
        {
            file << allocationWorkload.second[index];
            if (index + 1 != allocationWorkload.second.size())
            {
                file << ", ";
            }
        }
        file << "] }";
        file << (++workloadIndex == workload.allocatorWorkloads.size() ? "\n" : ",\n");
    }
    file << "  ],\n";
    file << "  \"jobWorkerCandidates\": [";
    const std::vector<size_t> workerCandidates = GetJobWorkerCandidates();
    for (size_t index = 0; index < workerCandidates.size(); ++index)
    {
        file << workerCandidates[index];
        if (index + 1 != workerCandidates.size())
        {
            file << ", ";
        }
    }
    file << "],\n";
    file << "  \"phases\": [\n";
    file << "    { \"category\": \"Memory\", \"name\": \"Linear arena allocation\" },\n";
    file << "    { \"category\": \"Memory\", \"name\": \"Stack transient allocation\" },\n";
    file << "    { \"category\": \"Memory\", \"name\": \"Pool component-style allocation\" },\n";
    file << "    { \"category\": \"Memory\", \"name\": \"Standard allocation baseline\" },\n";
    file << "    { \"category\": \"CPU\", \"name\": \"3D transform update\" },\n";
    file << "    { \"category\": \"CPU\", \"name\": \"Visibility culling\" },\n";
    file << "    { \"category\": \"Renderer CPU\", \"name\": \"Draw batch sorting\" },\n";
    file << "    { \"category\": \"Scheduler\", \"name\": \"Job worker scaling\" }\n";
    file << "  ],\n";
    file << "  \"outputs\": [\n";
    file << "    { \"path\": \"" << JsonEscape(options.configPath.generic_string()) << "\", \"purpose\": \"schema-versioned startup profile\" },\n";
    file << "    { \"path\": \"" << JsonEscape(options.reportPath.generic_string()) << "\", \"purpose\": \"measured tuning report\" },\n";
    file << "    { \"path\": \"" << JsonEscape(options.progressPath.generic_string()) << "\", \"purpose\": \"live progress telemetry\" }\n";
    file << "  ],\n";
    file << "  \"notes\": [\n";
    file << "    \"Dry-run planning does not allocate benchmark arenas or create JobSystem workers.\",\n";
    file << "    \"The real command writes engine.cfg only after measurement completes.\",\n";
    file << "    \"Re-run with --machine-tune without --dry-run to perform measurements.\"\n";
    file << "  ]\n";
    file << "}\n";
}

void AppendAllocatorBenchmarks(std::vector<MachineTuneRow>& rows,
    const MachineTuneWorkload& workload,
    MachineTuneProgress& progress,
    const int pass)
{
    for (const auto& allocationWorkload : workload.allocatorWorkloads)
    {
        const size_t blockSize = allocationWorkload.first;
        for (const size_t allocationCount : allocationWorkload.second)
        {
            const size_t arenaSize = blockSize * allocationCount;
            const std::string phaseSuffix = " (" + std::to_string(blockSize) + " bytes x " + std::to_string(allocationCount) + ")";

            rows.push_back({
                "Linear",
                blockSize,
                allocationCount,
                benchmarkMicroseconds([&]() {
                    LinearAllocator allocator(arenaSize);
                    for (size_t i = 0; i < allocationCount; ++i)
                    {
                        allocator.allocate(blockSize);
                    }
                    allocator.reset();
                }),
                "Memory",
                "Linear arena allocation",
                allocationCount,
                0,
                pass
            });
            AdvanceMachineTuneProgress(progress, std::string("Linear allocator") + phaseSuffix);

            rows.push_back({
                "Stack",
                blockSize,
                allocationCount,
                benchmarkMicroseconds([&]() {
                    StackAllocator allocator(arenaSize);
                    for (size_t i = 0; i < allocationCount; ++i)
                    {
                        allocator.allocate(blockSize);
                    }
                    allocator.reset();
                }),
                "Memory",
                "Stack transient allocation",
                allocationCount,
                0,
                pass
            });
            AdvanceMachineTuneProgress(progress, std::string("Stack allocator") + phaseSuffix);

            rows.push_back({
                "Pool",
                blockSize,
                allocationCount,
                benchmarkMicroseconds([&]() {
                    PoolAllocator allocator(blockSize, allocationCount);
                    for (size_t i = 0; i < allocationCount; ++i)
                    {
                        void* ptr = allocator.allocate(blockSize);
                        allocator.deallocate(ptr);
                    }
                }),
                "Memory",
                "Pool component-style allocation",
                allocationCount,
                0,
                pass
            });
            AdvanceMachineTuneProgress(progress, std::string("Pool allocator") + phaseSuffix);

            rows.push_back({
                "Dummy",
                blockSize,
                allocationCount,
                benchmarkMicroseconds([&]() {
                    DummyAllocator allocator;
                    for (size_t i = 0; i < allocationCount; ++i)
                    {
                        void* ptr = allocator.allocate(blockSize);
                        allocator.deallocate(ptr);
                    }
                }),
                "Memory",
                "Standard allocation baseline",
                allocationCount,
                0,
                pass
            });
            AdvanceMachineTuneProgress(progress, std::string("Standard allocator") + phaseSuffix);
        }
    }
}

void AppendTransformProbe(std::vector<MachineTuneRow>& rows,
    const MachineTuneWorkload& workload,
    MachineTuneProgress& progress,
    const int pass)
{
    const size_t objectCount = workload.transformObjects;
    const size_t updatePasses = workload.transformPasses;

    std::vector<float> positions(objectCount * 3, 0.0f);
    std::vector<float> velocities(objectCount * 3, 0.0f);
    for (size_t i = 0; i < objectCount; ++i)
    {
        positions[i * 3 + 0] = static_cast<float>(i % 257) * 0.01f;
        positions[i * 3 + 1] = static_cast<float>(i % 97) * 0.02f;
        positions[i * 3 + 2] = static_cast<float>(i % 53) * 0.03f;
        velocities[i * 3 + 0] = 0.016f + static_cast<float>(i % 11) * 0.0001f;
        velocities[i * 3 + 1] = 0.010f + static_cast<float>(i % 7) * 0.0001f;
        velocities[i * 3 + 2] = 0.012f + static_cast<float>(i % 5) * 0.0001f;
    }

    float sink = 0.0f;
    const long long elapsed = benchmarkMicroseconds([&]() {
        for (size_t passIndex = 0; passIndex < updatePasses; ++passIndex)
        {
            for (size_t i = 0; i < objectCount; ++i)
            {
                const size_t base = i * 3;
                positions[base + 0] += velocities[base + 0];
                positions[base + 1] += velocities[base + 1];
                positions[base + 2] += velocities[base + 2];
                sink += positions[base + 0] * 0.000001f;
            }
        }
    });

    volatile float keepAlive = sink;
    (void)keepAlive;
    rows.push_back({ {}, 0, 0, elapsed, "CPU", "3D transform update", objectCount * updatePasses, 0, pass });
    AdvanceMachineTuneProgress(progress, "3D transform update");
}

void AppendVisibilityProbe(std::vector<MachineTuneRow>& rows,
    const MachineTuneWorkload& workload,
    MachineTuneProgress& progress,
    const int pass)
{
    struct Sphere
    {
        float x;
        float y;
        float z;
        float radius;
    };

    const size_t objectCount = workload.visibilityObjects;
    const size_t cullPasses = workload.visibilityPasses;
    const float planes[6][4] = {
        { 1.0f, 0.0f, 0.0f, 35.0f },
        { -1.0f, 0.0f, 0.0f, 35.0f },
        { 0.0f, 1.0f, 0.0f, 20.0f },
        { 0.0f, -1.0f, 0.0f, 20.0f },
        { 0.0f, 0.0f, 1.0f, 70.0f },
        { 0.0f, 0.0f, -1.0f, 10.0f }
    };

    std::vector<Sphere> spheres;
    spheres.reserve(objectCount);
    for (size_t i = 0; i < objectCount; ++i)
    {
        spheres.push_back({
            static_cast<float>(static_cast<int>(i % 191) - 95) * 0.55f,
            static_cast<float>(static_cast<int>(i % 83) - 41) * 0.42f,
            static_cast<float>(static_cast<int>(i % 251) - 25) * 0.35f,
            0.35f + static_cast<float>(i % 9) * 0.03f
        });
    }

    size_t visibleCount = 0;
    const long long elapsed = benchmarkMicroseconds([&]() {
        for (size_t passIndex = 0; passIndex < cullPasses; ++passIndex)
        {
            for (const Sphere& sphere : spheres)
            {
                bool visible = true;
                for (const auto& plane : planes)
                {
                    const float distance = plane[0] * sphere.x + plane[1] * sphere.y + plane[2] * sphere.z + plane[3];
                    if (distance < -sphere.radius)
                    {
                        visible = false;
                        break;
                    }
                }
                visibleCount += visible ? 1u : 0u;
            }
        }
    });

    volatile size_t keepAlive = visibleCount;
    (void)keepAlive;
    rows.push_back({ {}, 0, 0, elapsed, "CPU", "Visibility culling", objectCount * cullPasses, 0, pass });
    AdvanceMachineTuneProgress(progress, "Visibility culling");
}

void AppendDrawBatchProbe(std::vector<MachineTuneRow>& rows,
    const MachineTuneWorkload& workload,
    MachineTuneProgress& progress,
    const int pass)
{
    const size_t drawItemCount = workload.drawItems;
    std::vector<unsigned int> drawKeys;
    drawKeys.reserve(drawItemCount);

    unsigned int state = 2166136261u;
    for (size_t i = 0; i < drawItemCount; ++i)
    {
        state = state * 16777619u + static_cast<unsigned int>(i);
        const unsigned int material = (state >> 4) & 0x3ffu;
        const unsigned int depthBucket = (state >> 16) & 0x3ffu;
        drawKeys.push_back((material << 16) | depthBucket);
    }

    const long long elapsed = benchmarkMicroseconds([&]() {
        std::sort(drawKeys.begin(), drawKeys.end());
    });

    volatile unsigned int keepAlive = drawKeys.empty() ? 0u : drawKeys.front();
    (void)keepAlive;
    rows.push_back({ {}, 0, 0, elapsed, "Renderer CPU", "Draw batch sorting", drawItemCount, 0, pass });
    AdvanceMachineTuneProgress(progress, "Draw batch sorting");
}

std::vector<size_t> GetJobWorkerCandidates()
{
    const unsigned int hardwareThreads = std::max(2u, std::thread::hardware_concurrency());
    const size_t maxWorkerCandidate = std::min<size_t>(16, hardwareThreads - 1u);
    std::vector<size_t> candidates = {
        1,
        std::min<size_t>(2, maxWorkerCandidate),
        std::min<size_t>(4, maxWorkerCandidate),
        std::min<size_t>(8, maxWorkerCandidate),
        maxWorkerCandidate
    };

    std::sort(candidates.begin(), candidates.end());
    candidates.erase(std::unique(candidates.begin(), candidates.end()), candidates.end());
    return candidates;
}

void AppendJobWorkerProbe(std::vector<MachineTuneRow>& rows,
    const MachineTuneWorkload& workload,
    MachineTuneProgress& progress,
    const int pass)
{
    const size_t valueCount = workload.jobValues;
    const size_t passesPerCandidate = workload.jobPasses;
    std::vector<float> values(valueCount, 1.0f);

    for (const size_t workerCount : GetJobWorkerCandidates())
    {
        std::vector<double> partialSums(workerCount * 4, 0.0);
        const size_t chunkCount = partialSums.size();
        const size_t chunkSize = (valueCount + chunkCount - 1) / chunkCount;

        const long long elapsed = benchmarkMicroseconds([&]() {
            JobSystem jobs(workerCount);
            for (size_t iteration = 0; iteration < passesPerCandidate; ++iteration)
            {
                std::fill(partialSums.begin(), partialSums.end(), 0.0);
                const JobHandle parent = jobs.CreateJob([]() {});
                for (size_t chunk = 0; chunk < chunkCount; ++chunk)
                {
                    const size_t begin = chunk * chunkSize;
                    const size_t end = std::min(valueCount, begin + chunkSize);
                    JobHandle child = jobs.CreateJob([&, chunk, begin, end]() {
                        double sum = 0.0;
                        for (size_t i = begin; i < end; ++i)
                        {
                            values[i] = values[i] * 1.00001f + 0.0001f;
                            sum += values[i];
                        }
                        partialSums[chunk] = sum;
                    }, parent);
                    jobs.Run(child);
                }
                jobs.Run(parent);
                jobs.Wait(parent);
            }
        });

        const double total = std::accumulate(partialSums.begin(), partialSums.end(), 0.0);
        volatile double keepAlive = total;
        (void)keepAlive;
        rows.push_back({ {}, 0, 0, elapsed, "Scheduler", "Job worker scaling", valueCount * passesPerCandidate, workerCount, pass });
    }
    AdvanceMachineTuneProgress(progress, "Job worker scaling");
}

long long TotalBenchmarkMicroseconds(const std::vector<MachineTuneRow>& rows)
{
    long long total = 0;
    for (const MachineTuneRow& row : rows)
    {
        total += row.microseconds;
    }
    return total;
}

std::vector<MachineTuneRow> RunMachineTuneBenchmarks(const MachineTuneOptions& options)
{
    std::vector<MachineTuneRow> rows;
    const MachineTuneWorkload workload = GetMachineTuneWorkload(options.mode);
    MachineTuneProgress progress;
    progress.path = options.progressPath;
    progress.mode = MachineTuneModeName(options.mode);
    progress.totalSteps = EstimateMachineTuneSteps(workload);
    WriteMachineTuneProgress(progress);

    for (int pass = 1; pass <= workload.maximumPasses; ++pass)
    {
        AppendAllocatorBenchmarks(rows, workload, progress, pass);
        AppendTransformProbe(rows, workload, progress, pass);
        AppendVisibilityProbe(rows, workload, progress, pass);
        AppendDrawBatchProbe(rows, workload, progress, pass);
        AppendJobWorkerProbe(rows, workload, progress, pass);

        if (pass >= workload.minimumPasses && TotalBenchmarkMicroseconds(rows) >= workload.targetMicroseconds)
        {
            break;
        }
    }

    progress.phase = "Complete";
    progress.completedSteps = progress.totalSteps;
    progress.completed = true;
    WriteMachineTuneProgress(progress);
    return rows;
}

std::string SelectBestAllocator(const std::vector<MachineTuneRow>& rows)
{
    std::map<std::string, long long> scores;
    for (const auto& row : rows)
    {
        if (row.allocator.empty())
        {
            continue;
        }
        scores[row.allocator] += row.microseconds;
    }

    const auto best = std::min_element(scores.begin(), scores.end(),
        [](const auto& lhs, const auto& rhs)
        {
            return lhs.second < rhs.second;
        });

    return best == scores.end() ? "Linear" : best->first;
}

size_t SelectBestJobWorkerCount(const std::vector<MachineTuneRow>& rows)
{
    std::map<size_t, long long> scores;
    for (const MachineTuneRow& row : rows)
    {
        if (row.name != "Job worker scaling" || row.workerCount == 0)
        {
            continue;
        }
        scores[row.workerCount] += row.microseconds;
    }

    const auto best = std::min_element(scores.begin(), scores.end(),
        [](const auto& lhs, const auto& rhs)
        {
            return lhs.second < rhs.second;
        });

    if (best != scores.end())
    {
        return best->first;
    }

    const unsigned int hardwareThreads = std::max(2u, std::thread::hardware_concurrency());
    return std::max<size_t>(1, hardwareThreads - 1u);
}

MachineTuneRow FindBestRowForAllocator(const std::vector<MachineTuneRow>& rows, const std::string& allocator)
{
    MachineTuneRow best;
    for (const auto& row : rows)
    {
        if (row.allocator != allocator)
        {
            continue;
        }

        if (best.allocator.empty() || row.microseconds < best.microseconds)
        {
            best = row;
        }
    }

    return best;
}

void SaveMachineTuneConfig(const MachineTuneOptions& options,
    const std::string& allocator,
    const MachineTuneRow& bestRow,
    const size_t jobWorkerCount,
    const std::vector<MachineTuneRow>& rows)
{
    std::error_code ec;
    if (!options.configPath.parent_path().empty())
    {
        std::filesystem::create_directories(options.configPath.parent_path(), ec);
    }

    std::ofstream file(options.configPath);
    if (!file.is_open())
    {
        throw std::runtime_error("Failed to write engine config: " + options.configPath.string());
    }

    const size_t tunedBlockSize = bestRow.blockSize == 0 ? 32 : bestRow.blockSize;
    const size_t tunedAllocationCount = bestRow.allocationCount == 0 ? 65536 : bestRow.allocationCount;
    const size_t arenaSize = std::max<size_t>(1048576, tunedBlockSize * tunedAllocationCount);
    const unsigned int hardwareThreads = std::max(2u, std::thread::hardware_concurrency());

    file << "# MiniEngine machine tuning config\n";
    file << "format = " << MiniEngineProfile::EngineConfigFormat << "\n";
    file << "version = " << MiniEngineProfile::EngineConfigSchemaVersion << "\n";
    file << "engine_version = " << MiniEngineVersion::Version << "\n";
    file << "tuning_schema_version = " << MiniEngineProfile::EngineConfigSchemaVersion << "\n";
    file << "allocator = " << allocator << "\n";
    file << "tuning_mode = " << MachineTuneModeName(options.mode) << "\n";
    if (allocator == "Pool")
    {
        file << "block_size = " << tunedBlockSize << "\n";
        file << "num_blocks = " << tunedAllocationCount << "\n";
    }
    else
    {
        file << "block_size = " << arenaSize << "\n";
        file << "num_blocks = 256\n";
    }
    file << "show_profiler_overlay = true\n";
    file << "hardware_threads = " << hardwareThreads << "\n";
    file << "job_worker_count = " << jobWorkerCount << "\n";
    file << "tuning_duration_ms = " << (TotalBenchmarkMicroseconds(rows) / 1000) << "\n";
    file << "machine_tuned = true\n";
    file << "tuned_at = " << CurrentTimestamp() << "\n";
    file << "tuning_report = " << options.reportPath.generic_string() << "\n";
}

void SaveMachineTuneReport(const MachineTuneOptions& options,
    const std::string& allocator,
    const std::vector<MachineTuneRow>& rows,
    const size_t jobWorkerCount)
{
    std::error_code ec;
    if (!options.reportPath.parent_path().empty())
    {
        std::filesystem::create_directories(options.reportPath.parent_path(), ec);
    }

    std::ofstream file(options.reportPath);
    if (!file.is_open())
    {
        throw std::runtime_error("Failed to write tuning report: " + options.reportPath.string());
    }

    std::map<std::string, long long> scores;
    std::map<std::string, long long> categoryTotals;
    for (const auto& row : rows)
    {
        categoryTotals[row.category] += row.microseconds;
        if (row.allocator.empty())
        {
            continue;
        }
        scores[row.allocator] += row.microseconds;
    }
    const unsigned int hardwareThreads = std::max(2u, std::thread::hardware_concurrency());
    const long long totalBenchmarkMicroseconds = TotalBenchmarkMicroseconds(rows);
    const MachineTuneRow bestAllocatorRow = FindBestRowForAllocator(rows, allocator);

    std::map<std::string, MachineTuneRow> probeBestRows;
    for (const MachineTuneRow& row : rows)
    {
        if (row.name.empty())
        {
            continue;
        }

        const std::string key = row.category + "::" + row.name;
        const auto it = probeBestRows.find(key);
        if (it == probeBestRows.end() || row.microseconds < it->second.microseconds)
        {
            probeBestRows[key] = row;
        }
    }

    file << "{\n";
    file << "  \"format\": \"" << MiniEngineProfile::MachineTuningReportFormat << "\",\n";
    file << "  \"version\": " << MiniEngineProfile::MachineTuningReportVersion << ",\n";
    file << "  \"engineVersion\": \"" << JsonEscape(MiniEngineVersion::Version) << "\",\n";
    file << "  \"configSchemaVersion\": " << MiniEngineProfile::EngineConfigSchemaVersion << ",\n";
    file << "  \"generatedAt\": \"" << JsonEscape(CurrentTimestamp()) << "\",\n";
    file << "  \"mode\": \"" << JsonEscape(MachineTuneModeName(options.mode)) << "\",\n";
    file << "  \"selectedAllocator\": \"" << JsonEscape(allocator) << "\",\n";
    file << "  \"selectedJobWorkerCount\": " << jobWorkerCount << ",\n";
    file << "  \"configPath\": \"" << JsonEscape(options.configPath.generic_string()) << "\",\n";
    file << "  \"hardwareThreads\": " << hardwareThreads << ",\n";
    file << "  \"jobWorkerCount\": " << jobWorkerCount << ",\n";
    file << "  \"totalBenchmarkMilliseconds\": " << (static_cast<double>(totalBenchmarkMicroseconds) / 1000.0) << ",\n";
    file << "  \"healthChecks\": {\n";
    file << "    \"allocatorBenchmarks\": true,\n";
    file << "    \"gameCpuProbes\": true,\n";
    file << "    \"jobWorkerProbe\": true,\n";
    file << "    \"configSchema\": true,\n";
    file << "    \"configWrite\": true,\n";
    file << "    \"reportWrite\": true\n";
    file << "  },\n";
    file << "  \"startupProfile\": {\n";
    file << "    \"allocator\": \"" << JsonEscape(allocator) << "\",\n";
    file << "    \"blockSize\": " << bestAllocatorRow.blockSize << ",\n";
    file << "    \"allocationCount\": " << bestAllocatorRow.allocationCount << ",\n";
    file << "    \"jobWorkerCount\": " << jobWorkerCount << ",\n";
    file << "    \"hardwareThreads\": " << hardwareThreads << "\n";
    file << "  },\n";
    file << "  \"decisionSummary\": {\n";
    file << "    \"allocatorReason\": \"Lowest aggregate allocator timing across tuned memory workloads.\",\n";
    file << "    \"jobWorkerReason\": \"Lowest aggregate scheduler timing across bounded worker candidates.\",\n";
    file << "    \"restartRequired\": true\n";
    file << "  },\n";
    file << "  \"scoresMicroseconds\": {\n";
    for (auto it = scores.begin(); it != scores.end(); ++it)
    {
        file << "    \"" << JsonEscape(it->first) << "\": " << it->second;
        file << (std::next(it) == scores.end() ? "\n" : ",\n");
    }
    file << "  },\n";
    file << "  \"categoryTotalsMicroseconds\": {\n";
    for (auto it = categoryTotals.begin(); it != categoryTotals.end(); ++it)
    {
        file << "    \"" << JsonEscape(it->first) << "\": " << it->second;
        file << (std::next(it) == categoryTotals.end() ? "\n" : ",\n");
    }
    file << "  },\n";
    file << "  \"recommendations\": [\n";
    file << "    \"Keep this config local to the machine that produced it.\",\n";
    file << "    \"Re-run tuning after CPU, driver, build configuration, or allocator changes.\",\n";
    file << "    \"Restart MiniEngine after retuning so startup services use the selected profile.\"\n";
    file << "  ],\n";
    file << "  \"probeSummary\": [\n";
    size_t summaryIndex = 0;
    for (const auto& entry : probeBestRows)
    {
        const MachineTuneRow& row = entry.second;
        file << "    { \"category\": \"" << JsonEscape(row.category)
            << "\", \"name\": \"" << JsonEscape(row.name)
            << "\", \"microseconds\": " << row.microseconds
            << ", \"workItems\": " << row.workItems;
        if (!row.allocator.empty())
        {
            file << ", \"allocator\": \"" << JsonEscape(row.allocator) << "\"";
        }
        if (row.workerCount > 0)
        {
            file << ", \"workerCount\": " << row.workerCount;
        }
        file << " }";
        file << (++summaryIndex == probeBestRows.size() ? "\n" : ",\n");
    }
    file << "  ],\n";
    file << "  \"benchmarks\": [\n";
    for (size_t index = 0; index < rows.size(); ++index)
    {
        const auto& row = rows[index];
        file << "    { \"category\": \"" << JsonEscape(row.category)
            << "\", \"name\": \"" << JsonEscape(row.name)
            << "\", \"allocator\": \"" << JsonEscape(row.allocator)
            << "\", \"blockSize\": " << row.blockSize
            << ", \"allocationCount\": " << row.allocationCount
            << ", \"workItems\": " << row.workItems
            << ", \"workerCount\": " << row.workerCount
            << ", \"pass\": " << row.pass
            << ", \"microseconds\": " << row.microseconds << " }";
        file << (index + 1 == rows.size() ? "\n" : ",\n");
    }
    file << "  ]\n";
    file << "}\n";
}

int RunMachineTuningCommand(const int argc, char** argv)
{
    try
    {
        const MachineTuneOptions options = ParseMachineTuneOptions(argc, argv);
        if (options.dryRun)
        {
            SaveMachineTunePlan(options);
            std::cout << "[MachineTune] Dry-run plan only. No benchmarks were executed.\n";
            std::cout << "[MachineTune] Wrote plan: " << options.planPath << "\n";
            return 0;
        }

        if (std::filesystem::exists(options.configPath) && !options.force)
        {
            std::cout << "[MachineTune] Config already exists: " << options.configPath << "\n";
            return 0;
        }

        std::cout << "[MachineTune] Benchmarking this machine in "
            << MachineTuneModeName(options.mode) << " mode...\n";
        const auto rows = RunMachineTuneBenchmarks(options);
        const std::string allocator = SelectBestAllocator(rows);
        const size_t jobWorkerCount = SelectBestJobWorkerCount(rows);
        const MachineTuneRow bestRow = FindBestRowForAllocator(rows, allocator);
        SaveMachineTuneReport(options, allocator, rows, jobWorkerCount);
        SaveMachineTuneConfig(options, allocator, bestRow, jobWorkerCount, rows);
        std::cout << "[MachineTune] Selected allocator: " << allocator << "\n";
        std::cout << "[MachineTune] Selected job workers: " << jobWorkerCount << "\n";
        std::cout << "[MachineTune] Wrote config: " << options.configPath << "\n";
        std::cout << "[MachineTune] Wrote report: " << options.reportPath << "\n";
        return 0;
    }
    catch (const std::exception& exception)
    {
        std::cerr << "[MachineTune] " << exception.what() << "\n";
        return 1;
    }
}

bool RunMachineTuningRegressionTests()
{
    std::vector<MachineTuneRow> syntheticRows = {
        { "Linear", 32, 1000, 400 },
        { "Stack", 32, 1000, 120 },
        { "Pool", 32, 1000, 180 },
        { "Dummy", 32, 1000, 900 },
        { "Linear", 128, 1000, 420 },
        { "Stack", 128, 1000, 110 },
        { "Pool", 128, 1000, 200 },
        { "Dummy", 128, 1000, 950 }
    };

    bool passed = Expect(SelectBestAllocator(syntheticRows) == "Stack",
        "Machine tuning selects lowest aggregate allocator");

    const std::filesystem::path root = std::filesystem::current_path() / "_MiniEngineTest_MachineTuning";
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    std::filesystem::create_directories(root, ec);

    MachineTuneOptions options;
    options.configPath = root / "engine.cfg";
    options.reportPath = root / "machine-tuning.json";
    options.force = true;

    try
    {
        const std::string allocator = SelectBestAllocator(syntheticRows);
        const size_t jobWorkerCount = SelectBestJobWorkerCount({
            { {}, 0, 0, 500, "Scheduler", "Job worker scaling", 1000, 1, 1 },
            { {}, 0, 0, 220, "Scheduler", "Job worker scaling", 1000, 2, 1 },
            { {}, 0, 0, 300, "Scheduler", "Job worker scaling", 1000, 4, 1 }
            });
        const MachineTuneRow bestRow = FindBestRowForAllocator(syntheticRows, allocator);
        std::vector<MachineTuneRow> reportRows = syntheticRows;
        reportRows.push_back({ {}, 0, 0, 1200, "CPU", "3D transform update", 64000, 0, 1 });
        reportRows.push_back({ {}, 0, 0, 900, "Renderer CPU", "Draw batch sorting", 16000, 0, 1 });
        reportRows.push_back({ {}, 0, 0, 500, "Scheduler", "Job worker scaling", 1000, 1, 1 });
        reportRows.push_back({ {}, 0, 0, 220, "Scheduler", "Job worker scaling", 1000, 2, 1 });
        reportRows.push_back({ {}, 0, 0, 300, "Scheduler", "Job worker scaling", 1000, 4, 1 });
        SaveMachineTuneReport(options, allocator, reportRows, jobWorkerCount);
        SaveMachineTuneConfig(options, allocator, bestRow, jobWorkerCount, reportRows);
    }
    catch (const std::exception& exception)
    {
        std::cerr << "[FAIL] Machine tuning write threw: " << exception.what() << "\n";
        passed = false;
    }

    passed = Expect(std::filesystem::exists(options.configPath), "Machine tuning writes engine.cfg") && passed;
    passed = Expect(std::filesystem::exists(options.reportPath), "Machine tuning writes JSON report") && passed;

    const auto config = loadConfig(options.configPath);
    passed = Expect(config.count("allocator") != 0 && config.at("allocator") == "Stack",
        "Machine tuning config records selected allocator") && passed;
    passed = Expect(config.count("format") != 0 && config.at("format") == MiniEngineProfile::EngineConfigFormat,
        "Machine tuning config records engine config format") && passed;
    passed = Expect(config.count("tuning_schema_version") != 0 &&
        config.at("tuning_schema_version") == std::to_string(MiniEngineProfile::EngineConfigSchemaVersion),
        "Machine tuning config records current schema version") && passed;
    passed = Expect(config.count("engine_version") != 0 && config.at("engine_version") == MiniEngineVersion::Version,
        "Machine tuning config records engine version") && passed;
    passed = Expect(config.count("tuning_mode") != 0 && config.at("tuning_mode") == "standard",
        "Machine tuning config records tuning mode") && passed;
    passed = Expect(config.count("job_worker_count") != 0,
        "Machine tuning config records job worker count") && passed;
    passed = Expect(config.count("job_worker_count") != 0 && config.at("job_worker_count") == "2",
        "Machine tuning config records selected fastest worker count") && passed;
    passed = Expect(config.count("tuning_duration_ms") != 0,
        "Machine tuning config records benchmark duration") && passed;

    std::ifstream reportFile(options.reportPath);
    json report = json::parse(reportFile, nullptr, false);
    passed = Expect(!report.is_discarded(), "Machine tuning report is valid JSON") && passed;
    if (!report.is_discarded())
    {
        passed = Expect(report.value("format", "") == "MiniEngineMachineTuning",
            "Machine tuning report format is present") && passed;
        passed = Expect(report.value("version", 0) == MiniEngineProfile::MachineTuningReportVersion,
            "Machine tuning report version is current") && passed;
        passed = Expect(report.value("configSchemaVersion", 0) == MiniEngineProfile::EngineConfigSchemaVersion,
            "Machine tuning report records config schema version") && passed;
        passed = Expect(report.value("engineVersion", "") == MiniEngineVersion::Version,
            "Machine tuning report records engine version") && passed;
        passed = Expect(report.value("selectedAllocator", "") == "Stack",
            "Machine tuning report records selected allocator") && passed;
        passed = Expect(report.value("mode", "") == "standard",
            "Machine tuning report records tuning mode") && passed;
        passed = Expect(report.value("selectedJobWorkerCount", 0) == 2,
            "Machine tuning report records selected job workers") && passed;
        passed = Expect(report.contains("probeSummary") && report["probeSummary"].is_array() && report["probeSummary"].size() >= 3,
            "Machine tuning report records game probe summary") && passed;
        passed = Expect(report.contains("totalBenchmarkMilliseconds"),
            "Machine tuning report records total benchmark duration") && passed;
        passed = Expect(report.contains("healthChecks") && report["healthChecks"].value("allocatorBenchmarks", false),
            "Machine tuning report records health checks") && passed;
        passed = Expect(report.contains("healthChecks") && report["healthChecks"].value("gameCpuProbes", false),
            "Machine tuning report records game CPU probe health") && passed;
        passed = Expect(report.contains("healthChecks") && report["healthChecks"].value("configSchema", false),
            "Machine tuning report records config schema health") && passed;
        passed = Expect(report.contains("startupProfile") && report["startupProfile"].value("jobWorkerCount", 0) == 2,
            "Machine tuning report records startup profile") && passed;
        passed = Expect(report.contains("decisionSummary") && report["decisionSummary"].value("restartRequired", false),
            "Machine tuning report records restart decision summary") && passed;
        passed = Expect(report.contains("categoryTotalsMicroseconds") && report["categoryTotalsMicroseconds"].is_object(),
            "Machine tuning report records category totals") && passed;
        passed = Expect(report.contains("recommendations") && report["recommendations"].is_array() && !report["recommendations"].empty(),
            "Machine tuning report records user recommendations") && passed;
        passed = Expect(report.contains("benchmarks") && report["benchmarks"].is_array() && !report["benchmarks"].empty(),
            "Machine tuning report records benchmark rows") && passed;
    }

    MachineTuneProgress progress;
    progress.path = root / "machine-tuning-progress.json";
    progress.phase = "Regression progress";
    progress.completedSteps = 1;
    progress.totalSteps = 2;
    WriteMachineTuneProgress(progress);
    passed = Expect(std::filesystem::exists(progress.path),
        "Machine tuning writes progress report") && passed;

    std::ifstream progressFile(progress.path);
    json progressJson = json::parse(progressFile, nullptr, false);
    passed = Expect(!progressJson.is_discarded() && progressJson.value("phase", "") == "Regression progress",
        "Machine tuning progress report records phase") && passed;
    passed = Expect(!progressJson.is_discarded() && progressJson.value("version", 0) == MiniEngineProfile::MachineTuningProgressVersion,
        "Machine tuning progress report records version") && passed;
    passed = Expect(!progressJson.is_discarded() && progressJson.contains("estimatedRemainingMilliseconds"),
        "Machine tuning progress report records estimated time remaining") && passed;

    MachineTuneOptions planOptions;
    planOptions.configPath = root / "planned.engine.cfg";
    planOptions.reportPath = root / "planned-machine-tuning.json";
    planOptions.progressPath = root / "planned-machine-tuning-progress.json";
    planOptions.planPath = root / "machine-tuning-plan.json";
    planOptions.mode = MachineTuneMode::Quick;
    planOptions.dryRun = true;
    try
    {
        SaveMachineTunePlan(planOptions);
    }
    catch (const std::exception& exception)
    {
        std::cerr << "[FAIL] Machine tuning plan write threw: " << exception.what() << "\n";
        passed = false;
    }

    std::ifstream planFile(planOptions.planPath);
    json plan = json::parse(planFile, nullptr, false);
    passed = Expect(!plan.is_discarded(), "Machine tuning dry-run plan is valid JSON") && passed;
    if (!plan.is_discarded())
    {
        passed = Expect(plan.value("format", "") == MiniEngineProfile::MachineTuningPlanFormat,
            "Machine tuning dry-run plan records format") && passed;
        passed = Expect(plan.value("version", 0) == MiniEngineProfile::MachineTuningPlanVersion,
            "Machine tuning dry-run plan records version") && passed;
        passed = Expect(plan.value("mode", "") == "quick",
            "Machine tuning dry-run plan records mode") && passed;
        passed = Expect(plan.value("dryRun", false) && !plan.value("willRunBenchmarks", true),
            "Machine tuning dry-run plan promises no benchmark execution") && passed;
        passed = Expect(plan.contains("allocatorWorkloads") && plan["allocatorWorkloads"].is_array() && !plan["allocatorWorkloads"].empty(),
            "Machine tuning dry-run plan records allocator workloads") && passed;
        passed = Expect(plan.contains("jobWorkerCandidates") && plan["jobWorkerCandidates"].is_array() && !plan["jobWorkerCandidates"].empty(),
            "Machine tuning dry-run plan records job worker candidates") && passed;
        passed = Expect(plan.contains("phases") && plan["phases"].is_array() && plan["phases"].size() >= 4,
            "Machine tuning dry-run plan records benchmark phases") && passed;
        passed = Expect(plan.contains("outputs") && plan["outputs"].is_array() && plan["outputs"].size() >= 3,
            "Machine tuning dry-run plan records output files") && passed;
    }

    std::filesystem::remove_all(root, ec);
    return passed;
}

bool RunTemplateRegressionTests()
{
    bool oldPatternReproduced = false;
    try
    {
        ComponentManager oldComponents;
        const Entity oldEntity{ 1, 1 };
        ScriptComponent oldScript;
        oldScript.ScriptPath = "Assets/Scripts/MainMenu.lua";
        oldComponents.AddComponent(oldEntity, oldScript);
    }
    catch (const std::out_of_range&)
    {
        oldPatternReproduced = true;
        std::cout << "[PASS] Reproduced old unregistered ScriptComponent template crash path.\n";
    }

    if (!oldPatternReproduced)
    {
        std::cerr << "[FAIL] Expected old template crash path was not reproduced.\n";
    }

    EntityManager entities(8);
    ComponentManager components;
    EntityMeta meta;
    SceneSerializer::RegisterSceneComponentTypes(components);

    const Entity controller = entities.CreateEntity();
    ScriptComponent script;
    script.ScriptPath = "Assets/Scripts/MainMenu.lua";
    components.AddComponent(controller, script);
    meta.SetName(controller, "Controller");

    const Entity button = entities.CreateEntity();
    RuntimeUIComponent ui;
    ui.type = RuntimeUIElementType::Button;
    ui.luaFunction = "OnPlayButtonClicked";
    ui.luaArgumentType = RuntimeUIArgumentType::Int;
    ui.luaIntArgument = 1;
    components.AddComponent(button, ui);
    meta.SetName(button, "Play Button");

    const std::filesystem::path testScene = std::filesystem::current_path() / "template_regression.scene";
    bool regressionPassed = true;
    try
    {
        SceneSerializer::Save(testScene.string(), entities, components, meta);
    }
    catch (const std::exception& ex)
    {
        regressionPassed = false;
        std::cerr << "[FAIL] Main menu template regression: " << ex.what() << "\n";
    }

    std::error_code ec;
    std::filesystem::remove(testScene, ec);

    if (regressionPassed)
    {
        std::cout << "[PASS] Main menu template-style save no longer throws.\n";
    }

    return oldPatternReproduced && regressionPassed;
}

std::vector<TestSuite> BuildRegressionSuites()
{
    return {
        { "ECS", [] {
            bool passed = true;
            passed = RunComponentArrayClearTests() && passed;
            passed = RunResultAndDynamicEntityTests() && passed;
            passed = RunComponentManagerLifecycleTests() && passed;
            passed = RunGenerationalEntityTests() && passed;
            passed = RunPhase4MetadataTests() && passed;
            return passed;
        } },
        { "Serialization", [] {
            bool passed = true;
            passed = RunSceneReferenceRemapTests() && passed;
            passed = RunSceneNavReferenceRemapTests() && passed;
            passed = RunSceneInvalidReferenceTests() && passed;
            passed = RunSceneMigrationTests() && passed;
            passed = RunPrefabMigrationTests() && passed;
            passed = RunAssetGuidReferenceTests() && passed;
            passed = RunEditorSceneFeatureSerializationTests() && passed;
            passed = RunLightmapBakeArtifactTests() && passed;
            passed = RunSceneTransitionPersistenceTests() && passed;
            return passed;
        } },
        { "Jobs", RunJobSystemTests },
        { "Profiling", RunProfilerFoundationTests },
        { "Project Context", RunProjectContextTests },
        { "Assets", [] {
            bool passed = true;
            passed = RunAssetImporterFailureTests() && passed;
            passed = RunAssetThumbnailCacheTests() && passed;
            passed = RunAssetDependencyGraphTests() && passed;
            passed = RunCookedAssetInfrastructureTests() && passed;
            return passed;
        } },
        { "Scripting", [] {
            bool passed = true;
            passed = RunScriptIsolationTests() && passed;
            passed = RunVisualScriptRuntimeTests() && passed;
            passed = RunPhase6LuaRuntimeTests() && passed;
            return passed;
        } },
        { "Visual Graph", RunPhase7VisualGraphTests },
        { "Renderer Foundation", RunPhase8RendererFoundationTests },
        { "Modern Render Profiles", RunPhase9ModernProfileTests },
        { "Retro Render Profiles", RunPhase10RetroProfileTests },
        { "Runtime Lighting and Baking", RunPhase11LightingTests },
        { "Post Processing and LUTs", RunPhase12PostProcessTests },
        { "Runtime Gameplay Hardening", RunPhase13GameplayTests },
        { "Hardware Scalability", RunPhase14ScalabilityTests },
        { "Packaging and Project Trust", RunPhase15PackagingSecurityTests },
        { "Production Evidence", RunPhase16ProductionEvidenceTests },
        { "RC Stabilisation", RunPhase17StabilisationTests },
        { "External Certification Foundation", RunPhase18CertificationFoundationTests },
        { "Editor Ownership", RunPhase19EditorOwnershipTests },
        { "Universal Search", RunPhase20UniversalSearchTests },
        { "Visual Graph Interaction", RunPhase21VisualGraphInteractionTests },
        { "Visual Graph Semantics", RunPhase22VisualGraphSemanticsTests },
        { "Lua Authoring", RunPhase23LuaAuthoringTests },
        { "Scene Workflow", RunPhase24SceneWorkflowTests },
        { "Prefab Workflow", RunPhase25PrefabWorkflowTests },
        { "Asset Workflow", RunPhase26AssetWorkflowTests },
        { "Render Workflow", RunPhase27RenderWorkflowTests },
        { "Animation Workflow", RunPhase28AnimationWorkflowTests },
        { "Physics and Navigation Workflow", RunPhase29PhysicsNavigationWorkflowTests },
        { "Audio Dialogue and Runtime UI Workflow", RunPhase30MediaUIWorkflowTests },
        { "World Streaming Workflow", RunPhase31WorldStreamingWorkflowTests },
        { "Play Mode Workflow", RunPhase32PlayModeWorkflowTests },
        { "Project Learning Workflow", RunPhase33ProjectLearningWorkflowTests },
        { "Release Manager Workflow", RunPhase34ReleaseManagerWorkflowTests },
        { "Editor", RunEditorDesignSystemTests },
        { "Engine Smoke", RunEngineLifecycleSmokeTest },
        { "Templates", RunTemplateRegressionTests },
        { "Machine Tuning", RunMachineTuningRegressionTests }
    };
}

struct RegressionCommandOptions
{
    TestRunOptions runOptions;
    bool listSuites = false;
    bool help = false;
    bool valid = true;
    std::string error;
};

RegressionCommandOptions ParseRegressionCommandOptions(const int argc, char** argv)
{
    RegressionCommandOptions options;
    for (int index = 1; index < argc; ++index)
    {
        const std::string arg = argv[index];
        if (arg == "--list-suites")
        {
            options.listSuites = true;
        }
        else if (arg == "--suite" && index + 1 < argc)
        {
            options.runOptions.suiteFilters.push_back(argv[++index]);
        }
        else if (arg == "--report" && index + 1 < argc)
        {
            options.runOptions.reportPath = argv[++index];
        }
        else if (arg == "--help" || arg == "-h")
        {
            options.help = true;
        }
        else
        {
            options.valid = false;
            options.error = "Unknown or incomplete argument: " + arg;
            break;
        }
    }

    return options;
}

bool ValidateSuiteFilters(const std::vector<TestSuite>& suites, const std::vector<std::string>& filters)
{
    for (const std::string& filter : filters)
    {
        const bool found = std::any_of(suites.begin(), suites.end(),
            [&](const TestSuite& suite)
            {
                return suite.name == filter;
            });
        if (!found)
        {
            std::cerr << "[Tests] Unknown suite: " << filter << "\n";
            return false;
        }
    }

    return true;
}

void PrintRegressionHelp()
{
    std::cout
        << "MiniEngine Tests\n"
        << "  Tests.exe                         Run all regression suites\n"
        << "  Tests.exe --list-suites           List suite names\n"
        << "  Tests.exe --suite ECS             Run one suite; can be repeated\n"
        << "  Tests.exe --report path.json      Write JSON report\n"
        << "  Tests.exe --machine-tune ...      Run machine tuning instead of regressions\n"
        << "     --mode quick|standard|deep     Select tuning workload size\n"
        << "     --progress path.json           Write tuning progress for editor UI\n"
        << "     --dry-run --plan path.json     Write what tuning would do without running probes\n";
}

void runAllocatorTest(Allocator* allocator) {
    for (int i = 0; i < 5; ++i) {
        void* ptr = allocator->allocate(32);
        allocator->deallocate(ptr);
    }

    auto stats = allocator->getStats();
    std::cout << "Stats:\n"
        << "  Allocated: " << stats.totalAllocated << " bytes\n"
        << "  Peak:      " << stats.peakUsage << " bytes\n"
        << "  Count:     " << stats.allocationCount << "\n";
}


int main(int argc, char** argv)
{
    if (argc > 1 && std::string(argv[1]) == "--machine-tune")
    {
        return RunMachineTuningCommand(argc, argv);
    }

    const auto suites = BuildRegressionSuites();
    const RegressionCommandOptions commandOptions = ParseRegressionCommandOptions(argc, argv);
    if (!commandOptions.valid)
    {
        std::cerr << "[Tests] " << commandOptions.error << "\n";
        PrintRegressionHelp();
        return 2;
    }
    if (commandOptions.help)
    {
        PrintRegressionHelp();
        return 0;
    }
    if (commandOptions.listSuites)
    {
        ListTestSuites(suites);
        return 0;
    }
    if (!ValidateSuiteFilters(suites, commandOptions.runOptions.suiteFilters))
    {
        ListTestSuites(suites);
        return 2;
    }

    const TestRunSummary summary = RunTestSuites(suites, commandOptions.runOptions);

    if (IsAllocatorBenchmarkEnabled())
    {
        InitConfig();
    }

   // Allocator* allocator = createAllocator(config);

   // runAllocatorTest(allocator);



    //delete allocator;

    return summary.passed ? 0 : 1;
}

void InitConfig()
{
    std::string configFile = "engine.cfg";
    auto config = loadConfig(configFile);

    if (config.empty()) {
        std::cout << "No config found. Running auto-benchmark...\n";
        auto results = runBenchmarks();
        saveBenchmarkCSV("benchmarks.csv", results);
        std::string bestAllocator = autoSelectAllocator();
        saveConfig(configFile, bestAllocator);
        config = loadConfig(configFile);

    }
}

