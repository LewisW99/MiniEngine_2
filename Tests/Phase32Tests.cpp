#include "Phase32Tests.h"
#include "MiniTest.h"

#include "../Engine/Editor/Play/PlayModeWorkflow.h"

#include <filesystem>

bool RunPhase32PlayModeWorkflowTests()
{
    MiniTestSuite tests;
    tests.Add("Play mode exposes pause, frame step, fixed step, timescale, and event pause", [] {
        MiniEngine::PlayModeWorkflow workflow;
        workflow.Begin("project", "Scenes/Main.scene", { { "entities", nlohmann::json::array() } });
        workflow.SetTimeScale(0.5f);
        MiniRequire(workflow.State() == MiniEngine::PlaySessionState::Playing &&
            workflow.ResolveSimulationDelta(0.02f) == 0.01f, "playing state did not apply timescale");
        workflow.Pause();
        MiniRequire(workflow.ResolveSimulationDelta(0.02f) == 0.0f, "paused state advanced simulation");
        workflow.RequestStep(MiniEngine::PlayStepKind::Fixed);
        MiniRequire(workflow.State() == MiniEngine::PlaySessionState::Stepping &&
            workflow.ResolveSimulationDelta(0.02f) > 0.008f &&
            workflow.State() == MiniEngine::PlaySessionState::Paused,
            "fixed-step request did not advance exactly once");
        workflow.SetEventsPaused(true);
        MiniRequire(!workflow.RecordReplayEvent({ 1, "input", "Jump", true }),
            "event pause still recorded replay input");
    });
    tests.Add("Apply-play-changes previews diffs and rejects project or prefab boundary crossings", [] {
        MiniEngine::PlayModeWorkflow workflow;
        const nlohmann::json edit{
            { "entities", nlohmann::json::array({
                { { "name", "Player" }, { "health", 100 }, { "prefab", { { "source", "Player.prefab" } } } },
                { { "name", "WorldState" }, { "counter", 1 } }
            }) }
        };
        nlohmann::json runtime = edit;
        runtime["entities"][0]["health"] = 80;
        runtime["entities"][0]["prefab"]["source"] = "Other.prefab";
        runtime["entities"][1]["counter"] = 2;
        workflow.Begin("project", "Scenes/Main.scene", edit);
        workflow.RequestStop(MiniEngine::PlayChangePolicy::ApplySelected, runtime);
        MiniRequire(workflow.Changes().size() == 3, "play-change diff omitted a changed field");
        MiniRequire(!workflow.ValidateApplyBoundary("other", "Scenes/Main.scene"),
            "play changes crossed a project boundary");
        MiniRequire(!workflow.ValidateApplyBoundary("project", "Scenes/Main.scene"),
            "prefab-owned play changes were silently accepted");
        for (std::size_t index = 0; index < workflow.Changes().size(); ++index)
            if (workflow.Changes()[index].crossesPrefabBoundary) workflow.SetChangeSelected(index, false);
        MiniRequire(static_cast<bool>(workflow.ValidateApplyBoundary("project", "Scenes/Main.scene")),
            "safe selected field changes were rejected");
        MiniRequire(workflow.BuildAppliedSnapshot()["entities"][0]["health"] == 100 &&
            workflow.BuildAppliedSnapshot()["entities"][0]["prefab"]["source"] == "Player.prefab" &&
            workflow.BuildAppliedSnapshot()["entities"][1]["counter"] == 2,
            "selected apply changed prefab-owned data");
    });
    tests.Add("Replay documents are deterministic, bounded, versioned, and project-relative", [] {
        MiniEngine::PlayModeWorkflow workflow;
        workflow.Begin("replay-project", "Scenes/Main.scene", nlohmann::json::object());
        MiniRequire(workflow.RecordReplayEvent({ 4, "input", "MoveForward", 1.0 }) &&
            workflow.RecordReplayEvent({ 4, "event", "TriggerEnter", "door" }) &&
            !workflow.RecordReplayEvent({ 3, "input", "Jump", true }),
            "replay accepted nondeterministic event ordering");
        const MiniEngine::ReplayDocument replay = workflow.BuildReplay();
        const auto parsed = MiniEngine::ReplayDocument::FromJson(replay.ToJson());
        MiniRequire(parsed && parsed.Value().events.size() == 2 &&
            parsed.Value().fixedTicksPerSecond == 60, "replay roundtrip lost versioned events");
        const auto root = std::filesystem::temp_directory_path() / "MiniEnginePhase32Replay";
        std::filesystem::create_directories(root);
        MiniRequire(static_cast<bool>(replay.SaveProjectRelative(root, "Replays/test.mereplay")),
            "project-relative replay save failed");
        MiniRequire(!replay.SaveProjectRelative(root, "../escape.mereplay"),
            "replay escaped the project root");
        std::error_code error;
        std::filesystem::remove_all(root, error);
    });
    tests.Add("Timeline correlations remain bounded and preserve profiler/script links", [] {
        MiniEngine::PlayModeWorkflow workflow;
        workflow.Begin("project", "Scenes/Main.scene", nlohmann::json::object());
        workflow.AppendTimelineEvent({
            0, 1.0, "player", "Transform", "Moved", "Gameplay/Movement",
            "Assets/Scripts/Player.lua", 42
        });
        const auto& event = workflow.Timeline().front();
        MiniRequire(event.sequence == 1 && event.cpuZone == "Gameplay/Movement" &&
            event.scriptPath == "Assets/Scripts/Player.lua" && event.scriptLine == 42,
            "timeline event lost profiler or script correlation");
    });
    tests.Add("Recovery offers reject absolute paths and lifecycle survives 100 cycles", [] {
        MiniEngine::RecoveryOffer offer{
            "project", "Scenes/Main.scene", ".mini/recovery/Main-autosave.scene",
            "autosave", "2026-07-29T00:00:00Z"
        };
        MiniRequire(static_cast<bool>(MiniEngine::RecoveryOffer::FromJson(offer.ToJson())),
            "project-relative recovery offer was rejected");
        nlohmann::json unsafe = offer.ToJson();
        unsafe["snapshotPath"] = "C:/Users/Lewis/Main.scene";
        MiniRequire(!MiniEngine::RecoveryOffer::FromJson(unsafe),
            "absolute recovery path was accepted");
        MiniRequire(MiniEngine::PlayModeWorkflow::RunLifecycleCertification(100),
            "100-cycle play-mode certification failed");
    });
    return tests.Run();
}
