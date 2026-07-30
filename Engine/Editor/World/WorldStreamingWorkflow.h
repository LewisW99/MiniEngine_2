#pragma once

#include "../../Streaming/StreamingManager.h"
#include "../../Streaming/WorldStreamingContracts.h"

#include <cstddef>
#include <string>
#include <unordered_map>
#include <vector>

namespace MiniEngine
{
    struct ChunkDependencyReport
    {
        std::vector<std::string> missing;
        std::vector<std::vector<std::string>> cycles;
    };

    struct ChunkMapItem
    {
        StreamingChunkDescriptor descriptor;
        float distance = 0.0f;
        int effectivePriority = 0;
        bool insideLoadRadius = false;
    };

    struct StreamingMemoryReport
    {
        std::size_t estimatedResidentBytes = 0;
        std::size_t budgetBytes = 0;
        std::size_t highWaterBytes = 0;
        std::unordered_map<std::string, std::size_t> groupBytes;
        std::vector<std::string> warnings;
    };

    struct StreamingPublication
    {
        std::uint64_t generation = 0;
        std::vector<std::string> readyChunks;
        bool cancelled = false;
        bool published = false;
    };

    class WorldStreamingWorkflow
    {
    public:
        [[nodiscard]] static ChunkDependencyReport ValidateDependencies(
            const std::vector<StreamingChunkDescriptor>& chunks);
        [[nodiscard]] static std::vector<ChunkMapItem> BuildSpatialMap(
            const std::vector<StreamingChunkDescriptor>& chunks,
            float cameraX, float cameraZ, float loadRadius);
        [[nodiscard]] static StreamingMemoryReport InspectMemory(
            const std::vector<StreamingChunkDescriptor>& chunks,
            const std::vector<std::string>& activeChunks,
            std::size_t budgetBytes, std::size_t highWaterBytes);
        [[nodiscard]] static StreamingPublication PublishIfComplete(
            std::uint64_t generation, const std::vector<WorldChunk>& chunks, bool cancelled);
        [[nodiscard]] static std::vector<std::string> RetryableChunks(
            const std::vector<WorldChunk>& chunks);
        [[nodiscard]] static bool RunBoundedLifecycleFixture(
            std::size_t chunkCount, std::size_t cycles, const StreamingSchedulerBudget& budget,
            std::size_t& peakBytes, std::size_t& residentAfterUnload);
    };
}

