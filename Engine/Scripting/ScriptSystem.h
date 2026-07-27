#pragma once
#include "../ECS/Entity.h"
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

struct ScriptComponent;
class ComponentManager;
class EntityManager;
class InputSystem;
class AudioSystem;
struct lua_State;

struct ScriptError
{
    std::string scriptPath;
    int line = -1;
    std::string message;
    std::string stackTrace;
    std::string callback;
    Entity entity{};
    bool runtime = false;
};

struct ScriptSecurityPolicy
{
    bool trustedProject = false;
    std::uint64_t instructionBudget = 250000;
    bool pauseOnError = true;
};

struct ScriptDebuggerFrame
{
    std::string function;
    std::string scriptPath;
    int line = -1;
};

struct ScriptDebuggerSnapshot
{
    bool paused = false;
    Entity entity{};
    std::string callback;
    std::string message;
    std::vector<ScriptDebuggerFrame> callStack;
    std::unordered_map<std::string, std::string> locals;
    std::unordered_map<std::string, std::string> watches;
};

class ScriptSystem
{
public:
    void ConfigureSecurity(const ScriptSecurityPolicy& policy) { m_Security = policy; }
    const ScriptSecurityPolicy& GetSecurityPolicy() const { return m_Security; }
    void Init(ComponentManager* components, EntityManager* entities);
    void Shutdown();

    void LoadScript(ScriptComponent& script);
    void BeginFrame();
    void EndFrame();
    void Update(Entity entity, ScriptComponent& script, float dt);
    void FixedUpdate(Entity entity, ScriptComponent& script, float fixedDt);
    void SetScriptEnabled(Entity entity, ScriptComponent& script, bool enabled);
    void NotifyDestroy(Entity entity, ScriptComponent& script);
    void NotifyCollision(Entity entity, ScriptComponent& script, Entity other, const char* phase);
    void NotifyInput(Entity entity, ScriptComponent& script, const std::string& action);
    void NotifyEvent(Entity entity, ScriptComponent& script, const std::string& name, const std::string& payload = {});
    void RequestDestroy(Entity entity);
    void FlushDeferredMutations();

    ComponentManager* GetComponents() const { return components; }
    EntityManager* GetEntities() const { return entityManager; }
    AudioSystem* GetAudioSystem() const { return m_AudioSystem; }
    static ScriptSystem& Get();
    bool ValidateScriptText(const std::string& scriptText, std::string& errorOut);
    void AutoReloadModifiedScripts(const EntityManager& entities, ComponentManager& components);
    bool CallNamedFunction(const std::string& functionName, Entity entity, bool includeUiArguments = true);

    const std::vector<ScriptError>& GetErrors() const { return m_Errors; }
    void ClearErrors() { m_Errors.clear(); }
    const std::string& GetLastReloadMessage() const { return m_LastReloadMessage; }
    bool WasLastReloadSuccessful() const { return m_LastReloadSucceeded; }
    const ScriptDebuggerSnapshot& GetDebuggerSnapshot() const { return m_Debugger; }
    void ResumeDebugger() { m_Debugger.paused = false; }
    void SetBreakpoint(const std::string& scriptPath, const std::string& callback, bool enabled);
    bool IsApiFunctionBound(const std::string& qualifiedName) const;
    bool GenerateApiArtifacts(const std::filesystem::path& documentation, const std::filesystem::path& stub) const;
    std::size_t GetCompiledChunkCount() const { return m_CompiledScripts.size(); }
    std::uint64_t GetCompileCount() const { return m_CompileCount; }
    std::size_t GetLuaMemoryBytes() const;
    std::string GetSerializableStateJson(const ScriptComponent& script) const;
    const std::vector<std::string>& GetLifecycleTrace() const { return m_LifecycleTrace; }
    void ClearLifecycleTrace() { m_LifecycleTrace.clear(); }

    void SetInputSystem(InputSystem* input);
    void SetAudioSystem(AudioSystem* audioSystem);
    InputSystem* m_InputSystem = nullptr;
    AudioSystem* m_AudioSystem = nullptr;

private:
    struct CompiledScript
    {
        std::filesystem::file_time_type writeTime{};
        std::vector<char> bytecode;
        std::string sourceHash;
    };

    lua_State* m_L = nullptr;
    int GetFunctionRef(const char* name);
    int GetFunctionRefFromEnvironment(int environmentRef, const char* name);
    void ReleaseScriptRefs(ScriptComponent& script);
    bool CallFunction(ScriptComponent& script, int fnRef, Entity entity, float dt, const char* functionName);
    bool CallTriggerFunction(ScriptComponent& script, int fnRef, Entity entity, Entity other, const char* functionName);
    bool LoadCompiledChunk(const std::filesystem::path& fullPath, const std::string& scriptPath, std::string& errorOut);
    void RecordRuntimeError(ScriptComponent& script, Entity entity, const char* callback, const std::string& error);
    void BeginBudget();
    void EndBudget();
    void CaptureDebugger(Entity entity, const ScriptComponent& script, const char* callback, const std::string& error);
    bool IsBreakpoint(const std::string& scriptPath, const std::string& callback) const;

    ComponentManager* components = nullptr;
    EntityManager* entityManager = nullptr;
    std::vector<ScriptError> m_Errors;
    std::unordered_map<std::string, std::filesystem::file_time_type> m_LastWriteTimes;
    std::unordered_map<std::string, CompiledScript> m_CompiledScripts;
    std::vector<Entity> m_DeferredDestroy;
    std::unordered_set<std::string> m_Breakpoints;
    std::vector<std::uint64_t> m_EventSubscriptions;
    std::vector<std::string> m_LifecycleTrace;
    ScriptSecurityPolicy m_Security{};
    ScriptDebuggerSnapshot m_Debugger{};
    std::uint64_t m_RemainingInstructions = 0;
    std::uint64_t m_CompileCount = 0;
    int m_CallbackDepth = 0;
    bool m_FrameActive = false;
    std::string m_LastReloadMessage;
    bool m_LastReloadSucceeded = true;
};
