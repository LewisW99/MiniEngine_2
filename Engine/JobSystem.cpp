#include "pch.h"
#include "JobSystem.h"
#include <thread>
#include <algorithm>

namespace
{
    size_t ResolveWorkerCount(size_t requestedWorkerCount)
    {
        if (requestedWorkerCount > 0)
        {
            return requestedWorkerCount;
        }

        const unsigned int hardwareThreads = std::max(2u, std::thread::hardware_concurrency());
        return std::max<size_t>(1, hardwareThreads - 1u);
    }
}

JobSystem::JobSystem(size_t workerCount)
    : m_Pool(ResolveWorkerCount(workerCount)) {
}

JobSystem::~JobSystem() = default;

JobHandle JobSystem::CreateJob(std::function<void()> task, const JobHandle& parent)
{
    auto job = std::make_shared<JobState>();
    job->task = std::move(task);
    job->parent = parent.m_State;
    if (job->parent)
    {
        job->parent->remaining.fetch_add(1, std::memory_order_relaxed);
    }
    return JobHandle{ std::move(job) };
}

void JobSystem::Run(const JobHandle& job)
{
    if (!job)
    {
        return;
    }

    auto state = job.m_State;
    m_Pool.Submit([this, state]() {
        if (state->task)
        {
            state->task();
        }
        Finish(state);
        });
}

void JobSystem::Finish(const std::shared_ptr<JobState>& job)
{
    if (!job)
    {
        return;
    }

    const int previous = job->remaining.fetch_sub(1, std::memory_order_acq_rel);
    if (previous > 1)
    {
        return;
    }

    job->finished.notify_all();

    if (job->parent)
    {
        Finish(job->parent);
    }
}

void JobSystem::Wait(const JobHandle& job)
{
    if (!job)
    {
        return;
    }

    std::unique_lock<std::mutex> lock(job.m_State->mutex);
    job.m_State->finished.wait(lock, [&job]() {
        return job.m_State->remaining.load(std::memory_order_acquire) <= 0;
        });
}
