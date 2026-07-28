#include "EditorSearch.h"

#include <algorithm>
#include <cctype>
#include <limits>

namespace
{
    std::string Normalize(std::string value)
    {
        std::transform(value.begin(), value.end(), value.begin(), [](const unsigned char ch)
            {
                return ch < 128 ? static_cast<char>(std::tolower(ch)) : static_cast<char>(ch);
            });
        return value;
    }

    std::vector<std::string> Tokens(const std::string& value)
    {
        std::vector<std::string> result;
        std::string token;
        for (const unsigned char ch : value)
        {
            if (ch >= 128 || std::isalnum(ch))
            {
                token.push_back(static_cast<char>(ch));
            }
            else if (!token.empty())
            {
                result.push_back(std::move(token));
                token.clear();
            }
        }
        if (!token.empty())
        {
            result.push_back(std::move(token));
        }
        return result;
    }

    std::string Acronym(const std::vector<std::string>& tokens)
    {
        std::string result;
        for (const std::string& token : tokens)
        {
            if (!token.empty())
            {
                result.push_back(token.front());
            }
        }
        return result;
    }

    bool StartsWith(const std::string& value, const std::string& prefix)
    {
        return value.size() >= prefix.size() &&
            value.compare(0, prefix.size(), prefix) == 0;
    }

    void AddReason(std::vector<MiniEngine::EditorSearchReason>& reasons,
        const MiniEngine::EditorSearchReason reason)
    {
        if (std::find(reasons.begin(), reasons.end(), reason) == reasons.end())
        {
            reasons.push_back(reason);
        }
    }

    bool HasContext(const MiniEngine::EditorSearchItem& item, const std::string& context)
    {
        const std::string normalized = Normalize(context);
        return std::any_of(item.contexts.begin(), item.contexts.end(), [&](const std::string& candidate)
            {
                return Normalize(candidate) == normalized;
            });
    }
}

namespace MiniEngine
{
    bool EditorSearchIndex::Upsert(EditorSearchItem item)
    {
        if (item.id.empty() || item.label.empty())
        {
            return false;
        }

        const auto existing = std::find_if(items.begin(), items.end(), [&](const EditorSearchItem& candidate)
            {
                return candidate.id == item.id;
            });
        if (existing != items.end())
        {
            *existing = std::move(item);
            return true;
        }
        items.push_back(std::move(item));
        return true;
    }

    void EditorSearchIndex::ReplaceOwner(const std::string& owner, std::vector<EditorSearchItem> replacements)
    {
        RemoveOwner(owner);
        for (EditorSearchItem& item : replacements)
        {
            item.owner = owner;
            Upsert(std::move(item));
        }
    }

    bool EditorSearchIndex::Remove(const std::string& id)
    {
        const auto oldSize = items.size();
        std::erase_if(items, [&](const EditorSearchItem& item) { return item.id == id; });
        return items.size() != oldSize;
    }

    std::size_t EditorSearchIndex::RemoveOwner(const std::string& owner)
    {
        const auto oldSize = items.size();
        std::erase_if(items, [&](const EditorSearchItem& item) { return item.owner == owner; });
        return oldSize - items.size();
    }

    void EditorSearchIndex::Clear()
    {
        items.clear();
    }

    void EditorSearchIndex::SetGeneration(const std::uint64_t value) noexcept
    {
        generation = value;
    }

    std::vector<EditorSearchResult> EditorSearchIndex::Search(const EditorSearchQuery& query) const
    {
        std::vector<EditorSearchResult> results;
        if ((query.expectedGeneration != 0 && query.expectedGeneration != generation) ||
            (query.cancellationRequested && query.cancellationRequested()))
        {
            return results;
        }
        const std::string normalizedQuery = Normalize(query.text);
        const auto queryTokens = Tokens(normalizedQuery);

        for (const EditorSearchItem& item : items)
        {
            if (query.cancellationRequested && query.cancellationRequested())
            {
                return {};
            }
            if (!query.allowedIds.empty() && !query.allowedIds.contains(item.id))
            {
                continue;
            }

            EditorSearchResult result;
            result.item = item;
            const std::string label = Normalize(item.label);
            const std::string category = Normalize(item.category);
            const auto labelTokens = Tokens(label);

            if (!normalizedQuery.empty())
            {
                bool matched = false;
                if (label == normalizedQuery)
                {
                    result.score += 10000;
                    AddReason(result.reasons, EditorSearchReason::Exact);
                    matched = true;
                }
                else if (StartsWith(label, normalizedQuery))
                {
                    result.score += 7000;
                    AddReason(result.reasons, EditorSearchReason::Prefix);
                    matched = true;
                }

                const bool allTokenPrefixes = !queryTokens.empty() &&
                    std::all_of(queryTokens.begin(), queryTokens.end(), [&](const std::string& queryToken)
                        {
                            return std::any_of(labelTokens.begin(), labelTokens.end(), [&](const std::string& labelToken)
                                {
                                    return StartsWith(labelToken, queryToken);
                                });
                        });
                if (allTokenPrefixes)
                {
                    result.score += 5000;
                    AddReason(result.reasons, EditorSearchReason::TokenPrefix);
                    matched = true;
                }
                if (StartsWith(Acronym(labelTokens), normalizedQuery))
                {
                    result.score += 4000;
                    AddReason(result.reasons, EditorSearchReason::Acronym);
                    matched = true;
                }
                if (label.find(normalizedQuery) != std::string::npos ||
                    category.find(normalizedQuery) != std::string::npos)
                {
                    result.score += 2500;
                    AddReason(result.reasons, EditorSearchReason::Substring);
                    matched = true;
                }

                for (const std::string& keyword : item.keywords)
                {
                    const std::string normalizedKeyword = Normalize(keyword);
                    if (normalizedKeyword.find(normalizedQuery) != std::string::npos ||
                        StartsWith(normalizedKeyword, normalizedQuery))
                    {
                        result.score += 1800;
                        AddReason(result.reasons, EditorSearchReason::Keyword);
                        matched = true;
                        break;
                    }
                }
                if (!matched)
                {
                    continue;
                }
            }

            for (const std::string& context : query.contexts)
            {
                if (HasContext(item, context))
                {
                    result.score += 800;
                    AddReason(result.reasons, EditorSearchReason::Context);
                }
            }
            if (item.favourite)
            {
                result.score += 600;
                AddReason(result.reasons, EditorSearchReason::Favourite);
            }
            if (item.recentWeight > 0)
            {
                result.score += std::min(item.recentWeight, 500);
                AddReason(result.reasons, EditorSearchReason::Recent);
            }
            if (item.priority != 0)
            {
                result.score += std::clamp(item.priority, -500, 500);
                AddReason(result.reasons, EditorSearchReason::Priority);
            }
            results.push_back(std::move(result));
        }

        std::stable_sort(results.begin(), results.end(), [](const EditorSearchResult& left,
            const EditorSearchResult& right)
            {
                if (left.score != right.score)
                {
                    return left.score > right.score;
                }
                if (left.item.label != right.item.label)
                {
                    return left.item.label < right.item.label;
                }
                return left.item.id < right.item.id;
            });
        if (query.resultOffset >= results.size())
        {
            results.clear();
        }
        else if (query.resultOffset > 0)
        {
            results.erase(results.begin(), results.begin() + static_cast<std::ptrdiff_t>(query.resultOffset));
        }
        if (results.size() > query.maximumResults)
        {
            results.resize(query.maximumResults);
        }
        return results;
    }

    std::size_t EditorSearchIndex::Size() const noexcept
    {
        return items.size();
    }

    std::uint64_t EditorSearchIndex::Generation() const noexcept
    {
        return generation;
    }

    std::size_t EditorSearchIndex::ApproximateMemoryBytes() const noexcept
    {
        std::size_t bytes = sizeof(*this) + items.capacity() * sizeof(EditorSearchItem);
        for (const auto& item : items)
        {
            bytes += item.id.capacity() + item.owner.capacity() + item.label.capacity() + item.category.capacity();
            for (const auto& keyword : item.keywords) bytes += keyword.capacity();
            for (const auto& context : item.contexts) bytes += context.capacity();
        }
        return bytes;
    }

    void EditorSearchSession::Open(std::string initialText)
    {
        query = std::move(initialText);
        open = true;
        focusRequested = true;
        selectedIndex = 0;
        previewRequested = false;
    }

    void EditorSearchSession::Close()
    {
        open = false;
        focusRequested = false;
    }

    void EditorSearchSession::SetQuery(std::string value)
    {
        if (query != value)
        {
            query = std::move(value);
            selectedIndex = 0;
        }
    }

    void EditorSearchSession::BufferText(const std::string& utf8Text)
    {
        query += utf8Text;
    }

    bool EditorSearchSession::ConsumeFocusRequest() noexcept
    {
        const bool requested = focusRequested;
        focusRequested = false;
        return requested;
    }

    bool EditorSearchSession::IsOpen() const noexcept
    {
        return open;
    }

    const std::string& EditorSearchSession::Query() const noexcept
    {
        return query;
    }

    void EditorSearchSession::MoveSelection(const int delta, const std::size_t resultCount) noexcept
    {
        if (resultCount == 0) { selectedIndex = 0; return; }
        const auto count = static_cast<long long>(resultCount);
        const auto current = static_cast<long long>(selectedIndex % resultCount);
        selectedIndex = static_cast<std::size_t>((current + delta + count) % count);
    }

    void EditorSearchSession::ResetSelection() noexcept
    {
        selectedIndex = 0;
    }

    std::size_t EditorSearchSession::SelectedIndex(const std::size_t resultCount) const noexcept
    {
        return resultCount == 0 ? 0 : selectedIndex % resultCount;
    }

    void EditorSearchSession::RequestPreview() noexcept
    {
        previewRequested = true;
    }

    bool EditorSearchSession::ConsumePreviewRequest() noexcept
    {
        const bool requested = previewRequested;
        previewRequested = false;
        return requested;
    }

    const char* EditorSearchReasonText(const EditorSearchReason reason) noexcept
    {
        switch (reason)
        {
        case EditorSearchReason::Exact: return "exact match";
        case EditorSearchReason::Prefix: return "name prefix";
        case EditorSearchReason::TokenPrefix: return "token match";
        case EditorSearchReason::Acronym: return "acronym match";
        case EditorSearchReason::Substring: return "text match";
        case EditorSearchReason::Keyword: return "keyword match";
        case EditorSearchReason::Context: return "recommended here";
        case EditorSearchReason::Favourite: return "favourite";
        case EditorSearchReason::Recent: return "recently used";
        case EditorSearchReason::Priority: return "priority";
        }
        return "match";
    }
}
