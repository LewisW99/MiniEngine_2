#include "EditorCommandRegistry.h"

#include <algorithm>

namespace MiniEngine
{
    bool EditorCommandRegistry::Register(EditorCommand command)
    {
        if (command.id.empty() || command.label.empty() || !command.execute)
        {
            return false;
        }
        const auto existing = std::find_if(commands.begin(), commands.end(), [&](const EditorCommand& candidate)
            {
                return candidate.id == command.id;
            });
        if (existing != commands.end())
        {
            *existing = std::move(command);
            return true;
        }
        commands.push_back(std::move(command));
        return true;
    }

    bool EditorCommandRegistry::Remove(const std::string& id)
    {
        const auto oldSize = commands.size();
        std::erase_if(commands, [&](const EditorCommand& command) { return command.id == id; });
        return commands.size() != oldSize;
    }

    void EditorCommandRegistry::Clear()
    {
        commands.clear();
    }

    const EditorCommand* EditorCommandRegistry::Find(const std::string& id) const
    {
        const auto found = std::find_if(commands.begin(), commands.end(), [&](const EditorCommand& command)
            {
                return command.id == id;
            });
        return found == commands.end() ? nullptr : &*found;
    }

    const std::vector<EditorCommand>& EditorCommandRegistry::Commands() const noexcept
    {
        return commands;
    }

    bool EditorCommandRegistry::Execute(const std::string& id) const
    {
        const EditorCommand* command = Find(id);
        if (command == nullptr || (command->enabled && !command->enabled()))
        {
            return false;
        }
        command->execute();
        return true;
    }

    std::vector<EditorSearchItem> EditorCommandRegistry::SearchItems() const
    {
        std::vector<EditorSearchItem> result;
        result.reserve(commands.size());
        for (const EditorCommand& command : commands)
        {
            EditorSearchItem item;
            item.id = command.id;
            item.owner = "editor.commands";
            item.label = command.label;
            item.category = command.category;
            item.keywords = command.keywords;
            if (!command.shortcut.empty())
            {
                item.keywords.push_back(command.shortcut);
            }
            item.contexts = { "command-palette", command.category };
            item.priority = command.priority;
            result.push_back(std::move(item));
        }
        return result;
    }
}
