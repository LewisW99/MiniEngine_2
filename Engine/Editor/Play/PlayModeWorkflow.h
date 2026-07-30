#pragma once

#include "../../Core/EngineResult.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <vector>

namespace MiniEngine
{
    enum class PlaySessionState
    {
        Edit,
        Playing,
        Paused,
        Stepping,
        Stopping,
        Recovering
    };

    enum class PlayChangePolicy
    {
        Discard,
        KeepSnapshot,
        ApplySelected
    };

    enum class PlayStepKind
    {
        Frame,
        Fixed
    };

    struct PlayChange
    {
        std::string jsonPointer;
        nlohmann::json before;
        nlohmann::json after;
        bool selected = true;
        bool crossesPrefabBoundary = false;
    };

    struct PlayTimelineEvent
    {
        std::uint64_t sequence = 0;
        double timeSeconds = 0.0;
        std::string entity;
        std::string component;
        std::string description;
        std::string cpuZone;
        std::string scriptPath;
        int scriptLine = 0;
    };

    struct ReplayEvent
    {
        std::uint64_t tick = 0;
        std::string channel;
        std::string name;
        nlohmann::json value;
    };

    struct ReplayDocument
    {
        static constexpr int CurrentVersion = 1;
        static constexpr std::size_t MaximumEvents = 100000;
        static constexpr std::uintmax_t MaximumBytes = 32ull * 1024ull * 1024ull;

        std::string projectId;
        std::uint32_t fixedTicksPerSecond = 60;
        std::vector<ReplayEvent> events;

        nlohmann::json ToJson() const;
        static Result<ReplayDocument> FromJson(const nlohmann::json& root);
        Result<void> SaveProjectRelative(
            const std::filesystem::path& projectRoot,
            const std::filesystem::path& relativePath) const;
        static Result<ReplayDocument> LoadProjectRelative(
            const std::filesystem::path& projectRoot,
            const std::filesystem::path& relativePath);
    };

    struct RecoveryOffer
    {
        static constexpr int CurrentVersion = 2;

        std::string projectId;
        std::string scenePath;
        std::string snapshotPath;
        std::string reason;
        std::string createdUtc;

        nlohmann::json ToJson() const;
        static Result<RecoveryOffer> FromJson(const nlohmann::json& root);
    };

    class PlayModeWorkflow
    {
    public:
        static constexpr std::size_t MaximumChanges = 10000;
        static constexpr std::size_t MaximumTimelineEvents = 20000;

        void Begin(
            std::string projectId,
            std::string scenePath,
            nlohmann::json editSnapshot);
        void Pause();
        void Resume();
        void RequestStep(PlayStepKind kind);
        void RequestStop(PlayChangePolicy policy, const nlohmann::json& runtimeSnapshot);
        void CompleteStop();
        void BeginRecovery();
        void CompleteRecovery();

        float ResolveSimulationDelta(float frameDeltaSeconds);
        void SetTimeScale(float value);
        void SetEventsPaused(bool paused);
        bool RecordReplayEvent(ReplayEvent event);
        void AppendTimelineEvent(PlayTimelineEvent event);
        bool SetChangeSelected(std::size_t index, bool selected);

        [[nodiscard]] Result<void> ValidateApplyBoundary(
            const std::string& projectId,
            const std::string& scenePath) const;
        [[nodiscard]] nlohmann::json BuildAppliedSnapshot() const;
        [[nodiscard]] ReplayDocument BuildReplay() const;

        [[nodiscard]] PlaySessionState State() const { return state_; }
        [[nodiscard]] PlayChangePolicy ChangePolicy() const { return changePolicy_; }
        [[nodiscard]] float TimeScale() const { return timeScale_; }
        [[nodiscard]] bool EventsPaused() const { return eventsPaused_; }
        [[nodiscard]] const std::vector<PlayChange>& Changes() const { return changes_; }
        [[nodiscard]] const std::vector<PlayTimelineEvent>& Timeline() const { return timeline_; }
        [[nodiscard]] const nlohmann::json& EditSnapshot() const { return editSnapshot_; }
        [[nodiscard]] const nlohmann::json& RuntimeSnapshot() const { return runtimeSnapshot_; }
        [[nodiscard]] const std::string& ProjectId() const { return projectId_; }
        [[nodiscard]] const std::string& ScenePath() const { return scenePath_; }

        static bool RunLifecycleCertification(std::size_t cycles);

    private:
        void Diff(
            const nlohmann::json& before,
            const nlohmann::json& after,
            const std::string& pointer,
            bool prefabOwned = false);

        PlaySessionState state_ = PlaySessionState::Edit;
        PlayChangePolicy changePolicy_ = PlayChangePolicy::Discard;
        std::optional<PlayStepKind> pendingStep_;
        float timeScale_ = 1.0f;
        bool eventsPaused_ = false;
        std::string projectId_;
        std::string scenePath_;
        nlohmann::json editSnapshot_;
        nlohmann::json runtimeSnapshot_;
        std::vector<PlayChange> changes_;
        std::vector<PlayTimelineEvent> timeline_;
        std::vector<ReplayEvent> replay_;
        std::uint64_t nextTimelineSequence_ = 1;
    };
}
