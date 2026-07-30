#include "PlayModeWorkflow.h"

#include "../../Packaging/SecurePath.h"
#include "../../Core/PathEncoding.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <set>

namespace
{
    bool IsPrefabPointer(const std::string& pointer)
    {
        return pointer.find("/prefab") != std::string::npos ||
            pointer.find("/Prefab") != std::string::npos ||
            pointer.find("/sourcePrefab") != std::string::npos;
    }

    bool HasPrefabOwnership(const nlohmann::json& value)
    {
        if (!value.is_object()) return false;
        for (const auto& [key, field] : value.items())
        {
            (void)field;
            std::string lowered = key;
            std::transform(lowered.begin(), lowered.end(), lowered.begin(), [](const unsigned char character) {
                return static_cast<char>(std::tolower(character));
            });
            if (lowered.find("prefab") != std::string::npos) return true;
        }
        return false;
    }

    std::string EscapePointerToken(const std::string& value)
    {
        std::string escaped;
        escaped.reserve(value.size());
        for (const char character : value)
        {
            if (character == '~') escaped += "~0";
            else if (character == '/') escaped += "~1";
            else escaped += character;
        }
        return escaped;
    }
}

namespace MiniEngine
{
    nlohmann::json ReplayDocument::ToJson() const
    {
        nlohmann::json values = nlohmann::json::array();
        for (const ReplayEvent& event : events)
        {
            values.push_back({
                { "tick", event.tick },
                { "channel", event.channel },
                { "name", event.name },
                { "value", event.value }
            });
        }
        return {
            { "format", "MiniEngineReplay" },
            { "version", CurrentVersion },
            { "projectId", projectId },
            { "fixedTicksPerSecond", fixedTicksPerSecond },
            { "events", std::move(values) }
        };
    }

    Result<ReplayDocument> ReplayDocument::FromJson(const nlohmann::json& root)
    {
        if (!root.is_object() || root.value("format", std::string{}) != "MiniEngineReplay")
        {
            return Result<ReplayDocument>::Failure({
                EngineErrorCode::Parse, "Replay format is invalid", {}, {}
            });
        }
        if (root.value("version", 0) != CurrentVersion)
        {
            return Result<ReplayDocument>::Failure({
                EngineErrorCode::Serialization, "Replay version is unsupported",
                std::to_string(root.value("version", 0)), {}
            });
        }

        const auto values = root.find("events");
        if (values == root.end() || !values->is_array() || values->size() > MaximumEvents)
        {
            return Result<ReplayDocument>::Failure({
                EngineErrorCode::Parse, "Replay event list is missing or exceeds its bound",
                std::to_string(MaximumEvents), {}
            });
        }

        ReplayDocument document;
        document.projectId = root.value("projectId", "");
        document.fixedTicksPerSecond = root.value("fixedTicksPerSecond", 0u);
        if (document.projectId.empty() || document.fixedTicksPerSecond < 1 ||
            document.fixedTicksPerSecond > 1000)
        {
            return Result<ReplayDocument>::Failure({
                EngineErrorCode::Parse, "Replay identity or fixed tick rate is invalid", {}, {}
            });
        }

        std::uint64_t previousTick = 0;
        bool first = true;
        for (const auto& value : *values)
        {
            if (!value.is_object())
            {
                return Result<ReplayDocument>::Failure({
                    EngineErrorCode::Parse, "Replay contains a malformed event", {}, {}
                });
            }
            ReplayEvent event;
            event.tick = value.value("tick", 0ull);
            event.channel = value.value("channel", "");
            event.name = value.value("name", "");
            event.value = value.value("value", nlohmann::json{});
            if (event.channel.empty() || event.name.empty() || (!first && event.tick < previousTick))
            {
                return Result<ReplayDocument>::Failure({
                    EngineErrorCode::Parse, "Replay events are invalid or not deterministically ordered",
                    event.name, {}
                });
            }
            first = false;
            previousTick = event.tick;
            document.events.push_back(std::move(event));
        }
        return Result<ReplayDocument>::Success(std::move(document));
    }

    Result<void> ReplayDocument::SaveProjectRelative(
        const std::filesystem::path& projectRoot,
        const std::filesystem::path& relativePath) const
    {
        if (events.size() > MaximumEvents)
        {
            return Result<void>::Failure({
                EngineErrorCode::Serialization, "Replay exceeds its event bound",
                std::to_string(MaximumEvents), MiniEngine::PathEncoding::ToUtf8(relativePath)
            });
        }
        const Result<std::filesystem::path> resolved =
            SecurePath::ResolveContained(projectRoot, relativePath, false);
        if (!resolved) return Result<void>::Failure(resolved.Error());

        std::error_code error;
        std::filesystem::create_directories(resolved.Value().parent_path(), error);
        if (error)
        {
            return Result<void>::Failure({
                EngineErrorCode::Io, "Could not create the replay directory", error.message(),
                MiniEngine::PathEncoding::ToUtf8(resolved.Value().parent_path())
            });
        }
        const std::string serialized = ToJson().dump(2);
        if (serialized.size() > MaximumBytes)
        {
            return Result<void>::Failure({
                EngineErrorCode::Serialization, "Replay exceeds its byte bound",
                std::to_string(MaximumBytes), MiniEngine::PathEncoding::ToUtf8(relativePath)
            });
        }

        std::filesystem::path temporary = resolved.Value();
        temporary += ".tmp";
        std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
        output.write(serialized.data(), static_cast<std::streamsize>(serialized.size()));
        output.close();
        if (!output)
        {
            return Result<void>::Failure({
                EngineErrorCode::Io, "Could not write replay", {},
                MiniEngine::PathEncoding::ToUtf8(temporary)
            });
        }
        std::filesystem::rename(temporary, resolved.Value(), error);
        if (error)
        {
            std::filesystem::remove(resolved.Value(), error);
            error.clear();
            std::filesystem::rename(temporary, resolved.Value(), error);
        }
        return error
            ? Result<void>::Failure({ EngineErrorCode::Io, "Could not publish replay",
                error.message(), MiniEngine::PathEncoding::ToUtf8(resolved.Value()) })
            : Result<void>::Success();
    }

    Result<ReplayDocument> ReplayDocument::LoadProjectRelative(
        const std::filesystem::path& projectRoot,
        const std::filesystem::path& relativePath)
    {
        const Result<std::filesystem::path> resolved =
            SecurePath::ResolveContained(projectRoot, relativePath, true);
        if (!resolved) return Result<ReplayDocument>::Failure(resolved.Error());
        std::error_code error;
        const std::uintmax_t bytes = std::filesystem::file_size(resolved.Value(), error);
        if (error || bytes > MaximumBytes)
        {
            return Result<ReplayDocument>::Failure({
                EngineErrorCode::Parse, "Replay is missing or exceeds its byte bound",
                std::to_string(bytes), MiniEngine::PathEncoding::ToUtf8(resolved.Value())
            });
        }
        std::ifstream input(resolved.Value(), std::ios::binary);
        const nlohmann::json root = nlohmann::json::parse(input, nullptr, false);
        if (root.is_discarded())
        {
            return Result<ReplayDocument>::Failure({
                EngineErrorCode::Parse, "Replay JSON is malformed", {},
                MiniEngine::PathEncoding::ToUtf8(resolved.Value())
            });
        }
        return FromJson(root);
    }

    nlohmann::json RecoveryOffer::ToJson() const
    {
        return {
            { "format", "MiniEngineRecoveryOffer" },
            { "version", CurrentVersion },
            { "projectId", projectId },
            { "scenePath", scenePath },
            { "snapshotPath", snapshotPath },
            { "reason", reason },
            { "createdUtc", createdUtc }
        };
    }

    Result<RecoveryOffer> RecoveryOffer::FromJson(const nlohmann::json& root)
    {
        if (!root.is_object() || root.value("format", std::string{}) != "MiniEngineRecoveryOffer" ||
            root.value("version", 0) != CurrentVersion)
        {
            return Result<RecoveryOffer>::Failure({
                EngineErrorCode::Parse, "Recovery offer format or version is invalid", {}, {}
            });
        }
        RecoveryOffer offer;
        offer.projectId = root.value("projectId", "");
        offer.scenePath = root.value("scenePath", "");
        offer.snapshotPath = root.value("snapshotPath", "");
        offer.reason = root.value("reason", "");
        offer.createdUtc = root.value("createdUtc", "");
        const auto safeRelative = [](const std::string& value) {
            const std::filesystem::path path(value);
            return !value.empty() && !path.is_absolute() &&
                std::find(path.begin(), path.end(), "..") == path.end();
        };
        if (offer.projectId.empty() || !safeRelative(offer.scenePath) || !safeRelative(offer.snapshotPath))
        {
            return Result<RecoveryOffer>::Failure({
                EngineErrorCode::InvalidArgument, "Recovery offer contains an unsafe or missing path", {}, {}
            });
        }
        return Result<RecoveryOffer>::Success(std::move(offer));
    }

    void PlayModeWorkflow::Begin(
        std::string projectId,
        std::string scenePath,
        nlohmann::json editSnapshot)
    {
        projectId_ = std::move(projectId);
        scenePath_ = std::move(scenePath);
        editSnapshot_ = std::move(editSnapshot);
        runtimeSnapshot_ = editSnapshot_;
        changes_.clear();
        timeline_.clear();
        replay_.clear();
        pendingStep_.reset();
        changePolicy_ = PlayChangePolicy::Discard;
        eventsPaused_ = false;
        nextTimelineSequence_ = 1;
        state_ = PlaySessionState::Playing;
    }

    void PlayModeWorkflow::Pause()
    {
        if (state_ == PlaySessionState::Playing || state_ == PlaySessionState::Stepping)
            state_ = PlaySessionState::Paused;
    }

    void PlayModeWorkflow::Resume()
    {
        if (state_ == PlaySessionState::Paused || state_ == PlaySessionState::Stepping)
        {
            pendingStep_.reset();
            state_ = PlaySessionState::Playing;
        }
    }

    void PlayModeWorkflow::RequestStep(const PlayStepKind kind)
    {
        if (state_ == PlaySessionState::Paused)
        {
            pendingStep_ = kind;
            state_ = PlaySessionState::Stepping;
        }
    }

    void PlayModeWorkflow::RequestStop(
        const PlayChangePolicy policy,
        const nlohmann::json& runtimeSnapshot)
    {
        if (state_ == PlaySessionState::Edit || state_ == PlaySessionState::Recovering)
            return;
        changePolicy_ = policy;
        runtimeSnapshot_ = runtimeSnapshot;
        changes_.clear();
        Diff(editSnapshot_, runtimeSnapshot_, "");
        pendingStep_.reset();
        state_ = PlaySessionState::Stopping;
    }

    void PlayModeWorkflow::CompleteStop()
    {
        changes_.clear();
        replay_.clear();
        pendingStep_.reset();
        state_ = PlaySessionState::Edit;
    }

    void PlayModeWorkflow::BeginRecovery()
    {
        if (state_ == PlaySessionState::Edit)
            state_ = PlaySessionState::Recovering;
    }

    void PlayModeWorkflow::CompleteRecovery()
    {
        if (state_ == PlaySessionState::Recovering)
            state_ = PlaySessionState::Edit;
    }

    float PlayModeWorkflow::ResolveSimulationDelta(const float frameDeltaSeconds)
    {
        const float clamped = std::clamp(frameDeltaSeconds, 0.0f, 0.25f);
        if (state_ == PlaySessionState::Playing)
            return clamped * timeScale_;
        if (state_ != PlaySessionState::Stepping || !pendingStep_.has_value())
            return 0.0f;
        const float result = *pendingStep_ == PlayStepKind::Fixed
            ? (1.0f / 60.0f)
            : clamped;
        pendingStep_.reset();
        state_ = PlaySessionState::Paused;
        return result * timeScale_;
    }

    void PlayModeWorkflow::SetTimeScale(const float value)
    {
        timeScale_ = std::clamp(value, 0.05f, 4.0f);
    }

    void PlayModeWorkflow::SetEventsPaused(const bool paused)
    {
        eventsPaused_ = paused;
    }

    bool PlayModeWorkflow::RecordReplayEvent(ReplayEvent event)
    {
        if (eventsPaused_ || replay_.size() >= ReplayDocument::MaximumEvents ||
            event.channel.empty() || event.name.empty())
            return false;
        if (!replay_.empty() && event.tick < replay_.back().tick)
            return false;
        replay_.push_back(std::move(event));
        return true;
    }

    void PlayModeWorkflow::AppendTimelineEvent(PlayTimelineEvent event)
    {
        event.sequence = nextTimelineSequence_++;
        if (timeline_.size() == MaximumTimelineEvents)
            timeline_.erase(timeline_.begin());
        timeline_.push_back(std::move(event));
    }

    bool PlayModeWorkflow::SetChangeSelected(const std::size_t index, const bool selected)
    {
        if (index >= changes_.size()) return false;
        changes_[index].selected = selected;
        return true;
    }

    Result<void> PlayModeWorkflow::ValidateApplyBoundary(
        const std::string& projectId,
        const std::string& scenePath) const
    {
        if (projectId != projectId_ || scenePath != scenePath_)
        {
            return Result<void>::Failure({
                EngineErrorCode::InvalidArgument,
                "Play changes belong to another project or scene",
                projectId + ":" + scenePath,
                scenePath_
            });
        }
        for (const PlayChange& change : changes_)
        {
            if (change.selected && change.crossesPrefabBoundary)
            {
                return Result<void>::Failure({
                    EngineErrorCode::InvalidArgument,
                    "Selected play changes cross a prefab ownership boundary",
                    change.jsonPointer,
                    scenePath_
                });
            }
        }
        return Result<void>::Success();
    }

    nlohmann::json PlayModeWorkflow::BuildAppliedSnapshot() const
    {
        nlohmann::json result = editSnapshot_;
        for (const PlayChange& change : changes_)
        {
            if (!change.selected || change.crossesPrefabBoundary) continue;
            const nlohmann::json::json_pointer pointer(change.jsonPointer.empty() ? "" : change.jsonPointer);
            if (change.after.is_discarded())
            {
                if (pointer.empty()) result = nlohmann::json{};
                else
                {
                    nlohmann::json& parent = result[pointer.parent_pointer()];
                    const std::string token = pointer.back();
                    if (parent.is_object()) parent.erase(token);
                    else if (parent.is_array())
                    {
                        const std::size_t index = static_cast<std::size_t>(std::stoull(token));
                        if (index < parent.size()) parent.erase(parent.begin() + static_cast<std::ptrdiff_t>(index));
                    }
                }
            }
            else result[pointer] = change.after;
        }
        return result;
    }

    ReplayDocument PlayModeWorkflow::BuildReplay() const
    {
        ReplayDocument document;
        document.projectId = projectId_;
        document.events = replay_;
        return document;
    }

    bool PlayModeWorkflow::RunLifecycleCertification(const std::size_t cycles)
    {
        PlayModeWorkflow workflow;
        for (std::size_t cycle = 0; cycle < cycles; ++cycle)
        {
            const nlohmann::json edit{ { "entities", nlohmann::json::array() } };
            workflow.Begin("certification", "Scenes/Main.scene", edit);
            workflow.Pause();
            workflow.RequestStep(PlayStepKind::Fixed);
            if (workflow.ResolveSimulationDelta(0.2f) <= 0.0f ||
                workflow.State() != PlaySessionState::Paused)
                return false;
            workflow.Resume();
            workflow.RequestStop(PlayChangePolicy::Discard, edit);
            workflow.CompleteStop();
            if (workflow.State() != PlaySessionState::Edit ||
                !workflow.Changes().empty() || !workflow.Timeline().empty())
                return false;
        }
        return true;
    }

    void PlayModeWorkflow::Diff(
        const nlohmann::json& before,
        const nlohmann::json& after,
        const std::string& pointer,
        const bool prefabOwned)
    {
        const bool owned = prefabOwned || HasPrefabOwnership(before) || HasPrefabOwnership(after);
        if (changes_.size() >= MaximumChanges || before == after) return;
        if (before.type() != after.type() || before.is_primitive())
        {
            changes_.push_back({ pointer, before, after, true, IsPrefabPointer(pointer) || owned });
            return;
        }
        if (before.is_array())
        {
            const std::size_t count = std::max(before.size(), after.size());
            for (std::size_t index = 0; index < count && changes_.size() < MaximumChanges; ++index)
            {
                const std::string child = pointer + "/" + std::to_string(index);
                if (index >= before.size())
                    changes_.push_back({ child, nlohmann::json(), after[index], true, IsPrefabPointer(child) || owned });
                else if (index >= after.size())
                    changes_.push_back({ child, before[index], nlohmann::json::value_t::discarded, true, IsPrefabPointer(child) || owned });
                else
                    Diff(before[index], after[index], child, owned);
            }
            return;
        }

        std::set<std::string> keys;
        for (const auto& [key, value] : before.items()) { (void)value; keys.insert(key); }
        for (const auto& [key, value] : after.items()) { (void)value; keys.insert(key); }
        for (const std::string& key : keys)
        {
            if (changes_.size() >= MaximumChanges) break;
            const std::string child = pointer + "/" + EscapePointerToken(key);
            const auto left = before.find(key);
            const auto right = after.find(key);
            if (left == before.end())
                changes_.push_back({ child, nlohmann::json(), *right, true, IsPrefabPointer(child) || owned });
            else if (right == after.end())
                changes_.push_back({ child, *left, nlohmann::json::value_t::discarded, true, IsPrefabPointer(child) || owned });
            else
                Diff(*left, *right, child, owned);
        }
    }
}
