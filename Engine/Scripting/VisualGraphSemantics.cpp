#include "pch.h"
#include "VisualGraphSemantics.h"

#include "ScriptApiRegistry.h"
#include "VisualGraphLanguage.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <unordered_map>

using json = nlohmann::json;

namespace
{
    std::string EventName(const json& node)
    {
        if (node.contains("event") && node["event"].is_string())
        {
            return node["event"].get<std::string>();
        }
        static const std::unordered_map<std::string, std::string> names = {
            { "Event.Create", "OnCreate" }, { "Event.Start", "OnStart" },
            { "Event.BeginPlay", "OnStart" }, { "Event.Update", "OnUpdate" },
            { "Event.Tick", "OnUpdate" }, { "Event.FixedUpdate", "OnFixedUpdate" },
            { "Event.FixedTick", "OnFixedUpdate" }, { "Event.Destroy", "OnDestroy" },
            { "Event.CollisionEnter", "OnCollisionEnter" }, { "Event.CollisionStay", "OnCollisionStay" },
            { "Event.CollisionExit", "OnCollisionExit" }, { "Event.TriggerEnter", "OnTriggerEnter" },
            { "Event.TriggerStay", "OnTriggerStay" }, { "Event.TriggerExit", "OnTriggerExit" },
            { "Event.InputAction", "OnInputAction" }, { "Event.Custom", "Custom" }
        };
        const auto found = names.find(node.value("type", ""));
        return found == names.end() ? std::string{} : found->second;
    }

    std::string SafeIdentifier(std::string value)
    {
        for (char& character : value)
        {
            if (!std::isalnum(static_cast<unsigned char>(character)) && character != '_')
            {
                character = '_';
            }
        }
        if (value.empty())
        {
            value = "value";
        }
        if (std::isdigit(static_cast<unsigned char>(value.front())))
        {
            value.insert(value.begin(), '_');
        }
        static const std::set<std::string> keywords = {
            "and", "break", "do", "else", "elseif", "end", "false", "for", "function",
            "goto", "if", "in", "local", "nil", "not", "or", "repeat", "return", "then",
            "true", "until", "while"
        };
        if (keywords.contains(value))
        {
            value += "_value";
        }
        return value;
    }

    std::string LuaLiteral(const json& value)
    {
        if (value.is_null())
        {
            return "nil";
        }
        if (value.is_boolean())
        {
            return value.get<bool>() ? "true" : "false";
        }
        if (value.is_number())
        {
            std::ostringstream output;
            output.precision(17);
            output << value.get<double>();
            return output.str();
        }
        if (value.is_string())
        {
            std::string escaped;
            for (const char character : value.get<std::string>())
            {
                if (character == '\\' || character == '"')
                {
                    escaped.push_back('\\');
                }
                escaped.push_back(character);
            }
            return '"' + escaped + '"';
        }
        if (value.is_array())
        {
            std::string result = "{";
            for (std::size_t index = 0; index < value.size(); ++index)
            {
                if (index != 0)
                {
                    result += ", ";
                }
                result += LuaLiteral(value[index]);
            }
            return result + "}";
        }
        return "nil";
    }

    std::string StableSuffix(const std::string& value)
    {
        std::uint64_t hash = 14695981039346656037ull;
        for (const unsigned char character : value)
        {
            hash ^= character;
            hash *= 1099511628211ull;
        }
        std::ostringstream result;
        result << std::hex << hash;
        return result.str();
    }

    void AddInputSymbols(std::vector<VisualGraphSymbol>& symbols, const json& input,
        const std::string& nodeGuid, const std::string& path)
    {
        if (input.is_object())
        {
            for (const auto& [key, value] : input.items())
            {
                const std::string childPath = path.empty() ? key : path + "." + key;
                if (key == "variable" && value.is_string())
                {
                    symbols.push_back({ VisualGraphSymbolKind::Variable, value.get<std::string>(),
                        nodeGuid, childPath, false });
                }
                else if ((key == "asset" || key == "assetPath") && value.is_string())
                {
                    symbols.push_back({ VisualGraphSymbolKind::AssetReference, value.get<std::string>(),
                        nodeGuid, childPath, false });
                }
                else if ((key == "graph" || key == "graphPath") && value.is_string())
                {
                    symbols.push_back({ VisualGraphSymbolKind::CrossGraphCall, value.get<std::string>(),
                        nodeGuid, childPath, false });
                }
                else if ((key == "field" || key == "componentField") && value.is_string())
                {
                    symbols.push_back({ VisualGraphSymbolKind::ComponentField, value.get<std::string>(),
                        nodeGuid, childPath, false });
                }
                AddInputSymbols(symbols, value, nodeGuid, childPath);
            }
        }
        else if (input.is_array())
        {
            for (std::size_t index = 0; index < input.size(); ++index)
            {
                AddInputSymbols(symbols, input[index], nodeGuid,
                    path + "." + std::to_string(index));
            }
        }
    }

    json* FindNode(json& graph, const std::string& guid)
    {
        for (auto& node : graph["nodes"])
        {
            if (node.value("guid", "") == guid)
            {
                return &node;
            }
        }
        return nullptr;
    }

    const json* FindFunction(const json& graph, const std::string& name)
    {
        if (!graph.contains("functions") || !graph["functions"].is_array()) return nullptr;
        for (const auto& function : graph["functions"])
        {
            if (function.is_object() && function.value("name", "") == name)
            {
                return &function;
            }
        }
        return nullptr;
    }

    bool IsWithin(const std::filesystem::path& child, const std::filesystem::path& root)
    {
        auto childIt = child.begin();
        auto rootIt = root.begin();
        for (; rootIt != root.end(); ++rootIt, ++childIt)
        {
            if (childIt == child.end() || *childIt != *rootIt)
            {
                return false;
            }
        }
        return true;
    }
}

VisualGraphSymbolIndex VisualGraphSymbolIndex::Build(const json& graph)
{
    VisualGraphSymbolIndex result;
    for (const auto& variable : graph.value("variables", json::array()))
    {
        result.symbols.push_back({ VisualGraphSymbolKind::Variable, variable.value("name", ""),
            {}, "variables", true });
    }
    for (const auto& function : graph.value("functions", json::array()))
    {
        result.symbols.push_back({ VisualGraphSymbolKind::Function, function.value("name", ""),
            function.value("guid", ""), "functions", true });
    }
    for (const auto& node : graph.value("nodes", json::array()))
    {
        const std::string guid = node.value("guid", "");
        const std::string event = EventName(node);
        if (!event.empty())
        {
            result.symbols.push_back({ VisualGraphSymbolKind::Event, event, guid, "event", true });
        }
        if (node.value("type", "") == "Function.Call")
        {
            result.symbols.push_back({ VisualGraphSymbolKind::Function,
                node.value("inputs", json::object()).value("function", ""), guid,
                "inputs.function", false });
        }
        AddInputSymbols(result.symbols, node.value("inputs", json::object()), guid, "inputs");
    }
    std::stable_sort(result.symbols.begin(), result.symbols.end(), [](const auto& left, const auto& right) {
        return std::tie(left.kind, left.name, left.nodeGuid, left.propertyPath, left.declaration) <
            std::tie(right.kind, right.name, right.nodeGuid, right.propertyPath, right.declaration);
    });
    return result;
}

const std::vector<VisualGraphSymbol>& VisualGraphSymbolIndex::Symbols() const noexcept
{
    return symbols;
}

std::vector<VisualGraphSymbol> VisualGraphSymbolIndex::FindReferences(
    const VisualGraphSymbolKind kind, const std::string& name) const
{
    std::vector<VisualGraphSymbol> result;
    std::copy_if(symbols.begin(), symbols.end(), std::back_inserter(result),
        [&](const auto& symbol) { return symbol.kind == kind && symbol.name == name; });
    return result;
}

VisualGraphRenamePreview VisualGraphSymbolIndex::PreviewRename(
    const VisualGraphSymbolKind kind, const std::string& oldName, const std::string& newName) const
{
    return { oldName, newName, FindReferences(kind, oldName) };
}

bool VisualGraphRefactor::ApplyRename(json& graph, const VisualGraphSymbolKind kind,
    const VisualGraphRenamePreview& preview, std::string& error)
{
    if (preview.oldName.empty() || preview.newName.empty() || preview.references.empty())
    {
        error = "Rename requires a non-empty name and at least one matching symbol";
        return false;
    }
    if (VisualGraphSymbolIndex::Build(graph).FindReferences(kind, preview.newName).size() > 0)
    {
        error = "The target symbol name already exists";
        return false;
    }
    for (auto& variable : graph["variables"])
    {
        if (kind == VisualGraphSymbolKind::Variable &&
            variable.value("name", "") == preview.oldName)
        {
            variable["name"] = preview.newName;
        }
    }
    for (auto& function : graph["functions"])
    {
        if (kind == VisualGraphSymbolKind::Function &&
            function.value("name", "") == preview.oldName)
        {
            function["name"] = preview.newName;
        }
    }
    const auto replace = [&](auto&& self, json& value) -> void {
        if (value.is_object())
        {
            for (auto& [key, child] : value.items())
            {
                const bool matches =
                    (kind == VisualGraphSymbolKind::Variable && key == "variable") ||
                    (kind == VisualGraphSymbolKind::Function && key == "function") ||
                    (kind == VisualGraphSymbolKind::ComponentField &&
                        (key == "field" || key == "componentField")) ||
                    (kind == VisualGraphSymbolKind::AssetReference &&
                        (key == "asset" || key == "assetPath")) ||
                    (kind == VisualGraphSymbolKind::CrossGraphCall &&
                        (key == "graph" || key == "graphPath"));
                if (matches && child.is_string() && child.get<std::string>() == preview.oldName)
                {
                    child = preview.newName;
                }
                self(self, child);
            }
        }
        else if (value.is_array())
        {
            for (auto& child : value)
            {
                self(self, child);
            }
        }
    };
    replace(replace, graph["nodes"]);
    error.clear();
    return true;
}

bool VisualGraphRefactor::ExtractSelection(json& graph,
    const std::unordered_set<std::string>& nodeGuids, const std::string& functionName,
    std::string& createdCallGuid, std::string& error)
{
    if (nodeGuids.empty() || functionName.empty())
    {
        error = "Extract requires selected nodes and a function name";
        return false;
    }
    if (FindFunction(graph, functionName) != nullptr)
    {
        error = "A function with that name already exists";
        return false;
    }

    json selectedNodes = json::array();
    json internalLinks = json::array();
    json incoming = json::array();
    json outgoing = json::array();
    for (const auto& node : graph["nodes"])
    {
        if (nodeGuids.contains(node.value("guid", "")))
        {
            if (VisualNodeRegistry::Find(node.value("type", "")) != nullptr &&
                VisualNodeRegistry::Find(node.value("type", ""))->event)
            {
                error = "Event nodes cannot be extracted into a function";
                return false;
            }
            selectedNodes.push_back(node);
        }
    }
    if (selectedNodes.size() != nodeGuids.size())
    {
        error = "Selection contains a missing graph node";
        return false;
    }
    for (const auto& link : graph["links"])
    {
        const bool fromSelected = nodeGuids.contains(link.value("fromNode", ""));
        const bool toSelected = nodeGuids.contains(link.value("toNode", ""));
        if (fromSelected && toSelected)
        {
            internalLinks.push_back(link);
        }
        else if (!fromSelected && toSelected)
        {
            incoming.push_back(link);
        }
        else if (fromSelected && !toSelected)
        {
            outgoing.push_back(link);
        }
    }
    if (incoming.size() > 1 || outgoing.size() > 1)
    {
        error = "Extract currently requires one execution entry and one execution exit";
        return false;
    }

    const std::string suffix = StableSuffix(graph.value("guid", "") + ":" + functionName);
    createdCallGuid = "function-call-" + suffix;
    json boundaryInputs = json::array();
    json boundaryOutputs = json::array();
    for (const auto& link : incoming)
    {
        boundaryInputs.push_back({ { "name", link.value("toPin", "Exec") },
            { "type", link.value("toType", link.value("kind", "Exec")) } });
    }
    for (const auto& link : outgoing)
    {
        boundaryOutputs.push_back({ { "name", link.value("fromPin", "Then") },
            { "type", link.value("fromType", link.value("kind", "Exec")) } });
    }
    graph["functions"].push_back({
        { "guid", "function-" + suffix }, { "name", functionName },
        { "inputs", boundaryInputs }, { "outputs", boundaryOutputs },
        { "nodes", selectedNodes }, { "links", internalLinks }
    });

    json remainingNodes = json::array();
    for (const auto& node : graph["nodes"])
    {
        if (!nodeGuids.contains(node.value("guid", "")))
        {
            remainingNodes.push_back(node);
        }
    }
    remainingNodes.push_back({ { "guid", createdCallGuid }, { "type", "Function.Call" },
        { "inputs", { { "function", functionName } } },
        { "editor", { { "position", { 0.0f, 0.0f } } } } });
    json remainingLinks = json::array();
    for (auto link : graph["links"])
    {
        const bool fromSelected = nodeGuids.contains(link.value("fromNode", ""));
        const bool toSelected = nodeGuids.contains(link.value("toNode", ""));
        if (fromSelected && toSelected)
        {
            continue;
        }
        if (toSelected)
        {
            link["toNode"] = createdCallGuid;
        }
        if (fromSelected)
        {
            link["fromNode"] = createdCallGuid;
        }
        remainingLinks.push_back(std::move(link));
    }
    graph["nodes"] = std::move(remainingNodes);
    graph["links"] = std::move(remainingLinks);
    error.clear();
    return true;
}

bool VisualGraphRefactor::InlineCall(json& graph, const std::string& callGuid, std::string& error)
{
    json* call = FindNode(graph, callGuid);
    if (call == nullptr || call->value("type", "") != "Function.Call")
    {
        error = "Selected node is not a function call";
        return false;
    }
    if (!call->contains("inputs") || !(*call)["inputs"].is_object() || !(*call)["inputs"].contains("function") || !(*call)["inputs"]["function"].is_string())
    {
        error = "Function call has no valid function name";
        return false;
    }
    const std::string functionName = (*call)["inputs"]["function"].get<std::string>();
    const json* functionDefinition = FindFunction(graph, functionName);
    if (functionDefinition == nullptr || !functionDefinition->is_object())
    {
        error = "Function definition is missing";
        return false;
    }
    const json function = *functionDefinition;
    const std::string prefix = callGuid + "-inline-";
    std::unordered_map<std::string, std::string> remap;
    for (const auto& node : function.value("nodes", json::array()))
    {
        if (!node.is_object() || !node.contains("guid") || !node["guid"].is_string()) { error = "Function contains a malformed node"; return false; }
        const std::string guid = node["guid"].get<std::string>();
        remap[guid] = prefix + guid;
    }
    json insertedNodes = json::array();
    for (auto node : function.value("nodes", json::array()))
    {
        const std::string originalGuid = node["guid"].get<std::string>();
        node["guid"] = remap[originalGuid];
        insertedNodes.push_back(std::move(node));
    }
    json insertedLinks = json::array();
    for (auto link : function.value("links", json::array()))
    {
        if (!link.is_object()) { error = "Function contains a malformed link"; return false; }
        link["guid"] = prefix + link.value("guid", "");
        link["fromNode"] = remap[link.value("fromNode", "")];
        link["toNode"] = remap[link.value("toNode", "")];
        insertedLinks.push_back(std::move(link));
    }

    std::set<std::string> hasIncoming;
    std::set<std::string> hasOutgoing;
    for (const auto& link : insertedLinks)
    {
        hasIncoming.insert(link.value("toNode", ""));
        hasOutgoing.insert(link.value("fromNode", ""));
    }
    std::string entry;
    std::string exit;
    for (const auto& node : insertedNodes)
    {
        const std::string guid = node.value("guid", "");
        if (!hasIncoming.contains(guid) && entry.empty())
        {
            entry = guid;
        }
        if (!hasOutgoing.contains(guid) && exit.empty())
        {
            exit = guid;
        }
    }
    if (entry.empty() || exit.empty())
    {
        error = "Function has no stable entry or exit";
        return false;
    }

    json rewrittenLinks = json::array();
    for (auto link : graph["links"])
    {
        if (link.value("toNode", "") == callGuid)
        {
            link["toNode"] = entry;
        }
        if (link.value("fromNode", "") == callGuid)
        {
            link["fromNode"] = exit;
        }
        rewrittenLinks.push_back(std::move(link));
    }
    for (auto& link : insertedLinks)
    {
        rewrittenLinks.push_back(std::move(link));
    }
    json rewrittenNodes = json::array();
    for (auto& node : graph["nodes"])
    {
        if (node.value("guid", "") != callGuid)
        {
            rewrittenNodes.push_back(node);
        }
    }
    for (auto& node : insertedNodes)
    {
        rewrittenNodes.push_back(std::move(node));
    }
    graph["nodes"] = std::move(rewrittenNodes);
    graph["links"] = std::move(rewrittenLinks);
    error.clear();
    return true;
}

std::string VisualLuaTranslation::NodeForLine(const std::size_t line) const
{
    std::string result;
    for (const auto& entry : sourceMap)
    {
        if (entry.line > line)
        {
            break;
        }
        result = entry.nodeGuid;
    }
    return result;
}

VisualLuaTranslation VisualGraphLuaTranslator::Translate(const json& graph)
{
    VisualLuaTranslation result;
    const auto compiled = VisualGraphCompiler::Compile(graph, true);
    for (const auto& diagnostic : compiled.diagnostics)
    {
        if (diagnostic.severity == VisualDiagnosticSeverity::Error)
        {
            result.warnings.push_back(diagnostic.code + ": " + diagnostic.message);
        }
    }
    if (std::any_of(compiled.diagnostics.begin(), compiled.diagnostics.end(), [](const auto& diagnostic) {
        return diagnostic.severity == VisualDiagnosticSeverity::Error;
    }))
    {
        return result;
    }

    std::vector<std::string> lines;
    auto append = [&](std::string line) {
        lines.push_back(std::move(line));
    };
    append("-- Generated by MiniEngine Visual Graph translator");
    append("-- graph-id: " + graph.value("guid", ""));
    append("-- conformance-corpus-version: " + std::to_string(ConformanceCorpusVersion));
    append("-- One-way output: the visual graph remains the source of truth.");
    append("");
    append("local function __me_graph_only(node_id, opcode)");
    append("    error(\"Unsupported generated graph node \" .. opcode .. \" (\" .. node_id .. \")\")");
    append("end");
    append("");

    std::map<std::string, std::string> variableNames;
    std::set<std::string> usedNames;
    for (const auto& variable : graph.value("variables", json::array()))
    {
        const std::string original = variable.value("name", "");
        std::string generated = SafeIdentifier(original);
        const std::string base = generated;
        unsigned collision = 2;
        while (usedNames.contains(generated))
        {
            generated = base + "_" + std::to_string(collision++);
        }
        usedNames.insert(generated);
        variableNames[original] = generated;
        append("local " + generated + " = " + LuaLiteral(variable.value("default", json{})));
    }
    if (!variableNames.empty())
    {
        append("");
    }

    std::vector<std::pair<std::string, std::uint32_t>> events(
        compiled.eventEntries.begin(), compiled.eventEntries.end());
    std::sort(events.begin(), events.end());

    for (const auto& [eventName, entry] : events)
    {
        append("function " + SafeIdentifier(eventName) + "(entity, dt)");
        std::set<std::uint32_t> visited;
        std::vector<std::uint32_t> pending{ entry };
        while (!pending.empty())
        {
            const auto index = pending.back();
            pending.pop_back();
            if (index >= compiled.instructions.size() || !visited.insert(index).second)
            {
                continue;
            }
            const auto& instruction = compiled.instructions[index];
            const std::string indent = "    ";
            append(indent + "-- node-id: " + instruction.nodeGuid);
            result.sourceMap.push_back({ lines.size(), instruction.nodeGuid, {} });
            result.emittedNodeGuids.push_back(instruction.nodeGuid);
            const auto& inputs = instruction.inputs;
            const std::string opcode = instruction.opcode;
            if (VisualNodeRegistry::Find(opcode) != nullptr && VisualNodeRegistry::Find(opcode)->event)
            {
                append(indent + "-- lifecycle entry");
            }
            else if (opcode == "Debug.Log" || opcode == "Debug.Warning")
            {
                append(indent + "print(" + LuaLiteral(inputs.value("message", json{})) + ")");
            }
            else if (opcode == "Debug.Error")
            {
                append(indent + "error(" + LuaLiteral(inputs.value("message", json{})) + ")");
            }
            else if (opcode == "Data.SetVariable")
            {
                const std::string variable = inputs.value("name", inputs.value("variable", ""));
                const auto found = variableNames.find(variable);
                if (found == variableNames.end())
                {
                    result.warnings.push_back("Uninitialised variable at node " + instruction.nodeGuid);
                    append(indent + "__me_graph_only(" + LuaLiteral(instruction.nodeGuid) +
                        ", \"Data.SetVariable\")");
                }
                else
                {
                    append(indent + found->second + " = " + LuaLiteral(inputs.value("value", json{})));
                }
            }
            else if (opcode == "Entity.SetTransform")
            {
                const auto value = inputs.value("position", json::array({ 0.0, 0.0, 0.0 }));
                append(indent + "Transform.SetPosition(entity, " + LuaLiteral(value.is_array() && value.size() > 0 ? value[0] : json(0.0)) +
                    ", " + LuaLiteral(value.is_array() && value.size() > 1 ? value[1] : json(0.0)) + ", " +
                    LuaLiteral(value.is_array() && value.size() > 2 ? value[2] : json(0.0)) + ")");
            }
            else if (opcode == "Entity.Translate" || opcode == "Entity.Rotate")
            {
                const auto value = inputs.value(opcode == "Entity.Rotate" ? "rotation" : "delta",
                    json::array({ 0.0, 0.0, 0.0 }));
                const std::string api = opcode == "Entity.Rotate" ? "Transform.Rotate" : "Transform.Translate";
                if (ScriptApiRegistry::Find(api) == nullptr)
                {
                    result.warnings.push_back("Scripting metadata is missing " + api);
                }
                append(indent + api + "(entity, " + LuaLiteral(value.is_array() && value.size() > 0 ? value[0] : json(0.0)) + ", " +
                    LuaLiteral(value.is_array() && value.size() > 1 ? value[1] : json(0.0)) + ", " + LuaLiteral(value.is_array() && value.size() > 2 ? value[2] : json(0.0)) + ")");
            }
            else if (opcode == "Event.Publish")
            {
                append(indent + "Graph.Publish(" + LuaLiteral(inputs.value("name", json{})) +
                    ", " + LuaLiteral(inputs.value("payload", json{})) + ")");
            }
            else if (opcode == "Scene.Load")
            {
                append(indent + "Scene.LoadByName(" + LuaLiteral(inputs.value("scene", json{})) + ")");
            }
            else if (opcode == "Function.Return")
            {
                append(indent + "return");
            }
            else if (!VisualNodeRegistry::Find(opcode)->event)
            {
                result.warnings.push_back("Compatibility shim emitted for " + opcode +
                    " at node " + instruction.nodeGuid);
                append(indent + "__me_graph_only(" + LuaLiteral(instruction.nodeGuid) +
                    ", " + LuaLiteral(opcode) + ")");
            }
            for (auto next = instruction.next.rbegin(); next != instruction.next.rend(); ++next)
            {
                pending.push_back(*next);
            }
        }
        append("end");
        append("");
    }

    std::ostringstream source;
    for (const auto& line : lines)
    {
        source << line << '\n';
    }
    result.source = source.str();
    result.success = true;
    return result;
}

bool VisualGraphLuaTranslator::WriteNewProjectAsset(const std::filesystem::path& projectRoot,
    const std::filesystem::path& projectRelativePath, const VisualLuaTranslation& translation,
    std::string& error)
{
    if (!translation.success || projectRoot.empty() || projectRelativePath.empty() ||
        projectRelativePath.is_absolute() || projectRelativePath.extension() != ".lua")
    {
        error = "Generated Lua requires a successful translation and a relative .lua path";
        return false;
    }
    for (const auto& part : projectRelativePath)
    {
        if (part == "..")
        {
            error = "Generated Lua path escapes the project";
            return false;
        }
    }
    std::error_code ec;
    const auto root = std::filesystem::weakly_canonical(projectRoot, ec);
    if (ec)
    {
        error = "Project root cannot be resolved";
        return false;
    }
    const auto output = std::filesystem::weakly_canonical(
        root / projectRelativePath.parent_path(), ec) / projectRelativePath.filename();
    if (ec || !IsWithin(output, root))
    {
        error = "Generated Lua path escapes the project";
        return false;
    }
    if (std::filesystem::exists(output))
    {
        error = "Generated Lua is a new asset and will not overwrite an existing file";
        return false;
    }
    std::filesystem::create_directories(output.parent_path(), ec);
    if (ec)
    {
        error = "Generated Lua directory could not be created";
        return false;
    }
    std::ofstream file(output, std::ios::binary | std::ios::trunc);
    if (!file)
    {
        error = "Generated Lua asset could not be written";
        return false;
    }
    file.write(translation.source.data(), static_cast<std::streamsize>(translation.source.size()));
    if (!file.good())
    {
        error = "Generated Lua asset write failed";
        return false;
    }
    error.clear();
    return true;
}
