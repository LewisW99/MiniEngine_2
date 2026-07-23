#include "pch.h"
#include "SceneTransitionManager.h"

#include <chrono>
#include <memory>
#include <optional>
#include "../Components/AudioListenerComponent.h"
#include "../Components/AudioSourceComponent.h"
#include "../Components/ColliderComponent.h"
#include "../Components/EnvironmentComponent.h"
#include "../Components/LightComponent.h"
#include "../Components/MaterialComponent.h"
#include "../Components/MeshComponent.h"
#include "../Components/ParticleEffectComponent.h"
#include "../Components/Physics/PhysicsComponent.h"
#include "../Components/PostProcessVolumeComponent.h"
#include "../Components/ScenePersistenceComponent.h"
#include "../Components/StaticSceneComponent.h"
#include "../Components/TagComponent.h"
#include "../ECS/ComponentManager.h"
#include "../ECS/EntityManager.h"
#include "../ECS/EntityMeta.h"
#include "../EventBus.h"
#include "../SceneSerializer.h"
#include "../TransformSystem.h"
#include "../Scripting/ScriptComponent.h"

struct SceneTransitionManager::PersistentSnapshot
{
    std::string key;
    std::string name;
    std::optional<TransformComponent> transform;
    std::optional<TagComponent> tag;
    std::optional<MeshComponent> mesh;
    std::optional<MaterialComponent> material;
    std::optional<LightComponent> light;
    std::optional<StaticSceneComponent> staticScene;
    std::optional<EnvironmentComponent> environment;
    std::optional<PostProcessVolumeComponent> postProcess;
    std::optional<ParticleEffectComponent> particle;
    std::optional<ScenePersistenceComponent> persistence;
    std::optional<ScriptComponent> script;
    std::optional<AudioSourceComponent> audioSource;
    std::optional<AudioListenerComponent> audioListener;
    std::optional<ColliderComponent> collider;
    std::optional<PhysicsComponent> physics;
};

SceneTransitionManager::~SceneTransitionManager() = default;

namespace
{
    template<typename T>
    void CaptureComponent(
        const ComponentManager& components,
        const Entity entity,
        std::optional<T>& output)
    {
        if (components.HasComponent<T>(entity))
        {
            output = components.GetComponent<T>(entity);
        }
    }

    template<typename T>
    void RestoreComponent(
        ComponentManager& components,
        const Entity entity,
        const std::optional<T>& value)
    {
        if (value.has_value())
        {
            components.AddComponent(entity, *value);
        }
    }

    std::string ResolvePersistenceKey(const Entity entity, const ScenePersistenceComponent& persistence)
    {
        if (!persistence.persistenceKey.empty())
        {
            return persistence.persistenceKey;
        }

        return "entity:" + std::to_string(entity.id) + ":" + std::to_string(entity.generation);
    }

    bool SceneAlreadyHasPersistenceKey(
        const EntityManager& entities,
        const ComponentManager& components,
        const std::string& key)
    {
        for (EntityID id = 0; id < entities.GetMaxEntities(); ++id)
        {
            const Entity entity = entities.GetEntity(id);
            if (!entities.IsAlive(entity) || !components.HasComponent<ScenePersistenceComponent>(entity))
            {
                continue;
            }

            const auto& persistence = components.GetComponent<ScenePersistenceComponent>(entity);
            if (ResolvePersistenceKey(entity, persistence) == key)
            {
                return true;
            }
        }

        return false;
    }
}

void SceneTransitionManager::CapturePersistentObjects(
    const EntityManager& entities,
    const ComponentManager& components,
    EntityMeta& meta)
{
    persistentObjects.clear();

    for (EntityID id = 0; id < entities.GetMaxEntities(); ++id)
    {
        const Entity entity = entities.GetEntity(id);
        if (!entities.IsAlive(entity) || !components.HasComponent<ScenePersistenceComponent>(entity))
        {
            continue;
        }

        const auto& persistence = components.GetComponent<ScenePersistenceComponent>(entity);
        if (!persistence.persistentAcrossScenes)
        {
            continue;
        }

        if (!persistence.onBeforeSceneUnload.empty())
        {
            EventBus::Publish({
                persistence.onBeforeSceneUnload,
                entity.id,
                entity.generation,
                "Scene is unloading",
                persistence.persistenceKey
                });
        }

        auto snapshot = std::make_shared<PersistentSnapshot>();
        snapshot->key = ResolvePersistenceKey(entity, persistence);
        snapshot->name = meta.GetName(entity);
        CaptureComponent(components, entity, snapshot->transform);
        CaptureComponent(components, entity, snapshot->tag);
        CaptureComponent(components, entity, snapshot->mesh);
        CaptureComponent(components, entity, snapshot->material);
        CaptureComponent(components, entity, snapshot->light);
        CaptureComponent(components, entity, snapshot->staticScene);
        CaptureComponent(components, entity, snapshot->environment);
        CaptureComponent(components, entity, snapshot->postProcess);
        CaptureComponent(components, entity, snapshot->particle);
        CaptureComponent(components, entity, snapshot->persistence);
        CaptureComponent(components, entity, snapshot->script);
        CaptureComponent(components, entity, snapshot->audioSource);
        CaptureComponent(components, entity, snapshot->audioListener);
        CaptureComponent(components, entity, snapshot->collider);
        CaptureComponent(components, entity, snapshot->physics);
        persistentObjects.push_back(std::move(snapshot));
    }
}

int SceneTransitionManager::RestorePersistentObjects(
    EntityManager& entities,
    ComponentManager& components,
    EntityMeta& meta) const
{
    int restored = 0;
    for (const auto& snapshotPtr : persistentObjects)
    {
        const PersistentSnapshot& snapshot = *snapshotPtr;
        if (SceneAlreadyHasPersistenceKey(entities, components, snapshot.key))
        {
            continue;
        }

        const Entity entity = entities.CreateEntity();
        meta.SetName(entity, snapshot.name.empty() ? snapshot.key : snapshot.name);
        RestoreComponent(components, entity, snapshot.transform);
        RestoreComponent(components, entity, snapshot.tag);
        RestoreComponent(components, entity, snapshot.mesh);
        RestoreComponent(components, entity, snapshot.material);
        RestoreComponent(components, entity, snapshot.light);
        RestoreComponent(components, entity, snapshot.staticScene);
        RestoreComponent(components, entity, snapshot.environment);
        RestoreComponent(components, entity, snapshot.postProcess);
        RestoreComponent(components, entity, snapshot.particle);
        RestoreComponent(components, entity, snapshot.persistence);
        RestoreComponent(components, entity, snapshot.script);
        RestoreComponent(components, entity, snapshot.audioSource);
        RestoreComponent(components, entity, snapshot.audioListener);
        RestoreComponent(components, entity, snapshot.collider);
        RestoreComponent(components, entity, snapshot.physics);

        if (snapshot.persistence.has_value() && !snapshot.persistence->onAfterSceneLoaded.empty())
        {
            EventBus::Publish({
                snapshot.persistence->onAfterSceneLoaded,
                entity.id,
                entity.generation,
                "Scene loaded",
                snapshot.key
                });
        }

        ++restored;
    }

    return restored;
}

SceneTransitionResult SceneTransitionManager::LoadScene(
    const std::filesystem::path& scenePath,
    EntityManager& entities,
    ComponentManager& components,
    EntityMeta& meta)
{
    SceneTransitionResult result;
    result.scenePath = scenePath;

    if (scenePath.empty() || !std::filesystem::exists(scenePath))
    {
        result.message = "Scene not found: " + scenePath.generic_string();
        return result;
    }

    CapturePersistentObjects(entities, components, meta);
    result.persistedObjects = static_cast<int>(persistentObjects.size());
    EventBus::Publish({ "SceneBeforeUnload", 0, 0, "Scene is unloading", scenePath.generic_string() });

    entities.Clear();
    components.Clear();
    meta.Clear();

    const auto startedAt = std::chrono::high_resolution_clock::now();
    SceneSerializer::Load(scenePath.string(), entities, components, meta);
    result.restoredObjects = RestorePersistentObjects(entities, components, meta);
    result.loadMilliseconds = std::chrono::duration<double, std::milli>(
        std::chrono::high_resolution_clock::now() - startedAt).count();

    EventBus::Publish({ "SceneLoaded", 0, 0, "Scene loaded", scenePath.string() });
    result.success = true;
    result.message = "Loaded scene with " + std::to_string(result.restoredObjects) + " persistent object(s) restored.";
    return result;
}

void SceneTransitionManager::ClearPersistentObjects()
{
    persistentObjects.clear();
}
