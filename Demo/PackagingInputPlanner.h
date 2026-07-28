#pragma once

#include "Editor/Managers/ProjectManager.h"
#include "../Engine/Packaging/SecurePath.h"
#include "../Engine/Core/PathEncoding.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace PackagingInputPlanner
{
    inline void CollectStrings(const nlohmann::json& value, std::vector<std::string>& strings)
    {
        if (value.is_string())
        {
            strings.push_back(value.get<std::string>());
            return;
        }
        if (value.is_array())
        {
            for (const auto& child : value) CollectStrings(child, strings);
            return;
        }
        if (value.is_object())
            for (const auto& [key, child] : value.items()) { (void)key; CollectStrings(child, strings); }
    }

    inline nlohmann::json ReadJson(const std::filesystem::path& path)
    {
        std::ifstream input(path);
        return input.is_open() ? nlohmann::json::parse(input, nullptr, false) : nlohmann::json{};
    }

    inline bool CopyInput(const std::filesystem::path& projectRoot,
        const std::filesystem::path& stagedRoot,
        const std::filesystem::path& source,
        std::string& error)
    {
        std::error_code ec;
        const std::filesystem::path relative = std::filesystem::relative(source, projectRoot, ec);
        if (ec || relative.empty() || relative.is_absolute() || *relative.begin() == "..")
        {
            error = "Packaging input escapes the project root: " + MiniEngine::PathEncoding::ToUtf8(source);
            return false;
        }
        const std::filesystem::path destination = stagedRoot / relative;
        std::filesystem::create_directories(destination.parent_path(), ec);
        if (ec)
        {
            error = "Failed to create staged packaging directory: " + ec.message();
            return false;
        }
        std::filesystem::copy_file(source, destination, std::filesystem::copy_options::overwrite_existing, ec);
        if (ec)
        {
            error = "Failed to stage packaging input '" + MiniEngine::PathEncoding::ToUtf8(relative) + "': " + ec.message();
            return false;
        }
        std::filesystem::path metadata = source;
        metadata += ".meta";
        if (std::filesystem::is_regular_file(metadata, ec))
        {
            ec.clear();
            std::filesystem::path metadataDestination = destination;
            metadataDestination += ".meta";
            std::filesystem::copy_file(metadata, metadataDestination,
                std::filesystem::copy_options::overwrite_existing, ec);
            if (ec)
            {
                error = "Failed to stage asset metadata for '" + MiniEngine::PathEncoding::ToUtf8(relative) + "': " + ec.message();
                return false;
            }
        }
        return true;
    }

    inline bool Stage(const Project& project, const std::filesystem::path& stagedRoot, std::string& error)
    {
        std::error_code ec;
        if (!project.buildProfile.cookReferencedOnly)
        {
            for (const char* folder : { "Assets", "Scenes" })
            {
                const std::filesystem::path source = project.rootPath / folder;
                if (!std::filesystem::exists(source, ec)) { ec.clear(); continue; }
                std::filesystem::copy(source, stagedRoot / folder,
                    std::filesystem::copy_options::recursive | std::filesystem::copy_options::overwrite_existing, ec);
                if (ec)
                {
                    error = "Failed to stage " + std::string(folder) + " for cooking: " + ec.message();
                    return false;
                }
            }
            return true;
        }

        std::unordered_map<std::string, std::filesystem::path> assetsByGuid;
        const std::filesystem::path assetsRoot = project.rootPath / "Assets";
        if (std::filesystem::exists(assetsRoot, ec))
        {
            for (const auto& entry : std::filesystem::recursive_directory_iterator(assetsRoot, ec))
            {
                if (ec) break;
                if (!entry.is_regular_file() || entry.path().extension() != ".meta") continue;
                const nlohmann::json metadata = ReadJson(entry.path());
                const std::string guid = metadata.is_object() ? metadata.value("guid", std::string{}) : std::string{};
                if (guid.empty()) continue;
                std::filesystem::path source = entry.path();
                source.replace_extension();
                if (const std::string stored = metadata.value("sourcePath", std::string{}); !stored.empty())
                {
                    const Result<std::filesystem::path> resolved = SecurePath::ResolveContained(project.rootPath, stored, true);
                    if (resolved) source = resolved.Value();
                }
                assetsByGuid.insert_or_assign(guid, source);
            }
        }
        if (ec)
        {
            error = "Failed to scan asset metadata: " + ec.message();
            return false;
        }

        std::set<std::filesystem::path> pending;
        std::set<std::filesystem::path> staged;
        auto addStoredPath = [&](const std::string& stored) -> bool
        {
            if (stored.empty() || stored.rfind("builtin://", 0) == 0) return true;
            if (const auto guid = assetsByGuid.find(stored); guid != assetsByGuid.end())
            {
                pending.insert(guid->second);
                return true;
            }
            if (stored.rfind("Assets/", 0) != 0 && stored.rfind("Assets\\", 0) != 0) return true;
            const Result<std::filesystem::path> resolved = SecurePath::ResolveContained(project.rootPath, stored, true);
            if (!resolved)
            {
                error = "Referenced package asset is missing or unsafe: " + stored;
                return false;
            }
            if (std::filesystem::is_directory(resolved.Value(), ec))
            {
                for (const auto& child : std::filesystem::recursive_directory_iterator(resolved.Value(), ec))
                    if (child.is_regular_file() && child.path().extension() != ".meta") pending.insert(child.path());
                if (ec)
                {
                    error = "Failed to enumerate explicit loose asset folder: " + stored;
                    return false;
                }
            }
            else pending.insert(resolved.Value());
            return true;
        };

        for (const auto& buildScene : project.buildScenes)
        {
            if (!buildScene.included) continue;
            const auto scene = std::find_if(project.scenes.begin(), project.scenes.end(),
                [&](const auto& value) { return value.id == buildScene.sceneId; });
            if (scene == project.scenes.end() || !std::filesystem::is_regular_file(scene->path, ec))
            {
                error = "Included build scene is missing: " + buildScene.sceneId;
                return false;
            }
            if (!CopyInput(project.rootPath, stagedRoot, scene->path, error)) return false;
            const nlohmann::json content = ReadJson(scene->path);
            if (content.is_discarded())
            {
                error = "Included scene is malformed: " + MiniEngine::PathEncoding::ToUtf8(scene->path);
                return false;
            }
            std::vector<std::string> strings;
            CollectStrings(content, strings);
            for (const auto& value : strings) if (!addStoredPath(value)) return false;
        }
        for (const auto& loose : project.buildProfile.explicitLooseAssets)
            if (!addStoredPath(loose)) return false;

        while (!pending.empty())
        {
            const std::filesystem::path source = *pending.begin();
            pending.erase(pending.begin());
            if (!staged.insert(source).second) continue;
            if (!std::filesystem::is_regular_file(source, ec))
            {
                error = "Required package asset is not a regular file: " + MiniEngine::PathEncoding::ToUtf8(source);
                return false;
            }
            if (!CopyInput(project.rootPath, stagedRoot, source, error)) return false;

            const nlohmann::json metadata = ReadJson(std::filesystem::path(source).concat(".meta"));
            if (!metadata.is_object())
            {
                error = "Required package asset has missing or malformed metadata: " + MiniEngine::PathEncoding::ToUtf8(source);
                return false;
            }
            if (const auto dependencies = metadata.find("dependencies"); dependencies != metadata.end())
            {
                if (!dependencies->is_array())
                {
                    error = "Asset dependencies must be an array: " + MiniEngine::PathEncoding::ToUtf8(source);
                    return false;
                }
                for (const auto& dependency : *dependencies)
                {
                    if (!dependency.is_string())
                    {
                        error = "Asset dependency GUID must be a string: " + MiniEngine::PathEncoding::ToUtf8(source);
                        return false;
                    }
                    const auto found = assetsByGuid.find(dependency.get<std::string>());
                    if (found == assetsByGuid.end())
                    {
                        error = "Missing asset dependency " + dependency.get<std::string>() +
                            " required by " + MiniEngine::PathEncoding::ToUtf8(source);
                        return false;
                    }
                    pending.insert(found->second);
                }
            }

            const nlohmann::json assetJson = ReadJson(source);
            if (!assetJson.is_discarded() && (assetJson.is_object() || assetJson.is_array()))
            {
                std::vector<std::string> strings;
                CollectStrings(assetJson, strings);
                for (const auto& value : strings) if (!addStoredPath(value)) return false;
            }
        }
        return true;
    }
}
