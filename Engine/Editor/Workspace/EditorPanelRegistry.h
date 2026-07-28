#pragma once

#include <string>
#include <vector>

namespace MiniEngine
{
    struct EditorPanelDescriptor
    {
        std::string id;
        std::string title;
        std::string owner;
        bool defaultOpen = true;
    };

    class EditorPanelRegistry
    {
    public:
        bool Register(EditorPanelDescriptor descriptor);
        bool SetOpen(const std::string& id, bool open);
        [[nodiscard]] bool IsOpen(const std::string& id) const;
        [[nodiscard]] const EditorPanelDescriptor* Find(const std::string& id) const;
        [[nodiscard]] const std::vector<EditorPanelDescriptor>& Panels() const noexcept;
        void ResetDefaults();
        void OpenAll();
        void CloseAll();

    private:
        struct Entry
        {
            EditorPanelDescriptor descriptor;
            bool open = false;
        };

        std::vector<Entry> entries;
        mutable std::vector<EditorPanelDescriptor> descriptorView;
    };
}
