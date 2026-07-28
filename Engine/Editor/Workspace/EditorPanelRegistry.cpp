#include "EditorPanelRegistry.h"

#include <algorithm>
#include <utility>

namespace MiniEngine
{
    bool EditorPanelRegistry::Register(EditorPanelDescriptor descriptor)
    {
        if (descriptor.id.empty() || descriptor.title.empty() ||
            Find(descriptor.id) != nullptr)
        {
            return false;
        }
        entries.push_back({ std::move(descriptor), false });
        entries.back().open = entries.back().descriptor.defaultOpen;
        descriptorView.clear();
        return true;
    }

    bool EditorPanelRegistry::SetOpen(const std::string& id, const bool open)
    {
        const auto found = std::find_if(entries.begin(), entries.end(), [&](const Entry& entry)
            {
                return entry.descriptor.id == id;
            });
        if (found == entries.end())
        {
            return false;
        }
        found->open = open;
        return true;
    }

    bool EditorPanelRegistry::IsOpen(const std::string& id) const
    {
        const auto found = std::find_if(entries.begin(), entries.end(), [&](const Entry& entry)
            {
                return entry.descriptor.id == id;
            });
        return found != entries.end() && found->open;
    }

    const EditorPanelDescriptor* EditorPanelRegistry::Find(const std::string& id) const
    {
        const auto found = std::find_if(entries.begin(), entries.end(), [&](const Entry& entry)
            {
                return entry.descriptor.id == id;
            });
        return found == entries.end() ? nullptr : &found->descriptor;
    }

    const std::vector<EditorPanelDescriptor>& EditorPanelRegistry::Panels() const noexcept
    {
        descriptorView.clear();
        descriptorView.reserve(entries.size());
        for (const Entry& entry : entries)
        {
            descriptorView.push_back(entry.descriptor);
        }
        return descriptorView;
    }

    void EditorPanelRegistry::ResetDefaults()
    {
        for (Entry& entry : entries)
        {
            entry.open = entry.descriptor.defaultOpen;
        }
    }

    void EditorPanelRegistry::OpenAll()
    {
        for (Entry& entry : entries)
        {
            entry.open = true;
        }
    }

    void EditorPanelRegistry::CloseAll()
    {
        for (Entry& entry : entries)
        {
            entry.open = false;
        }
    }
}
