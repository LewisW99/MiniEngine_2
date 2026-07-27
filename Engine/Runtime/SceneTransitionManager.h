#pragma once

#include <atomic>
#include <filesystem>
#include <mutex>
#include <memory>
#include <string>
#include <vector>
#include "../ECS/Entity.h"
#include "../JobSystem.h"

struct PreparedSceneLoad
{
    std::filesystem::path scenePath;
    JobHandle job;
    std::shared_ptr<std::atomic<bool>> cancelled = std::make_shared<std::atomic<bool>>(false);
    std::shared_ptr<std::atomic<bool>> finished = std::make_shared<std::atomic<bool>>(false);
    std::shared_ptr<std::mutex> mutex = std::make_shared<std::mutex>();
    std::shared_ptr<std::string> error = std::make_shared<std::string>();
};

class ComponentManager;
class EntityManager;
class EntityMeta;

struct SceneTransitionResult
{
    bool success = false;
    std::string message;
    std::filesystem::path scenePath;
    int persistedObjects = 0;
    int restoredObjects = 0;
    double loadMilliseconds = 0.0;
};

class SceneTransitionManager
{
public:
    SceneTransitionManager() = default;
    ~SceneTransitionManager();

    SceneTransitionResult LoadScene(
        const std::filesystem::path& scenePath,
        EntityManager& entities,
        ComponentManager& components,
        EntityMeta& meta);

    PreparedSceneLoad PrepareAsync(JobSystem& jobs, const std::filesystem::path& scenePath);
    SceneTransitionResult CommitPrepared(const PreparedSceneLoad& prepared, EntityManager& entities,
        ComponentManager& components, EntityMeta& meta);
    static void Cancel(PreparedSceneLoad& prepared);
    void ClearPersistentObjects();

private:
    struct PersistentSnapshot;
    std::vector<std::shared_ptr<PersistentSnapshot>> persistentObjects;

    void CapturePersistentObjects(
        const EntityManager& entities,
        const ComponentManager& components,
        EntityMeta& meta);

    int RestorePersistentObjects(
        EntityManager& entities,
        ComponentManager& components,
        EntityMeta& meta) const;
};
