#pragma once

#include "../../Gameplay/MediaUIContracts.h"
#include "../../Systems/AudioSystem.h"
#include "../../UI/RuntimeUILayout.h"

#include <string>
#include <vector>

namespace MiniEngine
{
    struct RuntimeUIAuthoringView
    {
        std::vector<RuntimeUIElement> hierarchy;
        RuntimeUIRect safeRect{};
        std::vector<std::string> diagnostics;
        std::size_t vertexCount = 0;
        bool insideBudget = true;
    };

    class MediaUIWorkflow
    {
    public:
        [[nodiscard]] static std::vector<AudioBusAuthoringState> InspectMixer(
            const AudioSystem& audio, const std::vector<float>& peaks = {});
        [[nodiscard]] static std::string PlatformFallbackDiagnostic(const AudioSystem::Counters& counters);
        [[nodiscard]] static SpatialAudioPreview PreviewSpatialAudio(
            const AudioSourceComponent& source, const Vec3& sourcePosition, const Vec3& listenerPosition);
        [[nodiscard]] static std::vector<std::string> ValidateDialogue(const DialogueDocument& document);
        [[nodiscard]] static std::vector<GameplayEventBinding> SearchEvents(
            const std::vector<GameplayEventBinding>& events, const std::string& query);
        [[nodiscard]] static RuntimeUIAuthoringView InspectRuntimeUI(
            std::vector<RuntimeUIElement> elements, int width, int height,
            const RuntimeUISafeArea& safeArea, const MediaUIBudget& budget);
        [[nodiscard]] static nlohmann::json SerializeStyle(const RuntimeUIStyleAsset& style);
        static bool DeserializeStyle(
            const nlohmann::json& input, RuntimeUIStyleAsset& style, std::string& error);
    };
}

