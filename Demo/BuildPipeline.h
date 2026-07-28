#pragma once

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include "Editor/Managers/ProjectManager.h"
#include "../Engine/Version.h"

class BuildPipeline
{
public:
    static void WriteRuntimeManifest(const Project& project, const std::filesystem::path& outputRoot)
    {
        nlohmann::json buildScenes = nlohmann::json::array();
        for (const auto& buildScene : project.buildScenes)
        {
            if (!buildScene.included)
            {
                continue;
            }

            for (const auto& scene : project.scenes)
            {
                if (scene.id == buildScene.sceneId)
                {
                    buildScenes.push_back({
                        { "id", scene.id },
                        { "name", scene.name },
                        { "path", std::filesystem::relative(scene.path, project.rootPath).generic_string() },
                        { "buildIndex", buildScene.buildIndex }
                    });
                    break;
                }
            }
        }

        nlohmann::json manifest = {
            { "format", "MiniEngineRuntimeManifest" },
            { "version", 2 },
            { "engineVersion", MiniEngineVersion::Version },
            { "runtimeId", project.runtimeIdentifier },
            { "runtimeIdentifier", project.runtimeIdentifier },
            { "buildProfile", BuildProfileName(project.buildProfile.profile) },
            { "packageProfile", {
                { "name", BuildProfileName(project.buildProfile.profile) },
                { "kind", BuildProfileKind(project.buildProfile.profile) },
                { "copyAssets", project.buildProfile.copyAssets },
                { "copyScripts", project.buildProfile.copyScripts },
                { "includeDebugConsole", project.buildProfile.includeDebugConsole },
                { "renderProfile", project.buildProfile.renderProfile }
            } },
            { "startupScene", project.startupScenePath.lexically_relative(project.rootPath).generic_string() },
            { "window", {
                { "width", project.buildProfile.windowWidth },
                { "height", project.buildProfile.windowHeight },
                { "fullscreen", project.buildProfile.fullscreen }
            } },
            { "renderProfile", project.buildProfile.renderProfile },
            { "includeDebugConsole", project.buildProfile.includeDebugConsole },
            { "buildScenes", buildScenes },
            { "executables", CollectRelativeFilesByExtension(outputRoot, outputRoot, { ".exe" }) },
            { "dynamicLibraries", CollectRelativeFilesByExtension(outputRoot, outputRoot, { ".dll" }) },
            { "assets", CollectRelativeFiles(outputRoot / "Assets", outputRoot) },
            { "scripts", CollectRelativeFiles(outputRoot / "Assets" / "Scripts", outputRoot) },
            { "scenes", CollectRelativeFiles(outputRoot / "Scenes", outputRoot) },
            { "config", CollectRelativeFiles(outputRoot / "Config", outputRoot) },
            { "logs", CollectRelativeFiles(outputRoot / "Logs", outputRoot) },
            { "runtimeData", CollectRelativeFiles(outputRoot / "RuntimeData", outputRoot) },
            { "diagnostics", {
                { "runtimeLog", "Logs/runtime.log" },
                { "runtimeMetrics", "Logs/runtime_metrics.json" },
                { "fatalErrorReport", "Logs/fatal_error.json" },
                { "diagnosticEvents", "Logs/diagnostic_events.jsonl" },
                { "packageReport", "Logs/package_report.txt" },
                { "packageSummary", "Logs/package_summary.md" },
                { "packageValidation", "Config/package_validation.json" }
            } }
        };

        std::ofstream file(outputRoot / "Config" / "runtime_manifest.json");
        if (file.is_open())
        {
            file << manifest.dump(4);
        }
    }

private:
    static const char* BuildProfileName(const BuildProfile profile)
    {
        switch (profile)
        {
        case BuildProfile::DebugGame:
            return "DebugGame";
        case BuildProfile::Release:
            return "Release";
        case BuildProfile::Development:
        default:
            return "Development";
        }
    }

    static const char* BuildProfileKind(const BuildProfile profile)
    {
        return profile == BuildProfile::Release ? "Shipping" : "Development";
    }

    static std::vector<std::string> CollectRelativeFiles(const std::filesystem::path& root, const std::filesystem::path& packageRoot)
    {
        std::vector<std::string> files;
        std::error_code ec;
        if (!std::filesystem::exists(root, ec))
        {
            return files;
        }

        for (const auto& entry : std::filesystem::recursive_directory_iterator(root, ec))
        {
            if (ec || !entry.is_regular_file())
            {
                continue;
            }

            const auto relativePath = std::filesystem::relative(entry.path(), packageRoot, ec);
            files.push_back(ec ? entry.path().generic_string() : relativePath.generic_string());
        }

        return files;
    }

    static std::vector<std::string> CollectRelativeFilesByExtension(const std::filesystem::path& root,
        const std::filesystem::path& packageRoot,
        const std::vector<std::string>& extensions)
    {
        std::vector<std::string> files;
        std::error_code ec;
        if (!std::filesystem::exists(root, ec))
        {
            return files;
        }

        for (const auto& entry : std::filesystem::recursive_directory_iterator(root, ec))
        {
            if (ec || !entry.is_regular_file())
            {
                continue;
            }

            const std::string extension = entry.path().extension().string();
            bool wanted = false;
            for (const std::string& expectedExtension : extensions)
            {
                if (extension == expectedExtension)
                {
                    wanted = true;
                    break;
                }
            }

            if (!wanted)
            {
                continue;
            }

            const auto relativePath = std::filesystem::relative(entry.path(), packageRoot, ec);
            files.push_back(ec ? entry.path().generic_string() : relativePath.generic_string());
        }

        return files;
    }
};
