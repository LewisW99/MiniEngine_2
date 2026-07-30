#include "ProjectCreationWorkflow.h"

#include "../../Core/PathEncoding.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <nlohmann/json.hpp>

namespace
{
    std::string Lower(std::string value)
    {
        std::transform(value.begin(), value.end(), value.begin(), [](const unsigned char character) {
            return static_cast<char>(std::tolower(character));
        });
        return value;
    }

    bool ContainsMachinePath(const std::string& value)
    {
        const std::string lowered = Lower(value);
        return lowered.find("c:\\users\\") != std::string::npos ||
            lowered.find("/users/") != std::string::npos ||
            lowered.find("/home/") != std::string::npos ||
            lowered.find("\\\\") == 0;
    }

    bool ContainsGeneratedOutput(const std::filesystem::path& relative)
    {
        for (const auto& component : relative)
        {
            const std::string value = Lower(component.string());
            if (value == "x64" || value == "debug" || value == "release" ||
                value == "obj" || value == ".vs" || value == "vcpkg_installed")
                return true;
        }
        return false;
    }
}

namespace MiniEngine
{
    const std::vector<ProjectTemplateDescriptor>& ProjectCreationWorkflow::Templates()
    {
        static const std::vector<ProjectTemplateDescriptor> templates{
            { "lua-gameplay", "Lua Gameplay",
                "A compact gameplay loop with input, lifecycle callbacks, and save state.",
                1, "script.new-lua", { "lua", "input", "save" } },
            { "visual-scripting", "Visual Scripting",
                "A pin-based event graph with Begin Play, Tick, and an inspectable Lua translation.",
                1, "script.visual-graph", { "visual-graph", "lua-translation" } },
            { "modern-3d", "Modern 3D",
                "A lit modern-forward scene with scalable quality defaults.",
                1, "project.render-profiles", { "modern-renderer", "lighting" } },
            { "retro-3d", "Retro 3D",
                "A low-resolution retro profile without applying effects to editor UI.",
                1, "project.render-profiles", { "retro-renderer", "scalability" } },
            { "dialogue", "Dialogue",
                "A small trigger-to-dialogue flow with data and Lua callbacks.",
                1, "project.media-ui", { "dialogue", "lua" } },
            { "runtime-ui", "Runtime UI",
                "A keyboard/controller-friendly runtime menu and HUD flow.",
                1, "project.media-ui", { "runtime-ui", "input" } }
        };
        return templates;
    }

    const std::vector<ContextHelpEntry>& ProjectCreationWorkflow::HelpEntries()
    {
        static const std::vector<ContextHelpEntry> entries{
            { "create-entity", "Create an entity", "Open the searchable entity picker.",
                "scene.add-entity", "docs/GETTING_STARTED.md", { "actor", "object", "scene" } },
            { "save-scene", "Save the active scene", "Persist scene changes using the validated scene path.",
                "scene.save", "docs/GETTING_STARTED.md", { "persist", "write" } },
            { "play-game", "Play and debug", "Open the play-mode loop and use pause or stepping.",
                "play.toggle", "docs/FIRST_GAME_TUTORIAL.md", { "run", "test", "pause", "step" } },
            { "create-script", "Create a Lua script", "Create a project-relative Lua source file.",
                "script.new-lua", "docs/TUTORIAL_LUA_INTERACTABLE.md", { "code", "lua", "logic" } },
            { "visual-graph", "Open visual scripting", "Author node graphs with contextual pin search.",
                "script.visual-graph", "docs/VISUAL_SCRIPTING.md", { "blueprint", "node", "pin", "graph" } },
            { "render-profile", "Choose a render profile", "Inspect modern, retro, and scalability settings.",
                "project.render-profiles", "docs/RENDER_PROFILES.md", { "graphics", "retro", "quality" } },
            { "media-ui", "Author dialogue or runtime UI", "Open the audio, dialogue, and UI workflow.",
                "project.media-ui", "docs/RUNTIME_UI.md", { "dialogue", "hud", "menu", "audio" } },
            { "package", "Package the project", "Review profile policy and package preflight before building.",
                "project.build-settings", "docs/PACKAGING.md", { "build", "shipping", "release" } },
            { "diagnose", "Diagnose a project", "Open project health for actionable dependency and asset errors.",
                "project.health", "docs/TROUBLESHOOTING.md", { "missing", "error", "repair" } }
        };
        return entries;
    }

    std::vector<ProjectCreationCheck> ProjectCreationWorkflow::Inspect(
        const std::filesystem::path& parentDirectory,
        const bool sdkAvailable,
        const bool vcpkgAvailable,
        const bool baselineGpuAvailable)
    {
        std::vector<ProjectCreationCheck> checks;
        std::error_code error;
        const bool exists = !parentDirectory.empty() &&
            std::filesystem::is_directory(parentDirectory, error);
        bool writable = false;
        if (exists && !error)
        {
            const auto permissions = std::filesystem::status(parentDirectory, error).permissions();
            writable = !error && permissions != std::filesystem::perms::unknown &&
                (permissions & (std::filesystem::perms::owner_write |
                    std::filesystem::perms::group_write |
                    std::filesystem::perms::others_write)) != std::filesystem::perms::none;
        }
        checks.push_back({
            "writable-path", "Project location is writable", writable, true,
            writable ? ProjectCheckSeverity::Information : ProjectCheckSeverity::Error,
            writable ? MiniEngine::PathEncoding::ToUtf8(parentDirectory) :
                "Choose an existing folder for which the current user has write permission.",
            "Choose another folder or grant write permission; MiniEngine will never redirect the project silently."
        });
        checks.push_back({
            "windows-sdk", "Windows SDK and C++ build tools", sdkAvailable, false,
            sdkAvailable ? ProjectCheckSeverity::Information : ProjectCheckSeverity::Warning,
            sdkAvailable ? "Build tool discovery succeeded." :
                "Native source builds are unavailable; packaged engine binaries can still be used.",
            RecoveryFor("missing-sdk")
        });
        checks.push_back({
            "vcpkg", "Manifest dependency provider", vcpkgAvailable, false,
            vcpkgAvailable ? ProjectCheckSeverity::Information : ProjectCheckSeverity::Warning,
            vcpkgAvailable ? "VCPKG_ROOT is available." :
                "Manifest dependency restore cannot run until VCPKG_ROOT is configured.",
            RecoveryFor("missing-vcpkg")
        });
        checks.push_back({
            "baseline-gpu", "Baseline OpenGL capability", baselineGpuAvailable, true,
            baselineGpuAvailable ? ProjectCheckSeverity::Information : ProjectCheckSeverity::Error,
            baselineGpuAvailable ? "The active adapter meets the baseline feature level." :
                "OpenGL 3.3 core capability was not confirmed.",
            RecoveryFor("missing-gpu")
        });
        return checks;
    }

    bool ProjectCreationWorkflow::CanCreate(const std::vector<ProjectCreationCheck>& checks)
    {
        return std::none_of(checks.begin(), checks.end(), [](const ProjectCreationCheck& check) {
            return check.blocking && !check.passed;
        });
    }

    std::vector<ContextHelpEntry> ProjectCreationWorkflow::SearchHelp(
        const std::string& query,
        const std::size_t maximumResults)
    {
        const std::string normalized = Lower(query);
        struct Scored
        {
            int score = 0;
            ContextHelpEntry entry;
        };
        std::vector<Scored> scored;
        for (const ContextHelpEntry& entry : HelpEntries())
        {
            int score = 0;
            if (normalized.empty()) score = 1;
            if (Lower(entry.title).find(normalized) != std::string::npos) score += 100;
            if (Lower(entry.summary).find(normalized) != std::string::npos) score += 40;
            for (const std::string& keyword : entry.keywords)
                if (Lower(keyword).find(normalized) != std::string::npos) score += 20;
            if (score > 0) scored.push_back({ score, entry });
        }
        std::stable_sort(scored.begin(), scored.end(), [](const Scored& left, const Scored& right) {
            if (left.score != right.score) return left.score > right.score;
            return left.entry.id < right.entry.id;
        });
        std::vector<ContextHelpEntry> results;
        for (std::size_t index = 0; index < std::min(maximumResults, scored.size()); ++index)
            results.push_back(std::move(scored[index].entry));
        return results;
    }

    TemplateValidation ProjectCreationWorkflow::ValidateTemplate(
        const std::filesystem::path& templateRoot,
        const std::set<std::string>& registeredCommandIds)
    {
        TemplateValidation result;
        const std::filesystem::path descriptorPath = templateRoot / "template.json";
        std::ifstream input(descriptorPath, std::ios::binary);
        const nlohmann::json root = nlohmann::json::parse(input, nullptr, false);
        if (root.is_discarded() || !root.is_object())
        {
            result.errors.push_back("Template descriptor is missing or malformed.");
            return result;
        }
        if (root.value("format", std::string{}) != "MiniEngineProjectTemplate" ||
            root.value("version", 0) < 1 || root.value("id", std::string{}).empty())
            result.errors.push_back("Template identity or version is invalid.");

        const auto tutorials = root.find("tutorials");
        if (tutorials == root.end() || !tutorials->is_array())
            result.errors.push_back("Template does not define a tutorial.");
        else
        {
            for (const auto& tutorial : *tutorials)
            {
                const std::string commandId = tutorial.value("commandId", "");
                if (commandId.empty() || !registeredCommandIds.contains(commandId))
                    result.errors.push_back("Tutorial references an unknown command ID: " + commandId);
            }
        }

        std::error_code error;
        for (const auto& entry : std::filesystem::recursive_directory_iterator(templateRoot, error))
        {
            if (error) break;
            const std::filesystem::path relative = entry.path().lexically_relative(templateRoot);
            if (ContainsGeneratedOutput(relative))
                result.errors.push_back("Template includes generated output: " + relative.generic_string());
            if (!entry.is_regular_file()) continue;
            std::ifstream file(entry.path(), std::ios::binary);
            const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
            if (ContainsMachinePath(text))
                result.errors.push_back("Template includes a machine-specific path: " + relative.generic_string());
        }
        if (error) result.errors.push_back("Template tree could not be enumerated.");
        result.valid = result.errors.empty();
        return result;
    }

    std::string ProjectCreationWorkflow::RecoveryFor(const std::string& failureId)
    {
        if (failureId == "missing-sdk")
            return "Install the Visual Studio C++ workload and a supported Windows SDK, then rerun dependency checks.";
        if (failureId == "missing-vcpkg")
            return "Set VCPKG_ROOT to the vcpkg installation and run manifest restore for x64-windows.";
        if (failureId == "missing-gpu")
            return "Update the display driver or select the Potato profile on an adapter supporting OpenGL 3.3 core.";
        if (failureId == "corrupt-template")
            return "Restore Samples/Templates from source control and rerun tools/validate-project-templates.ps1.";
        return "Open Project Health for the exact failing check and a repository-relative recovery command.";
    }
}
