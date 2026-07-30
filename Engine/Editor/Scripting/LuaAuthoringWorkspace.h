#pragma once

#include "../../ECS/Entity.h"
#include "../../Scripting/VisualGraphSemantics.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace MiniEngine
{
enum class LuaDiagnosticSeverity { Information, Warning, Error };
enum class LuaReloadDisposition { PreserveState, ResetState, Reject };
enum class LuaDebuggerCommand { Continue, StepInto, StepOver, StepOut };

struct LuaDocumentDiagnostic
{
    LuaDiagnosticSeverity severity = LuaDiagnosticSeverity::Error;
    std::string projectRelativePath;
    std::uint64_t documentVersion = 0;
    std::size_t line = 0;
    std::size_t column = 0;
    std::string code;
    std::string message;
};

struct LuaCompletionItem
{
    std::string qualifiedName;
    std::string signature;
    std::string documentation;
    bool graphCallable = false;
};

struct LuaOutlineSymbol
{
    std::string name;
    std::size_t line = 0;
};

struct LuaTextEdit
{
    std::size_t offset = 0;
    std::size_t length = 0;
    std::string replacement;
};

struct LuaRefactorPreview
{
    std::uint64_t documentVersion = 0;
    std::string label;
    std::vector<LuaTextEdit> edits;
};

struct LuaConditionalBreakpoint
{
    std::string projectRelativePath;
    std::size_t line = 0;
    std::string condition;
    bool enabled = true;
};

struct LuaDebuggerState
{
    bool paused = false;
    bool shutdown = false;
    std::uint64_t remainingInstructionBudget = 0;
    Entity entity{};
    std::string reason;
    std::vector<std::string> callStack;
    std::unordered_map<std::string, std::string> locals;
    std::unordered_map<std::string, std::string> watches;
    LuaDebuggerCommand lastCommand = LuaDebuggerCommand::Continue;
};

struct LuaReloadPreview
{
    LuaReloadDisposition disposition = LuaReloadDisposition::Reject;
    std::string explanation;
    std::vector<LuaDocumentDiagnostic> diagnostics;
};

struct LuaContractComparison
{
    std::vector<std::string> sharedEvents;
    std::vector<std::string> graphOnlyEvents;
    std::vector<std::string> luaOnlyEvents;
    std::vector<std::string> sharedVariables;
};

struct LuaCapability
{
    std::string name;
    bool enabled = false;
    std::string explanation;
};

struct LuaErrorNavigation
{
    std::string projectRelativePath;
    std::size_t line = 0;
    std::string graphNodeGuid;
};

class LuaAuthoringWorkspace
{
public:
    bool Open(std::filesystem::path projectRelativePath, std::string text, std::string& error);
    [[nodiscard]] const std::string& Text() const noexcept { return text; }
    [[nodiscard]] const std::string& ProjectRelativePath() const noexcept { return path; }
    [[nodiscard]] std::uint64_t Version() const noexcept { return version; }

    [[nodiscard]] std::vector<LuaCompletionItem> Complete(std::size_t cursor) const;
    [[nodiscard]] std::string FocusedApiQuery(std::size_t cursor) const;
    [[nodiscard]] std::vector<LuaOutlineSymbol> Outline() const;
    [[nodiscard]] std::vector<std::size_t> FindReferences(const std::string& symbol) const;
    [[nodiscard]] std::string HoverDocumentation(const std::string& symbol) const;
    [[nodiscard]] std::vector<LuaDocumentDiagnostic> Diagnose() const;

    [[nodiscard]] LuaRefactorPreview PreviewApiRename(
        const std::string& oldQualifiedName, const std::string& newQualifiedName) const;
    [[nodiscard]] LuaRefactorPreview PreviewAssetPathRename(
        const std::string& oldPath, const std::string& newPath) const;
    bool ApplyRefactor(const LuaRefactorPreview& preview, std::string& error);
    [[nodiscard]] std::string Format() const;

    void SetBreakpoint(LuaConditionalBreakpoint breakpoint);
    [[nodiscard]] const std::vector<LuaConditionalBreakpoint>& Breakpoints() const noexcept;
    void SetWatch(std::string expression, std::string value = {});
    bool Pause(Entity entity, std::string reason, std::uint64_t instructionBudget,
        std::vector<std::string> callStack = {},
        std::unordered_map<std::string, std::string> locals = {});
    bool DebuggerCommand(LuaDebuggerCommand command, std::uint64_t instructionCost = 1);
    void ShutdownDebugger();
    [[nodiscard]] const LuaDebuggerState& Debugger() const noexcept { return debugger; }

    [[nodiscard]] LuaReloadPreview PreviewHotReload(const std::string& replacementText) const;
    [[nodiscard]] LuaContractComparison CompareGraphContract(const nlohmann::json& graph) const;
    [[nodiscard]] std::vector<LuaCapability> Capabilities(bool trustedProject) const;
    [[nodiscard]] LuaErrorNavigation NavigateError(
        std::size_t luaLine, const VisualLuaTranslation* generatedTranslation = nullptr) const;

private:
    std::filesystem::path documentPath;
    std::string path;
    std::string text;
    std::uint64_t version = 0;
    std::vector<LuaConditionalBreakpoint> breakpoints;
    LuaDebuggerState debugger;

    static bool IsIdentifier(char value) noexcept;
    static bool IsConfinedRelativePath(const std::filesystem::path& value);
    static std::vector<std::string> StateFields(const std::string& source);
};
}
