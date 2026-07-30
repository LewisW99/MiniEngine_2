#define WIN32_LEAN_AND_MEAN
#include "../StartupScreen.h"
#include <imgui.h>
#include "../ImGuiCompat.h"
#include <cstddef>
#include <cstring>
#include <filesystem>
#include <windows.h>
#include <shobjidl.h>
#include <objbase.h>
#include "Projects/RecentProjects.h"
#include "../../Engine/Editor/Projects/ProjectCreationWorkflow.h"
#include <cstdlib>

#pragma comment(lib, "Ole32.lib")

namespace
{
    struct StartupTemplateOption
    {
        const char* id;
        const char* name;
        const char* description;
        const char* tone;
        bool onboardingDefault;
    };

    constexpr StartupTemplateOption kProjectTemplates[] =
    {
        { "guided-first-game", "Guided First Game",
          "A complete first-project checklist with starter gameplay scripts.",
          "Best for a first run or beta mission.", true },
        { "lua-gameplay", "Lua Gameplay",
          "Input, lifecycle, interaction, and save/load Lua examples.",
          "Best for script-first gameplay.", true },
        { "visual-scripting", "Visual Scripting",
          "A pin-based Begin Play and Tick graph with Lua translation.",
          "Best for node-based logic.", true },
        { "modern-3d", "Modern 3D",
          "A lit modern-forward scene with scalable quality defaults.",
          "Best for contemporary 3D rendering.", true },
        { "retro-3d", "Retro 3D",
          "A low-resolution Retro PSX scene and profile.",
          "Best for stylised low-spec games.", true },
        { "dialogue", "Dialogue",
          "A trigger, dialogue data, and Lua callback starter loop.",
          "Best for narrative prototypes.", true },
        { "runtime-ui", "Runtime UI",
          "A controller-friendly menu, HUD, and scene action flow.",
          "Best for UI-led projects.", true },
        { "blank-3d", "Blank 3D",
          "The cleanest possible 3D project with no tutorial checklist.",
          "Best for experienced users.", false }
    };

    constexpr const char* kProjectTemplateNames[] =
    {
        "Guided First Game", "Lua Gameplay", "Visual Scripting", "Modern 3D",
        "Retro 3D", "Dialogue", "Runtime UI", "Blank 3D"
    };

    const StartupTemplateOption& GetSelectedTemplate(int& index)
    {
        constexpr int count = static_cast<int>(sizeof(kProjectTemplates) / sizeof(kProjectTemplates[0]));
        if (index < 0 || index >= count) index = 0;
        return kProjectTemplates[index];
    }
    void DrawMutedWrapped(const char* text)
    {
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        ImGui::TextWrapped("%s", text);
        ImGui::PopStyleColor();
    }

    void DrawInfoBox(const char* title, const char* body)
    {
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImGui::GetStyleColorVec4(ImGuiCol_FrameBg));
        ImGui::BeginChild(title, ImVec2(0.0f, 86.0f), true);
        ImGui::TextUnformatted(title);
        ImGui::Separator();
        DrawMutedWrapped(body);
        ImGui::EndChild();
        ImGui::PopStyleColor();
    }

    bool HasEnvironmentVariable(const char* name)
    {
        char* value = nullptr;
        std::size_t length = 0;
        const errno_t error = _dupenv_s(&value, &length, name);
        const bool present = error == 0 && value != nullptr && length > 1;
        std::free(value);
        return present;
    }

    void ResetNewProjectState(char* projectName, const std::size_t projectNameSize, char* sceneName, const std::size_t sceneNameSize,
        std::filesystem::path& projectLocation, int& projectTemplateIndex, bool& onboardingEnabled, int& lastTemplateIndex)
    {
        if (projectNameSize > 0)
        {
            projectName[0] = '\0';
        }
        strcpy_s(sceneName, sceneNameSize, "Main");
        projectLocation.clear();
        projectTemplateIndex = 0;
        onboardingEnabled = kProjectTemplates[0].onboardingDefault;
        lastTemplateIndex = -1;
    }
}


static std::filesystem::path OpenFolderDialog()
{
    std::filesystem::path result;

    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    bool shouldUninit = SUCCEEDED(hr);

    IFileOpenDialog* dialog = nullptr;
    hr = CoCreateInstance(
        CLSID_FileOpenDialog,
        nullptr,
        CLSCTX_INPROC_SERVER,
        IID_PPV_ARGS(&dialog)
    );

    if (SUCCEEDED(hr))
    {
        DWORD options;
        dialog->GetOptions(&options);
        dialog->SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);

        dialog->SetTitle(L"Select Project Location");

        if (SUCCEEDED(dialog->Show(nullptr)))
        {
            IShellItem* item = nullptr;
            if (SUCCEEDED(dialog->GetResult(&item)))
            {
                PWSTR path = nullptr;
                if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)))
                {
                    result = std::filesystem::path(path);
                    CoTaskMemFree(path);
                }
                item->Release();
            }
        }
        dialog->Release();
    }

    if (shouldUninit)
        CoUninitialize();

    return result;
}

static std::filesystem::path OpenProjectFileDialog()
{
    std::filesystem::path result;

    IFileOpenDialog* dialog = nullptr;
    if (SUCCEEDED(CoCreateInstance(
        CLSID_FileOpenDialog,
        nullptr,
        CLSCTX_INPROC_SERVER,
        IID_PPV_ARGS(&dialog))))
    {
        COMDLG_FILTERSPEC filters[] =
        {
            { L"MiniEngine Project (*.meproj)", L"*.meproj" }
        };

        dialog->SetFileTypes(1, filters);
        dialog->SetTitle(L"Open MiniEngine Project");

        if (SUCCEEDED(dialog->Show(nullptr)))
        {
            IShellItem* item = nullptr;
            if (SUCCEEDED(dialog->GetResult(&item)))
            {
                PWSTR path = nullptr;
                if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)))
                {
                    result = std::filesystem::path(path);
                    CoTaskMemFree(path);
                }
                item->Release();
            }
        }
        dialog->Release();
    }

    return result;
}


StartupResult StartupScreen::Draw()
{
    StartupResult result{};

    ImGui::SetNextWindowPos(
        ImGui::GetMainViewport()->GetCenter(),
        ImGuiCond_Always,
        { 0.5f, 0.5f }
    );

    ImGui::SetNextWindowSize({ 640, 520 }, ImGuiCond_Always);

    ImGui::Begin("Welcome to MiniEngine", nullptr,
        ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_NoDocking);

    ImGui::TextUnformatted("MiniEngine");
    DrawMutedWrapped("Create, open, tune, and package small C++/Lua projects from one focused editor.");
    ImGui::Spacing();

    DrawInfoBox("First Run", "Guided templates create starter Lua scripts under Assets/Scripts and write onboarding state so the editor can point to the next useful step.");

    // ---------------- Buttons ----------------
    if (ImGui::Button("New Project", { -1, 42 }))
    {
        ImGui::OpenPopup("New Project");
    }

    if (ImGui::Button("Open Project", { -1, 42 }))
    {
        auto folder = OpenProjectFileDialog();
        if (!folder.empty())
        {
            result.projectChosen = true;
            result.projectPath = folder;
        }
    }

    // ---------------- New Project Modal ----------------
    static char projectName[128] = "";
    static char sceneName[128] = "Main";
    static std::filesystem::path projectLocation;
    static int projectTemplateIndex = 0;
    static bool onboardingEnabled = true;
    static int lastTemplateIndex = -1;

    if (ImGui::BeginPopupModal("New Project", nullptr,
        ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::SetNextItemWidth(520.0f);
        ImGui::TextUnformatted("Create a new project");
        DrawMutedWrapped("Pick a template, choose a location, and MiniEngine will create project folders, default config, input bindings, and template state.");
        ImGui::Separator();

        ImGui::SetNextItemWidth(360.0f);
        ImGui::InputText("Project Name", projectName, IM_ARRAYSIZE(projectName));
        ImGui::SetNextItemWidth(360.0f);
        ImGui::InputText("Startup Scene", sceneName, IM_ARRAYSIZE(sceneName));

        ImGui::SetNextItemWidth(360.0f);
        if (ImGui::Combo("Template", &projectTemplateIndex, kProjectTemplateNames, IM_ARRAYSIZE(kProjectTemplateNames)) ||
            lastTemplateIndex != projectTemplateIndex)
        {
            const auto& selectedTemplateForDefault = GetSelectedTemplate(projectTemplateIndex);
            onboardingEnabled = selectedTemplateForDefault.onboardingDefault;
            lastTemplateIndex = projectTemplateIndex;
        }

        const auto& selectedTemplate = GetSelectedTemplate(projectTemplateIndex);
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImGui::GetStyleColorVec4(ImGuiCol_FrameBg));
        ImGui::BeginChild("TemplatePreview", ImVec2(520.0f, 104.0f), true);
        ImGui::TextUnformatted(selectedTemplate.name);
        ImGui::Separator();
        ImGui::TextWrapped("%s", selectedTemplate.description);
        DrawMutedWrapped(selectedTemplate.tone);
        ImGui::EndChild();
        ImGui::PopStyleColor();

        if (!selectedTemplate.onboardingDefault)
        {
            onboardingEnabled = false;
            ImGui::BeginDisabled();
        }
        ImGui::Checkbox("Start guided onboarding", &onboardingEnabled);
        if (!selectedTemplate.onboardingDefault)
        {
            ImGui::EndDisabled();
        }

        ImGui::Text("Location:");
        ImGui::SameLine();
        const std::string locationText = projectLocation.empty()
            ? std::string{ "<not selected>" }
            : projectLocation.string();
        ImGui::TextWrapped("%s", locationText.c_str());

        if (ImGui::Button("Browse..."))
        {
            auto folder = OpenFolderDialog();
            if (!folder.empty())
                projectLocation = folder;
        }

        ImGui::Spacing();
        ImGui::Separator();

        const bool sdkAvailable = HasEnvironmentVariable("VCToolsInstallDir") ||
            HasEnvironmentVariable("VSINSTALLDIR");
        const bool vcpkgAvailable = HasEnvironmentVariable("VCPKG_ROOT");
        // Reaching this screen means the editor already created its required GL context.
        const bool baselineGpuAvailable = true;
        const auto checks = MiniEngine::ProjectCreationWorkflow::Inspect(
            projectLocation, sdkAvailable, vcpkgAvailable, baselineGpuAvailable);
        ImGui::SeparatorText("Environment checks");
        for (const auto& check : checks)
        {
            const ImVec4 color = check.passed ? ImVec4(0.4f, 0.9f, 0.5f, 1.0f) :
                (check.blocking ? ImVec4(1.0f, 0.4f, 0.3f, 1.0f) : ImVec4(1.0f, 0.75f, 0.25f, 1.0f));
            ImGui::TextColored(color, "%s %s", check.passed ? "[OK]" : "[ACTION]", check.label.c_str());
            if (!check.passed && ImGui::IsItemHovered()) ImGui::SetTooltip("%s\n%s", check.detail.c_str(), check.recovery.c_str());
        }

        bool canCreate =
            strlen(projectName) > 0 &&
            strlen(sceneName) > 0 &&
            !projectLocation.empty() &&
            MiniEngine::ProjectCreationWorkflow::CanCreate(checks);

        if (!canCreate)
        {
            DrawInfoBox("Ready Check", "Enter a project name and scene, then resolve the blocking path or GPU checks. SDK/vcpkg warnings include recovery guidance but do not block use of packaged binaries.");
        }

        if (!canCreate)
            ImGui::BeginDisabled();

        if (ImGui::Button("Create Project", { 150, 32 }))
        {
            result.projectChosen = true;
            result.projectPath = projectLocation / projectName;
            result.initialSceneName = sceneName;
            result.projectTemplateId = selectedTemplate.id;
            result.onboardingEnabled = onboardingEnabled;

            // Reset state
            ResetNewProjectState(projectName, sizeof(projectName), sceneName, sizeof(sceneName),
                projectLocation, projectTemplateIndex, onboardingEnabled, lastTemplateIndex);

            ImGui::CloseCurrentPopup();
        }

        if (!canCreate)
            ImGui::EndDisabled();

        ImGui::SameLine();

        if (ImGui::Button("Cancel", { 120, 32 }))
        {
            ResetNewProjectState(projectName, sizeof(projectName), sceneName, sizeof(sceneName),
                projectLocation, projectTemplateIndex, onboardingEnabled, lastTemplateIndex);
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }

    if (bShowLoadError)
    {
        ImGui::OpenPopup("Failed to Load Project");
        bShowLoadError = false;
    }

    if (ImGui::BeginPopupModal("Failed to Load Project", nullptr,
        ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::TextWrapped(
            "This project could not be loaded.\n\n"
            "The project file may be invalid, missing, or created with a newer version of MiniEngine."
        );

        ImGui::Separator();

        if (ImGui::Button("OK", { 120, 0 }))
            ImGui::CloseCurrentPopup();

        ImGui::EndPopup();
    }

    ImGui::SeparatorText("Recent Projects");
    ImGui::BeginChild("RecentProjects", ImVec2(0.0f, 0.0f), true);

    const auto& recentProjects = RecentProjects::Get();
    if (recentProjects.empty())
    {
        DrawMutedWrapped("No recent projects yet. Create a Guided First Game project to start with scripts, onboarding, and a clean folder structure.");
    }

    for (const auto& p : recentProjects)
    {
        if (ImGui::Selectable(p.filename().string().c_str()))
        {
            result.projectChosen = true;
            result.projectPath = p;
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetTooltip("%s", p.string().c_str());
        }
    }
    ImGui::EndChild();

    ImGui::End();
    return result;
}

void StartupScreen::NotifyLoadError()
{
	bShowLoadError = true;
}
