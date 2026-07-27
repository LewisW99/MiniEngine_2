#include "pch.h"
#include "ProfilerOverlay.h"
#include "Core/Profiling/CpuProfiler.h"

ProfilerOverlay::ProfilerOverlay(Allocator* allocator)
    : m_Allocator(allocator), m_FrameCount(0), m_AccumTime(0.0f) {
}

void ProfilerOverlay::update(float frameTimeMs) {
    MINIENGINE_PROFILE_ZONE("ProfilerOverlay::update");
    CpuProfiler::Instance().RecordFrame(frameTimeMs);
    m_FrameCount++;
    m_AccumTime += frameTimeMs;

    if (m_AccumTime >= 1000.0f) { // once per second
        float fps = (m_FrameCount * 1000.0f) / m_AccumTime;

        auto stats = m_Allocator->getStats();
        CpuProfiler::Instance().SetCounter("memory.current_bytes", static_cast<std::int64_t>(stats.totalAllocated));
        CpuProfiler::Instance().SetCounter("memory.peak_bytes", static_cast<std::int64_t>(stats.peakUsage));
        CpuProfiler::Instance().SetCounter("memory.allocations", static_cast<std::int64_t>(stats.allocationCount));

        std::cout << "==== Profiler Overlay ====\n";
        std::cout << "FPS: " << fps
            << " | Frame Time: " << (m_AccumTime / m_FrameCount) << " ms\n";
        std::cout << "Allocator Stats: total=" << stats.totalAllocated
            << " bytes, peak=" << stats.peakUsage
            << " bytes, allocations=" << stats.allocationCount << "\n";
        std::cout << "==========================\n";

        // reset counters
        m_FrameCount = 0;
        m_AccumTime = 0.0f;
    }
}
