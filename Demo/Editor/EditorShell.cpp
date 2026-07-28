#include "../Editor.h"

#include <imgui_internal.h>

#include "../../Engine/Editor/Design/EditorLayout.h"
#include "../../Engine/Editor/Design/EditorTheme.h"
#include "../Editor/Managers/ProjectManager.h"

void Editor::ApplyLayoutPreset(const EditorLayoutPreset preset)
{
    activeLayoutPreset = preset;
    rebuildDockLayout = true;
}

void Editor::DrawStatusBar()
{
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    const float height = 24.0f * themeSettings.dpiScale;
    ImGui::SetNextWindowPos({ viewport->WorkPos.x, viewport->WorkPos.y + viewport->WorkSize.y - height });
    ImGui::SetNextWindowSize({ viewport->WorkSize.x, height });
    ImGui::SetNextWindowViewport(viewport->ID);
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoDocking |
        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,
        ImVec2(EditorTheme::Spacing().mediumGap, EditorTheme::Spacing().smallGap));
    if (ImGui::Begin("##MiniEngineStatusBar", nullptr, flags))
    {
        const auto& project = ProjectManager::GetActive();
        ImGui::Text("%s  |  %s", project.name.c_str(),
            activeScenePath.empty() ? "No scene" : activeScenePath.filename().string().c_str());
        ImGui::SameLine();
        ImGui::TextColored(sceneDirty ? EditorTheme::Color(EditorColorRole::Warning) :
            EditorTheme::Color(EditorColorRole::Success), "| %s", sceneDirty ? "Unsaved" : "Saved");
        ImGui::SameLine();
        ImGui::Text("| %s | %s | %.1f FPS (%.2f ms)",
            engineMode == EngineMode::Play ? "Play" : "Edit",
            packageBuildRunning ? "Build running" : "Background idle",
            ImGui::GetIO().Framerate,
            ImGui::GetIO().Framerate > 0.0f ? 1000.0f / ImGui::GetIO().Framerate : 0.0f);
    }
    ImGui::End();
    ImGui::PopStyleVar();
}

void Editor::BeginDockSpace()
{
    ImGuiWindowFlags windowFlags =
        ImGuiWindowFlags_MenuBar | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoTitleBar |
        ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus;

    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->Pos);
    ImGui::SetNextWindowSize(viewport->Size);
    ImGui::SetNextWindowViewport(viewport->ID);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::Begin("DockSpaceRoot", nullptr, windowFlags);
    ImGui::PopStyleVar(2);

    const ImGuiID dockspaceID = ImGui::GetID("MainDockSpace");
    ImGui::DockSpace(dockspaceID, ImVec2(0.0f, -24.0f * themeSettings.dpiScale),
        ImGuiDockNodeFlags_PassthruCentralNode);

    if (rebuildDockLayout)
    {
        const EditorLayoutSpec& spec = EditorLayout::Describe(activeLayoutPreset);
        ImGui::DockBuilderRemoveNode(dockspaceID);
        ImGui::DockBuilderAddNode(dockspaceID, ImGuiDockNodeFlags_DockSpace);
        ImGui::DockBuilderSetNodeSize(dockspaceID, viewport->Size);

        ImGuiID dockMain = dockspaceID;
        ImGuiID dockLeft = 0;
        ImGuiID dockRight = 0;
        ImGuiID dockBottom = 0;
        ImGui::DockBuilderSplitNode(dockMain, ImGuiDir_Left, spec.leftRatio, &dockLeft, &dockMain);
        ImGui::DockBuilderSplitNode(dockMain, ImGuiDir_Right, spec.rightRatio, &dockRight, &dockMain);
        ImGui::DockBuilderSplitNode(dockMain, ImGuiDir_Down, spec.bottomRatio, &dockBottom, &dockMain);
        for (const auto& panel : spec.leftPanels)
        {
            ImGui::DockBuilderDockWindow(panel.c_str(), dockLeft);
        }
        for (const auto& panel : spec.centrePanels)
        {
            ImGui::DockBuilderDockWindow(panel.c_str(), dockMain);
        }
        for (const auto& panel : spec.rightPanels)
        {
            ImGui::DockBuilderDockWindow(panel.c_str(), dockRight);
        }
        for (const auto& panel : spec.bottomPanels)
        {
            ImGui::DockBuilderDockWindow(panel.c_str(), dockBottom);
        }
        ImGui::DockBuilderFinish(dockspaceID);
        rebuildDockLayout = false;
    }
    ImGui::End();
}
