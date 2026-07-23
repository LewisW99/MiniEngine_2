#pragma once
#include <functional>
#include <atomic>
#include "ThreadPool.h"
#include <vector>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <utility>

struct JobState {
    std::function<void()> task;
    std::atomic<int> remaining{ 1 };
    std::shared_ptr<JobState> parent;
    std::mutex mutex;
    std::condition_variable finished;
};

class JobHandle {
public:
    JobHandle() = default;

    explicit operator bool() const { return static_cast<bool>(m_State); }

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

    void Run(const JobHandle& job);           // submits to thread pool
    void Wait(const JobHandle& job);          // blocks until finished

private:
    ThreadPool m_Pool;

    void Finish(const std::shared_ptr<JobState>& job);
};
