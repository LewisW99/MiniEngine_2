#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_set>
#include <vector>

namespace MiniEngine
{
    enum class EditorSearchReason
    {
        Exact,
        Prefix,
        TokenPrefix,
        Acronym,
        Substring,
        Keyword,
        Context,
        Favourite,
        Recent,
        Priority
    };

    struct EditorSearchItem
    {
        std::string id;
        std::string owner;
        std::string label;
        std::string category;
        std::vector<std::string> keywords;
        std::vector<std::string> contexts;
        int priority = 0;
        int recentWeight = 0;
        bool favourite = false;
    };

    struct EditorSearchQuery
    {
        std::string text;
        std::vector<std::string> contexts;
        std::unordered_set<std::string> allowedIds;
        std::size_t maximumResults = 100;
        std::size_t resultOffset = 0;
        std::uint64_t expectedGeneration = 0;
        std::function<bool()> cancellationRequested;
    };

    struct EditorSearchResult
    {
        EditorSearchItem item;
        int score = 0;
        std::vector<EditorSearchReason> reasons;
    };

    class EditorSearchIndex
    {
    public:
        bool Upsert(EditorSearchItem item);
        void ReplaceOwner(const std::string& owner, std::vector<EditorSearchItem> items);
        bool Remove(const std::string& id);
        std::size_t RemoveOwner(const std::string& owner);
        void Clear();
        void SetGeneration(std::uint64_t value) noexcept;

        [[nodiscard]] std::vector<EditorSearchResult> Search(const EditorSearchQuery& query) const;
        [[nodiscard]] std::size_t Size() const noexcept;
        [[nodiscard]] std::uint64_t Generation() const noexcept;
        [[nodiscard]] std::size_t ApproximateMemoryBytes() const noexcept;

    private:
        std::vector<EditorSearchItem> items;
        std::uint64_t generation = 1;
    };

    class EditorSearchSession
    {
    public:
        void Open(std::string initialText = {});
        void Close();
        void SetQuery(std::string query);
        void BufferText(const std::string& utf8Text);
        [[nodiscard]] bool ConsumeFocusRequest() noexcept;
        [[nodiscard]] bool IsOpen() const noexcept;
        [[nodiscard]] const std::string& Query() const noexcept;
        void MoveSelection(int delta, std::size_t resultCount) noexcept;
        void ResetSelection() noexcept;
        [[nodiscard]] std::size_t SelectedIndex(std::size_t resultCount) const noexcept;
        void RequestPreview() noexcept;
        [[nodiscard]] bool ConsumePreviewRequest() noexcept;

    private:
        std::string query;
        bool open = false;
        bool focusRequested = false;
        std::size_t selectedIndex = 0;
        bool previewRequested = false;
    };

    [[nodiscard]] const char* EditorSearchReasonText(EditorSearchReason reason) noexcept;
}
