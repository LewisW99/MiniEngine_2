#pragma once

#include "../ECS/Entity.h"
#include <nlohmann/json.hpp>
#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

class ComponentManager;
class EntityManager;

enum class VisualGraphKind { EntityBehaviour, Function };
enum class VisualValueType { Exec, Bool, Int, Float, String, Vec2, Vec3, Color, EntityRef, AssetRef, Enum, Any };
enum class VisualDiagnosticSeverity { Warning, Error };

struct VisualGraphDiagnostic
{
    std::string code;
    VisualDiagnosticSeverity severity = VisualDiagnosticSeverity::Error;
    std::string message;
    std::string nodeGuid;
    std::string pinGuid;
};

struct VisualNodeDefinition
{
    std::string stableTypeId;
    std::string category;
    bool pure = false;
    bool event = false;
    bool loop = false;
    bool runtimeAvailable = true;
};

class VisualNodeRegistry
{
public:
    static const std::vector<VisualNodeDefinition>& Definitions();
    static const VisualNodeDefinition* Find(const std::string& stableTypeId);
};

struct VisualInstruction
{
    std::string nodeGuid;
    std::string opcode;
    nlohmann::json inputs = nlohmann::json::object();
    std::vector<std::uint32_t> next;
};

struct CompiledVisualGraph
{
    static constexpr std::uint32_t CurrentFormatVersion = 2;
    static constexpr std::uint32_t CurrentBytecodeVersion = 1;
    std::uint32_t bytecodeVersion = CurrentBytecodeVersion;
    std::string graphGuid;
    VisualGraphKind kind = VisualGraphKind::EntityBehaviour;
    std::string contentHash;
    std::unordered_map<std::string, std::uint32_t> eventEntries;
    std::unordered_map<std::string, nlohmann::json> defaults;
    std::vector<VisualInstruction> instructions;
    std::vector<std::string> dependencies;
    std::vector<VisualGraphDiagnostic> diagnostics;

    std::vector<char> Serialize(bool includeDebugSourceMap = true) const;
    static bool Deserialize(const std::vector<char>& bytes, CompiledVisualGraph& graph, std::string& errorOut);
};

class VisualGraphCompiler
{
public:
    static CompiledVisualGraph Compile(nlohmann::json authoring, bool runtimePackage = false);
    static bool Migrate(nlohmann::json& authoring, std::vector<std::string>& notes, std::string& errorOut);
};

struct VisualVmResult
{
    bool success = true;
    bool yielded = false;
    std::string message;
    std::string nodeGuid;
    std::uint32_t executedInstructions = 0;
};

struct VisualGraphInstance
{
    std::unordered_map<std::string, nlohmann::json> variables;
    std::unordered_map<std::string, bool> gates;
    std::unordered_map<std::string, std::uint32_t> loopCounts;
    struct Continuation { std::uint32_t instruction = 0; float remainingSeconds = 0.0f; };
    std::vector<Continuation> continuations;
    std::uint64_t deterministicSeed = 1;
    bool destroyed = false;
};

class VisualGraphVm
{
public:
    static VisualVmResult Execute(const CompiledVisualGraph& graph, VisualGraphInstance& instance,
        const std::string& eventName, Entity entity, float dt, EntityManager* entities,
        ComponentManager* components, std::uint32_t instructionBudget = 10000);
    static VisualVmResult Tick(const CompiledVisualGraph& graph, VisualGraphInstance& instance,
        Entity entity, float dt, EntityManager* entities, ComponentManager* components,
        std::uint32_t instructionBudget = 10000);
};
