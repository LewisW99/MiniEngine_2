#pragma once

#include <filesystem>
#include <string>
#include "Core/EngineResult.h"

class ProjectContext
{
public:
    static void SetActiveProjectRoot(const std::filesystem::path& rootPath);
    static void SetActiveAssetRoot(const std::filesystem::path& assetRoot);
    static void ClearActiveProjectRoot();
    static bool HasActiveProjectRoot();
    static std::filesystem::path GetProjectRoot();
    static std::filesystem::path GetAssetRoot();

    static Result<void> SetCookedAssetRoot(const std::filesystem::path& cookedRoot);
    static void ClearCookedAssetRoot();
    static bool HasCookedAssetRoot();
    static Result<std::filesystem::path> ResolveCookedAsset(const std::string& guid);

    static std::filesystem::path ResolveProjectPath(const std::filesystem::path& path);
    static std::filesystem::path ResolveAssetPath(const std::filesystem::path& path);
    static std::string ToProjectRelativeString(const std::filesystem::path& path);
};
