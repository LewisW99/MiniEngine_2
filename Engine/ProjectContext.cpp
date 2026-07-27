#include "pch.h"
#include "ProjectContext.h"
#include "Assets/CookedAssetManifest.h"

#include <algorithm>
#include <cctype>
#include <mutex>
#include <optional>

namespace
{
    std::mutex g_ProjectContextMutex;
    std::filesystem::path g_ProjectRoot;
    std::filesystem::path g_AssetRoot;
    std::filesystem::path g_CookedAssetRoot;
    std::optional<CookedAssetManifest> g_CookedManifest;

    bool StartsWithAssetsDirectory(const std::filesystem::path& path)
    {
        auto it = path.begin();
        if (it == path.end())
        {
            return false;
        }

        std::string first = it->generic_string();
        std::transform(first.begin(), first.end(), first.begin(), [](unsigned char ch) {
            return static_cast<char>(std::tolower(ch));
            });
        return first == "assets";
    }
}

void ProjectContext::SetActiveProjectRoot(const std::filesystem::path& rootPath)
{
    std::scoped_lock lock(g_ProjectContextMutex);
    g_ProjectRoot = rootPath;
    g_AssetRoot = rootPath / "Assets";
    g_CookedAssetRoot.clear();
    g_CookedManifest.reset();
}

void ProjectContext::SetActiveAssetRoot(const std::filesystem::path& assetRoot)
{
    std::scoped_lock lock(g_ProjectContextMutex);
    g_AssetRoot = assetRoot;
}

void ProjectContext::ClearActiveProjectRoot()
{
    std::scoped_lock lock(g_ProjectContextMutex);
    g_ProjectRoot.clear();
    g_AssetRoot.clear();
    g_CookedAssetRoot.clear();
    g_CookedManifest.reset();
}

bool ProjectContext::HasActiveProjectRoot()
{
    std::scoped_lock lock(g_ProjectContextMutex);
    return !g_ProjectRoot.empty();
}

std::filesystem::path ProjectContext::GetProjectRoot()
{
    std::scoped_lock lock(g_ProjectContextMutex);
    if (!g_ProjectRoot.empty())
    {
        return g_ProjectRoot;
    }

    std::error_code ec;
    const auto current = std::filesystem::current_path(ec);
    return ec ? std::filesystem::path{} : current;
}

std::filesystem::path ProjectContext::GetAssetRoot()
{
    std::scoped_lock lock(g_ProjectContextMutex);
    if (!g_AssetRoot.empty())
    {
        return g_AssetRoot;
    }

    if (!g_ProjectRoot.empty())
    {
        return g_ProjectRoot / "Assets";
    }

    std::error_code ec;
    const auto current = std::filesystem::current_path(ec);
    return ec ? std::filesystem::path{} : current / "Assets";
}

Result<void> ProjectContext::SetCookedAssetRoot(const std::filesystem::path& cookedRoot)
{
    const std::filesystem::path normalizedRoot = cookedRoot.lexically_normal();
    const Result<CookedAssetManifest> loaded = CookedAssetManifest::Load(normalizedRoot / "cooked_assets.json");
    if (!loaded)
    {
        return Result<void>::Failure(loaded.Error());
    }

    std::scoped_lock lock(g_ProjectContextMutex);
    g_CookedAssetRoot = normalizedRoot;
    g_CookedManifest = loaded.Value();
    return Result<void>::Success();
}

void ProjectContext::ClearCookedAssetRoot()
{
    std::scoped_lock lock(g_ProjectContextMutex);
    g_CookedAssetRoot.clear();
    g_CookedManifest.reset();
}

bool ProjectContext::HasCookedAssetRoot()
{
    std::scoped_lock lock(g_ProjectContextMutex);
    return g_CookedManifest.has_value();
}

Result<std::filesystem::path> ProjectContext::ResolveCookedAsset(const std::string& guid)
{
    std::scoped_lock lock(g_ProjectContextMutex);
    if (!g_CookedManifest.has_value())
    {
        return Result<std::filesystem::path>::Failure({
            EngineErrorCode::NotFound,
            "No cooked asset manifest is loaded",
            guid,
            g_CookedAssetRoot.generic_string() });
    }
    return g_CookedManifest->Resolve(g_CookedAssetRoot, guid);
}

std::filesystem::path ProjectContext::ResolveProjectPath(const std::filesystem::path& path)
{
    if (path.empty() || path.is_absolute())
    {
        return path;
    }

    return GetProjectRoot() / path;
}

std::filesystem::path ProjectContext::ResolveAssetPath(const std::filesystem::path& path)
{
    if (path.empty() || path.is_absolute())
    {
        return path;
    }

    if (StartsWithAssetsDirectory(path))
    {
        return ResolveProjectPath(path);
    }

    return GetAssetRoot() / path;
}

std::string ProjectContext::ToProjectRelativeString(const std::filesystem::path& path)
{
    const std::filesystem::path root = GetProjectRoot();
    std::error_code ec;
    const auto relativePath = std::filesystem::relative(path, root, ec);
    return ec ? path.generic_string() : relativePath.generic_string();
}
