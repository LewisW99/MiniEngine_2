#pragma once

#include "../Search/EditorSearch.h"

#include <functional>
#include <string>
#include <vector>

namespace MiniEngine
{
    struct EditorCommand
    {
        std::string id;
        std::string label;
        std::string category;
        std::vector<std::string> keywords;
        std::string shortcut;
        std::function<bool()> enabled;
        std::function<void()> execute;
        int priority = 0;
    };

    class EditorCommandRegistry
    {
    public:
        bool Register(EditorCommand command);
        bool Remove(const std::string& id);
        void Clear();

        [[nodiscard]] const EditorCommand* Find(const std::string& id) const;
        [[nodiscard]] const std::vector<EditorCommand>& Commands() const noexcept;
        [[nodiscard]] bool Execute(const std::string& id) const;
        [[nodiscard]] std::vector<EditorSearchItem> SearchItems() const;

    private:
        std::vector<EditorCommand> commands;
    };
}
