#pragma once

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

struct CpuProfileEvent
{
    std::string name;
    std::uint64_t threadId = 0;
    std::int64_t startMicroseconds = 0;
    std::int64_t durationMicroseconds = 0;
};

struct FrameTimingSummary
{
    double minimumMs = 0.0;
    double averageMs = 0.0;
    double maximumMs = 0.0;
    double p95Ms = 0.0;
};

class CpuProfiler
{
public:
    using Clock = std::chrono::steady_clock;

    static CpuProfiler& Instance()
    {
        static CpuProfiler profiler;
        return profiler;
    }

    void Record(CpuProfileEvent event)
    {
        std::scoped_lock lock(m_Mutex);
        m_Events.push_back(std::move(event));
    }

    void SetCounter(std::string name, const std::int64_t value)
    {
        std::scoped_lock lock(m_Mutex);
        m_Counters[std::move(name)] = value;
    }

    void RecordFrame(const double milliseconds)
    {
        std::scoped_lock lock(m_Mutex);
        m_FrameTimes.push_back(milliseconds);
        if (m_FrameTimes.size() > 2048) m_FrameTimes.erase(m_FrameTimes.begin());
    }

    [[nodiscard]] FrameTimingSummary GetFrameSummary() const
    {
        std::scoped_lock lock(m_Mutex);
        if (m_FrameTimes.empty()) return {};
        std::vector<double> sorted = m_FrameTimes;
        std::sort(sorted.begin(), sorted.end());
        double total = 0.0;
        for (const double value : sorted) total += value;
        const std::size_t p95 = std::min(sorted.size() - 1,
            static_cast<std::size_t>(static_cast<double>(sorted.size() - 1) * 0.95));
        return { sorted.front(), total / static_cast<double>(sorted.size()), sorted.back(), sorted[p95] };
    }

    bool ExportChromeTrace(const std::string& path) const
    {
        std::scoped_lock lock(m_Mutex);
        std::ofstream file(path);
        if (!file.is_open()) return false;
        file << "{\n  \"traceEvents\": [\n";
        bool first = true;
        for (const auto& event : m_Events)
        {
            if (!first) file << ",\n";
            first = false;
            file << "    {\"name\":\"" << Escape(event.name) << "\",\"ph\":\"X\",\"pid\":1,\"tid\":"
                << event.threadId << ",\"ts\":" << event.startMicroseconds << ",\"dur\":" << event.durationMicroseconds << "}";
        }
        for (const auto& [name, value] : m_Counters)
        {
            if (!first) file << ",\n";
            first = false;
            file << "    {\"name\":\"" << Escape(name) << "\",\"ph\":\"C\",\"pid\":1,\"ts\":0,\"args\":{\"value\":" << value << "}}";
        }
        file << "\n  ]\n}\n";
        return file.good();
    }

    void Clear()
    {
        std::scoped_lock lock(m_Mutex);
        m_Events.clear();
        m_Counters.clear();
        m_FrameTimes.clear();
    }

private:
    static std::string Escape(const std::string& value)
    {
        std::string escaped;
        for (const char ch : value)
        {
            if (ch == '\\' || ch == '"') escaped.push_back('\\');
            escaped.push_back(ch);
        }
        return escaped;
    }

    mutable std::mutex m_Mutex;
    std::vector<CpuProfileEvent> m_Events;
    std::map<std::string, std::int64_t> m_Counters;
    std::vector<double> m_FrameTimes;
};

class ScopedCpuZone
{
public:
    explicit ScopedCpuZone(std::string name)
        : m_Name(std::move(name)), m_Start(CpuProfiler::Clock::now()) {}

    ~ScopedCpuZone()
    {
        const auto end = CpuProfiler::Clock::now();
        const auto epoch = m_Start.time_since_epoch();
        CpuProfiler::Instance().Record({
            std::move(m_Name),
            static_cast<std::uint64_t>(std::hash<std::thread::id>{}(std::this_thread::get_id())),
            std::chrono::duration_cast<std::chrono::microseconds>(epoch).count(),
            std::chrono::duration_cast<std::chrono::microseconds>(end - m_Start).count()
            });
    }

private:
    std::string m_Name;
    CpuProfiler::Clock::time_point m_Start;
};

#define MINIENGINE_PROFILE_ZONE(name) ScopedCpuZone miniEngineCpuZone_##__LINE__(name)
