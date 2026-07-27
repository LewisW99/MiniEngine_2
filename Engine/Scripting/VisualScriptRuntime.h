#pragma once

#include "VisualGraphLanguage.h"
#include <filesystem>
#include <string>
#include <vector>
#include "../ECS/Entity.h"

class ComponentManager;
class EntityManager;

struct VisualScriptExecutionResult
{
    bool success = true;
    bool yielded = false;
    std::string message;
    std::string nodeGuid;
    int executedActions = 0;
};

struct VisualGraphDebugState
{
    bool paused = false;
    std::string graphPath;
    std::string activeNodeGuid;
    Entity entity{};
    std::unordered_map<std::string, nlohmann::json> watches;
};

class VisualScriptRuntime
{
public:
    static VisualScriptExecutionResult ExecuteEvent(const std::string& graphPath, const std::string& eventName,
        Entity entity, float dt, EntityManager* entities, ComponentManager* components);
    static VisualScriptExecutionResult Tick(const std::string& graphPath, Entity entity, float dt,
        EntityManager* entities, ComponentManager* components);
    static bool ValidateGraph(const std::string& graphPath, std::string& errorOut);
    static bool CompileToCooked(const std::string& graphPath, const std::filesystem::path& output,
        bool stripDebugSourceMap, std::string& errorOut);
    static const std::vector<VisualGraphDiagnostic>& Diagnostics(const std::string& graphPath);
    static std::size_t CachedGraphCount();
    static void Invalidate(const std::string& graphPath = {});
    static void DestroyInstance(const std::string& graphPath, Entity entity);
    static void SetBreakpoint(const std::string& graphPath, const std::string& nodeGuid, bool enabled);
    static const VisualGraphDebugState& DebugState();
    static void Resume();
};
