#include "Phase18To20Tests.h"
#include "MiniTest.h"

#include "../Engine/Editor/Commands/EditorCommandRegistry.h"
#include "../Engine/Editor/Search/EditorSearch.h"
#include "../Engine/Editor/Search/EditorSearchBuildQueue.h"
#include "../Engine/Editor/Workspace/EditorPanelRegistry.h"
#include "../Engine/Editor/Design/VisualGraphEditorModel.h"
#include "../Engine/Scripting/VisualGraphLanguage.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <unordered_set>
#include <vector>

bool RunPhase18CertificationFoundationTests()
{
    MiniTestSuite tests;
    tests.Add("External certification plan matches the pending RC checklist", [] {
        std::ifstream planInput("Config/rc-certification-plan.json");
        std::ifstream checklistInput("Config/rc-external-evidence.json");
        const auto plan = nlohmann::json::parse(planInput, nullptr, false);
        const auto checklist = nlohmann::json::parse(checklistInput, nullptr, false);
        MiniRequire(plan.value("format", "") == "MiniEngineRcCertificationPlan",
            "external certification plan is missing");
        MiniRequire(checklist.value("format", "") == "MiniEngineRcExternalEvidence",
            "external evidence checklist is missing");
        std::unordered_set<std::string> requirementIds;
        for (const auto& requirement : plan["requirements"])
        {
            MiniRequire(requirement.contains("description"), "certification requirement has no description");
            requirementIds.insert(requirement.value("id", ""));
        }
        for (const auto& [id, status] : checklist["items"].items())
        {
            MiniRequire(requirementIds.contains(id), "pending checklist ID is absent from the certification plan");
            MiniRequire(status == "pending", "checked-in external evidence fabricates a pass");
        }
        MiniRequire(requirementIds.size() == checklist["items"].size(),
            "certification plan and checklist do not contain the same requirements");
        MiniRequire(plan["policy"].value("syntheticEvidenceAllowed", true) == false,
            "synthetic certification evidence is allowed");
    });
    tests.Add("Phase 18 evidence tools are repository-owned and reproducible", [] {
        for (const char* path : {
            "tools/new-rc-external-evidence.ps1",
            "tools/validate-rc-external-evidence.ps1",
            "tools/run-phase18-certification-preflight.ps1" })
        {
            MiniRequire(std::filesystem::is_regular_file(path), path);
        }
    });
    return tests.Run();
}

bool RunPhase19EditorOwnershipTests()
{
    MiniTestSuite tests;
    tests.Add("Typed editor command IDs replace deterministically", [] {
        MiniEngine::EditorCommandRegistry registry;
        int calls = 0;
        MiniRequire(registry.Register({ "scene.save", "Save", "Scene", {}, "Ctrl+S", {},
            [&] { ++calls; }, 0 }), "valid command was rejected");
        MiniRequire(registry.Register({ "scene.save", "Save Scene", "Scene", {}, "Ctrl+S", {},
            [&] { calls += 2; }, 0 }), "replacement command was rejected");
        MiniRequire(registry.Commands().size() == 1, "duplicate command ID was retained");
        MiniRequire(registry.Execute("scene.save"), "registered command did not execute");
        MiniRequire(calls == 2, "replacement command action did not run");
        MiniRequire(!registry.Execute("missing"), "missing command executed");
    });
    tests.Add("Disabled editor commands cannot execute", [] {
        MiniEngine::EditorCommandRegistry registry;
        bool called = false;
        registry.Register({ "play.toggle", "Toggle Play", "Play", {}, "F5",
            [] { return false; }, [&] { called = true; }, 0 });
        MiniRequire(!registry.Execute("play.toggle"), "disabled command executed");
        MiniRequire(!called, "disabled command invoked its action");
    });
    tests.Add("Editor shell and command ownership are split from the coordinator", [] {
        MiniRequire(std::filesystem::is_regular_file("Demo/Editor/EditorShell.cpp"),
            "editor shell translation unit is missing");
        MiniRequire(std::filesystem::is_regular_file("Demo/Editor/EditorCommands.cpp"),
            "editor command translation unit is missing");
    });
    return tests.Run();
}

bool RunPhase20UniversalSearchTests()
{
    MiniTestSuite tests;
    tests.Add("Search ranks exact, prefix, acronym, keyword, and context matches", [] {
        MiniEngine::EditorSearchIndex index;
        index.Upsert({ "node.branch", "nodes", "Flow Branch", "Visual", { "conditional" },
            { "visual-node", "compatible-pin" }, 0, 0, false });
        index.Upsert({ "node.begin-play", "nodes", "Begin Play", "Events", { "startup" },
            { "visual-node", "event" }, 0, 0, false });
        index.Upsert({ "command.build", "commands", "Build Project", "Project", { "package" },
            { "command-palette" }, 0, 0, false });

        auto exact = index.Search({ "Flow Branch", { "compatible-pin" }, {}, 10 });
        MiniRequire(!exact.empty() && exact.front().item.id == "node.branch",
            "exact/context result was not ranked first");
        MiniRequire(!exact.front().reasons.empty() &&
            exact.front().reasons.front() == MiniEngine::EditorSearchReason::Exact,
            "exact match reason was not exposed");

        const auto acronym = index.Search({ "bp", { "visual-node" }, {}, 10 });
        MiniRequire(!acronym.empty() && acronym.front().item.id == "node.begin-play",
            "acronym result was not found");
        const auto keyword = index.Search({ "package", {}, {}, 10 });
        MiniRequire(!keyword.empty() && keyword.front().item.id == "command.build",
            "keyword result was not found");
    });
    tests.Add("Search supports project-owner replacement and compatible-ID filtering", [] {
        MiniEngine::EditorSearchIndex index;
        index.ReplaceOwner("project-a", {
            { "a", "", "Alpha", "", {}, {}, 0, 0, false },
            { "b", "", "Beta", "", {}, {}, 0, 0, false } });
        index.ReplaceOwner("project-a", {
            { "c", "", "Gamma", "", {}, {}, 0, 0, false } });
        MiniRequire(index.Size() == 1, "stale owner entries survived replacement");
        MiniEngine::EditorSearchQuery query;
        query.allowedIds.insert("c");
        MiniRequire(index.Search(query).size() == 1, "allowed-ID filter removed a compatible result");
        query.allowedIds.clear();
        query.allowedIds.insert("missing");
        MiniRequire(index.Search(query).empty(), "allowed-ID filter returned an incompatible result");
        MiniRequire(index.RemoveOwner("project-a") == 1 && index.Size() == 0,
            "project-owned index entries were not released");
    });
    tests.Add("Search rejects stale generations and observes cancellation", [] {
        MiniEngine::EditorSearchIndex index;
        index.SetGeneration(7);
        index.Upsert({ "current", "project", "Current Item", "", {}, {}, 0, 0, false });
        MiniEngine::EditorSearchQuery stale;
        stale.expectedGeneration = 6;
        MiniRequire(index.Search(stale).empty(), "stale index generation returned results");
        MiniEngine::EditorSearchQuery cancelled;
        cancelled.expectedGeneration = 7;
        cancelled.cancellationRequested = [] { return true; };
        MiniRequire(index.Search(cancelled).empty(), "cancelled search returned results");
    });
    tests.Add("Search session buffers non-ASCII input and consumes focus once", [] {
        MiniEngine::EditorSearchSession session;
        session.Open("Cré");
        session.BufferText("er Ω");
        MiniRequire(session.Query() == "Créer Ω", "UTF-8 buffered search text was corrupted");
        MiniRequire(session.ConsumeFocusRequest(), "opening search did not request focus");
        MiniRequire(!session.ConsumeFocusRequest(), "search repeatedly stole focus");
        session.Close();
        MiniRequire(!session.IsOpen(), "closed search session remained open");
    });
    tests.Add("Ten-thousand-item search stays inside the automated local budget", [] {
        MiniEngine::EditorSearchIndex index;
        for (int item = 0; item < 10000; ++item)
        {
            index.Upsert({ "asset." + std::to_string(item), "assets",
                "Environment Texture " + std::to_string(item), "Assets",
                { "texture", "environment" }, { "asset-browser" }, 0, 0, false });
        }
        const auto start = std::chrono::steady_clock::now();
        const auto results = index.Search({ "Environment Texture 9999", { "asset-browser" }, {}, 100 });
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - start).count();
        MiniRequire(!results.empty() && results.front().item.id == "asset.9999",
            "large-index search returned the wrong first result");
#ifdef NDEBUG
        MiniRequire(elapsed < 50, "Release search exceeded the 50 ms local automated budget");
#else
        MiniRequire(elapsed < 500, "Debug search exceeded the 500 ms diagnostic budget");
#endif
    });
    return tests.Run();
}


bool RunPhase21VisualGraphInteractionTests()
{
    MiniTestSuite tests;
    tests.Add("Panel registry preserves stable IDs and reset behavior", [] {
        MiniEngine::EditorPanelRegistry panels;
        MiniRequire(panels.Register({ "scene", "Scene", "scene-viewport", true }),
            "scene panel registration failed");
        MiniRequire(panels.Register({ "assets", "Assets", "asset-browser", false }),
            "asset panel registration failed");
        MiniRequire(!panels.Register({ "scene", "Duplicate", "other", true }),
            "duplicate panel ID was accepted");
        panels.CloseAll();
        MiniRequire(!panels.IsOpen("scene") && !panels.IsOpen("assets"),
            "close-all did not close registered panels");
        panels.OpenAll();
        MiniRequire(panels.IsOpen("scene") && panels.IsOpen("assets"),
            "open-all did not open registered panels");
        panels.ResetDefaults();
        MiniRequire(panels.IsOpen("scene") && !panels.IsOpen("assets"),
            "panel defaults were not restored");
    });
    tests.Add("Incremental search publication is atomic, cancellable, and paged", [] {
        MiniEngine::EditorSearchIndex index;
        index.ReplaceOwner("project", {{ "old", "project", "Old", "Assets", {}, {}, 0, 0, false }});
        MiniEngine::EditorSearchBuildQueue queue;
        std::vector<MiniEngine::EditorSearchItem> items;
        for (int value = 0; value < 12; ++value)
        {
            items.push_back({ "item." + std::to_string(value), "project",
                "Item " + std::to_string(value), "Assets", {}, {}, 0, 0, false });
        }
        queue.Queue("project", std::move(items), 2);
        MiniRequire(!queue.Tick(index, 5) && index.Size() == 1,
            "partial index build leaked incomplete results");
        MiniRequire(!queue.Tick(index, 5) && queue.Processed() == 10,
            "incremental index did not respect its item budget");
        MiniRequire(queue.Tick(index, 5) && index.Size() == 12 && index.Generation() == 2,
            "completed index was not published atomically");
        MiniEngine::EditorSearchQuery page; page.maximumResults = 4; page.resultOffset = 4;
        MiniRequire(index.Search(page).size() == 4, "search result paging failed");
        MiniRequire(index.ApproximateMemoryBytes() > sizeof(index),
            "search memory accounting did not include indexed content");
        queue.Queue("project", {{ "cancelled", "project", "Cancelled", "", {}, {}, 0, 0, false }}, 3);
        queue.Cancel();
        MiniRequire(!queue.Tick(index) && index.Size() == 12,
            "cancelled build replaced the live index");
        index.RemoveOwner("project");
        MiniRequire(index.Size() == 0, "project search entries were not released");
    });
    tests.Add("Graph transactions validate links and remap copied IDs", [] {
        VisualGraphEditorModel graph;
        graph.Load({{ "format", "MiniEngineVisualGraph" }, { "version", 2 },
            { "guid", "phase21-transactions" }, { "nodes", nlohmann::json::array() },
            { "links", nlohmann::json::array() }});
        MiniRequire(graph.BeginTransaction("Create chain"), "graph transaction did not begin");
        MiniRequire(graph.AddNode("begin", "Event.BeginPlay", 0.0f, 0.0f), "event node failed");
        MiniRequire(graph.AddNode("set", "Entity.SetTransform", 300.0f, 0.0f), "action node failed");
        MiniRequire(graph.Link("execution", "begin", "set"), "valid execution link failed");
        MiniRequire(graph.CommitTransaction() && graph.UndoDepth() == 1,
            "multi-step graph edit did not create one undo record");
        MiniRequire(!graph.Link("bad", "begin", "set", "Data", "String", "Vec3", "Result", "Vector"),
            "invalid typed connection was persisted");
        MiniRequire(graph.AddNode("other", "Event.Tick", 0.0f, 180.0f), "second event failed");
        MiniRequire(!graph.Link("duplicate-input", "other", "set"),
            "second connection to a single input was persisted");
        graph.Select("begin", false); graph.Select("set", true);
        const auto copied = graph.CopySelection();
        MiniRequire(copied["nodes"].size() == 2 && copied["links"].size() == 1,
            "copy did not include the selected internal link");
        MiniRequire(graph.Paste(copied, "-paste") && graph.FindNode("begin-paste") != nullptr &&
            graph.FindNode("set-paste") != nullptr, "paste did not remap stable node IDs");
        const auto pastedLink = std::find_if(graph.Document()["links"].begin(), graph.Document()["links"].end(),
            [](const auto& link) { return link.value("fromNode", "") == "begin-paste"; });
        MiniRequire(pastedLink != graph.Document()["links"].end() &&
            pastedLink->value("toNode", "") == "set-paste", "pasted link endpoints were not remapped");
        MiniRequire(graph.AddNode("replacement-target", "Debug.Log", 600.0f, 0.0f) &&
            graph.ReconnectLink("execution", "begin", "replacement-target", "Exec", "Exec", "Then", "Exec"),
            "valid link reconnection failed");
        MiniRequire(graph.ReplaceNode("replacement-target", "Flow.Branch") &&
            std::none_of(graph.Document()["links"].begin(), graph.Document()["links"].end(),
                [](const auto& link) { return link.value("toNode", "") == "replacement-target"; }),
            "node replacement retained potentially invalid links");
    });
    tests.Add("Graph groups move contents, collapse safely, and cull large documents", [] {
        VisualGraphEditorModel graph;
        graph.Load({{ "format", "MiniEngineVisualGraph" }, { "version", 2 },
            { "guid", "phase21-groups" }, { "nodes", nlohmann::json::array() },
            { "links", nlohmann::json::array() }});
        MiniRequire(graph.AddNode("inside", "Debug.Log", 40.0f, 60.0f), "group child failed");
        MiniRequire(graph.AddComment("group", "Gameplay", 0.0f, 0.0f, 500.0f, 300.0f) &&
            graph.SetCommentKind("group", "group"), "graph group failed");
        MiniRequire(graph.MoveComment("group", 100.0f, 80.0f), "group move failed");
        const auto position = graph.FindNode("inside")->at("editor").at("position");
        MiniRequire(position[0].get<float>() == 140.0f && position[1].get<float>() == 140.0f,
            "group movement did not move contained nodes");
        MiniRequire(graph.SetCommentCollapsed("group", true) &&
            graph.IsNodeHiddenByCollapsedGroup("inside"), "collapsed group did not hide its contents");
        MiniRequire(graph.BeginTransaction("Stress graph"), "stress transaction failed");
        for (int index = 0; index < 2000; ++index)
        {
            MiniRequire(graph.AddNode("stress-" + std::to_string(index), "Debug.Log",
                2000.0f + static_cast<float>((index % 50) * 260),
                2000.0f + static_cast<float>((index / 50) * 150)), "stress node failed");
        }
        MiniRequire(graph.CommitTransaction(), "stress graph transaction failed");
        const auto started = std::chrono::steady_clock::now();
        const auto visible = graph.VisibleNodeGuids({ 1900.0f, 1900.0f, 3300.0f, 2800.0f }, 0.0f);
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - started).count();
        MiniRequire(!visible.empty() && visible.size() < 200,
            "large graph culling did not limit work to visible nodes");
#ifdef NDEBUG
        MiniRequire(elapsed < 50, "2,000-node Release culling exceeded 50 ms");
#else
        MiniRequire(elapsed < 250, "2,000-node Debug culling exceeded 250 ms");
#endif
    });
    tests.Add("Keyboard node workflow compiles through the existing versioned IR", [] {
        MiniEngine::EditorSearchIndex search;
        search.Upsert({ "visual.Event.BeginPlay", "visual", "Begin Play", "Events",
            { "start" }, { "visual-node", "event" }, 0, 0, false });
        search.Upsert({ "visual.Entity.SetTransform", "visual", "Set Position (Transform)", "Entity",
            { "position" }, { "visual-node", "accepts:Exec" }, 0, 0, false });
        search.Upsert({ "visual.Event.Tick", "visual", "Tick", "Events",
            { "update" }, { "visual-node", "event" }, 0, 0, false });
        search.Upsert({ "visual.Entity.Rotate", "visual", "Rotate", "Entity",
            { "rotation", "turn" }, { "visual-node", "accepts:Exec" }, 0, 0, false });
        MiniRequire(search.Search({ "begin", { "visual-node" }, {}, 1 }).front().item.id ==
            "visual.Event.BeginPlay", "keyboard search did not resolve Begin Play");
        MiniRequire(search.Search({ "set pos", { "visual-node" }, {}, 1 }).front().item.id ==
            "visual.Entity.SetTransform", "keyboard search did not resolve Set Transform");
        nlohmann::json authoring = {{ "format", "MiniEngineVisualGraph" }, { "version", 2 },
            { "guid", "phase21-keyboard" }, { "nodes", nlohmann::json::array({
                {{ "guid", "begin" }, { "type", "Event.BeginPlay" }},
                {{ "guid", "set" }, { "type", "Entity.SetTransform" }},
                {{ "guid", "tick" }, { "type", "Event.Tick" }},
                {{ "guid", "rotate" }, { "type", "Entity.Rotate" }} }) },
            { "links", nlohmann::json::array({
                {{ "guid", "l1" }, { "fromNode", "begin" }, { "toNode", "set" }, { "kind", "Exec" }},
                {{ "guid", "l2" }, { "fromNode", "tick" }, { "toNode", "rotate" }, { "kind", "Exec" }} }) }};
        for (const char* eventType : { "Event.BeginPlay", "Event.Tick", "Event.FixedTick",
            "Event.CollisionEnter", "Event.CollisionStay", "Event.CollisionExit",
            "Event.TriggerEnter", "Event.TriggerStay", "Event.TriggerExit", "Event.InputAction",
            "Event.SceneLoaded", "Event.UI", "Event.Animation", "Event.Dialogue", "Event.Custom" })
        {
            MiniRequire(VisualNodeRegistry::Find(eventType) != nullptr, "first-class event node is missing");
        }
        const auto compiled = VisualGraphCompiler::Compile(authoring);
        MiniRequire(compiled.bytecodeVersion == CompiledVisualGraph::CurrentBytecodeVersion &&
            compiled.eventEntries.contains("OnStart") && compiled.eventEntries.contains("OnUpdate"),
            "keyboard-authored graph did not compile through the existing versioned IR");
        MiniRequire(std::none_of(compiled.diagnostics.begin(), compiled.diagnostics.end(),
            [](const auto& diagnostic) { return diagnostic.severity == VisualDiagnosticSeverity::Error; }),
            "keyboard-authored graph produced compiler errors");
    });
    return tests.Run();
}
