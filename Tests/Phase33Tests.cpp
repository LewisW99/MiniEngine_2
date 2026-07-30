#include "Phase33Tests.h"
#include "MiniTest.h"

#include "../Engine/Editor/Projects/ProjectCreationWorkflow.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <set>

namespace
{
    std::filesystem::path FindRepositoryRoot()
    {
        std::filesystem::path candidate = std::filesystem::current_path();
        for (int depth = 0; depth < 8; ++depth)
        {
            if (std::filesystem::exists(candidate / "MiniEngine.sln")) return candidate;
            if (candidate == candidate.parent_path()) break;
            candidate = candidate.parent_path();
        }
        return std::filesystem::current_path();
    }
}

bool RunPhase33ProjectLearningWorkflowTests()
{
    MiniTestSuite tests;
    tests.Add("Template catalog covers the six public-alpha creation missions", [] {
        const auto& templates = MiniEngine::ProjectCreationWorkflow::Templates();
        const std::set<std::string> ids{
            "lua-gameplay", "visual-scripting", "modern-3d",
            "retro-3d", "dialogue", "runtime-ui"
        };
        for (const std::string& id : ids)
            MiniRequire(std::any_of(templates.begin(), templates.end(),
                [&](const auto& value) { return value.id == id && value.version > 0; }),
                ("required template is missing or unversioned: " + id).c_str());
    });
    tests.Add("Creation preflight blocks unsafe paths and unsupported GPUs with recovery guidance", [] {
        const auto invalid = MiniEngine::ProjectCreationWorkflow::Inspect(
            std::filesystem::path{}, false, false, false);
        MiniRequire(!MiniEngine::ProjectCreationWorkflow::CanCreate(invalid),
            "creation preflight accepted an empty path and missing GPU capability");
        MiniRequire(!MiniEngine::ProjectCreationWorkflow::RecoveryFor("missing-sdk").empty() &&
            !MiniEngine::ProjectCreationWorkflow::RecoveryFor("missing-vcpkg").empty() &&
            !MiniEngine::ProjectCreationWorkflow::RecoveryFor("missing-gpu").empty() &&
            !MiniEngine::ProjectCreationWorkflow::RecoveryFor("corrupt-template").empty(),
            "creation failure did not provide a recovery path");
    });
    tests.Add("Context help is searchable and every Show Me result uses a real command ID", [] {
        const std::set<std::string> commands{
            "scene.add-entity", "scene.save", "play.toggle", "script.new-lua",
            "script.visual-graph", "project.render-profiles", "project.media-ui",
            "project.build-settings", "project.health"
        };
        const auto results = MiniEngine::ProjectCreationWorkflow::SearchHelp("package");
        MiniRequire(!results.empty() && results.front().commandId == "project.build-settings",
            "context help did not rank the packaging action");
        for (const auto& entry : MiniEngine::ProjectCreationWorkflow::HelpEntries())
            MiniRequire(commands.contains(entry.commandId),
                ("Show Me entry references an unknown command ID: " + entry.commandId).c_str());
    });
    tests.Add("Checked-in templates contain no generated paths and all tutorials use current command IDs", [] {
        const std::set<std::string> commands{
            "scene.save", "scene.add-entity", "play.toggle", "project.build-settings",
            "project.health", "project.asset-workflow", "project.render-profiles",
            "project.media-ui", "project.release-manager", "help.context",
            "script.new-lua", "script.visual-graph"
        };
        const std::array<const char*, 8> directories{
            "Blank3D", "GuidedFirstGame", "LuaGameplay", "VisualScripting",
            "Modern3D", "Retro3D", "Dialogue", "RuntimeUI"
        };
        for (const char* directory : directories)
        {
            const auto validation = MiniEngine::ProjectCreationWorkflow::ValidateTemplate(
                FindRepositoryRoot() / "Samples" / "Templates" / directory, commands);
            const std::string message = std::string("checked-in template failed validation: ") + directory +
                (validation.errors.empty() ? "" : " / " + validation.errors.front());
            MiniRequire(validation.valid, message.c_str());
        }
    });
    tests.Add("Template validator rejects machine paths, generated output, and stale tutorial commands", [] {
        const auto root = std::filesystem::temp_directory_path() / "MiniEnginePhase33Template";
        std::filesystem::create_directories(root / "x64" / "Debug");
        {
            std::ofstream descriptor(root / "template.json");
            descriptor << R"({"format":"MiniEngineProjectTemplate","version":1,"id":"bad","tutorials":[{"commandId":"missing.command"}]})";
        }
        {
            std::ofstream generated(root / "x64" / "Debug" / "state.txt");
            generated << "C:\\Users\\Developer\\machine-only";
        }
        const auto validation = MiniEngine::ProjectCreationWorkflow::ValidateTemplate(
            root, { "scene.save" });
        MiniRequire(!validation.valid && validation.errors.size() >= 2,
            "corrupt template passed validation");
        std::error_code error;
        std::filesystem::remove_all(root, error);
    });
    return tests.Run();
}
