#pragma once

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>
#include "JobSystem.h"
#include "ProjectContext.h"

// CPU-side, package-aware file loading. GPU resources are deliberately handed
// back through Update() so uploads can be completed by the main thread.
enum class AssetLoadState { Unloaded = 0, Queued, Loading, Ready, Failed, Unloading };

struct AsyncAssetSnapshot
{
    std::uint64_t id = 0;
    std::string virtualPath;
    AssetLoadState state = AssetLoadState::Unloaded;
    std::size_t bytes = 0;
    int references = 0;
    float progress = 0.0f;
    std::string error;
};

class AsyncLoader
{
public:
    explicit AsyncLoader(JobSystem& jobs, const std::size_t memoryBudgetBytes = 128ull * 1024ull * 1024ull)
        : m_JobSystem(jobs), m_MemoryBudget(memoryBudgetBytes) {}

    ~AsyncLoader()
    {
        for (const auto& job : m_Jobs) { m_JobSystem.Cancel(job); }
        for (const auto& job : m_Jobs) { m_JobSystem.Wait(job); }
    }

    std::uint64_t RequestLoad(const std::string& virtualPath,
        const JobPriority priority = JobPriority::Normal)
    {
        std::scoped_lock lock(m_Mutex);
        if (const auto found = m_PathToId.find(virtualPath); found != m_PathToId.end())
        {
            auto& record = m_Records.at(found->second);
            ++record.references;
            record.lastTouch = ++m_TouchCounter;
            if (record.state == AssetLoadState::Unloaded || record.state == AssetLoadState::Failed)
            {
                record.cancelled.store(false, std::memory_order_release);
                record.progress = 0.0f;
                record.state = AssetLoadState::Queued;
                record.error.clear();
                m_Queue.push_back({ record.id, priority, m_Sequence++ });
            }
            return record.id;
        }
        Record record;
        record.id = m_NextId++;
        record.virtualPath = virtualPath;
        record.state = AssetLoadState::Queued;
        record.references = 1;
        m_PathToId.emplace(virtualPath, record.id);
        m_Records.emplace(record.id, std::move(record));
        m_Queue.push_back({ m_NextId - 1, priority, m_Sequence++ });
        return m_NextId - 1;
    }

    void Cancel(const std::uint64_t id)
    {
        std::scoped_lock lock(m_Mutex);
        if (auto found = m_Records.find(id); found != m_Records.end())
        {
            found->second.cancelled.store(true, std::memory_order_release);
            if (found->second.state == AssetLoadState::Queued) found->second.state = AssetLoadState::Unloaded;
        }
    }

    void Release(const std::uint64_t id)
    {
        std::scoped_lock lock(m_Mutex);
        if (auto found = m_Records.find(id); found != m_Records.end())
            found->second.references = std::max(0, found->second.references - 1);
    }

    void Update()
    {
        DrainCompletions();
        ScheduleQueued();
        EvictToBudget();
    }

    std::optional<AsyncAssetSnapshot> GetSnapshot(const std::uint64_t id) const
    {
        std::scoped_lock lock(m_Mutex);
        const auto found = m_Records.find(id);
        if (found == m_Records.end()) return std::nullopt;
        const auto& record = found->second;
        return AsyncAssetSnapshot{ record.id, record.virtualPath, record.state, record.data.size(),
            record.references, record.progress, record.error };
    }

    std::vector<std::byte> CopyData(const std::uint64_t id) const
    {
        std::scoped_lock lock(m_Mutex);
        const auto found = m_Records.find(id);
        return found != m_Records.end() && found->second.state == AssetLoadState::Ready
            ? found->second.data : std::vector<std::byte>{};
    }

    void SetMemoryBudget(const std::size_t bytes) { std::scoped_lock lock(m_Mutex); m_MemoryBudget = bytes; }
    void SetMaxConcurrent(const std::size_t count) { std::scoped_lock lock(m_Mutex); m_MaxConcurrent = std::clamp<std::size_t>(count, 1, 64); }
    std::size_t MemoryBudget() const { std::scoped_lock lock(m_Mutex); return m_MemoryBudget; }
    std::size_t ResidentBytes() const { std::scoped_lock lock(m_Mutex); return m_ResidentBytes; }
    std::size_t HighWaterBytes() const { std::scoped_lock lock(m_Mutex); return m_HighWaterBytes; }
    std::size_t PendingCount() const
    {
        std::scoped_lock lock(m_Mutex);
        return static_cast<std::size_t>(std::count_if(m_Records.begin(), m_Records.end(), [](const auto& item)
            { return item.second.state == AssetLoadState::Queued || item.second.state == AssetLoadState::Loading; }));
    }

private:
    struct Record
    {
        std::uint64_t id = 0;
        std::string virtualPath;
        AssetLoadState state = AssetLoadState::Unloaded;
        std::vector<std::byte> data;
        std::atomic<bool> cancelled{ false };
        int references = 0;
        float progress = 0.0f;
        std::uint64_t lastTouch = 0;
        std::string error;

        Record() = default;
        Record(Record&& other) noexcept
            : id(other.id), virtualPath(std::move(other.virtualPath)), state(other.state), data(std::move(other.data)),
              cancelled(other.cancelled.load()), references(other.references), progress(other.progress),
              lastTouch(other.lastTouch), error(std::move(other.error)) {}
        Record& operator=(Record&& other) noexcept
        {
            if (this != &other) { id=other.id; virtualPath=std::move(other.virtualPath); state=other.state;
                data=std::move(other.data); cancelled.store(other.cancelled.load()); references=other.references;
                progress=other.progress; lastTouch=other.lastTouch; error=std::move(other.error); }
            return *this;
        }
        Record(const Record&) = delete;
        Record& operator=(const Record&) = delete;
    };
    struct Request { std::uint64_t id; JobPriority priority; std::uint64_t sequence; };
    struct Completion { std::uint64_t id; std::vector<std::byte> data; std::string error; bool cancelled=false; };

    void ScheduleQueued()
    {
        for (;;)
        {
            Request request{};
            std::string path;
            std::shared_ptr<std::atomic<bool>> cancellation;
            {
                std::scoped_lock lock(m_Mutex);
                const std::size_t loading = static_cast<std::size_t>(std::count_if(m_Records.begin(), m_Records.end(),
                    [](const auto& item) { return item.second.state == AssetLoadState::Loading; }));
                if (loading >= m_MaxConcurrent || m_Queue.empty()) return;
                std::stable_sort(m_Queue.begin(), m_Queue.end(), [](const auto& a, const auto& b)
                    { return a.priority != b.priority ? a.priority < b.priority : a.sequence < b.sequence; });
                request = m_Queue.front(); m_Queue.pop_front();
                auto found = m_Records.find(request.id);
                if (found == m_Records.end() || found->second.state != AssetLoadState::Queued) continue;
                found->second.state = AssetLoadState::Loading;
                found->second.progress = 0.1f;
                path = found->second.virtualPath;
            }
            JobHandle job = m_JobSystem.CreateJob([this, id=request.id, path=std::move(path)]
            {
                Completion completion; completion.id = id;
                {
                    std::scoped_lock lock(m_Mutex);
                    const auto found = m_Records.find(id);
                    if (found == m_Records.end() || found->second.cancelled.load()) { completion.cancelled=true; }
                }
                if (!completion.cancelled)
                {
                    std::filesystem::path resolved(path);
                    if (!resolved.is_absolute()) resolved = ProjectContext::ResolveAssetPath(resolved);
                    std::ifstream file(resolved, std::ios::binary | std::ios::ate);
                    if (!file) completion.error = "Unable to open asset: " + resolved.generic_string();
                    else
                    {
                        const std::streamoff length = file.tellg();
                        if (length < 0 || length > static_cast<std::streamoff>(512ull * 1024ull * 1024ull))
                            completion.error = "Asset exceeds bounded loader size: " + resolved.generic_string();
                        else
                        {
                            completion.data.resize(static_cast<std::size_t>(length)); file.seekg(0);
                            if (length > 0 && !file.read(reinterpret_cast<char*>(completion.data.data()), length))
                            { completion.data.clear(); completion.error = "Short read while loading: " + resolved.generic_string(); }
                        }
                    }
                }
                std::scoped_lock completionLock(m_CompletionMutex);
                m_Completions.push_back(std::move(completion));
            });
            m_Jobs.push_back(job);
            m_JobSystem.Run(job, request.priority);
        }
    }

    void DrainCompletions()
    {
        std::vector<Completion> completed;
        { std::scoped_lock lock(m_CompletionMutex); completed.swap(m_Completions); }
        if (completed.empty()) return;
        std::scoped_lock lock(m_Mutex);
        for (auto& completion : completed)
        {
            const auto found = m_Records.find(completion.id); if (found == m_Records.end()) continue;
            auto& record = found->second;
            if (completion.cancelled || record.cancelled.load())
            { record.state=AssetLoadState::Unloaded; record.progress=0.0f; record.data.clear(); continue; }
            if (!completion.error.empty())
            { record.state=AssetLoadState::Failed; record.error=std::move(completion.error); record.progress=1.0f; continue; }
            m_ResidentBytes -= std::min(m_ResidentBytes, record.data.size());
            record.data=std::move(completion.data); m_ResidentBytes += record.data.size();
            m_HighWaterBytes = std::max(m_HighWaterBytes, m_ResidentBytes);
            record.state=AssetLoadState::Ready; record.progress=1.0f; record.lastTouch=++m_TouchCounter;
        }
    }

    void EvictToBudget()
    {
        std::scoped_lock lock(m_Mutex);
        while (m_ResidentBytes > m_MemoryBudget)
        {
            auto victim = m_Records.end();
            for (auto it=m_Records.begin(); it!=m_Records.end(); ++it)
                if (it->second.state==AssetLoadState::Ready && it->second.references==0 &&
                    (victim==m_Records.end() || it->second.lastTouch < victim->second.lastTouch)) victim=it;
            if (victim==m_Records.end()) break;
            victim->second.state=AssetLoadState::Unloading;
            m_ResidentBytes -= victim->second.data.size(); victim->second.data.clear();
            victim->second.state=AssetLoadState::Unloaded; victim->second.progress=0.0f;
        }
    }

    JobSystem& m_JobSystem;
    mutable std::mutex m_Mutex;
    std::mutex m_CompletionMutex;
    std::unordered_map<std::uint64_t, Record> m_Records;
    std::unordered_map<std::string, std::uint64_t> m_PathToId;
    std::deque<Request> m_Queue;
    std::vector<Completion> m_Completions;
    std::vector<JobHandle> m_Jobs;
    std::uint64_t m_NextId=1, m_Sequence=0, m_TouchCounter=0;
    std::size_t m_MemoryBudget=0, m_ResidentBytes=0, m_HighWaterBytes=0, m_MaxConcurrent=4;
};
