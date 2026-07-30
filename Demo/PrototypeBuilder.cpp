#include "PrototypeBuilder.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <unordered_set>
#include <vector>
#include <nlohmann/json.hpp>
#ifdef _WIN32
#define NOMINMAX
#include <Windows.h>
#endif
#include "BuildPipeline.h"
#include "Editor/Managers/ProjectManager.h"
#include "PackagingInputPlanner.h"
#include "../Engine/Packaging/PackageManifest.h"
#include "../Engine/Version.h"
#include "../Engine/Core/PathEncoding.h"

namespace
{
    void SetError(std::string* errorOut, const std::string& message)
    {
        if (errorOut != nullptr)
        {
            *errorOut = message;
        }
    }

    void AppendReport(std::string* errorOut, const std::string& message)
    {
        if (errorOut == nullptr || message.empty())
        {
            return;
        }

        if (!errorOut->empty())
        {
            *errorOut += "\n";
        }

        *errorOut += message;
    }

    const char* BuildProfileName(const BuildProfile profile)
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

    const char* BuildProfileKind(const BuildProfile profile)
    {
        return profile == BuildProfile::Release ? "Shipping" : "Development";
    }

    bool AllowsDebugDependencies(const BuildProfile profile)
    {
        return profile == BuildProfile::DebugGame;
    }

    std::string ToLowerCopy(std::string value)
    {
        std::transform(value.begin(), value.end(), value.begin(), [](const unsigned char character)
            {
                return static_cast<char>(std::tolower(character));
            });
        return value;
    }

    bool IsDebugDllName(const std::filesystem::path& path)
    {
        const std::string name = ToLowerCopy(path.filename().string());
        return name == "sdl2d.dll" ||
            name == "glew32d.dll" ||
            name == "zlibd1.dll" ||
            name.find("-mtd.dll") != std::string::npos;
    }

    bool IsDebugPath(const std::filesystem::path& path)
    {
        const std::string text = ToLowerCopy(path.generic_string());
        return text.find("/debug/") != std::string::npos ||
            text.find("/x64/debug/") != std::string::npos ||
            text.find("/debug") != std::string::npos;
    }

    std::uintmax_t FileSizeOrZero(const std::filesystem::path& path)
    {
        std::error_code ec;
        const std::uintmax_t size = std::filesystem::file_size(path, ec);
        return ec ? 0 : size;
    }

    std::uintmax_t DirectorySizeBytes(const std::filesystem::path& root)
    {
        std::uintmax_t total = 0;
        std::error_code ec;
        if (!std::filesystem::exists(root, ec))
        {
            return total;
        }

        for (const auto& entry : std::filesystem::recursive_directory_iterator(root, ec))
        {
            if (ec)
            {
                break;
            }
            if (entry.is_regular_file())
            {
                total += FileSizeOrZero(entry.path());
            }
        }
        return total;
    }

    std::uintmax_t DirectoryBytesByExtension(const std::filesystem::path& root, const std::string& extension)
    {
        std::uintmax_t total = 0;
        std::error_code ec;
        if (!std::filesystem::exists(root, ec))
        {
            return total;
        }

        for (const auto& entry : std::filesystem::recursive_directory_iterator(root, ec))
        {
            if (ec)
            {
                break;
            }
            if (entry.is_regular_file() && ToLowerCopy(entry.path().extension().string()) == extension)
            {
                total += FileSizeOrZero(entry.path());
            }
        }
        return total;
    }

    std::string FormatBytes(const std::uintmax_t bytes)
    {
        std::ostringstream stream;
        const double megabytes = static_cast<double>(bytes) / (1024.0 * 1024.0);
        stream.setf(std::ios::fixed);
        stream.precision(2);
        stream << megabytes << " MB";
        return stream.str();
    }

    std::filesystem::path FindRepositoryRoot(const std::filesystem::path& executableDir, const std::filesystem::path& projectRoot)
    {
        const std::vector<std::filesystem::path> starts = {
            executableDir,
            projectRoot,
            std::filesystem::current_path()
        };

        for (const std::filesystem::path& start : starts)
        {
            std::filesystem::path cursor = start;
            for (int depth = 0; depth < 8 && !cursor.empty(); ++depth)
            {
                std::error_code ec;
                if (std::filesystem::exists(cursor / "Build" / "MiniEngine.Dependencies.props", ec) ||
                    std::filesystem::exists(cursor / "vcpkg_installed", ec))
                {
                    return cursor;
                }

                if (cursor == cursor.parent_path())
                {
                    break;
                }
                cursor = cursor.parent_path();
            }
        }

        return {};
    }

    std::vector<std::string> FindDebugDynamicLibraries(const std::filesystem::path& outputRoot)
    {
        std::vector<std::string> libraries;
        std::error_code ec;
        if (!std::filesystem::exists(outputRoot, ec))
        {
            return libraries;
        }

        for (const auto& entry : std::filesystem::recursive_directory_iterator(outputRoot, ec))
        {
            if (ec || !entry.is_regular_file() || ToLowerCopy(entry.path().extension().string()) != ".dll")
            {
                continue;
            }

            if (!IsDebugDllName(entry.path()))
            {
                continue;
            }

            const auto relativePath = std::filesystem::relative(entry.path(), outputRoot, ec);
            libraries.push_back(ec ? entry.path().filename().generic_string() : relativePath.generic_string());
            ec.clear();
        }

        return libraries;
    }

    bool HasTextExtension(const std::filesystem::path& path)
    {
        const std::string extension = path.extension().string();
        return extension == ".cfg" ||
            extension == ".json" ||
            extension == ".scene" ||
            extension == ".prefab" ||
            extension == ".txt" ||
            extension == ".lua" ||
            extension == ".md";
    }

    std::vector<std::string> FindMissingPackageFiles(const std::filesystem::path& outputRoot,
        const std::vector<std::string>& requiredRelativeFiles)
    {
        std::vector<std::string> missing;
        std::error_code ec;
        for (const std::string& relativeFile : requiredRelativeFiles)
        {
            if (!std::filesystem::exists(outputRoot / relativeFile, ec) || ec)
            {
                missing.push_back(relativeFile);
            }
            ec.clear();
        }
        return missing;
    }

    bool TextContainsAnyNeedle(const std::string& text, const std::vector<std::string>& needles)
    {
        for (const std::string& needle : needles)
        {
            if (!needle.empty() && text.find(needle) != std::string::npos)
            {
                return true;
            }
        }
        return false;
    }

    std::vector<std::string> FindPathLeakFiles(const std::filesystem::path& outputRoot,
        const std::filesystem::path& projectRoot,
        const std::filesystem::path& executableDir)
    {
        std::vector<std::string> leakedFiles;
        std::vector<std::string> needles = {
            MiniEngine::PathEncoding::ToUtf8(projectRoot),
            MiniEngine::PathEncoding::ToUtf8(projectRoot),
            MiniEngine::PathEncoding::ToUtf8(executableDir),
            MiniEngine::PathEncoding::ToUtf8(executableDir),
            "C:\\Users\\",
            "C:\\Libraries\\"
        };

        std::error_code ec;
        for (const auto& entry : std::filesystem::recursive_directory_iterator(outputRoot, ec))
        {
            if (ec || !entry.is_regular_file() || !HasTextExtension(entry.path()))
            {
                continue;
            }

            std::ifstream file(entry.path(), std::ios::in | std::ios::binary);
            if (!file.is_open())
            {
                continue;
            }

            std::ostringstream contents;
            contents << file.rdbuf();
            if (TextContainsAnyNeedle(contents.str(), needles))
            {
                const auto relativePath = std::filesystem::relative(entry.path(), outputRoot, ec);
                leakedFiles.push_back(ec ? entry.path().generic_string() : relativePath.generic_string());
                ec.clear();
            }
        }

        return leakedFiles;
    }

    void WritePackageValidationJson(const std::filesystem::path& outputRoot,
        const Project& project,
        const std::vector<std::string>& requiredFiles,
        const std::vector<std::string>& missingFiles,
        const std::vector<std::string>& pathLeakFiles,
        const std::vector<std::string>& debugDynamicLibraries,
        const std::uintmax_t packageBytes,
        const std::uintmax_t dynamicLibraryBytes,
        const int copiedDllCount,
        const int skippedDebugDllCount)
    {
        nlohmann::json validation = {
            { "format", "MiniEnginePackageValidation" },
            { "version", 2 },
            { "engineVersion", MiniEngineVersion::Version },
            { "runtimeIdentifier", project.runtimeIdentifier },
            { "buildProfile", BuildProfileName(project.buildProfile.profile) },
            { "profileKind", BuildProfileKind(project.buildProfile.profile) },
            { "dependencyPolicy", AllowsDebugDependencies(project.buildProfile.profile) ? "debug-permissive" : "release-only" },
            { "packageBytes", packageBytes },
            { "dynamicLibraryBytes", dynamicLibraryBytes },
            { "copiedDllCount", copiedDllCount },
            { "skippedDebugDllCount", skippedDebugDllCount },
            { "requiredFiles", requiredFiles },
            { "missingRequiredFiles", missingFiles },
            { "pathLeakFiles", pathLeakFiles },
            { "debugDynamicLibraries", debugDynamicLibraries },
            { "passed", missingFiles.empty() && pathLeakFiles.empty() && (AllowsDebugDependencies(project.buildProfile.profile) || debugDynamicLibraries.empty()) }
        };

        std::error_code ec;
        std::filesystem::create_directories(outputRoot / "Config", ec);
        std::ofstream file(outputRoot / "Config" / "package_validation.json", std::ios::out | std::ios::trunc);
        if (file.is_open())
        {
            file << validation.dump(4);
        }
    }

    void WritePackageSummaryMarkdown(const std::filesystem::path& outputRoot,
        const Project& project,
        const std::vector<std::string>& requiredFiles,
        const std::vector<std::string>& missingFiles,
        const std::vector<std::string>& pathLeakFiles,
        const std::vector<std::string>& debugDynamicLibraries,
        const std::uintmax_t packageBytes,
        const std::uintmax_t dynamicLibraryBytes,
        const int copiedDllCount,
        const int skippedDebugDllCount,
        const std::vector<std::string>& packageReport)
    {
        std::error_code ec;
        std::filesystem::create_directories(outputRoot / "Logs", ec);
        std::ofstream file(outputRoot / "Logs" / "package_summary.md", std::ios::out | std::ios::trunc);
        if (!file.is_open())
        {
            return;
        }

        file << "# MiniEngine Package Summary\n\n";
        file << "- Runtime ID: " << project.runtimeIdentifier << "\n";
        file << "- Build Profile: " << BuildProfileName(project.buildProfile.profile) << "\n";
        file << "- Profile Kind: " << BuildProfileKind(project.buildProfile.profile) << "\n";
        file << "- Dependency Policy: " << (AllowsDebugDependencies(project.buildProfile.profile) ? "debug-permissive" : "release-only") << "\n";
        file << "- Render Profile: " << project.buildProfile.renderProfile << "\n";
        file << "- Startup Scene: " << project.startupScenePath.lexically_relative(project.rootPath).generic_string() << "\n";
        file << "- Package Size: " << FormatBytes(packageBytes) << "\n";
        file << "- Dynamic Library Size: " << FormatBytes(dynamicLibraryBytes) << "\n";
        file << "- Copied DLLs: " << copiedDllCount << "\n";
        file << "- Skipped Debug DLLs: " << skippedDebugDllCount << "\n";
        const bool passed = missingFiles.empty() &&
            pathLeakFiles.empty() &&
            (AllowsDebugDependencies(project.buildProfile.profile) || debugDynamicLibraries.empty());
        file << "- Status: " << (passed ? "Passed" : "Failed") << "\n\n";

        file << "## Required Files\n\n";
        for (const std::string& requiredFile : requiredFiles)
        {
            const bool missing = std::find(missingFiles.begin(), missingFiles.end(), requiredFile) != missingFiles.end();
            file << "- [" << (missing ? " " : "x") << "] " << requiredFile << "\n";
        }

        if (!pathLeakFiles.empty())
        {
            file << "\n## Path Leaks\n\n";
            for (const std::string& leakedFile : pathLeakFiles)
            {
                file << "- " << leakedFile << "\n";
            }
        }

        if (!debugDynamicLibraries.empty())
        {
            file << "\n## Debug DLLs\n\n";
            for (const std::string& debugDll : debugDynamicLibraries)
            {
                file << "- " << debugDll << "\n";
            }
        }

        if (!packageReport.empty())
        {
            file << "\n## Packaging Notes\n\n";
            for (const std::string& line : packageReport)
            {
                file << "- " << line << "\n";
            }
        }
    }

    std::string TryRelativeReportPath(const std::filesystem::path& root,
        const std::filesystem::path& value,
        const std::string& prefix)
    {
        if (root.empty())
        {
            return {};
        }

        std::error_code ec;
        const std::filesystem::path relative = std::filesystem::relative(value, root, ec);
        if (ec)
        {
            return {};
        }

        const std::string text = relative.generic_string();
        if (text.empty() || text == "." || text == ".." || text.rfind("../", 0) == 0 || text.find("/../") != std::string::npos)
        {
            return {};
        }

        return prefix + text;
    }

    std::string DescribeReportPath(const std::filesystem::path& value,
        const std::filesystem::path& projectRoot,
        const std::filesystem::path& executableDir,
        const std::filesystem::path& outputRoot)
    {
        if (const std::string packagePath = TryRelativeReportPath(outputRoot, value, "Package/"); !packagePath.empty())
        {
            return packagePath;
        }
        if (const std::string projectPath = TryRelativeReportPath(projectRoot, value, "Project/"); !projectPath.empty())
        {
            return projectPath;
        }
        if (const std::string runtimePath = TryRelativeReportPath(executableDir, value, "Runtime/"); !runtimePath.empty())
        {
            return runtimePath;
        }

        return value.filename().generic_string();
    }
    bool RunAssetWorker(const std::filesystem::path& workerPath,
        const Project& project,
        const std::filesystem::path& cookedRoot,
        std::string& error)
    {
#ifndef _WIN32
        (void)workerPath; (void)project; (void)cookedRoot;
        error = "MiniAssetWorker process isolation is currently available on Windows only.";
        return false;
#else
        if (!std::filesystem::exists(workerPath))
        {
            error = "MiniAssetWorker executable not found: " + MiniEngine::PathEncoding::ToUtf8(workerPath);
            return false;
        }

        const std::filesystem::path requestDirectory = cookedRoot.parent_path() / "RuntimeData" / "AssetWorker";
        const std::filesystem::path stagedSourceRoot = requestDirectory / "Source";
        const std::filesystem::path requestPath = requestDirectory / "request.json";
        const std::filesystem::path responsePath = requestDirectory / "response.json";
        const std::filesystem::path progressPath = requestDirectory / "progress.json";
        std::error_code ec;
        std::filesystem::create_directories(stagedSourceRoot, ec);
        if (ec)
        {
            error = "Failed to create asset worker request directory: " + ec.message();
            return false;
        }

        if (!PackagingInputPlanner::Stage(project, stagedSourceRoot, error))
        {
            return false;
        }

        nlohmann::json request = {
            { "format", "MiniAssetWorkerRequest" }, { "version", 1 },
            { "sourceRoot", MiniEngine::PathEncoding::ToUtf8(stagedSourceRoot) }, { "outputRoot", MiniEngine::PathEncoding::ToUtf8(cookedRoot) },
            { "responsePath", MiniEngine::PathEncoding::ToUtf8(responsePath) }, { "progressPath", MiniEngine::PathEncoding::ToUtf8(progressPath) },
            { "timeoutMs", 120000 }
        };
        {
            std::ofstream file(requestPath, std::ios::trunc);
            file << request.dump(2);
            if (!file.good())
            {
                error = "Failed to write MiniAssetWorker request.";
                return false;
            }
        }

        std::wstring commandLine = L"\"" + workerPath.wstring() + L"\" --request \"" + requestPath.wstring() + L"\"";
        std::vector<wchar_t> mutableCommand(commandLine.begin(), commandLine.end());
        mutableCommand.push_back(L'\0');
        STARTUPINFOW startup{};
        startup.cb = static_cast<DWORD>(sizeof(startup));
        PROCESS_INFORMATION process{};
        const BOOL started = CreateProcessW(workerPath.c_str(), mutableCommand.data(), nullptr, nullptr, FALSE,
            CREATE_NO_WINDOW, nullptr, workerPath.parent_path().c_str(), &startup, &process);
        if (started == FALSE)
        {
            error = "Failed to start MiniAssetWorker (Windows error " + std::to_string(GetLastError()) + ").";
            return false;
        }

        const DWORD waitResult = WaitForSingleObject(process.hProcess, 125000);
        if (waitResult == WAIT_TIMEOUT)
        {
            TerminateProcess(process.hProcess, 4);
            error = "MiniAssetWorker exceeded its packaging timeout.";
        }
        DWORD exitCode = 1;
        GetExitCodeProcess(process.hProcess, &exitCode);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);

        nlohmann::json response;
        std::ifstream responseFile(responsePath);
        if (responseFile.is_open()) response = nlohmann::json::parse(responseFile, nullptr, false);
        const bool succeeded = waitResult == WAIT_OBJECT_0 && exitCode == 0 && response.is_object() && response.value("success", false);
        if (!succeeded && error.empty())
        {
            if (!response.is_object()) error = "MiniAssetWorker did not write a valid response.";
            else if (response.contains("message")) error = response.value("message", "MiniAssetWorker failed.");
            else if (response.contains("errors") && response["errors"].is_array() && !response["errors"].empty())
                error = "MiniAssetWorker quarantined inputs: " + response["errors"].dump();
            else error = "MiniAssetWorker failed without a message.";
        }

        std::filesystem::remove_all(requestDirectory, ec);
        return succeeded;
#endif
    }

}

namespace
{
    bool BuildProjectSnapshot(Project project, std::string* errorOut, PrototypeBuilder::BuildResult* resultOut)
    {
    const std::filesystem::path outputRoot = project.buildOutputPath.is_absolute()
        ? project.buildOutputPath
        : project.rootPath / project.buildOutputPath;
    if (project.buildProfile.profile == BuildProfile::Release)
    {
        project.buildProfile.copyAssets = false;
        project.buildProfile.copyScripts = false;
        project.buildProfile.includeDebugConsole = false;
        project.buildProfile.cookReferencedOnly = true;
    }
    if (resultOut != nullptr)
    {
        *resultOut = {};
        resultOut->outputRoot = outputRoot;
    }

    char modulePath[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, modulePath, MAX_PATH);
    const std::filesystem::path executablePath = modulePath;
    const std::filesystem::path executableDir = executablePath.parent_path();

    std::error_code ec;
    bool buildSucceeded = true;
    int copiedDllCount = 0;
    int skippedDebugDllCount = 0;
    std::vector<std::string> packageReport;
    auto addReport = [&](const std::string& message)
        {
            packageReport.push_back(message);
            AppendReport(errorOut, message);
        };

    std::filesystem::remove_all(outputRoot, ec);
    ec.clear();
    std::filesystem::create_directories(outputRoot, ec);
    if (ec)
    {
        SetError(errorOut, "Failed to create package folder: " + MiniEngine::PathEncoding::ToUtf8(outputRoot));
        return false;
    }

    for (const auto& folder : { "Assets", "Cooked", "Scenes", "Scripts", "Config", "RenderProfiles", "Shaders", "QualityPresets", "Luts", "RuntimeData", "Logs" })
    {
        std::filesystem::create_directories(outputRoot / folder, ec);
        if (ec)
        {
            SetError(errorOut, "Failed to create package folder: " + MiniEngine::PathEncoding::ToUtf8(outputRoot / folder));
            return false;
        }
        ec.clear();
    }

    auto copyIfExists = [&](const std::filesystem::path& source, const std::filesystem::path& dest, const bool required = false)
        {
            const std::string sourceLabel = DescribeReportPath(source, project.rootPath, executableDir, outputRoot);
            const std::string destLabel = DescribeReportPath(dest, project.rootPath, executableDir, outputRoot);

            if (!std::filesystem::exists(source))
            {
                const std::string message = "[Packaging] Missing " + std::string(required ? "required" : "optional") +
                    " path: " + sourceLabel;
                if (required)
                {
                    SetError(errorOut, message);
                    buildSucceeded = false;
                }
                else
                {
                    addReport(message);
                }
                return;
            }

            std::filesystem::create_directories(dest.parent_path(), ec);
            ec.clear();
            std::filesystem::copy(source,
                dest,
                std::filesystem::copy_options::recursive | std::filesystem::copy_options::overwrite_existing,
                ec);
            if (ec)
            {
                const std::string message = "[Packaging] Copy failed from " + sourceLabel + " to " + destLabel +
                    ": " + ec.message();
                if (required)
                {
                    SetError(errorOut, message);
                    buildSucceeded = false;
                }
                else
                {
                    addReport(message);
                }
            }
            else
            {
                packageReport.push_back("[Packaging] Copied " + sourceLabel + " -> " + destLabel);
            }
        };

    const std::filesystem::path gameExePath = outputRoot / "Game.exe";
    copyIfExists(executableDir / "Demo.exe", gameExePath, true);
    copyIfExists(executableDir / "MiniEnginePlayer.exe", outputRoot / "MiniEnginePlayer.exe", true);
    copyIfExists(executableDir / "RenderProfiles", outputRoot / "RenderProfiles", true);
    copyIfExists(executableDir / "Shaders", outputRoot / "Shaders", true);
    if (project.buildProfile.profile == BuildProfile::Release)
    {
        for (const auto* debugShaderName : { "debug.vert", "debug.frag" })
        {
            ec.clear();
            const auto debugShaderPath = outputRoot / "Shaders" / debugShaderName;
            if (std::filesystem::exists(debugShaderPath)) std::filesystem::remove(debugShaderPath, ec);
            if (ec)
            {
                SetError(errorOut, "[Packaging] Could not strip Shipping debug shader " +
                    debugShaderPath.filename().string() + ": " + ec.message());
                return false;
            }
        }
        packageReport.push_back("[Packaging] Shipping shader reachability stripped editor debug shaders.");
    }
    copyIfExists(executableDir / "QualityPresets", outputRoot / "QualityPresets", true);
    copyIfExists(executableDir / "Luts", outputRoot / "Luts", true);
    if (!std::filesystem::exists(gameExePath))
    {
        return false;
    }

    std::unordered_set<std::string> copiedDllNames;
    const bool allowDebugDependencies = AllowsDebugDependencies(project.buildProfile.profile);
    const std::filesystem::path repoRoot = FindRepositoryRoot(executableDir, project.rootPath);
    const std::filesystem::path releaseDependencyDir = repoRoot / "vcpkg_installed" / "x64-windows" / "bin";
    const std::filesystem::path debugDependencyDir = repoRoot / "vcpkg_installed" / "x64-windows" / "debug" / "bin";
    const std::vector<std::string> releaseMetadataFiles = {
        "VERSION",
        "README.md",
        "LICENSE",
        "CHANGELOG.md"
    };

    if (!repoRoot.empty())
    {
        for (const std::string& releaseFile : releaseMetadataFiles)
        {
            copyIfExists(repoRoot / releaseFile, outputRoot / releaseFile);
        }
    }

    auto copyDllDirectory = [&](const std::filesystem::path& sourceDir, const bool allowDebugDlls, const char* sourceLabel)
        {
            std::error_code dllEc;
            if (sourceDir.empty() || !std::filesystem::exists(sourceDir, dllEc) || dllEc)
            {
                addReport("[Packaging] Dependency folder not found: " + std::string(sourceLabel));
                return;
            }

            for (const auto& entry : std::filesystem::directory_iterator(sourceDir, dllEc))
            {
                if (dllEc || !entry.is_regular_file() || ToLowerCopy(entry.path().extension().string()) != ".dll")
                {
                    continue;
                }

                const bool debugDll = IsDebugDllName(entry.path()) || IsDebugPath(entry.path());
                if (!allowDebugDlls && debugDll)
                {
                    ++skippedDebugDllCount;
                    packageReport.push_back("[Packaging] Skipped debug DLL for " + std::string(sourceLabel) + ": " + entry.path().filename().string());
                    continue;
                }

                const std::string lowerName = ToLowerCopy(entry.path().filename().string());
                if (copiedDllNames.find(lowerName) != copiedDllNames.end())
                {
                    continue;
                }

                copyIfExists(entry.path(), outputRoot / entry.path().filename());
                if (std::filesystem::exists(outputRoot / entry.path().filename()))
                {
                    copiedDllNames.insert(lowerName);
                    ++copiedDllCount;
                }
            }
        };

    if (allowDebugDependencies)
    {
        copyDllDirectory(executableDir, true, "runtime output");
        copyDllDirectory(debugDependencyDir, true, "vcpkg debug bin");
    }
    else
    {
        copyDllDirectory(releaseDependencyDir, false, "vcpkg release bin");
        copyDllDirectory(executableDir, false, "runtime output fallback");
    }

    if (project.buildProfile.copyAssets)
    {
        copyIfExists(project.rootPath / "Assets", outputRoot / "Assets", true);
    }
    else
    {
        addReport("[Packaging] Asset copy disabled by build profile.");
    }

    if (project.buildProfile.profile == BuildProfile::Release)
    {
        for (const std::string& loose : project.buildProfile.explicitLooseAssets)
        {
            const Result<std::filesystem::path> source = SecurePath::ResolveContained(project.rootPath, loose, true);
            if (!source || !std::filesystem::is_regular_file(source.Value()))
            {
                SetError(errorOut, "[Packaging] Shipping loose asset is missing, unsafe, or not a file: " + loose);
                return false;
            }
            copyIfExists(source.Value(), outputRoot / std::filesystem::path(loose), true);
        }
    }

    std::string assetWorkerError;
    if (!RunAssetWorker(executableDir / "MiniAssetWorker.exe", project, outputRoot / "Cooked", assetWorkerError))
    {
        SetError(errorOut, "[Packaging] Cook failed: " + assetWorkerError);
        return false;
    }
    addReport("[Packaging] Cooked project assets through MiniAssetWorker.");

    if (project.buildProfile.copyScripts)
    {
        const std::filesystem::path assetScriptRoot = project.rootPath / "Assets" / "Scripts";
        const std::filesystem::path packagedAssetScriptRoot = outputRoot / "Assets" / "Scripts";
        if (!project.buildProfile.copyAssets)
        {
            copyIfExists(assetScriptRoot, packagedAssetScriptRoot);
        }

        const std::filesystem::path legacyScriptRoot = project.rootPath / "Scripts";
        if (std::filesystem::exists(legacyScriptRoot))
        {
            copyIfExists(legacyScriptRoot, packagedAssetScriptRoot);
        }
    }
    else
    {
        addReport("[Packaging] Script copy disabled by build profile.");
    }

    copyIfExists(project.rootPath / "Config", outputRoot / "Config", true);

    const std::filesystem::path packagedScenesRoot = outputRoot / "Scenes";
    std::filesystem::create_directories(packagedScenesRoot, ec);
    if (ec)
    {
        SetError(errorOut, "Failed to create packaged Scenes folder: " + MiniEngine::PathEncoding::ToUtf8(packagedScenesRoot));
        return false;
    }

    bool copiedAnyScene = false;
    for (const auto& buildScene : project.buildScenes)
    {
        if (!buildScene.included)
        {
            continue;
        }

        for (const auto& scene : project.scenes)
        {
            if (scene.id != buildScene.sceneId)
            {
                continue;
            }

            const auto relativeScenePath = std::filesystem::relative(scene.path, project.rootPath, ec);
            ec.clear();
            copyIfExists(scene.path, outputRoot / relativeScenePath, true);
            copiedAnyScene = true;
            break;
        }
    }

    if (!copiedAnyScene)
    {
        SetError(errorOut, "[Packaging] No scenes are included in Build Settings.");
        return false;
    }

    if (!std::filesystem::exists(outputRoot / "Config" / "game.cfg") && std::filesystem::exists(project.configPath))
    {
        copyIfExists(project.configPath, outputRoot / "Config" / "game.cfg");
    }

    std::ofstream runtimeConfig(outputRoot / "Config" / "runtime.cfg");
    if (runtimeConfig.is_open())
    {
        runtimeConfig << "game_id = " << project.runtimeIdentifier << "\n";
        runtimeConfig << "build_profile = " << BuildProfileName(project.buildProfile.profile) << "\n";
        runtimeConfig << "startup_scene = "
            << project.startupScenePath.lexically_relative(project.rootPath).generic_string() << "\n";
        runtimeConfig << "asset_dir = Assets\n";
        runtimeConfig << "cooked_dir = Cooked\n";
        runtimeConfig << "scene_dir = Scenes\n";
        runtimeConfig << "config_dir = Config\n";
        runtimeConfig << "window_width = " << project.buildProfile.windowWidth << "\n";
        runtimeConfig << "window_height = " << project.buildProfile.windowHeight << "\n";
        runtimeConfig << "fullscreen = " << (project.buildProfile.fullscreen ? "true" : "false") << "\n";
        runtimeConfig << "render_profile = " << project.buildProfile.renderProfile << "\n";
        runtimeConfig << "include_debug_console = " << (project.buildProfile.includeDebugConsole ? "true" : "false") << "\n";
        runtimeConfig.flush();
        if (!runtimeConfig.good())
        {
            SetError(errorOut, "[Packaging] Failed to write runtime configuration.");
            return false;
        }
        runtimeConfig.close();
    }
    else
    {
        SetError(errorOut, "[Packaging] Failed to create runtime configuration.");
        return false;
    }

    auto hasAnyDll = [&](const std::vector<std::string>& names)
    {
        for (const std::string& name : names)
        {
            if (std::filesystem::exists(outputRoot / name))
            {
                return true;
            }
        }
        return false;
    };

    const std::vector<std::vector<std::string>> requiredDllGroups = allowDebugDependencies
        ? std::vector<std::vector<std::string>>{
            { "SDL2d.dll", "SDL2.dll" },
            { "glew32d.dll", "glew32.dll" }
        }
        : std::vector<std::vector<std::string>>{
            { "SDL2.dll" },
            { "glew32.dll" }
        };
    for (const auto& group : requiredDllGroups)
    {
        if (!hasAnyDll(group))
        {
            SetError(errorOut, "[Packaging] Missing required runtime DLL group. Expected one of: " + group.front());
            buildSucceeded = false;
        }
    }

    const std::vector<std::vector<std::string>> optionalDllGroups = allowDebugDependencies
        ? std::vector<std::vector<std::string>>{
            { "assimp-vc145-mtd.dll", "assimp-vc145-mt.dll", "assimp-vc143-mtd.dll", "assimp-vc143-mt.dll" },
            { "zlibd1.dll", "zlib1.dll" }
        }
        : std::vector<std::vector<std::string>>{
            { "assimp-vc145-mt.dll", "assimp-vc143-mt.dll" },
            { "zlib1.dll" }
        };
    for (const auto& group : optionalDllGroups)
    {
        if (!hasAnyDll(group))
        {
            addReport("[Packaging] Optional dependency DLL not found. Expected one of: " + group.front());
        }
    }

    if (project.buildProfile.profile == BuildProfile::Release && project.buildProfile.includeDebugConsole)
    {
        addReport("[Packaging] Release profile warning: runtime debug console is enabled.");
    }

    BuildPipeline::WriteRuntimeManifest(project, outputRoot);

    auto writePackageReport = [&]()
    {
        std::ofstream packageReportFile(outputRoot / "Logs" / "package_report.txt", std::ios::out | std::ios::trunc);
        if (packageReportFile.is_open())
        {
            packageReportFile << "MiniEngine package report\n";
            packageReportFile << "Runtime ID: " << project.runtimeIdentifier << "\n";
            packageReportFile << "Build Profile: " << BuildProfileName(project.buildProfile.profile) << "\n";
            packageReportFile << "Profile Kind: " << BuildProfileKind(project.buildProfile.profile) << "\n\n";
            packageReportFile << "Dependency Policy: " << (allowDebugDependencies ? "debug-permissive" : "release-only") << "\n";
            packageReportFile << "Copied DLLs: " << copiedDllCount << "\n";
            packageReportFile << "Skipped Debug DLLs: " << skippedDebugDllCount << "\n\n";
            for (const std::string& line : packageReport)
            {
                packageReportFile << line << "\n";
            }
        }
    };
    writePackageReport();

    const Result<PackageManifest> packageManifest = PackageManifest::Build(
        outputRoot, MiniEngineVersion::Version, BuildProfileName(project.buildProfile.profile),
        BuildProfileKind(project.buildProfile.profile), allowDebugDependencies ? "debug-permissive" : "release-only");
    if (!packageManifest)
    {
        SetError(errorOut, "[Packaging] Failed to build package manifest: " + packageManifest.Error().message);
        return false;
    }
    const Result<void> savedPackageManifest = packageManifest.Value().SaveAtomic(outputRoot / "Config" / "package_manifest.json");
    if (!savedPackageManifest)
    {
        SetError(errorOut, "[Packaging] Failed to publish package manifest: " + savedPackageManifest.Error().message);
        return false;
    }
    addReport("[Packaging] Published SHA-256 package manifest with build ID " + packageManifest.Value().buildId);

    std::vector<std::string> requiredPackageFiles = {
        "Game.exe",
        "MiniEnginePlayer.exe",
        "Config/runtime.cfg",
        "Config/runtime_manifest.json",
        "Config/package_manifest.json",
        "Config/game.cfg",
        "Cooked/cooked_assets.json",
        "Logs/package_report.txt"
    };
    for (const std::string& releaseFile : releaseMetadataFiles)
    {
        if (std::filesystem::exists(outputRoot / releaseFile))
        {
            requiredPackageFiles.push_back(releaseFile);
        }
    }

    const std::string startupSceneRelative = project.startupScenePath.lexically_relative(project.rootPath).generic_string();
    if (!startupSceneRelative.empty())
    {
        requiredPackageFiles.push_back(startupSceneRelative);
    }

    std::vector<std::string> missingPackageFiles = FindMissingPackageFiles(outputRoot, requiredPackageFiles);
    std::vector<std::string> pathLeakFiles = FindPathLeakFiles(outputRoot, project.rootPath, executableDir);
    std::vector<std::string> debugDynamicLibraries = FindDebugDynamicLibraries(outputRoot);
    std::uintmax_t packageBytes = DirectorySizeBytes(outputRoot);
    std::uintmax_t dynamicLibraryBytes = DirectoryBytesByExtension(outputRoot, ".dll");
    WritePackageSummaryMarkdown(
        outputRoot,
        project,
        requiredPackageFiles,
        missingPackageFiles,
        pathLeakFiles,
        debugDynamicLibraries,
        packageBytes,
        dynamicLibraryBytes,
        copiedDllCount,
        skippedDebugDllCount,
        packageReport);

    requiredPackageFiles.push_back("Logs/package_summary.md");
    missingPackageFiles = FindMissingPackageFiles(outputRoot, requiredPackageFiles);
    pathLeakFiles = FindPathLeakFiles(outputRoot, project.rootPath, executableDir);
    debugDynamicLibraries = FindDebugDynamicLibraries(outputRoot);
    packageBytes = DirectorySizeBytes(outputRoot);
    dynamicLibraryBytes = DirectoryBytesByExtension(outputRoot, ".dll");
    WritePackageValidationJson(
        outputRoot,
        project,
        requiredPackageFiles,
        missingPackageFiles,
        pathLeakFiles,
        debugDynamicLibraries,
        packageBytes,
        dynamicLibraryBytes,
        copiedDllCount,
        skippedDebugDllCount);

    requiredPackageFiles.push_back("Config/package_validation.json");
    missingPackageFiles = FindMissingPackageFiles(outputRoot, requiredPackageFiles);
    pathLeakFiles = FindPathLeakFiles(outputRoot, project.rootPath, executableDir);
    debugDynamicLibraries = FindDebugDynamicLibraries(outputRoot);
    packageBytes = DirectorySizeBytes(outputRoot);
    dynamicLibraryBytes = DirectoryBytesByExtension(outputRoot, ".dll");
    WritePackageValidationJson(
        outputRoot,
        project,
        requiredPackageFiles,
        missingPackageFiles,
        pathLeakFiles,
        debugDynamicLibraries,
        packageBytes,
        dynamicLibraryBytes,
        copiedDllCount,
        skippedDebugDllCount);
    WritePackageSummaryMarkdown(
        outputRoot,
        project,
        requiredPackageFiles,
        missingPackageFiles,
        pathLeakFiles,
        debugDynamicLibraries,
        packageBytes,
        dynamicLibraryBytes,
        copiedDllCount,
        skippedDebugDllCount,
        packageReport);
    for (const std::string& missingFile : missingPackageFiles)
    {
        addReport("[Packaging] Missing required package file: " + missingFile);
        buildSucceeded = false;
    }
    for (const std::string& leakedFile : pathLeakFiles)
    {
        addReport("[Packaging] Package text file contains a machine-local path: " + leakedFile);
        buildSucceeded = false;
    }
    if (!allowDebugDependencies)
    {
        for (const std::string& debugDll : debugDynamicLibraries)
        {
            addReport("[Packaging] Development/Release package contains debug DLL: " + debugDll);
            buildSucceeded = false;
        }
    }
    writePackageReport();

    packageBytes = DirectorySizeBytes(outputRoot);
    dynamicLibraryBytes = DirectoryBytesByExtension(outputRoot, ".dll");
    debugDynamicLibraries = FindDebugDynamicLibraries(outputRoot);
    WritePackageValidationJson(
        outputRoot,
        project,
        requiredPackageFiles,
        missingPackageFiles,
        pathLeakFiles,
        debugDynamicLibraries,
        packageBytes,
        dynamicLibraryBytes,
        copiedDllCount,
        skippedDebugDllCount);
    WritePackageSummaryMarkdown(
        outputRoot,
        project,
        requiredPackageFiles,
        missingPackageFiles,
        pathLeakFiles,
        debugDynamicLibraries,
        packageBytes,
        dynamicLibraryBytes,
        copiedDllCount,
        skippedDebugDllCount,
        packageReport);

    const bool succeeded = buildSucceeded && std::filesystem::exists(gameExePath);
    if (resultOut != nullptr)
    {
        resultOut->succeeded = succeeded;
        resultOut->report = errorOut != nullptr ? *errorOut : "";
        resultOut->outputRoot = outputRoot;
        resultOut->packageBytes = packageBytes;
        resultOut->dynamicLibraryBytes = dynamicLibraryBytes;
        resultOut->copiedDllCount = copiedDllCount;
        resultOut->skippedDebugDllCount = skippedDebugDllCount;
        resultOut->buildId = packageManifest.Value().buildId;
    }

    return succeeded;
    }
}

bool PrototypeBuilder::Build(const std::filesystem::path& projectFile, std::string* errorOut)
{
    if (!ProjectManager::Load(projectFile))
    {
        SetError(errorOut, "Failed to load project: " + MiniEngine::PathEncoding::ToUtf8(projectFile));
        return false;
    }

    return BuildProjectSnapshot(ProjectManager::GetActive(), errorOut, nullptr);
}

bool PrototypeBuilder::Build(const Project& projectSnapshot, std::string* errorOut)
{
    return BuildProjectSnapshot(projectSnapshot, errorOut, nullptr);
}

PrototypeBuilder::BuildResult PrototypeBuilder::BuildWithResult(const std::filesystem::path& projectFile)
{
    BuildResult result;
    std::string report;
    if (!ProjectManager::Load(projectFile))
    {
        report = "Failed to load project: " + MiniEngine::PathEncoding::ToUtf8(projectFile);
        result.report = report;
        return result;
    }

    BuildProjectSnapshot(ProjectManager::GetActive(), &report, &result);
    result.report = report;
    return result;
}

PrototypeBuilder::BuildResult PrototypeBuilder::BuildWithResult(const Project& projectSnapshot)
{
    BuildResult result;
    std::string report;
    BuildProjectSnapshot(projectSnapshot, &report, &result);
    result.report = report;
    return result;
}
