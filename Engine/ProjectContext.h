#pragma once

#include <filesystem>
#include <string>

class ProjectContext
{
public:
    static void SetActiveProjectRoot(const std::filesystem::path& rootPath);
    static void SetActiveAssetRoot(const std::filesystem::path& assetRoot);
    static void ClearActiveProjectRoot();
    static bool HasActiveProjectRoot();
    static std::filesystem::path GetProjectRoot();
    static std::filesystem::path GetAssetRoot();

    static std::filesystem::path ResolveProjectPath(const std::filesystem::path& path);
    static std::filesystem::path ResolveAssetPath(const std::filesystem::path& path);
    static std::string ToProjectRelativeString(const std::filesystem::path& path);
};
