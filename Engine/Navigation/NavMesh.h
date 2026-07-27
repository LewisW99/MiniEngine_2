#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <mutex>
#include <queue>
#include <string>
#include <utility>
#include <vector>
#include "../JobSystem.h"
#include "../Math/MathTypes.h"

struct NavMeshBuildSettings
{
    float cellSize = 0.5f;
    float agentRadius = 0.35f;
    float agentHeight = 1.8f;
    float maxSlopeDegrees = 45.0f;
    float stepHeight = 0.3f;
};

struct NavMeshObstacle
{
    Vec3 minimum{};
    Vec3 maximum{};
};

class NavMesh
{
public:
    bool Build(const Vec3& minimum, const Vec3& maximum,
        const std::vector<NavMeshObstacle>& obstacles,
        const NavMeshBuildSettings& settings,
        const std::atomic<bool>* cancellation = nullptr,
        std::string* error = nullptr)
    {
        Clear();
        if (settings.cellSize <= 0.01f || maximum.x <= minimum.x || maximum.z <= minimum.z)
        {
            if (error != nullptr) *error = "Navmesh bounds or cell size are invalid";
            return false;
        }
        m_Minimum = minimum;
        m_Maximum = maximum;
        m_Settings = settings;
        m_Width = std::max(1, static_cast<int>(std::ceil((maximum.x - minimum.x) / settings.cellSize)));
        m_Height = std::max(1, static_cast<int>(std::ceil((maximum.z - minimum.z) / settings.cellSize)));
        if (static_cast<std::uint64_t>(m_Width) * static_cast<std::uint64_t>(m_Height) > 4'000'000ull)
        {
            if (error != nullptr) *error = "Navmesh exceeds the bounded RC cell budget";
            Clear();
            return false;
        }
        m_Walkable.assign(static_cast<std::size_t>(m_Width * m_Height), true);
        for (int z = 0; z < m_Height; ++z)
        {
            if (cancellation != nullptr && cancellation->load(std::memory_order_acquire))
            {
                if (error != nullptr) *error = "Navmesh build cancelled";
                Clear();
                return false;
            }
            for (int x = 0; x < m_Width; ++x)
            {
                const Vec3 center = CellCenter(x, z);
                for (const auto& obstacle : obstacles)
                {
                    const float padding = std::max(settings.agentRadius, 0.0f);
                    if (center.x >= obstacle.minimum.x - padding && center.x <= obstacle.maximum.x + padding &&
                        center.z >= obstacle.minimum.z - padding && center.z <= obstacle.maximum.z + padding)
                    {
                        m_Walkable[Index(x, z)] = false;
                        break;
                    }
                }
            }
        }
        m_Ready = true;
        if (error != nullptr) error->clear();
        return true;
    }

    std::vector<Vec3> FindPath(const Vec3& start, const Vec3& destination) const
    {
        if (!m_Ready) return {};
        const auto [sx, sz] = ToCell(start);
        const auto [gx, gz] = ToCell(destination);
        if (!IsWalkable(sx, sz) || !IsWalkable(gx, gz)) return {};

        struct QueueNode { int index; float score; };
        struct Compare { bool operator()(const QueueNode& a, const QueueNode& b) const { return a.score > b.score; } };
        const int count = m_Width * m_Height;
        std::vector<float> cost(static_cast<std::size_t>(count), std::numeric_limits<float>::infinity());
        std::vector<int> parent(static_cast<std::size_t>(count), -1);
        std::priority_queue<QueueNode, std::vector<QueueNode>, Compare> open;
        const int startIndex = static_cast<int>(Index(sx, sz));
        const int goalIndex = static_cast<int>(Index(gx, gz));
        cost[static_cast<std::size_t>(startIndex)] = 0.0f;
        open.push({ startIndex, 0.0f });
        constexpr int offsets[8][2] = {{1,0},{-1,0},{0,1},{0,-1},{1,1},{1,-1},{-1,1},{-1,-1}};
        while (!open.empty())
        {
            const int current = open.top().index;
            open.pop();
            if (current == goalIndex) break;
            const int x = current % m_Width;
            const int z = current / m_Width;
            for (const auto& offset : offsets)
            {
                const int nx = x + offset[0];
                const int nz = z + offset[1];
                if (!IsWalkable(nx, nz)) continue;
                if (offset[0] != 0 && offset[1] != 0 &&
                    (!IsWalkable(x + offset[0], z) || !IsWalkable(x, z + offset[1]))) continue;
                const int next = static_cast<int>(Index(nx, nz));
                const float step = (offset[0] == 0 || offset[1] == 0) ? 1.0f : 1.41421356f;
                const float nextCost = cost[static_cast<std::size_t>(current)] + step;
                if (nextCost >= cost[static_cast<std::size_t>(next)]) continue;
                cost[static_cast<std::size_t>(next)] = nextCost;
                parent[static_cast<std::size_t>(next)] = current;
                const float dx = static_cast<float>(gx - nx);
                const float dz = static_cast<float>(gz - nz);
                open.push({ next, nextCost + std::sqrt(dx * dx + dz * dz) });
            }
        }
        if (goalIndex != startIndex && parent[static_cast<std::size_t>(goalIndex)] < 0) return {};
        std::vector<Vec3> reverse;
        for (int current = goalIndex; current >= 0; current = parent[static_cast<std::size_t>(current)])
        {
            reverse.push_back(CellCenter(current % m_Width, current / m_Width));
            if (current == startIndex) break;
        }
        std::reverse(reverse.begin(), reverse.end());
        if (!reverse.empty()) { reverse.front() = start; reverse.back() = destination; }
        return Smooth(reverse);
    }

    void Clear() { m_Walkable.clear(); m_Width = 0; m_Height = 0; m_Ready = false; }
    bool IsReady() const { return m_Ready; }
    int Width() const { return m_Width; }
    int Height() const { return m_Height; }
    const std::vector<bool>& WalkableCells() const { return m_Walkable; }

private:
    std::size_t Index(const int x, const int z) const { return static_cast<std::size_t>(z * m_Width + x); }
    bool IsWalkable(const int x, const int z) const
    {
        return x >= 0 && z >= 0 && x < m_Width && z < m_Height && m_Walkable[Index(x, z)];
    }
    Vec3 CellCenter(const int x, const int z) const
    {
        return { m_Minimum.x + (static_cast<float>(x) + 0.5f) * m_Settings.cellSize,
            m_Minimum.y, m_Minimum.z + (static_cast<float>(z) + 0.5f) * m_Settings.cellSize };
    }
    std::pair<int, int> ToCell(const Vec3& point) const
    {
        const int x = std::clamp(static_cast<int>((point.x - m_Minimum.x) / m_Settings.cellSize), 0, m_Width - 1);
        const int z = std::clamp(static_cast<int>((point.z - m_Minimum.z) / m_Settings.cellSize), 0, m_Height - 1);
        return { x, z };
    }
    bool HasLine(const Vec3& a, const Vec3& b) const
    {
        auto [x0, z0] = ToCell(a); const auto [x1, z1] = ToCell(b);
        const int dx = std::abs(x1 - x0), dz = std::abs(z1 - z0);
        const int sx = x0 < x1 ? 1 : -1, sz = z0 < z1 ? 1 : -1;
        int error = dx - dz;
        for (;;) { if (!IsWalkable(x0, z0)) return false; if (x0 == x1 && z0 == z1) return true;
            const int twice = error * 2; if (twice > -dz) { error -= dz; x0 += sx; } if (twice < dx) { error += dx; z0 += sz; } }
    }
    std::vector<Vec3> Smooth(const std::vector<Vec3>& path) const
    {
        if (path.size() <= 2) return path;
        std::vector<Vec3> result{ path.front() };
        std::size_t anchor = 0;
        while (anchor + 1 < path.size())
        {
            std::size_t furthest = anchor + 1;
            for (std::size_t candidate = furthest + 1; candidate < path.size(); ++candidate)
                if (HasLine(path[anchor], path[candidate])) furthest = candidate; else break;
            result.push_back(path[furthest]); anchor = furthest;
        }
        return result;
    }

    Vec3 m_Minimum{};
    Vec3 m_Maximum{};
    NavMeshBuildSettings m_Settings{};
    int m_Width = 0;
    int m_Height = 0;
    std::vector<bool> m_Walkable;
    bool m_Ready = false;
};

struct AsyncNavMeshBuild
{
    JobHandle job;
    std::shared_ptr<NavMesh> mesh = std::make_shared<NavMesh>();
    std::shared_ptr<std::atomic<bool>> cancelled = std::make_shared<std::atomic<bool>>(false);
    std::shared_ptr<std::atomic<bool>> finished = std::make_shared<std::atomic<bool>>(false);
    std::shared_ptr<std::mutex> mutex = std::make_shared<std::mutex>();
    std::shared_ptr<std::string> error = std::make_shared<std::string>();
};

inline AsyncNavMeshBuild BuildNavMeshAsync(JobSystem& jobs, const Vec3& minimum, const Vec3& maximum,
    std::vector<NavMeshObstacle> obstacles, const NavMeshBuildSettings settings)
{
    AsyncNavMeshBuild request;
    auto mesh = request.mesh; auto cancelled = request.cancelled; auto finished = request.finished;
    auto mutex = request.mutex; auto error = request.error;
    request.job = jobs.CreateJob([mesh, cancelled, finished, mutex, error, minimum, maximum,
        obstacles = std::move(obstacles), settings]() mutable
    {
        std::string localError;
        mesh->Build(minimum, maximum, obstacles, settings, cancelled.get(), &localError);
        { std::scoped_lock lock(*mutex); *error = std::move(localError); }
        finished->store(true, std::memory_order_release);
    });
    jobs.Run(request.job, JobPriority::Background);
    return request;
}
