#pragma once

#include "../Components/AudioSourceComponent.h"
#include "../Components/RuntimeUIComponent.h"
#include "../Math/MathTypes.h"
#include "../Scalability/Scalability.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <unordered_set>
#include <vector>
#include <nlohmann/json.hpp>

enum class GameplayEventTarget
{
    Engine = 0,
    Lua,
    VisualGraph
};

struct GameplayEventBinding
{
    std::string eventName;
    GameplayEventTarget target = GameplayEventTarget::Engine;
    std::string handler;

    [[nodiscard]] bool IsValid() const
    {
        return !eventName.empty() && (target == GameplayEventTarget::Engine || !handler.empty());
    }
};

struct AudioBusAuthoringState
{
    AudioBus bus = AudioBus::Master;
    std::string name{ "Master" };
    float volume = 1.0f;
    float peak = 0.0f;
    float rms = 0.0f;
    std::size_t activeVoices = 0;
    std::size_t voiceLimit = 32;
    bool muted = false;
    bool paused = false;
};

struct SpatialAudioPreview
{
    float distance = 0.0f;
    float attenuation = 1.0f;
    bool insideRange = true;
    std::string diagnostic;
};

struct DialogueAuthoringEntry
{
    std::uint32_t id = 0;
    std::string speaker;
    std::string localizationKey;
    std::string previewText;
    std::uint32_t nextId = 0;
    GameplayEventBinding event;
};

struct DialogueDocument
{
    std::string id{ "dialogue" };
    std::uint32_t entryId = 0;
    std::vector<DialogueAuthoringEntry> entries;

    [[nodiscard]] std::vector<std::string> Validate() const
    {
        std::vector<std::string> errors;
        std::unordered_set<std::uint32_t> ids;
        std::unordered_set<std::string> keys;
        for (const auto& entry : entries)
        {
            if (entry.id == 0 || !ids.insert(entry.id).second)
                errors.emplace_back("Dialogue entry IDs must be unique and non-zero.");
            if (entry.localizationKey.empty() || !keys.insert(entry.localizationKey).second)
                errors.emplace_back("Dialogue localization keys must be unique and non-empty.");
            if (entry.nextId != 0 && std::none_of(entries.begin(), entries.end(),
                [&](const auto& candidate) { return candidate.id == entry.nextId; }))
                errors.emplace_back("Dialogue next-entry link is missing.");
            if (!entry.event.eventName.empty() && !entry.event.IsValid())
                errors.emplace_back("Dialogue event binding is incomplete.");
        }
        if (entryId != 0 && ids.find(entryId) == ids.end())
            errors.emplace_back("Dialogue entry point is missing.");
        return errors;
    }

    [[nodiscard]] nlohmann::json ToJson() const
    {
        nlohmann::json list = nlohmann::json::array();
        for (const auto& entry : entries)
        {
            list.push_back({
                { "id", entry.id }, { "speaker", entry.speaker },
                { "localizationKey", entry.localizationKey }, { "previewText", entry.previewText },
                { "nextId", entry.nextId },
                { "event", {
                    { "name", entry.event.eventName },
                    { "target", static_cast<int>(entry.event.target) },
                    { "handler", entry.event.handler }
                } }
            });
        }
        return {
            { "format", "MiniEngineDialogue" }, { "version", 1 },
            { "id", id }, { "entryId", entryId }, { "entries", std::move(list) }
        };
    }

    static bool FromJson(const nlohmann::json& input, DialogueDocument& output, std::string& error)
    {
        if (!input.is_object() || input.value("format", std::string{}) != "MiniEngineDialogue" ||
            input.value("version", 0) != 1 || !input.contains("entries") || !input["entries"].is_array() ||
            input["entries"].size() > 100'000)
        {
            error = "Unsupported or unbounded dialogue document.";
            return false;
        }
        DialogueDocument parsed;
        parsed.id = input.value("id", std::string{});
        parsed.entryId = input.value("entryId", 0u);
        for (const auto& value : input["entries"])
        {
            if (!value.is_object()) { error = "Dialogue entry must be an object."; return false; }
            DialogueAuthoringEntry entry;
            entry.id = value.value("id", 0u);
            entry.speaker = value.value("speaker", std::string{});
            entry.localizationKey = value.value("localizationKey", std::string{});
            entry.previewText = value.value("previewText", std::string{});
            entry.nextId = value.value("nextId", 0u);
            if (value.contains("event") && value["event"].is_object())
            {
                entry.event.eventName = value["event"].value("name", std::string{});
                const int target = std::clamp(value["event"].value("target", 0), 0, 2);
                entry.event.target = static_cast<GameplayEventTarget>(target);
                entry.event.handler = value["event"].value("handler", std::string{});
            }
            parsed.entries.push_back(std::move(entry));
        }
        const auto errors = parsed.Validate();
        if (!errors.empty()) { error = errors.front(); return false; }
        output = std::move(parsed);
        error.clear();
        return true;
    }
};

struct RuntimeUIStyleAsset
{
    std::string id{ "default" };
    RuntimeUIColor normal{ 0.24f, 0.44f, 0.76f, 1.0f };
    RuntimeUIColor hovered{ 0.30f, 0.52f, 0.86f, 1.0f };
    RuntimeUIColor pressed{ 0.16f, 0.28f, 0.48f, 1.0f };
    RuntimeUIColor text{ 1.0f, 1.0f, 1.0f, 1.0f };
    float padding = 8.0f;
};

struct RuntimeUISafeArea
{
    float left = 0.0f;
    float top = 0.0f;
    float right = 0.0f;
    float bottom = 0.0f;
};

struct MediaUIBudget
{
    std::size_t audioVoices = 12;
    std::size_t streamedVoices = 2;
    std::size_t visibleUiElements = 128;
    std::size_t uiVertices = 2048;
};

inline MediaUIBudget ResolveMediaUIBudget(const QualityPreset preset)
{
    const auto quality = ScalabilityResolver::Budgets(preset);
    MediaUIBudget result;
    result.audioVoices = static_cast<std::size_t>(std::max(quality.audioVoices, 1));
    switch (preset)
    {
    case QualityPreset::Potato: result.streamedVoices = 2; result.visibleUiElements = 128; result.uiVertices = 2048; break;
    case QualityPreset::Low: result.streamedVoices = 4; result.visibleUiElements = 256; result.uiVertices = 4096; break;
    case QualityPreset::High: result.streamedVoices = 12; result.visibleUiElements = 1024; result.uiVertices = 16'384; break;
    case QualityPreset::Ultra: result.streamedVoices = 16; result.visibleUiElements = 2048; result.uiVertices = 32'768; break;
    default: result.streamedVoices = 8; result.visibleUiElements = 512; result.uiVertices = 8192; break;
    }
    return result;
}

