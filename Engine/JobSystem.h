#pragma once
#include <functional>
#include <atomic>
#include "ThreadPool.h"
#include <vector>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <utility>
#include <algorithm>
#include <cstddef>

enum class JobPriority : std::size_t
{
    FrameCritical = 0,
    Normal = 1,
    Background = 2
};

struct JobState {
    std::function<void()> task;
    std::atomic<int> remaining{ 1 };
    std::shared_ptr<JobState> parent;
    std::mutex mutex;
    std::condition_variable finished;
    std::atomic<bool> cancelled{ false };
    std::exception_ptr exception;
};

class JobHandle {
public:
    JobHandle() = default;

    explicit operator bool() const { return static_cast<bool>(m_State); }
    [[nodiscard]] bool IsCancelled() const { return m_State && m_State->cancelled.load(std::memory_order_acquire); }
    [[nodiscard]] bool HasException() const { if (!m_State) return false; std::scoped_lock lock(m_State->mutex); return static_cast<bool>(m_State->exception); }

private:
    explicit JobHandle(std::shared_ptr<JobState> state)
        : m_State(std::move(state))
    {
    }

    std::shared_ptr<JobState> m_State;
    friend class JobSystem;
};

class JobSystem {
public:
    explicit JobSystem(size_t workerCount = 0);
    ~JobSystem();

    JobHandle CreateJob(std::function<void()> task, const JobHandle& parent = {});

    void Run(const JobHandle& job, JobPriority priority = JobPriority::Normal);           // submits to thread pool
    void Wait(const JobHandle& job);          // blocks until finished
    void Cancel(const JobHandle& job);
    void RethrowIfFailed(const JobHandle& job) const;

    template<typename Fn>
    JobHandle ParallelFor(const std::size_t count, const std::size_t batchSize, Fn fn,
        const JobPriority priority = JobPriority::Normal)
    {
        JobHandle root = CreateJob([] {});
        const std::size_t step = std::max<std::size_t>(1, batchSize);
        for (std::size_t begin = 0; begin < count; begin += step)
        {
            const std::size_t end = std::min(count, begin + step);
            JobHandle child = CreateJob([begin, end, fn]() mutable {
                for (std::size_t index = begin; index < end; ++index) fn(index);
                }, root);
            Run(child, priority);
        }
        Run(root, priority);
        return root;
    }

private:
    ThreadPool m_Pool;

    void Finish(const std::shared_ptr<JobState>& job);
};
