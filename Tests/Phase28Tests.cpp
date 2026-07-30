#include "Phase28Tests.h"
#include "MiniTest.h"

#include "../Engine/Editor/Animation/AnimationWorkflow.h"
#include "../Engine/Serialization/AnimationSerialization.h"
#include "../Engine/Systems/AnimationSystem.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace
{
    TransformAnimationClip Clip(const std::string& name, const float end)
    {
        TransformAnimationClip clip;
        clip.name = name;
        clip.duration = 2.0f;
        clip.positionKeys = { { 0.0f, { 0, 0, 0 } }, { 2.0f, { end, 0, 0 } } };
        clip.rotationKeys = { { 0.0f, { 0, 0, 0 } }, { 2.0f, { 0, 90, 0 } } };
        clip.scaleKeys = { { 0.0f, { 1, 1, 1 } }, { 2.0f, { 2, 2, 2 } } };
        return clip;
    }

    AnimationComponent Fixture()
    {
        AnimationComponent animation;
        animation.states = { { "Idle", Clip("Idle", 0.0f), true, 1.0f }, { "Run", Clip("Run", 10.0f), true, 1.0f } };
        animation.currentState = "Idle";
        animation.clip = animation.states[0].clip;
        animation.parameters["speed"] = 1.0f;
        return animation;
    }
}

bool RunPhase28AnimationWorkflowTests()
{
    MiniTestSuite tests;
    tests.Add("Clip trim, speed, loop, markers, and root-motion path are validated", [] {
        MiniEngine::AnimationWorkflow workflow;
        workflow.Load(Fixture());
        std::string error;
        MiniRequire(workflow.ConfigureClip({ "Run", 0.25f, 1.75f, 1.5f, false }, error),
            "valid clip authoring was rejected");
        MiniRequire(!workflow.ConfigureClip({ "Run", 1.5f, 0.5f, 1.0f, true }, error),
            "invalid reversed trim was accepted");
        MiniRequire(workflow.AddEventMarker({ "Footstep", 0.5f, "OnFootstep", "Assets/Audio/step.wav", false }, error),
            "valid animation marker was rejected");
        const auto path = workflow.RootMotionPath("Run", 5);
        const auto& authoredState = workflow.Document().states[1];
        const auto serialized = AnimationSerialization::WriteAdvanced(workflow.Document());
        AnimationComponent restored;
        AnimationSerialization::ReadAdvanced(serialized, restored);
        MiniRequire(path.size() == 5 && path.front().x > 0.0f && path.back().x < 10.0f &&
            authoredState.trimStart == 0.25f && authoredState.trimEnd == 1.75f &&
            restored.states[1].trimStart == 0.25f && restored.states[1].trimEnd == 1.75f,
            "trimmed clip authoring was not evaluated and serialized consistently");
    });
    tests.Add("Retarget diagnostics report unmapped target/source bones and invalid tracks", [] {
        auto animation = Fixture();
        animation.skeleton = { { "Root", -1 }, { "Hip", 0 } };
        SkeletalAnimationClip clip;
        clip.name = "Run";
        clip.tracks = { { "Hip" }, { "Ghost" } };
        animation.skeletalClips = { clip };
        MiniEngine::AnimationWorkflow workflow;
        workflow.Load(std::move(animation));
        const auto diagnostics = workflow.DiagnoseRetarget({ "Root", "Spine" });
        MiniRequire(std::any_of(diagnostics.begin(), diagnostics.end(), [](const auto& value) { return value.bone == "Hip" && value.severity == "Error"; }) &&
            std::any_of(diagnostics.begin(), diagnostics.end(), [](const auto& value) { return value.bone == "Spine" && value.severity == "Warning"; }) &&
            std::any_of(diagnostics.begin(), diagnostics.end(), [](const auto& value) { return value.bone == "Ghost"; }),
            "retarget diagnostics omitted source, target, or track problems");
    });
    tests.Add("State graph search, typed transition pins, priority, interruption, and serialization are stable", [] {
        MiniEngine::AnimationWorkflow workflow;
        workflow.Load(Fixture());
        const auto search = workflow.SearchStates("ru");
        MiniRequire(search.size() == 1 && search[0].stateName == "Run" && search[0].rank == 10,
            "state search did not focus/rank the prefix match");
        std::string error;
        AnimationTransition transition{ "Idle", "Run", "speed", 0.5f, 0.2f, true };
        transition.priority = 10;
        transition.canInterrupt = false;
        MiniRequire(workflow.ConnectTransition(transition, error), "valid transition pin connection failed");
        const auto visualization = workflow.VisualizeTransitions();
        MiniRequire(visualization.size() == 1 && visualization[0].active && visualization[0].priority == 10 &&
            !visualization[0].canInterrupt && visualization[0].explanation.find("blend") != std::string::npos,
            "transition priority/interruption visualization was incomplete");
        const auto serialized = AnimationSerialization::WriteAdvanced(workflow.Document());
        AnimationComponent restored;
        AnimationSerialization::ReadAdvanced(serialized, restored);
        MiniRequire(restored.transitions.size() == 1 && restored.transitions[0].priority == 10 &&
            !restored.transitions[0].canInterrupt, "transition priority/interruption did not serialize");
    });
    tests.Add("Non-interruptible active transitions block replacement until their blend completes", [] {
        auto animation = Fixture();
        AnimationTransition enterRun{ "Idle", "Run", "speed", 0.5f, 0.5f, true };
        enterRun.priority = 10;
        enterRun.canInterrupt = false;
        AnimationTransition returnIdle{ "Run", "Idle", "return", 0.5f, 0.1f, true };
        returnIdle.priority = 100;
        animation.transitions = { enterRun, returnIdle };
        animation.parameters["return"] = 1.0f;
        MiniRequire(AnimationSystem::Play(animation, "Idle"), "interruption fixture could not start Idle");
        EntityManager entities(2);
        ComponentManager components;
        components.RegisterComponent<TransformComponent>("TransformComponent");
        components.RegisterComponent<AnimationComponent>("AnimationComponent");
        const Entity entity = entities.CreateEntity();
        components.AddComponent(entity, TransformComponent{});
        components.AddComponent(entity, animation);
        AnimationSystem::Update(entities, components, 0.05f);
        auto& running = components.GetComponent<AnimationComponent>(entity);
        MiniRequire(running.currentState == "Run" && !running.activeTransitionCanInterrupt,
            "highest-priority entry transition did not become the active non-interruptible blend");
        AnimationSystem::Update(entities, components, 0.05f);
        MiniRequire(running.currentState == "Run", "active non-interruptible blend was replaced early");
        running.crossFadeTime = running.crossFadeDuration;
        AnimationSystem::Update(entities, components, 0.01f);
        MiniRequire(running.currentState == "Idle", "eligible transition did not run after the protected blend completed");
    });    tests.Add("Blend-tree weights are normalized and respond to live parameter values", [] {
        const auto middle = MiniEngine::AnimationWorkflow::EvaluateBlendTree(
            { { "Idle", 0.0f }, { "Walk", 0.5f }, { "Run", 1.0f } }, 0.75f);
        float total = 0.0f;
        for (const auto& value : middle) total += value.weight;
        MiniRequire(middle.size() == 3 && std::abs(total - 1.0f) < 0.0001f &&
            middle[1].weight == 0.5f && middle[2].weight == 0.5f,
            "blend-tree interpolation was not normalized");
    });
    tests.Add("Editor preview and runtime use the same clip evaluation contract", [] {
        MiniEngine::AnimationWorkflow workflow;
        workflow.Load(Fixture());
        std::string error;
        MiniRequire(workflow.ConfigureClip({ "Run", 0.25f, 1.75f, 1.5f, true }, error),
            "shared sampler fixture rejected trim authoring");
        const auto preview = workflow.PreviewSample("Run", 0.5f);
        const auto runtime = AnimationSystem::SampleClip(Clip("Run", 10.0f), 1.0f);
        auto playback = workflow.Document();
        MiniRequire(AnimationSystem::Play(playback, "Run") && playback.playbackStart == 0.25f &&
            playback.playbackEnd == 1.75f && playback.currentTime == playback.playbackStart,
            "runtime did not adopt authored trim boundaries");
        MiniRequire(std::abs(preview.position.x - runtime.position.x) < 0.0001f &&
            std::abs(preview.rotation.y - runtime.rotation.y) < 0.0001f &&
            std::abs(preview.scale.x - runtime.scale.x) < 0.0001f,
            "animation preview diverged from the runtime sampler");
    });
    tests.Add("Runtime inspection exposes state, blend, events, root motion, and bone palette", [] {
        auto animation = Fixture();
        animation.previousState = "Run";
        animation.currentTime = 1.0f;
        animation.crossFadeDuration = 2.0f;
        animation.crossFadeTime = 0.5f;
        animation.events = { { "Footstep", 0.5f, "OnFootstep", {}, true } };
        animation.bonePalette.resize(12, Mat4::Identity());
        MiniEngine::AnimationWorkflow workflow;
        workflow.Load(std::move(animation));
        const auto snapshot = workflow.InspectRuntime();
        MiniRequire(snapshot.currentState == "Idle" && snapshot.previousState == "Run" &&
            std::abs(snapshot.normalizedTime - 0.5f) < 0.0001f && std::abs(snapshot.crossFadeWeight - 0.25f) < 0.0001f &&
            snapshot.firedEvents == std::vector<std::string>{ "Footstep" } && snapshot.boneCount == 12,
            "runtime animation snapshot omitted observable state");
    });
    tests.Add("Animation markers generate matching Lua and visual graph insertion contracts", [] {
        MiniEngine::AnimationWorkflow workflow;
        workflow.Load(Fixture());
        const auto insertion = workflow.CreateEventInsertion({ "Land", 1.0f, "OnLand", {}, false });
        MiniRequire(insertion.luaFunction == "OnLand" && insertion.luaSnippet.find("function OnLand") != std::string::npos &&
            insertion.graphNode["type"] == "Event.Animation" && insertion.graphNode["event"] == "Land",
            "Lua/graph marker insertion contracts diverged");
    });
    tests.Add("Reimport refreshes clips while preserving state-machine authoring", [] {
        auto animation = Fixture();
        animation.states[1].speed = 2.0f;
        animation.states[1].loop = false;
        animation.states[1].trimStart = 0.25f;
        animation.states[1].trimEnd = 1.75f;
        animation.transitions = { { "Idle", "Run", "speed", 0.5f, 0.2f, true } };
        animation.events = { { "Footstep", 0.5f, "OnFootstep", {}, false } };
        MiniEngine::AnimationWorkflow workflow;
        workflow.Load(std::move(animation));
        auto refreshedIdle = Clip("Idle", 1.0f);
        auto refreshedRun = Clip("Run", 20.0f);
        const auto result = workflow.ReimportPreservingAuthoring({ refreshedIdle, refreshedRun }, {}, {});
        MiniRequire(result.success && result.refreshedStates == 2 && workflow.Document().states[1].speed == 2.0f &&
            !workflow.Document().states[1].loop && workflow.Document().states[1].trimStart == 0.25f &&
            workflow.Document().states[1].trimEnd == 1.75f &&
            workflow.Document().states[1].clip.positionKeys.back().value.x == 20.0f &&
            workflow.Document().transitions.size() == 1 && workflow.Document().events.size() == 1,
            "reimport destroyed state-machine authoring or failed to refresh imported clip data");
    });
    tests.Add("CPU/GPU skinning budgets scale monotonically by quality tier", [] {
        const auto low = MiniEngine::AnimationWorkflow::ResolveSkinningBudget(RenderQualityTier::Low, true);
        const auto balanced = MiniEngine::AnimationWorkflow::ResolveSkinningBudget(RenderQualityTier::Balanced, true);
        const auto ultra = MiniEngine::AnimationWorkflow::ResolveSkinningBudget(RenderQualityTier::Ultra, true);
        const auto cpu = MiniEngine::AnimationWorkflow::ResolveSkinningBudget(RenderQualityTier::Ultra, false);
        MiniRequire(low.gpuSkinning && low.maximumVisibleSkinnedMeshes < balanced.maximumVisibleSkinnedMeshes &&
            balanced.maximumVisibleSkinnedMeshes < ultra.maximumVisibleSkinnedMeshes && !cpu.gpuSkinning &&
            cpu.maximumBonesPerMesh < ultra.maximumBonesPerMesh, "skinning budgets do not scale by tier/capability");
    });
    return tests.Run();
}
