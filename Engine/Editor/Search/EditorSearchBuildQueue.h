#pragma once

#include "EditorSearch.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace MiniEngine
{
    class EditorSearchBuildQueue
    {
    public:
        void Queue(std::string owner, std::vector<EditorSearchItem> items, std::uint64_t generation);
        void Cancel();
        bool Tick(EditorSearchIndex& destination, std::size_t maximumItemsPerTick = 256);

        [[nodiscard]] bool Pending() const noexcept;
        [[nodiscard]] std::size_t Processed() const noexcept;
        [[nodiscard]] std::size_t Total() const noexcept;
        [[nodiscard]] std::uint64_t Generation() const noexcept;

    private:
        std::string owner;
        std::vector<EditorSearchItem> source;
        std::vector<EditorSearchItem> staged;
        std::size_t cursor = 0;
        std::uint64_t generation = 0;
        bool pending = false;
        bool cancelled = false;
    };
}
