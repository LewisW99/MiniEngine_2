#include "LuaAuthoringWorkspace.h"

#include "../../Scripting/ScriptApiRegistry.h"

#include <algorithm>
#include <cctype>
#include <set>
#include <sstream>

namespace MiniEngine
{
namespace
{
    std::string Trim(std::string value)
    {
        while (!value.empty() && std::isspace(static_cast<unsigned char>(value.front()))) value.erase(value.begin());
        while (!value.empty() && std::isspace(static_cast<unsigned char>(value.back()))) value.pop_back();
        return value;
    }

    std::vector<std::string> LifecycleNames()
    {
        return { "OnCreate", "OnEnable", "OnStart", "OnUpdate", "OnFixedUpdate", "OnDisable",
            "OnDestroy", "OnCollisionEnter", "OnCollisionStay", "OnCollisionExit",
            "OnTriggerEnter", "OnTriggerStay", "OnTriggerExit", "OnInput", "OnEvent" };
    }
}

bool LuaAuthoringWorkspace::IsIdentifier(const char value) noexcept
{
    return std::isalnum(static_cast<unsigned char>(value)) != 0 || value == '_';
}

bool LuaAuthoringWorkspace::IsConfinedRelativePath(const std::filesystem::path& value)
{
    if (value.empty() || value.is_absolute()) return false;
    for (const auto& part : value) if (part == "..") return false;
    return true;
}

bool LuaAuthoringWorkspace::Open(
    std::filesystem::path projectRelativePath, std::string source, std::string& error)
{
    if (!IsConfinedRelativePath(projectRelativePath) || projectRelativePath.extension() != ".lua")
    {
        error = "Lua documents must use a confined project-relative .lua path";
        return false;
    }
    documentPath = projectRelativePath.lexically_normal();
    path = documentPath.generic_string();
    text = std::move(source);
    ++version;
    error.clear();
    return true;
}

std::string LuaAuthoringWorkspace::FocusedApiQuery(const std::size_t cursor) const
{
    const std::size_t end = std::min(cursor, text.size());
    std::size_t begin = end;
    while (begin > 0 && (IsIdentifier(text[begin - 1]) || text[begin - 1] == '.')) --begin;
    const std::string expression = text.substr(begin, end - begin);
    const auto dot = expression.find('.');
    return dot == std::string::npos ? std::string{} : expression;
}

std::vector<LuaCompletionItem> LuaAuthoringWorkspace::Complete(const std::size_t cursor) const
{
    const std::string query = FocusedApiQuery(cursor);
    const auto dot = query.find('.');
    if (dot == std::string::npos) return {};
    const std::string module = query.substr(0, dot);
    const std::string prefix = query.substr(dot + 1);
    std::vector<LuaCompletionItem> result;
    for (const auto& function : ScriptApiRegistry::Functions())
    {
        if (function.module != module || function.name.rfind(prefix, 0) != 0) continue;
        result.push_back({ function.QualifiedName(), function.signature, function.description, function.graphCallable });
    }
    std::sort(result.begin(), result.end(), [](const auto& left, const auto& right) {
        return left.qualifiedName < right.qualifiedName;
    });
    return result;
}

std::vector<LuaOutlineSymbol> LuaAuthoringWorkspace::Outline() const
{
    std::vector<LuaOutlineSymbol> result;
    std::istringstream source(text);
    std::string line;
    std::size_t lineNumber = 0;
    while (std::getline(source, line))
    {
        ++lineNumber;
        const std::string trimmed = Trim(line);
        const std::string prefix = "function ";
        if (trimmed.rfind(prefix, 0) != 0) continue;
        const auto end = trimmed.find('(', prefix.size());
        if (end != std::string::npos) result.push_back({ trimmed.substr(prefix.size(), end - prefix.size()), lineNumber });
    }
    return result;
}

std::vector<std::size_t> LuaAuthoringWorkspace::FindReferences(const std::string& symbol) const
{
    std::vector<std::size_t> result;
    if (symbol.empty()) return result;
    for (std::size_t offset = text.find(symbol); offset != std::string::npos; offset = text.find(symbol, offset + symbol.size()))
    {
        const bool leftBoundary = offset == 0 || (!IsIdentifier(text[offset - 1]) && text[offset - 1] != '.');
        const std::size_t right = offset + symbol.size();
        const bool rightBoundary = right == text.size() || (!IsIdentifier(text[right]) && text[right] != '.');
        if (leftBoundary && rightBoundary) result.push_back(offset);
    }
    return result;
}

std::string LuaAuthoringWorkspace::HoverDocumentation(const std::string& symbol) const
{
    const auto* function = ScriptApiRegistry::Find(symbol);
    return function == nullptr ? std::string{} : function->signature + "\n" + function->description;
}

std::vector<LuaDocumentDiagnostic> LuaAuthoringWorkspace::Diagnose() const
{
    std::vector<LuaDocumentDiagnostic> result;
    int blocks = 0;
    std::istringstream source(text);
    std::string line;
    std::size_t lineNumber = 0;
    while (std::getline(source, line))
    {
        ++lineNumber;
        const std::string trimmed = Trim(line);
        if (trimmed.rfind("function ", 0) == 0 || trimmed.rfind("if ", 0) == 0 ||
            trimmed.rfind("for ", 0) == 0 || trimmed.rfind("while ", 0) == 0 || trimmed == "do") ++blocks;
        if (trimmed == "end") --blocks;
        if (blocks < 0)
        {
            result.push_back({ LuaDiagnosticSeverity::Error, path, version, lineNumber, 1,
                "LUA001", "Unexpected end" });
            blocks = 0;
        }
        if (!line.empty() && line.back() == ' ')
            result.push_back({ LuaDiagnosticSeverity::Warning, path, version, lineNumber, line.size(),
                "LUA002", "Trailing whitespace" });
        for (const auto forbidden : { "io.", "os.", "package.", "debug." })
        {
            const auto column = line.find(forbidden);
            if (column != std::string::npos)
                result.push_back({ LuaDiagnosticSeverity::Error, path, version, lineNumber, column + 1,
                    "LUA003", std::string("Sandboxed capability is unavailable: ") + forbidden });
        }
    }
    if (blocks != 0)
        result.push_back({ LuaDiagnosticSeverity::Error, path, version, lineNumber, 1,
            "LUA004", "Unclosed Lua block" });
    return result;
}

LuaRefactorPreview LuaAuthoringWorkspace::PreviewApiRename(
    const std::string& oldQualifiedName, const std::string& newQualifiedName) const
{
    LuaRefactorPreview preview{ version, "Rename API " + oldQualifiedName + " to " + newQualifiedName, {} };
    for (const auto offset : FindReferences(oldQualifiedName))
        preview.edits.push_back({ offset, oldQualifiedName.size(), newQualifiedName });
    return preview;
}

LuaRefactorPreview LuaAuthoringWorkspace::PreviewAssetPathRename(
    const std::string& oldPath, const std::string& newPath) const
{
    LuaRefactorPreview preview{ version, "Update asset path " + oldPath + " to " + newPath, {} };
    const std::string quotedOld = "\"" + oldPath + "\"";
    const std::string quotedNew = "\"" + newPath + "\"";
    for (std::size_t offset = text.find(quotedOld); offset != std::string::npos;
        offset = text.find(quotedOld, offset + quotedOld.size()))
        preview.edits.push_back({ offset, quotedOld.size(), quotedNew });
    return preview;
}

bool LuaAuthoringWorkspace::ApplyRefactor(const LuaRefactorPreview& preview, std::string& error)
{
    if (preview.documentVersion != version)
    {
        error = "Refactor preview is stale for the current document version";
        return false;
    }
    std::size_t previous = text.size();
    for (auto edit = preview.edits.rbegin(); edit != preview.edits.rend(); ++edit)
    {
        if (edit->offset + edit->length > text.size() || edit->offset > previous)
        {
            error = "Refactor contains an invalid or overlapping edit";
            return false;
        }
        previous = edit->offset;
    }
    std::string replacement = text;
    for (auto edit = preview.edits.rbegin(); edit != preview.edits.rend(); ++edit)
        replacement.replace(edit->offset, edit->length, edit->replacement);
    text = std::move(replacement);
    ++version;
    error.clear();
    return true;
}

std::string LuaAuthoringWorkspace::Format() const
{
    std::ostringstream output;
    std::istringstream source(text);
    std::string line;
    int depth = 0;
    while (std::getline(source, line))
    {
        std::string trimmed = Trim(line);
        if (trimmed == "end" || trimmed.rfind("else", 0) == 0 || trimmed.rfind("elseif", 0) == 0)
            depth = std::max(0, depth - 1);
        output << std::string(static_cast<std::size_t>(depth) * 4, ' ') << trimmed << '\n';
        if (trimmed.rfind("function ", 0) == 0 || trimmed.rfind("if ", 0) == 0 ||
            trimmed.rfind("for ", 0) == 0 || trimmed.rfind("while ", 0) == 0 ||
            trimmed.rfind("else", 0) == 0 || trimmed.rfind("elseif", 0) == 0) ++depth;
    }
    return output.str();
}

void LuaAuthoringWorkspace::SetBreakpoint(LuaConditionalBreakpoint breakpoint)
{
    const auto found = std::find_if(breakpoints.begin(), breakpoints.end(), [&](const auto& value) {
        return value.projectRelativePath == breakpoint.projectRelativePath && value.line == breakpoint.line;
    });
    if (found == breakpoints.end()) breakpoints.push_back(std::move(breakpoint)); else *found = std::move(breakpoint);
}

const std::vector<LuaConditionalBreakpoint>& LuaAuthoringWorkspace::Breakpoints() const noexcept
{
    return breakpoints;
}

void LuaAuthoringWorkspace::SetWatch(std::string expression, std::string value)
{
    debugger.watches[std::move(expression)] = std::move(value);
}

bool LuaAuthoringWorkspace::Pause(Entity entity, std::string reason, const std::uint64_t instructionBudget,
    std::vector<std::string> callStack, std::unordered_map<std::string, std::string> locals)
{
    if (debugger.shutdown || instructionBudget == 0) return false;
    debugger.paused = true;
    debugger.entity = entity;
    debugger.reason = std::move(reason);
    debugger.remainingInstructionBudget = instructionBudget;
    debugger.callStack = std::move(callStack);
    debugger.locals = std::move(locals);
    return true;
}

bool LuaAuthoringWorkspace::DebuggerCommand(
    const LuaDebuggerCommand command, const std::uint64_t instructionCost)
{
    if (debugger.shutdown || !debugger.paused || instructionCost > debugger.remainingInstructionBudget) return false;
    debugger.remainingInstructionBudget -= instructionCost;
    debugger.lastCommand = command;
    debugger.paused = command != LuaDebuggerCommand::Continue;
    return true;
}

void LuaAuthoringWorkspace::ShutdownDebugger()
{
    debugger.shutdown = true;
    debugger.paused = false;
    debugger.remainingInstructionBudget = 0;
}

std::vector<std::string> LuaAuthoringWorkspace::StateFields(const std::string& source)
{
    std::set<std::string> fields;
    for (std::size_t offset = source.find("State."); offset != std::string::npos; offset = source.find("State.", offset + 6))
    {
        std::size_t end = offset + 6;
        while (end < source.size() && IsIdentifier(source[end])) ++end;
        if (end > offset + 6) fields.insert(source.substr(offset + 6, end - offset - 6));
    }
    return { fields.begin(), fields.end() };
}

LuaReloadPreview LuaAuthoringWorkspace::PreviewHotReload(const std::string& replacementText) const
{
    LuaAuthoringWorkspace replacement;
    std::string error;
    replacement.Open(documentPath, replacementText, error);
    auto diagnostics = replacement.Diagnose();
    if (std::any_of(diagnostics.begin(), diagnostics.end(), [](const auto& value) {
        return value.severity == LuaDiagnosticSeverity::Error;
    })) return { LuaReloadDisposition::Reject, "Replacement has syntax or sandbox diagnostics", std::move(diagnostics) };
    if (StateFields(text) == StateFields(replacementText))
        return { LuaReloadDisposition::PreserveState, "Serializable State field contract is unchanged", {} };
    return { LuaReloadDisposition::ResetState, "Serializable State field contract changed", {} };
}

LuaContractComparison LuaAuthoringWorkspace::CompareGraphContract(const nlohmann::json& graph) const
{
    LuaContractComparison result;
    std::set<std::string> luaEvents;
    for (const auto& symbol : Outline()) luaEvents.insert(symbol.name);
    std::set<std::string> graphEvents;
    const auto index = VisualGraphSymbolIndex::Build(graph);
    const auto lifecycleNames = LifecycleNames();
    for (const auto& symbol : index.Symbols())
        if (symbol.kind == VisualGraphSymbolKind::Event) graphEvents.insert(symbol.name);
    for (const auto& event : graphEvents)
        (luaEvents.contains(event) ? result.sharedEvents : result.graphOnlyEvents).push_back(event);
    for (const auto& event : luaEvents)
        if (!graphEvents.contains(event) && std::find(lifecycleNames.begin(), lifecycleNames.end(), event) != lifecycleNames.end())
            result.luaOnlyEvents.push_back(event);
    for (const auto& symbol : index.Symbols())
        if (symbol.kind == VisualGraphSymbolKind::Variable && symbol.declaration &&
            text.find("State." + symbol.name) != std::string::npos) result.sharedVariables.push_back(symbol.name);
    return result;
}

std::vector<LuaCapability> LuaAuthoringWorkspace::Capabilities(const bool trustedProject) const
{
    return {
        { "Engine API", true, "Versioned MiniEngine bindings generated from ScriptApiRegistry." },
        { "Project assets", true, "Read-only project-relative asset access through engine services." },
        { "File system", false, "Lua io and arbitrary file access are removed from the sandbox." },
        { "Processes", false, "Lua os/process execution is removed from the sandbox." },
        { "Network", trustedProject, trustedProject ? "Trusted-project network capability may be host-provided." : "Network access is disabled by default." }
    };
}

LuaErrorNavigation LuaAuthoringWorkspace::NavigateError(
    const std::size_t luaLine, const VisualLuaTranslation* generatedTranslation) const
{
    return { path, luaLine, generatedTranslation == nullptr ? std::string{} : generatedTranslation->NodeForLine(luaLine) };
}
}
