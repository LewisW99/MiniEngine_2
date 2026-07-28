#include "EditorSearchBuildQueue.h"

#include <algorithm>
#include <utility>

namespace MiniEngine
{
    void EditorSearchBuildQueue::Queue(std::string requestedOwner,
        std::vector<EditorSearchItem> items, const std::uint64_t requestedGeneration)
    {
        owner = std::move(requestedOwner);
        source = std::move(items);
        staged.clear();
        staged.reserve(source.size());
        cursor = 0;
        generation = requestedGeneration;
        pending = true;
        cancelled = false;
    }

    void EditorSearchBuildQueue::Cancel()
    {
        cancelled = true;
    }

    bool EditorSearchBuildQueue::Tick(
        EditorSearchIndex& destination, const std::size_t maximumItemsPerTick)
    {
        if (!pending)
        {
            return false;
        }
        if (cancelled || destination.Generation() > generation)
        {
            source.clear();
            staged.clear();
            pending = false;
            return false;
        }

        const std::size_t end = std::min(source.size(), cursor + std::max<std::size_t>(1, maximumItemsPerTick));
        while (cursor < end)
        {
            staged.push_back(std::move(source[cursor]));
            ++cursor;
        }
        if (cursor < source.size())
        {
            return false;
        }

        destination.ReplaceOwner(owner, std::move(staged));
        destination.SetGeneration(generation);
        source.clear();
        pending = false;
        return true;
    }

    bool EditorSearchBuildQueue::Pending() const noexcept
    {
        return pending;
    }

    std::size_t EditorSearchBuildQueue::Processed() const noexcept
    {
        return cursor;
    }

    std::size_t EditorSearchBuildQueue::Total() const noexcept
    {
        return source.size();
    }

    std::uint64_t EditorSearchBuildQueue::Generation() const noexcept
    {
        return generation;
    }
}
