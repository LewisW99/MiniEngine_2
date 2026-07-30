#pragma once

#include <algorithm>
#include <cstddef>
#include <iostream>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>
#include "../AsyncLoader.h"
#include "WorldStreamingContracts.h"

struct WorldChunk
{
    std::string name;
    std::string virtualPath;
    float minimumX = 0.0f;
    float minimumZ = 0.0f;
    float maximumX = 0.0f;
    float maximumZ = 0.0f;
    std::uint64_t requestId = 0;
    AssetLoadState state = AssetLoadState::Unloaded;
    bool desired = false;
    bool loaded = false;
    std::string error;
    std::string assetGroup{ "World" };
    std::size_t estimatedBytes = 0;
    int priority = 0;
    std::vector<std::string> dependencies;
    std::size_t attempts = 0;
};

class StreamingManager
{
public:
    explicit StreamingManager(JobSystem& jobs) : m_Loader(jobs) {}

    void RegisterChunk(const std::string& name, const std::string& virtualPath,
        const float minimumX, const float minimumZ, const float maximumX, const float maximumZ)
    {
        std::scoped_lock lock(m_Mutex);
        m_Chunks[name] = { name, virtualPath, minimumX, minimumZ, maximumX, maximumZ };
    }

    void RegisterChunk(const StreamingChunkDescriptor& descriptor)
    {
        std::scoped_lock lock(m_Mutex);
        WorldChunk chunk;
        chunk.name = descriptor.id; chunk.virtualPath = descriptor.virtualPath;
        chunk.minimumX = descriptor.minimumX; chunk.minimumZ = descriptor.minimumZ;
        chunk.maximumX = descriptor.maximumX; chunk.maximumZ = descriptor.maximumZ;
        chunk.assetGroup = descriptor.assetGroup; chunk.estimatedBytes = descriptor.estimatedBytes;
        chunk.priority = descriptor.priority; chunk.dependencies = descriptor.dependencies;
        m_Chunks[descriptor.id] = std::move(chunk);
    }

    void SetCameraPos(const float x, const float z) { m_CamX=x; m_CamZ=z; }
    void SetLoadRadius(const float radius) { m_LoadRadius=std::max(radius, 0.0f); }
    void SetMemoryBudget(const std::size_t bytes) { m_Loader.SetMemoryBudget(bytes); }
    void ConfigureBudget(const StreamingSchedulerBudget& budget)
    {
        m_Loader.SetMemoryBudget(budget.memoryBytes);
        m_Loader.SetMaxConcurrent(budget.concurrentLoads);
        m_BackgroundMicroseconds = budget.backgroundMicroseconds;
    }
    std::size_t ResidentBytes() const { return m_Loader.ResidentBytes(); }
    std::size_t HighWaterBytes() const { return m_Loader.HighWaterBytes(); }
    std::size_t MemoryBudget() const { return m_Loader.MemoryBudget(); }
    std::size_t BackgroundMicroseconds() const { return m_BackgroundMicroseconds; }

    void Update()
    {
        {
            std::scoped_lock lock(m_Mutex);
            for (auto& [name, chunk] : m_Chunks)
            {
                (void)name;
                const float closestX=std::clamp(m_CamX, chunk.minimumX, chunk.maximumX);
                const float closestZ=std::clamp(m_CamZ, chunk.minimumZ, chunk.maximumZ);
                const float dx=m_CamX-closestX, dz=m_CamZ-closestZ;
                chunk.desired=dx*dx+dz*dz <= m_LoadRadius*m_LoadRadius;
                if (chunk.desired && chunk.requestId==0)
                {
                    chunk.requestId=m_Loader.RequestLoad(chunk.virtualPath,
                        chunk.priority > 0 ? JobPriority::Normal : JobPriority::Background);
                    ++chunk.attempts;
                }
                else if (!chunk.desired && chunk.requestId!=0)
                {
                    m_Loader.Release(chunk.requestId);
                    chunk.requestId=0; chunk.loaded=false; chunk.state=AssetLoadState::Unloading;
                }
            }
        }
        m_Loader.Update();
        std::scoped_lock lock(m_Mutex);
        for (auto& [name, chunk] : m_Chunks)
        {
            (void)name;
            if (chunk.requestId==0) { if (!chunk.desired) chunk.state=AssetLoadState::Unloaded; continue; }
            const auto snapshot=m_Loader.GetSnapshot(chunk.requestId);
            if (!snapshot) continue;
            chunk.state=snapshot->state; chunk.loaded=chunk.state==AssetLoadState::Ready; chunk.error=snapshot->error;
        }
    }

    bool Retry(const std::string& name)
    {
        std::scoped_lock lock(m_Mutex);
        const auto found = m_Chunks.find(name);
        if (found == m_Chunks.end() || found->second.state != AssetLoadState::Failed) return false;
        auto& chunk = found->second;
        if (chunk.requestId != 0) { m_Loader.Cancel(chunk.requestId); m_Loader.Release(chunk.requestId); }
        chunk.requestId = m_Loader.RequestLoad(chunk.virtualPath,
            chunk.priority > 0 ? JobPriority::Normal : JobPriority::Background);
        ++chunk.attempts; chunk.state = AssetLoadState::Queued; chunk.error.clear(); chunk.desired = true;
        return true;
    }

    void CancelAll()
    {
        std::scoped_lock lock(m_Mutex);
        for (auto& [name, chunk] : m_Chunks)
        {
            (void)name;
            if (chunk.requestId!=0) { m_Loader.Cancel(chunk.requestId); m_Loader.Release(chunk.requestId); }
            chunk.requestId=0; chunk.desired=false; chunk.loaded=false; chunk.state=AssetLoadState::Unloaded;
        }
    }

    float Progress() const
    {
        std::scoped_lock lock(m_Mutex);
        std::size_t desired=0, ready=0;
        for (const auto& [name, chunk] : m_Chunks) { (void)name; if (chunk.desired) { ++desired; if (chunk.loaded) ++ready; } }
        return desired==0 ? 1.0f : static_cast<float>(ready)/static_cast<float>(desired);
    }

    void DebugPrintActive() const
    {
        std::cout << "[StreamingManager] Ready chunks: " << GetActiveChunkNames().size()
            << ", progress=" << Progress() << "\n";
    }

    std::vector<std::string> GetActiveChunkNames() const
    {
        std::scoped_lock lock(m_Mutex);
        std::vector<std::string> names;
        for (const auto& [name, chunk] : m_Chunks) if (chunk.loaded) names.push_back(name);
        std::sort(names.begin(), names.end());
        return names;
    }

    std::vector<WorldChunk> Snapshot() const
    {
        std::scoped_lock lock(m_Mutex);
        std::vector<WorldChunk> result; result.reserve(m_Chunks.size());
        for (const auto& [name, chunk] : m_Chunks) { (void)name; result.push_back(chunk); }
        std::sort(result.begin(), result.end(), [](const auto& a,const auto& b){return a.name<b.name;});
        return result;
    }

private:
    mutable std::mutex m_Mutex;
    std::unordered_map<std::string, WorldChunk> m_Chunks;
    AsyncLoader m_Loader;
    float m_CamX=0.0f, m_CamZ=0.0f, m_LoadRadius=100.0f;
    std::size_t m_BackgroundMicroseconds=500;
};
