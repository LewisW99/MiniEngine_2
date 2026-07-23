#pragma once

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <nlohmann/json.hpp>
#include "../ProjectContext.h"

namespace AssetReference
{
    inline bool IsBuiltinPath(const std::string& path)
    {
        return path.rfind("builtin://", 0) == 0;
    }

    inline std::string ToLower(std::string value)
    {
        std::transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) {
            return static_cast<char>(std::tolower(ch));
            });
        return value;
    }

    inline bool IsGeneratedDirectory(const std::filesystem::path& path)
    {
        auto it = path.begin();
        if (it == path.end())
        {
            return false;
        }

        const std::string first = ToLower(it->generic_string());
        return first == "config" ||
            first == "logs" ||
            first == "packagedbuild" ||
            first == "runtimedata" ||
            first == "saves";
    }

    inline std::filesystem::path ResolveStoredPath(const std::string& storedPath)
    {
        if (storedPath.empty() || IsBuiltinPath(storedPath))
        {
            return {};
        }

        std::filesystem::path path(storedPath);
        if (path.is_absolute())
        {
            return path;
        }

        const std::filesystem::path projectPath = ProjectContext::ResolveProjectPath(path);
        std::error_code ec;
        if (std::filesystem::exists(projectPath, ec))
        {
            return projectPath;
        }

        const std::filesystem::path assetPath = ProjectContext::ResolveAssetPath(path);
        if (std::filesystem::exists(assetPath, ec))
        {
            return assetPath;
        }

        return projectPath;
    }

    inline std::string ToStoredPath(const std::filesystem::path& absolutePath)
    {
        if (absolutePath.empty())
        {
            return {};
        }

        const std::filesystem::path projectRoot = ProjectContext::GetProjectRoot();
        std::error_code ec;
        const std::filesystem::path relative = std::filesystem::relative(absolutePath, projectRoot, ec);
        return ec ? absolutePath.generic_string() : relative.generic_string();
    }

    inline std::string ReadGuidFromMetadata(const std::filesystem::path& assetPath)
    {
        if (assetPath.empty())
        {
            return {};
        }

        const std::filesystem::path metadataPath = assetPath.string() + ".meta";
        std::ifstream file(metadataPath);
        if (!file.is_open())
        {
            return {};
        }

        const nlohmann::json metadata = nlohmann::json::parse(file, nullptr, false);
        if (metadata.is_discarded() || !metadata.is_object())
        {
            return {};
        }

        const auto it = metadata.find("guid");
        return it != metadata.end() && it->is_string() ? it->get<std::string>() : std::string{};
    }

    inline std::string FindPathByGuid(const std::string& guid)
    {
        if (guid.empty())
        {
            return {};
        }

        const std::filesystem::path projectRoot = ProjectContext::GetProjectRoot();
        std::error_code ec;
        if (projectRoot.empty() || !std::filesystem::exists(projectRoot, ec))
        {
            return {};
        }

        for (const auto& entry : std::filesystem::recursive_directory_iterator(projectRoot, ec))
        {
            if (ec)
            {
                break;
            }
            if (!entry.is_regular_file() || entry.path().extension() != ".meta")
            {
                continue;
            }

            std::error_code relativeEc;
            std::filesystem::path relativeMeta = std::filesystem::relative(entry.path(), projectRoot, relativeEc);
            if (!relativeEc && IsGeneratedDirectory(relativeMeta))
            {
                continue;
            }

            std::ifstream file(entry.path());
            if (!file.is_open())
            {
                continue;
            }

            const nlohmann::json metadata = nlohmann::json::parse(file, nullptr, false);
            if (metadata.is_discarded() || !metadata.is_object())
            {
                continue;
            }

            const auto guidIt = metadata.find("guid");
            if (guidIt == metadata.end() || !guidIt->is_string() || guidIt->get<std::string>() != guid)
            {
                continue;
            }

            const auto importedIt = metadata.find("importedPath");
            if (importedIt != metadata.end() && importedIt->is_string())
            {
                return importedIt->get<std::string>();
            }

            const auto sourceIt = metadata.find("sourcePath");
            if (sourceIt != metadata.end() && sourceIt->is_string())
            {
                return sourceIt->get<std::string>();
            }

            std::string assetPath = entry.path().generic_string();
            const std::string suffix = ".meta";
            if (assetPath.size() > suffix.size() &&
                assetPath.compare(assetPath.size() - suffix.size(), suffix.size(), suffix) == 0)
            {
                assetPath.erase(assetPath.size() - suffix.size());
            }
            return ToStoredPath(assetPath);
        }

        return {};
    }

    inline std::string GuidForPath(const std::string& storedPath)
    {
        if (storedPath.empty() || IsBuiltinPath(storedPath))
        {
            return {};
        }

        return ReadGuidFromMetadata(ResolveStoredPath(storedPath));
    }

    inline void WriteGuid(nlohmann::json& object, const char* key, const std::string& storedPath)
    {
        const std::string guid = GuidForPath(storedPath);
        if (!guid.empty())
        {
            object[key] = guid;
        }
    }

    inline std::string ReadPath(
        const nlohmann::json& object,
        const char* pathKey,
        const char* guidKey,
        const std::string& fallback)
    {
        std::string path = fallback;
        if (object.is_object())
        {
            const auto pathIt = object.find(pathKey);
            if (pathIt != object.end() && pathIt->is_string())
            {
                path = pathIt->get<std::string>();
            }
        }

        if (path.empty() || IsBuiltinPath(path))
        {
            return path;
        }

        std::error_code ec;
        if (std::filesystem::exists(ResolveStoredPath(path), ec))
        {
            return path;
        }

        if (object.is_object())
        {
            const auto guidIt = object.find(guidKey);
            if (guidIt != object.end() && guidIt->is_string())
            {
                const std::string resolved = FindPathByGuid(guidIt->get<std::string>());
                if (!resolved.empty())
                {
                    std::cerr << "[AssetReference] Resolved missing path '"
                        << path << "' from GUID " << guidIt->get<std::string>()
                        << " -> " << resolved << "\n";
                    return resolved;
                }
            }
        }

        return path;
    }
}
