#include "Phase30Tests.h"
#include "MiniTest.h"

#include "../Engine/Editor/Gameplay/MediaUIWorkflow.h"

#include <algorithm>

bool RunPhase30MediaUIWorkflowTests()
{
    MiniTestSuite tests;
    tests.Add("Audio mixer exposes buses, meters, limits, and silent platform fallback", [] {
        AudioSystem audio;
        audio.SetVoiceLimit(12);
        audio.SetBusVolume(AudioBus::Music, 0.4f);
        const auto buses = MiniEngine::MediaUIWorkflow::InspectMixer(audio, { 0.8f, 0.5f });
        const auto counters = audio.GetCounters();
        MiniRequire(buses.size() == 6 && buses[1].volume == 0.4f &&
            buses.front().peak == 0.8f && buses.front().voiceLimit == 12,
            "mixer inspection omitted bus, meter, or voice-limit state");
        MiniRequire(MiniEngine::MediaUIWorkflow::PlatformFallbackDiagnostic(counters).find("silent fallback") != std::string::npos,
            "headless audio state did not explain its platform fallback");
        audio.Shutdown();
        audio.Shutdown();
    });
    tests.Add("Spatial audio preview resolves attenuation handles deterministically", [] {
        AudioSourceComponent source;
        source.spatial = true;
        source.minDistance = 2.0f;
        source.maxDistance = 10.0f;
        const auto inside = MiniEngine::MediaUIWorkflow::PreviewSpatialAudio(
            source, { 6, 0, 0 }, { 0, 0, 0 });
        const auto outside = MiniEngine::MediaUIWorkflow::PreviewSpatialAudio(
            source, { 20, 0, 0 }, { 0, 0, 0 });
        MiniRequire(inside.insideRange && inside.attenuation > 0.0f && inside.attenuation < 1.0f &&
            !outside.insideRange && outside.attenuation == 0.0f,
            "spatial preview did not match authored attenuation handles");
    });
    tests.Add("Dialogue graph validates localization, links, and Lua or graph events", [] {
        DialogueDocument document;
        document.id = "intro";
        document.entryId = 1;
        document.entries = {
            { 1, "Guide", "intro.hello", "Welcome", 2, { "Dialogue.Advance", GameplayEventTarget::Lua, "OnDialogueAdvance" } },
            { 2, "Player", "intro.reply", "Ready", 0, { "Dialogue.Complete", GameplayEventTarget::VisualGraph, "DialogueComplete" } }
        };
        MiniRequire(document.Validate().empty(), "valid dialogue graph was rejected");
        DialogueDocument loaded;
        std::string error;
        MiniRequire(DialogueDocument::FromJson(document.ToJson(), loaded, error) &&
            loaded.entries.size() == 2 && loaded.entries[1].event.handler == "DialogueComplete",
            "dialogue lifecycle serialization lost graph/event data");
        document.entries[1].localizationKey = "intro.hello";
        MiniRequire(!document.Validate().empty(), "duplicate localization key was accepted");
    });
    tests.Add("Shared event picker searches audio dialogue UI Lua and visual events", [] {
        const std::vector<GameplayEventBinding> events{
            { "Audio.MusicEnded", GameplayEventTarget::Engine, {} },
            { "Dialogue.Advance", GameplayEventTarget::Lua, "OnAdvance" },
            { "UI.PlayClicked", GameplayEventTarget::VisualGraph, "PlayClicked" },
            { "Broken", GameplayEventTarget::Lua, {} }
        };
        const auto result = MiniEngine::MediaUIWorkflow::SearchEvents(events, "play");
        MiniRequire(result.size() == 1 && result.front().eventName == "UI.PlayClicked",
            "shared event picker search returned invalid or unrelated events");
    });
    tests.Add("Runtime UI hierarchy reports safe-area and low-end budget pressure", [] {
        RuntimeUIComponent canvas;
        canvas.isCanvasRoot = true;
        canvas.type = RuntimeUIElementType::Canvas;
        canvas.canvasId = "HUD";
        RuntimeUIComponent button;
        button.type = RuntimeUIElementType::Button;
        button.canvasId = "HUD";
        button.text = "Play";
        button.offsetX = 0.0f;
        button.offsetY = 0.0f;
        button.width = 300.0f;
        button.height = 100.0f;
        const std::vector<RuntimeUIElement> elements{
            { Entity{ 1, 1 }, canvas, {} }, { Entity{ 2, 1 }, button, {} }
        };
        MediaUIBudget budget;
        budget.visibleUiElements = 1;
        budget.uiVertices = 3;
        const auto view = MiniEngine::MediaUIWorkflow::InspectRuntimeUI(
            elements, 1920, 1080, { 80, 40, 80, 40 }, budget);
        MiniRequire(view.hierarchy.size() == 2 && !view.insideBudget && !view.diagnostics.empty(),
            "runtime UI authoring view omitted safe-area or budget diagnostics");
    });
    tests.Add("Runtime UI style assets serialize with bounded validation", [] {
        RuntimeUIStyleAsset style;
        style.id = "menu";
        const auto json = MiniEngine::MediaUIWorkflow::SerializeStyle(style);
        RuntimeUIStyleAsset loaded;
        std::string error;
        MiniRequire(MiniEngine::MediaUIWorkflow::DeserializeStyle(json, loaded, error) &&
            loaded.id == "menu", "runtime UI style failed to round-trip");
        auto malformed = json;
        malformed["normal"] = nlohmann::json::array({ 1, 2 });
        MiniRequire(!MiniEngine::MediaUIWorkflow::DeserializeStyle(malformed, loaded, error),
            "malformed style color was accepted");
    });
    tests.Add("Low-end audio and UI budgets are conservative and visible", [] {
        const auto potato = ResolveMediaUIBudget(QualityPreset::Potato);
        const auto high = ResolveMediaUIBudget(QualityPreset::High);
        MiniRequire(potato.audioVoices == 12 && potato.streamedVoices < high.streamedVoices &&
            potato.visibleUiElements < high.visibleUiElements && potato.uiVertices < high.uiVertices,
            "media/UI quality budgets do not scale by hardware profile");
    });
    return tests.Run();
}

