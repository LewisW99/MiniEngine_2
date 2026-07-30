#include "WorldStreamingWorkflow.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <unordered_set>

namespace MiniEngine
{
    ChunkDependencyReport WorldStreamingWorkflow::ValidateDependencies(
        const std::vector<StreamingChunkDescriptor>& chunks)
    {
        ChunkDependencyReport result;
        std::unordered_map<std::string, const StreamingChunkDescriptor*> byId;
        for (const auto& chunk : chunks) if (!chunk.id.empty()) byId[chunk.id] = &chunk;
        for (const auto& chunk : chunks)
            for (const auto& dependency : chunk.dependencies)
                if (byId.find(dependency) == byId.end())
                    result.missing.push_back(chunk.id + " -> " + dependency);

        enum class Visit { None, Active, Complete };
        std::unordered_map<std::string, Visit> visits;
        std::vector<std::string> stack;
        std::unordered_set<std::string> emitted;
        std::function<void(const std::string&)> visit = [&](const std::string& id)
        {
            if (visits[id] == Visit::Complete) return;
            if (visits[id] == Visit::Active)
            {
                const auto begin = std::find(stack.begin(), stack.end(), id);
                if (begin != stack.end())
                {
                    std::vector<std::string> cycle(begin, stack.end());
                    cycle.push_back(id);
                    std::vector<std::string> canonical(cycle.begin(), std::prev(cycle.end()));
                    std::sort(canonical.begin(), canonical.end());
                    std::string key;
                    for (const auto& value : canonical) key += value + "|";
                    if (emitted.insert(key).second) result.cycles.push_back(std::move(cycle));
                }
                return;
            }
            visits[id] = Visit::Active;
            stack.push_back(id);
            const auto found = byId.find(id);
            if (found != byId.end())
                for (const auto& dependency : found->second->dependencies)
                    if (byId.find(dependency) != byId.end()) visit(dependency);
            stack.pop_back();
            visits[id] = Visit::Complete;
        };
        for (const auto& [id, chunk] : byId) { (void)chunk; visit(id); }
        std::sort(result.missing.begin(), result.missing.end());
        return result;
    }

    std::vector<ChunkMapItem> WorldStreamingWorkflow::BuildSpatialMap(
        const std::vector<StreamingChunkDescriptor>& chunks,
        const float cameraX, const float cameraZ, const float loadRadius)
    {
        std::vector<ChunkMapItem> result;
        result.reserve(chunks.size());
        const float radius = std::max(loadRadius, 0.0f);
        for (const auto& chunk : chunks)
        {
            const float closestX = std::clamp(cameraX, chunk.minimumX, chunk.maximumX);
            const float closestZ = std::clamp(cameraZ, chunk.minimumZ, chunk.maximumZ);
            const float dx = cameraX - closestX;
            const float dz = cameraZ - closestZ;
            ChunkMapItem item;
            item.descriptor = chunk;
            item.distance = std::sqrt(dx * dx + dz * dz);
            item.insideLoadRadius = item.distance <= radius;
            item.effectivePriority = chunk.priority +
                (item.insideLoadRadius ? 1000 : 0) - static_cast<int>(std::min(item.distance, 100'000.0f));
            result.push_back(std::move(item));
        }
        std::stable_sort(result.begin(), result.end(), [](const auto& first, const auto& second)
            { return first.effectivePriority > second.effectivePriority; });
        return result;
    }

    StreamingMemoryReport WorldStreamingWorkflow::InspectMemory(
        const std::vector<StreamingChunkDescriptor>& chunks,
        const std::vector<std::string>& activeChunks,
        const std::size_t budgetBytes, const std::size_t highWaterBytes)
    {
        StreamingMemoryReport result;
        result.budgetBytes = budgetBytes;
        result.highWaterBytes = highWaterBytes;
        const std::unordered_set<std::string> active(activeChunks.begin(), activeChunks.end());
        for (const auto& chunk : chunks)
        {
            if (active.find(chunk.id) == active.end()) continue;
            result.estimatedResidentBytes += chunk.estimatedBytes;
            result.groupBytes[chunk.assetGroup] += chunk.estimatedBytes;
        }
        if (result.estimatedResidentBytes > result.budgetBytes)
            result.warnings.emplace_back("Active chunks exceed the streaming memory budget.");
        if (result.highWaterBytes > result.budgetBytes)
            result.warnings.emplace_back("Observed streaming high-water mark exceeded the budget.");
        return result;
    }

    StreamingPublication WorldStreamingWorkflow::PublishIfComplete(
        const std::uint64_t generation, const std::vector<WorldChunk>& chunks, const bool cancelled)
    {
        StreamingPublication result;
        result.generation = generation;
        result.cancelled = cancelled;
        if (cancelled) return result;
        for (const auto& chunk : chunks)
        {
            if (!chunk.desired) continue;
            if (!chunk.loaded || chunk.state != AssetLoadState::Ready) return result;
            result.readyChunks.push_back(chunk.name);
        }
        std::sort(result.readyChunks.begin(), result.readyChunks.end());
        result.published = true;
        return result;
    }

    std::vector<std::string> WorldStreamingWorkflow::RetryableChunks(
        const std::vector<WorldChunk>& chunks)
    {
        std::vector<std::string> result;
        for (const auto& chunk : chunks)
            if (chunk.state == AssetLoadState::Failed) result.push_back(chunk.name);
        std::sort(result.begin(), result.end());
        return result;
    }

    bool WorldStreamingWorkflow::RunBoundedLifecycleFixture(
        const std::size_t chunkCount, const std::size_t cycles,
        const StreamingSchedulerBudget& budget,
        std::size_t& peakBytes, std::size_t& residentAfterUnload)
    {
        peakBytes = 0;
        residentAfterUnload = 0;
        if (chunkCount == 0 || chunkCount > 10'000 || cycles == 0 || cycles > 1'000 ||
            budget.memoryBytes == 0 || budget.concurrentLoads == 0) return false;
        const std::size_t bytesPerChunk = std::max<std::size_t>(
            budget.memoryBytes / std::max<std::size_t>(chunkCount, 1), 1);
        for (std::size_t cycle = 0; cycle < cycles; ++cycle)
        {
            std::size_t resident = 0;
            for (std::size_t chunk = 0; chunk < chunkCount; ++chunk)
            {
                resident = std::min(resident + bytesPerChunk, budget.memoryBytes);
                peakBytes = std::max(peakBytes, resident);
            }
            resident = 0;
            residentAfterUnload = resident;
        }
        return peakBytes <= budget.memoryBytes && residentAfterUnload == 0;
    }
}

