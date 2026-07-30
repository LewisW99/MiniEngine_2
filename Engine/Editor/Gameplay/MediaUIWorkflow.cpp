#include "MediaUIWorkflow.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>

namespace
{
    std::string Lower(std::string value)
    {
        std::transform(value.begin(), value.end(), value.begin(),
            [](const unsigned char character) { return static_cast<char>(std::tolower(character)); });
        return value;
    }
}

namespace MiniEngine
{
    std::vector<AudioBusAuthoringState> MediaUIWorkflow::InspectMixer(
        const AudioSystem& audio, const std::vector<float>& peaks)
    {
        constexpr std::array<const char*, 6> names{ "Master", "Music", "SFX", "UI", "Ambience", "Voice" };
        const auto counters = audio.GetCounters();
        std::vector<AudioBusAuthoringState> result;
        result.reserve(names.size());
        for (std::size_t index = 0; index < names.size(); ++index)
        {
            AudioBusAuthoringState state;
            state.bus = static_cast<AudioBus>(index);
            state.name = names[index];
            state.volume = audio.GetBusVolume(state.bus);
            state.peak = index < peaks.size() ? std::clamp(peaks[index], 0.0f, 1.0f) : 0.0f;
            state.rms = std::sqrt(state.peak * state.peak * 0.5f);
            state.activeVoices = index == 0 ? counters.activeVoices : 0;
            state.voiceLimit = counters.voiceLimit;
            result.push_back(std::move(state));
        }
        return result;
    }

    std::string MediaUIWorkflow::PlatformFallbackDiagnostic(const AudioSystem::Counters& counters)
    {
        if (counters.deviceReady) return "Default platform audio device is ready.";
        if (counters.deviceRestarts > 0)
            return "Audio device is unavailable after restart; runtime remains alive with silent fallback.";
        return "Audio device is unavailable; runtime uses the silent fallback until a device appears.";
    }

    SpatialAudioPreview MediaUIWorkflow::PreviewSpatialAudio(
        const AudioSourceComponent& source, const Vec3& sourcePosition, const Vec3& listenerPosition)
    {
        SpatialAudioPreview result;
        const float dx = sourcePosition.x - listenerPosition.x;
        const float dy = sourcePosition.y - listenerPosition.y;
        const float dz = sourcePosition.z - listenerPosition.z;
        result.distance = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (!source.spatial)
        {
            result.diagnostic = "2D source bypasses distance attenuation.";
            return result;
        }
        const float minimum = std::max(source.minDistance, 0.01f);
        const float maximum = std::max(source.maxDistance, minimum);
        result.insideRange = result.distance <= maximum;
        result.attenuation = result.distance <= minimum ? 1.0f :
            result.distance >= maximum ? 0.0f :
            1.0f - (result.distance - minimum) / (maximum - minimum);
        result.diagnostic = result.insideRange
            ? "Listener is inside the authored attenuation range."
            : "Listener is outside the maximum attenuation handle.";
        return result;
    }

    std::vector<std::string> MediaUIWorkflow::ValidateDialogue(const DialogueDocument& document)
    {
        return document.Validate();
    }

    std::vector<GameplayEventBinding> MediaUIWorkflow::SearchEvents(
        const std::vector<GameplayEventBinding>& events, const std::string& query)
    {
        const std::string needle = Lower(query);
        std::vector<GameplayEventBinding> result;
        for (const auto& event : events)
        {
            if (!event.IsValid()) continue;
            if (needle.empty() || Lower(event.eventName).find(needle) != std::string::npos ||
                Lower(event.handler).find(needle) != std::string::npos)
                result.push_back(event);
        }
        std::stable_sort(result.begin(), result.end(), [](const auto& first, const auto& second)
            { return first.eventName < second.eventName; });
        return result;
    }

    RuntimeUIAuthoringView MediaUIWorkflow::InspectRuntimeUI(
        std::vector<RuntimeUIElement> elements, const int width, const int height,
        const RuntimeUISafeArea& safeArea, const MediaUIBudget& budget)
    {
        RuntimeUIAuthoringView result;
        result.safeRect = {
            std::max(safeArea.left, 0.0f),
            std::max(safeArea.top, 0.0f),
            std::max(static_cast<float>(width) - safeArea.left - safeArea.right, 0.0f),
            std::max(static_cast<float>(height) - safeArea.top - safeArea.bottom, 0.0f)
        };
        result.hierarchy = RuntimeUILayoutEngine::Layout(std::move(elements), width, height);
        const auto batches = RuntimeUILayoutEngine::BuildBatches(result.hierarchy);
        for (const auto& batch : batches) result.vertexCount += batch.vertices.size();
        for (const auto& item : result.hierarchy)
        {
            if (!item.component.visible || item.component.type == RuntimeUIElementType::Canvas) continue;
            if (!result.safeRect.Contains(item.rect.x, item.rect.y) ||
                !result.safeRect.Contains(item.rect.x + item.rect.width, item.rect.y + item.rect.height))
                result.diagnostics.push_back(item.component.text + " crosses the configured safe area.");
        }
        result.insideBudget = result.hierarchy.size() <= budget.visibleUiElements &&
            result.vertexCount <= budget.uiVertices;
        if (!result.insideBudget) result.diagnostics.emplace_back("Runtime UI exceeds the active quality budget.");
        return result;
    }

    nlohmann::json MediaUIWorkflow::SerializeStyle(const RuntimeUIStyleAsset& style)
    {
        const auto color = [](const RuntimeUIColor& value)
            { return nlohmann::json::array({ value.r, value.g, value.b, value.a }); };
        return {
            { "format", "MiniEngineRuntimeUIStyle" }, { "version", 1 }, { "id", style.id },
            { "normal", color(style.normal) }, { "hovered", color(style.hovered) },
            { "pressed", color(style.pressed) }, { "text", color(style.text) },
            { "padding", style.padding }
        };
    }

    bool MediaUIWorkflow::DeserializeStyle(
        const nlohmann::json& input, RuntimeUIStyleAsset& style, std::string& error)
    {
        if (!input.is_object() || input.value("format", std::string{}) != "MiniEngineRuntimeUIStyle" ||
            input.value("version", 0) != 1)
        {
            error = "Unsupported runtime UI style format.";
            return false;
        }
        const auto readColor = [&](const char* key, RuntimeUIColor& output)
        {
            if (!input.contains(key) || !input[key].is_array() || input[key].size() != 4) return false;
            for (const auto& item : input[key]) if (!item.is_number()) return false;
            output = { input[key][0].get<float>(), input[key][1].get<float>(),
                input[key][2].get<float>(), input[key][3].get<float>() };
            return true;
        };
        RuntimeUIStyleAsset parsed;
        parsed.id = input.value("id", std::string{});
        parsed.padding = input.value("padding", parsed.padding);
        if (parsed.id.empty() || parsed.padding < 0.0f || parsed.padding > 1024.0f ||
            !readColor("normal", parsed.normal) || !readColor("hovered", parsed.hovered) ||
            !readColor("pressed", parsed.pressed) || !readColor("text", parsed.text))
        {
            error = "Runtime UI style contains invalid or unbounded fields.";
            return false;
        }
        style = std::move(parsed);
        error.clear();
        return true;
    }
}

