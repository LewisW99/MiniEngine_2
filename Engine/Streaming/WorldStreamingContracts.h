#pragma once

#include "../ECS/Entity.h"
#include "../Scalability/Scalability.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

struct StreamingChunkDescriptor
{
    std::string id;
    std::string virtualPath;
    std::string assetGroup{ "World" };
    float minimumX = 0.0f;
    float minimumZ = 0.0f;
    float maximumX = 0.0f;
    float maximumZ = 0.0f;
    std::size_t estimatedBytes = 0;
    int priority = 0;
    std::vector<std::string> dependencies;
};

struct StreamingSchedulerBudget
{
    std::size_t memoryBytes = 128U * 1024U * 1024U;
    std::size_t backgroundMicroseconds = 500;
    std::size_t concurrentLoads = 1;
};

inline StreamingSchedulerBudget ResolveStreamingBudget(const QualityPreset preset)
{
    const auto quality = ScalabilityResolver::Budgets(preset);
    StreamingSchedulerBudget result;
    result.memoryBytes = std::max<std::size_t>(quality.meshBytes / 2U + quality.textureBytes / 4U, 32U * 1024U * 1024U);
    result.backgroundMicroseconds = quality.backgroundJobMicroseconds;
    switch (preset)
    {
    case QualityPreset::Potato: result.concurrentLoads = 1; break;
    case QualityPreset::Low: result.concurrentLoads = 2; break;
    case QualityPreset::High: result.concurrentLoads = 6; break;
    case QualityPreset::Ultra: result.concurrentLoads = 8; break;
    default: result.concurrentLoads = 4; break;
    }
    return result;
}

struct PersistentEntityState
{
    std::string stableId;
    Entity runtimeHandle{};
    std::string ownerChunk;
    std::uint64_t revision = 0;
};

struct PersistentEntityHandoff
{
    std::vector<PersistentEntityState> accepted;
    std::vector<std::string> rejected;

    static PersistentEntityHandoff Resolve(
        const std::vector<PersistentEntityState>& current,
        const std::vector<PersistentEntityState>& incoming)
    {
        std::map<std::string, PersistentEntityState> winners;
        for (const auto& value : current)
            if (!value.stableId.empty()) winners[value.stableId] = value;
        PersistentEntityHandoff result;
        for (const auto& value : incoming)
        {
            if (value.stableId.empty())
            {
                result.rejected.emplace_back("Persistent entity has no stable ID.");
                continue;
            }
            const auto found = winners.find(value.stableId);
            if (found == winners.end() || value.revision > found->second.revision ||
                (value.revision == found->second.revision && value.ownerChunk < found->second.ownerChunk))
                winners[value.stableId] = value;
            else
                result.rejected.push_back("Rejected stale handoff for " + value.stableId + ".");
        }
        for (auto& [id, value] : winners) { (void)id; result.accepted.push_back(std::move(value)); }
        return result;
    }
};

struct OriginRebaseAssessment
{
    bool recommended = false;
    double maximumDistance = 0.0;
    double measuredPositionError = 0.0;
    double allowedPositionError = 0.01;
    std::string explanation;
};

inline OriginRebaseAssessment AssessOriginRebasing(
    const double maximumDistance,
    const double measuredPositionError,
    const double allowedPositionError)
{
    OriginRebaseAssessment result;
    result.maximumDistance = std::max(maximumDistance, 0.0);
    result.measuredPositionError = std::max(measuredPositionError, 0.0);
    result.allowedPositionError = std::max(allowedPositionError, 0.000001);
    result.recommended = result.measuredPositionError > result.allowedPositionError;
    result.explanation = result.recommended
        ? "Measured position error exceeds the declared gameplay tolerance."
        : "Keep the simpler fixed origin until measured precision exceeds the declared tolerance.";
    return result;
}

