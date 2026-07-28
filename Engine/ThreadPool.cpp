#include "pch.h"
#include "ThreadPool.h"
#include <algorithm>
#include <cstdlib>
#include <iostream>

namespace
{
    bool ShouldLogThreadPoolLifecycle()
    {
#if defined(_WIN32)
        char* value = nullptr;
        size_t length = 0;
        if (_dupenv_s(&value, &length, "MINIENGINE_LOG_THREADPOOL") != 0 || value == nullptr)
        {
            return false;
        }

        const bool enabled = length > 0 && value[0] != '\0' && value[0] != '0';
        std::free(value);
        return enabled;
#else
        const char* value = std::getenv("MINIENGINE_LOG_THREADPOOL");
        return value != nullptr && value[0] != '\0' && value[0] != '0';
#endif
    }
}

ThreadPool::ThreadPool(size_t threadCount)
{
    if (threadCount == 0)
        threadCount = 1;

    m_Workers.reserve(threadCount);
    for (size_t i = 0; i < threadCount; ++i)
    {
        m_Workers.emplace_back([this] { WorkerLoop(); });
    }

    if (ShouldLogThreadPoolLifecycle())
    {
        std::cout << "[ThreadPool] Started " << m_Workers.size() << " threads.\n";
    }
}

ThreadPool::~ThreadPool()
{
    {
        std::scoped_lock lock(m_QueueMutex);
        m_Stop.store(true, std::memory_order_release);
    }
    m_Condition.notify_all();

    for (auto& thread : m_Workers)
        if (thread.joinable()) thread.join();

    if (ShouldLogThreadPoolLifecycle())
    {
        std::cout << "[ThreadPool] Shutdown complete.\n";
    }
}

bool ThreadPool::Submit(std::function<void()> task, const std::size_t priority)
{
    {
        std::scoped_lock lock(m_QueueMutex);
        if (m_Stop) return false;
        m_Tasks[std::min<std::size_t>(priority, m_Tasks.size() - 1)].push_back(std::move(task));
    }
    m_Condition.notify_one();
    return true;
}

bool ThreadPool::TryTakeTask(std::function<void()>& task)
{
    std::scoped_lock lock(m_QueueMutex);
    for (auto& queue : m_Tasks)
    {
        if (!queue.empty())
        {
            task = std::move(queue.front());
            queue.pop_front();
            return true;
        }
    }
    return false;
}

bool ThreadPool::TryExecuteOne()
{
    std::function<void()> task;
    if (!TryTakeTask(task)) return false;
    task();
    return true;
}

void ThreadPool::WorkerLoop()
{
    while (true)
    {
        std::function<void()> job;

        {
            std::unique_lock lock(m_QueueMutex);
            m_Condition.wait(lock, [this] {
                return m_Stop || std::any_of(m_Tasks.begin(), m_Tasks.end(),
                    [](const auto& queue) { return !queue.empty(); });
                });
            const bool queuesEmpty = std::all_of(m_Tasks.begin(), m_Tasks.end(),
                [](const auto& queue) { return queue.empty(); });
            if (m_Stop && queuesEmpty) return;
            for (auto& queue : m_Tasks)
            {
                if (!queue.empty())
                {
                    job = std::move(queue.front());
                    queue.pop_front();
                    break;
                }
            }
        }

        try
        {
            job();
        }
        catch (const std::exception& e)
        {
            std::cerr << "[ThreadPool] Task threw exception: " << e.what() << "\n";
        }
    }
}

size_t ThreadPool::GetQueueSize() const
{
    std::scoped_lock lock(m_QueueMutex);
    std::size_t size = 0;
    for (const auto& queue : m_Tasks) size += queue.size();
    return size;
}
