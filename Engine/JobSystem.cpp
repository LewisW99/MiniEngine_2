#include "pch.h"
#include "JobSystem.h"
#include <thread>
#include <algorithm>
#include <chrono>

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

void JobSystem::Run(const JobHandle& job, const JobPriority priority)
{
    if (!job)
    {
        return;
    }

    auto state = job.m_State;
    const bool submitted = m_Pool.Submit([this, state]() {
        try
        {
            if (!state->cancelled.load(std::memory_order_acquire) && state->task)
            {
                state->task();
            }
        }
        catch (...)
        {
            std::scoped_lock lock(state->mutex);
            state->exception = std::current_exception();
        }
        Finish(state);
        }, static_cast<std::size_t>(priority));
    if (!submitted)
    {
        state->cancelled.store(true, std::memory_order_release);
        Finish(state);
    }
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

void JobSystem::Cancel(const JobHandle& job)
{
    if (job)
    {
        job.m_State->cancelled.store(true, std::memory_order_release);
    }
}

void JobSystem::Wait(const JobHandle& job)
{
    if (!job) return;
    while (job.m_State->remaining.load(std::memory_order_acquire) > 0)
    {
        if (m_Pool.TryExecuteOne()) continue;
        std::unique_lock<std::mutex> lock(job.m_State->mutex);
        job.m_State->finished.wait_for(lock, std::chrono::milliseconds(1), [&job]() {
            return job.m_State->remaining.load(std::memory_order_acquire) <= 0;
            });
    }
}

void JobSystem::RethrowIfFailed(const JobHandle& job) const
{
    if (!job) return;
    std::exception_ptr exception;
    {
        std::scoped_lock lock(job.m_State->mutex);
        exception = job.m_State->exception;
    }
    if (exception) std::rethrow_exception(exception);
}
