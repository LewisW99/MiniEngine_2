#include "Phase23Tests.h"
#include "MiniTest.h"

#include "../Engine/Editor/Scripting/LuaAuthoringWorkspace.h"

#include <algorithm>
#include <string>

bool RunPhase23LuaAuthoringTests()
{
    MiniTestSuite tests;
    tests.Add("Lua authoring completion, outline, hover, references, and diagnostics are document-aware", [] {
        MiniEngine::LuaAuthoringWorkspace workspace;
        std::string error;
        const std::string source =
            "function OnStart(entity)\n"
            "    State.speed = 2\n"
            "    Transform.SetP\n"
            "end\n";
        MiniRequire(workspace.Open("Assets/Scripts/Movement.lua", source, error), "project Lua did not open");
        const auto cursor = source.find("Transform.SetP") + std::string("Transform.SetP").size();
        MiniRequire(workspace.FocusedApiQuery(cursor) == "Transform.SetP", "incomplete member did not focus API search");
        const auto completions = workspace.Complete(cursor);
        MiniRequire(std::any_of(completions.begin(), completions.end(), [](const auto& item) {
            return item.qualifiedName == "Transform.SetPosition" && item.graphCallable;
        }), "typed API completion was missing");
        MiniRequire(workspace.Outline().size() == 1 && workspace.Outline()[0].name == "OnStart",
            "document outline did not index the lifecycle callback");
        MiniRequire(workspace.HoverDocumentation("Transform.SetPosition").find("Set world position") != std::string::npos,
            "hover did not use shared API metadata");
        MiniRequire(workspace.FindReferences("State.speed").size() == 1, "reference search missed State field");
        const auto diagnostics = workspace.Diagnose();
        MiniRequire(std::all_of(diagnostics.begin(), diagnostics.end(), [&](const auto& diagnostic) {
            return diagnostic.projectRelativePath == "Assets/Scripts/Movement.lua" &&
                diagnostic.documentVersion == workspace.Version();
        }), "diagnostics were not tied to the current project document version");
        MiniRequire(!workspace.Open("../outside.lua", source, error), "Lua document escaped the project root");
    });
    tests.Add("Lua refactors are previewed and stale edits are rejected atomically", [] {
        MiniEngine::LuaAuthoringWorkspace workspace;
        std::string error;
        MiniRequire(workspace.Open("Assets/Scripts/Refactor.lua",
            "function OnStart(entity)\n    Transform.SetPosition(entity, 0, 0, 0)\n    local p = \"Assets/Old.mesh\"\nend\n", error),
            "refactor fixture did not open");
        const auto apiPreview = workspace.PreviewApiRename("Transform.SetPosition", "Transform.Translate");
        MiniRequire(apiPreview.edits.size() == 1 && workspace.ApplyRefactor(apiPreview, error), "API rename was not applied atomically");
        MiniRequire(!workspace.ApplyRefactor(apiPreview, error) && error.find("stale") != std::string::npos,
            "stale refactor preview was accepted");
        const auto assetPreview = workspace.PreviewAssetPathRename("Assets/Old.mesh", "Assets/New.mesh");
        MiniRequire(assetPreview.edits.size() == 1 && workspace.ApplyRefactor(assetPreview, error),
            "quoted asset reference rename failed");
        MiniRequire(workspace.Text().find("Assets/New.mesh") != std::string::npos, "asset path did not change");
        MiniRequire(workspace.Format().find("    Transform.Translate") != std::string::npos,
            "repository formatter did not apply configured indentation");
    });
    tests.Add("Debugger commands respect budgets, preserve entity context, and stop safely", [] {
        MiniEngine::LuaAuthoringWorkspace workspace;
        std::string error;
        MiniRequire(workspace.Open("Assets/Scripts/Debug.lua", "function OnUpdate(entity, dt)\nend\n", error),
            "debug fixture did not open");
        workspace.SetBreakpoint({ "Assets/Scripts/Debug.lua", 1, "State.health < 1", true });
        workspace.SetWatch("State.health", "0");
        const Entity entity{ 7, 2 };
        MiniRequire(workspace.Pause(entity, "conditional breakpoint", 3, { "OnUpdate", "Tick" },
            { { "dt", "0.016" } }), "debugger did not pause");
        MiniRequire(workspace.DebuggerCommand(MiniEngine::LuaDebuggerCommand::StepInto, 2), "step did not consume budget");
        MiniRequire(!workspace.DebuggerCommand(MiniEngine::LuaDebuggerCommand::StepOver, 2),
            "debugger exceeded its instruction budget");
        MiniRequire(workspace.Debugger().entity == entity && workspace.Debugger().callStack.size() == 2 &&
            workspace.Debugger().locals.at("dt") == "0.016" && workspace.Debugger().watches.at("State.health") == "0",
            "debugger snapshot lost entity, stack, locals, or watches");
        workspace.ShutdownDebugger();
        MiniRequire(!workspace.Debugger().paused && workspace.Debugger().shutdown &&
            !workspace.Pause(entity, "late callback", 10), "shutdown race accepted a late pause");
    });
    tests.Add("Hot reload explicitly preserves, resets, or rejects state", [] {
        MiniEngine::LuaAuthoringWorkspace workspace;
        std::string error;
        MiniRequire(workspace.Open("Assets/Scripts/Reload.lua",
            "function OnStart(entity)\n    State.score = 1\nend\n", error), "reload fixture did not open");
        MiniRequire(workspace.PreviewHotReload(
            "function OnStart(entity)\n    State.score = 2\nend\n").disposition == MiniEngine::LuaReloadDisposition::PreserveState,
            "compatible reload did not preserve state");
        MiniRequire(workspace.PreviewHotReload(
            "function OnStart(entity)\n    State.lives = 3\nend\n").disposition == MiniEngine::LuaReloadDisposition::ResetState,
            "state contract change did not require reset");
        MiniRequire(workspace.PreviewHotReload(
            "function OnStart(entity)\n    os.execute('bad')\n").disposition == MiniEngine::LuaReloadDisposition::Reject,
            "invalid or unsafe replacement was not rejected");
    });
    tests.Add("Graph and Lua contracts share lifecycle, state, and generated error navigation", [] {
        MiniEngine::LuaAuthoringWorkspace workspace;
        std::string error;
        MiniRequire(workspace.Open("Assets/Scripts/Interop.lua",
            "function OnStart(entity)\n    State.speed = 1\nend\nfunction OnUpdate(entity, dt)\nend\n", error),
            "interop fixture did not open");
        nlohmann::json graph = {
            { "variables", nlohmann::json::array({ { { "name", "speed" } } }) },
            { "functions", nlohmann::json::array() },
            { "nodes", nlohmann::json::array({
                { { "guid", "begin" }, { "type", "Event.Custom" }, { "event", "OnStart" } },
                { { "guid", "hit" }, { "type", "Event.Custom" }, { "event", "OnHit" } }
            }) },
            { "links", nlohmann::json::array() }
        };
        const auto contract = workspace.CompareGraphContract(graph);
        MiniRequire(contract.sharedEvents.size() == 1 && contract.sharedEvents[0] == "OnStart",
            "shared lifecycle contract was not detected");
        MiniRequire(contract.graphOnlyEvents.size() == 1 && contract.graphOnlyEvents[0] == "OnHit",
            "graph-only event was not reported");
        MiniRequire(contract.sharedVariables.size() == 1 && contract.sharedVariables[0] == "speed",
            "shared State variable was not reported");
        VisualLuaTranslation translation;
        translation.sourceMap.push_back({ 12, "graph-node-guid", "exec-pin" });
        const auto navigation = workspace.NavigateError(12, &translation);
        MiniRequire(navigation.projectRelativePath == "Assets/Scripts/Interop.lua" &&
            navigation.graphNodeGuid == "graph-node-guid", "generated Lua error did not map to its graph node");
        const auto capabilities = workspace.Capabilities(false);
        MiniRequire(std::none_of(capabilities.begin(), capabilities.end(), [](const auto& capability) {
            return (capability.name == "File system" || capability.name == "Processes") && capability.enabled;
        }), "sandbox capability view exposed unsafe defaults");
    });
    return tests.Run();
}
