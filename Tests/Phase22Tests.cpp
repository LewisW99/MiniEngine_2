#include "Phase22Tests.h"
#include "MiniTest.h"

#include "../Engine/Editor/Design/VisualGraphEditorModel.h"
#include "../Engine/Scripting/VisualGraphLanguage.h"
#include "../Engine/Scripting/VisualGraphSemantics.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <unordered_set>

namespace
{
    nlohmann::json BaseGraph(const std::string& guid)
    {
        return {
            { "format", "MiniEngineVisualGraph" },
            { "version", 2 },
            { "guid", guid },
            { "kind", "EntityBehaviour" },
            { "variables", nlohmann::json::array() },
            { "functions", nlohmann::json::array() },
            { "nodes", nlohmann::json::array() },
            { "links", nlohmann::json::array() }
        };
    }

    bool HasDiagnostic(const CompiledVisualGraph& graph, const std::string& code)
    {
        return std::any_of(graph.diagnostics.begin(), graph.diagnostics.end(),
            [&](const auto& diagnostic) { return diagnostic.code == code; });
    }
}

bool RunPhase22VisualGraphSemanticsTests()
{
    MiniTestSuite tests;
    tests.Add("Symbol index covers all graph-wide symbol kinds", [] {
        auto graph = BaseGraph("phase22-symbols");
        graph["variables"].push_back({ { "name", "speed" }, { "default", 1.0 } });
        graph["functions"].push_back({ { "guid", "function-a" }, { "name", "Move" },
            { "nodes", nlohmann::json::array() }, { "links", nlohmann::json::array() } });
        graph["nodes"] = nlohmann::json::array({
            { { "guid", "begin" }, { "type", "Event.Custom" }, { "event", "Ready" } },
            { { "guid", "call" }, { "type", "Function.Call" },
                { "inputs", { { "function", "Move" }, { "variable", "speed" },
                    { "componentField", "Transform.position" },
                    { "assetPath", "Assets/Meshes/box.mesh" },
                    { "graphPath", "Assets/Graphs/Shared.vgraph" } } } }
        });
        const auto symbols = VisualGraphSymbolIndex::Build(graph).Symbols();
        for (const auto kind : { VisualGraphSymbolKind::Event, VisualGraphSymbolKind::Variable,
            VisualGraphSymbolKind::Function, VisualGraphSymbolKind::ComponentField,
            VisualGraphSymbolKind::AssetReference, VisualGraphSymbolKind::CrossGraphCall })
        {
            MiniRequire(std::any_of(symbols.begin(), symbols.end(),
                [&](const auto& symbol) { return symbol.kind == kind; }),
                "symbol kind was not indexed");
        }
    });
    tests.Add("Rename preview applies as exactly one undo transaction", [] {
        VisualGraphEditorModel model;
        auto graph = BaseGraph("phase22-rename");
        graph["variables"].push_back({ { "name", "speed" }, { "default", 2.0 } });
        graph["nodes"].push_back({ { "guid", "begin" }, { "type", "Event.BeginPlay" } });
        graph["nodes"].push_back({ { "guid", "set" }, { "type", "Data.SetVariable" },
            { "inputs", { { "variable", "speed" }, { "value", 3.0 } } } });
        model.Load(std::move(graph));
        const auto preview = model.PreviewRename(VisualGraphSymbolKind::Variable, "speed", "moveSpeed");
        MiniRequire(preview.references.size() == 2, "rename preview omitted declaration or reference");
        std::string error;
        MiniRequire(model.ApplyRename(VisualGraphSymbolKind::Variable, preview, error),
            "rename was not applied");
        MiniRequire(model.UndoDepth() == 1, "rename did not create exactly one undo transaction");
        MiniRequire(model.Document()["variables"][0].value("name", "") == "moveSpeed",
            "declaration was not renamed");
        MiniRequire(model.Undo() && model.Document()["variables"][0].value("name", "") == "speed",
            "rename could not be undone atomically");
    });
    tests.Add("Extract and inline preserve typed boundaries with stable remapped IDs", [] {
        VisualGraphEditorModel model;
        auto graph = BaseGraph("phase22-refactor");
        graph["nodes"] = nlohmann::json::array({
            { { "guid", "begin" }, { "type", "Event.BeginPlay" } },
            { { "guid", "one" }, { "type", "Debug.Log" }, { "inputs", { { "message", "one" } } } },
            { { "guid", "two" }, { "type", "Debug.Log" }, { "inputs", { { "message", "two" } } } },
            { { "guid", "tail" }, { "type", "Entity.Translate" },
                { "inputs", { { "delta", { 1.0, 0.0, 0.0 } } } } }
        });
        graph["links"] = nlohmann::json::array({
            { { "guid", "entry" }, { "fromNode", "begin" }, { "toNode", "one" },
                { "kind", "Exec" }, { "fromType", "Exec" }, { "toType", "Exec" } },
            { { "guid", "middle" }, { "fromNode", "one" }, { "toNode", "two" },
                { "kind", "Exec" }, { "fromType", "Exec" }, { "toType", "Exec" } },
            { { "guid", "exit" }, { "fromNode", "two" }, { "toNode", "tail" },
                { "kind", "Exec" }, { "fromType", "Exec" }, { "toType", "Exec" } }
        });
        model.Load(std::move(graph));
        model.Select("one", false);
        model.Select("two", true);
        std::string callGuid;
        std::string error;
        bool extracted = false;
        try { extracted = model.ExtractSelectionToFunction("LogPair", callGuid, error); }
        catch (const std::exception& exception) { throw std::runtime_error(std::string("extract: ") + exception.what()); }
        MiniRequire(extracted, "selection extraction failed");
        MiniRequire(model.Document()["functions"][0]["inputs"].size() == 1 &&
            model.Document()["functions"][0]["outputs"].size() == 1,
            "typed extract boundary was not recorded");
        bool inlined = false;
        try { inlined = model.InlineFunctionCall(callGuid, error); }
        catch (const std::exception& exception) { throw std::runtime_error(std::string("inline: ") + exception.what()); }
        if (!inlined) throw std::runtime_error("function inline failed: " + error);
        MiniRequire(model.FindNode(callGuid) == nullptr, "call node survived inline");
        MiniRequire(model.FindNode(callGuid + "-inline-one") != nullptr &&
            model.FindNode(callGuid + "-inline-two") != nullptr,
            "inline IDs were not deterministically remapped");
        CompiledVisualGraph compiled;
        try { compiled = VisualGraphCompiler::Compile(model.Document(), true); }
        catch (const std::exception& exception) { throw std::runtime_error(std::string("compile: ") + exception.what()); }
        MiniRequire(!HasDiagnostic(compiled, "VG009"), "refactored graph has an unknown node");
        MiniRequire(model.UndoDepth() == 2, "extract and inline were not one transaction each");
    });
    tests.Add("Diagnostics cover missing events, impossible branches, values, cycles, and budgets", [] {
        auto graph = BaseGraph("phase22-diagnostics");
        graph["instructionBudget"] = 0;
        graph["nodes"] = nlohmann::json::array({
            { { "guid", "branch" }, { "type", "Flow.Branch" },
                { "inputs", { { "condition", true }, { "source", { { "variable", "missing" } } } } } }
        });
        graph["links"].push_back({ { "guid", "cycle" }, { "fromNode", "branch" },
            { "toNode", "branch" }, { "kind", "Exec" } });
        const auto compiled = VisualGraphCompiler::Compile(graph, true);
        MiniRequire(HasDiagnostic(compiled, "VG018"), "missing-event diagnostic was absent");
        MiniRequire(HasDiagnostic(compiled, "VG019"), "impossible-branch diagnostic was absent");
        MiniRequire(HasDiagnostic(compiled, "VG020"), "uninitialised-value diagnostic was absent");
        MiniRequire(HasDiagnostic(compiled, "VG021"), "budget diagnostic was absent");
        MiniRequire(HasDiagnostic(compiled, "VG015") || HasDiagnostic(compiled, "VG014"),
            "cycle/dead-path diagnostic was absent");
    });
    tests.Add("Lua generation is deterministic, metadata-backed, mapped, and explicit about shims", [] {
        auto graph = BaseGraph("phase22-lua-v1");
        graph["variables"] = nlohmann::json::array({
            { { "name", "end" }, { "default", 1.0 } },
            { { "name", "end!" }, { "default", 2.0 } }
        });
        graph["nodes"] = nlohmann::json::array({
            { { "guid", "begin" }, { "type", "Event.BeginPlay" } },
            { { "guid", "move" }, { "type", "Entity.Translate" },
                { "inputs", { { "delta", { 1.0, 2.0, 3.0 } } } } },
            { { "guid", "delay" }, { "type", "Flow.Delay" },
                { "inputs", { { "seconds", 0.5 } } } }
        });
        graph["links"] = nlohmann::json::array({
            { { "guid", "a" }, { "fromNode", "begin" }, { "toNode", "move" }, { "kind", "Exec" } },
            { { "guid", "b" }, { "fromNode", "move" }, { "toNode", "delay" }, { "kind", "Exec" } }
        });
        const auto first = VisualGraphLuaTranslator::Translate(graph);
        const auto second = VisualGraphLuaTranslator::Translate(graph);
        MiniRequire(first.success && first.source == second.source,
            "unchanged graph did not produce byte-identical Lua");
        MiniRequire(first.source.find("function OnStart(entity, dt)") != std::string::npos &&
            first.source.find("Transform.Translate(entity, 1, 2, 3)") != std::string::npos,
            "supported graph semantics were not translated through the shared API metadata");
        MiniRequire(first.source.find("__me_graph_only(\"delay\", \"Flow.Delay\")") != std::string::npos &&
            !first.warnings.empty(), "unsupported semantics did not emit a tested compatibility shim");
        const auto mapped = first.NodeForLine(first.sourceMap.back().line);
        MiniRequire(mapped == "delay", "Lua error line did not map back to its graph node");
        MiniRequire(first.emittedNodeGuids.size() == 3 &&
            first.emittedNodeGuids[0] == "begin" && first.emittedNodeGuids[1] == "move",
            "versioned conformance operation order differs from graph IR");
    });
    tests.Add("Generated Lua writes only a new confined project-relative asset", [] {
        const auto root = std::filesystem::temp_directory_path() / "MiniEnginePhase22Tests";
        std::error_code ec;
        std::filesystem::remove_all(root, ec);
        std::filesystem::create_directories(root, ec);
        VisualLuaTranslation translation;
        translation.success = true;
        translation.source = "-- generated\n";
        std::string error;
        MiniRequire(VisualGraphLuaTranslator::WriteNewProjectAsset(
            root, "Assets/Scripts/Generated.lua", translation, error),
            "confined generated asset was not written");
        MiniRequire(!VisualGraphLuaTranslator::WriteNewProjectAsset(
            root, "Assets/Scripts/Generated.lua", translation, error),
            "existing Lua asset was overwritten");
        MiniRequire(!VisualGraphLuaTranslator::WriteNewProjectAsset(
            root, "../escape.lua", translation, error),
            "generated Lua escaped the project root");
        std::filesystem::remove_all(root, ec);
    });
    return tests.Run();
}
