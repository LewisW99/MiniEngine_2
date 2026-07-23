#pragma once

#include <imgui.h>
#include <imgui_internal.h>

#ifndef IMGUI_HAS_DOCK
#define ImGuiWindowFlags_NoDocking 0
#endif

#if !defined(IMGUI_VERSION_NUM) || IMGUI_VERSION_NUM < 18100
namespace ImGui
{
    inline void BeginDisabled(bool disabled = true)
    {
        PushItemFlag(ImGuiItemFlags_Disabled, disabled);
        PushStyleVar(ImGuiStyleVar_Alpha, disabled ? GetStyle().Alpha * 0.60f : GetStyle().Alpha);
    }

    inline void EndDisabled()
    {
        PopStyleVar();
        PopItemFlag();
    }
}
#endif

class ImGuiDisabledScope
{
public:
    explicit ImGuiDisabledScope(const bool disabled = true)
        : active(disabled)
    {
        if (active)
        {
            ImGui::BeginDisabled(true);
        }
    }

    ~ImGuiDisabledScope()
    {
        if (active)
        {
            ImGui::EndDisabled();
        }
    }

    ImGuiDisabledScope(const ImGuiDisabledScope&) = delete;
    ImGuiDisabledScope& operator=(const ImGuiDisabledScope&) = delete;

private:
    bool active = false;
};
