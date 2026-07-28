#pragma once

#include "../Core/EngineResult.h"
#include "../Core/PathEncoding.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <vector>

struct CookedAssetRecord
{
    std::string guid;
    std::string type;
    std::string sourcePath;
    std::string sourceHash;
    std::string settingsHash;
    std::string outputPath;
    std::string outputHash;
    int importerVersion = 1;
    std::vector<std::string> dependencies;
};

class CookedAssetManifest
{
public:
    static constexpr int CurrentVersion = 1;

    std::string platform = "windows-x64";
    std::string profile = "runtime";
    std::vector<CookedAssetRecord> assets;

    [[nodiscard]] Result<void> Validate() const
    {
        std::set<std::string> guids;
        for (const auto& asset : assets)
        {
            if (asset.guid.empty()) return Result<void>::Failure({ EngineErrorCode::Asset, "Cooked asset has no GUID", asset.sourcePath, {} });
            if (!guids.insert(asset.guid).second) return Result<void>::Failure({ EngineErrorCode::Asset, "Duplicate cooked asset GUID", asset.guid, {} });
        }
        for (const auto& asset : assets)
        {
            for (const auto& dependency : asset.dependencies)
            {
                if (!guids.contains(dependency)) return Result<void>::Failure({ EngineErrorCode::Asset, "Missing cooked dependency", asset.guid + " -> " + dependency, {} });
            }
        }
        std::set<std::string> visiting;
        std::set<std::string> visited;
        for (const auto& asset : assets)
        {
            if (HasCycle(asset.guid, visiting, visited)) return Result<void>::Failure({ EngineErrorCode::Asset, "Cyclic asset dependency", asset.guid, {} });
        }
        return Result<void>::Success();
    }

    [[nodiscard]] Result<void> SaveAtomic(const std::filesystem::path& path) const
    {
        const Result<void> validation = Validate();
        if (!validation) return validation;
        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(), ec);
        if (ec) return Result<void>::Failure({ EngineErrorCode::Io, "Failed to create manifest directory", ec.message(), MiniEngine::PathEncoding::ToUtf8(path) });
        std::filesystem::path temporary = path;
        temporary += ".tmp";
        {
            std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
            if (!file.is_open()) return Result<void>::Failure({ EngineErrorCode::Io, "Failed to open temporary manifest", {}, MiniEngine::PathEncoding::ToUtf8(temporary) });
            file << ToJson().dump(2);
            file.flush();
            if (!file.good()) return Result<void>::Failure({ EngineErrorCode::Io, "Failed to flush temporary manifest", {}, MiniEngine::PathEncoding::ToUtf8(temporary) });
        }
        const Result<CookedAssetManifest> verified = Load(temporary);
        if (!verified) return Result<void>::Failure(verified.Error());
        if (std::filesystem::exists(path, ec))
        {
            const auto stamp = std::chrono::system_clock::now().time_since_epoch().count();
            std::filesystem::path recovery = path;
            recovery += ".recovery." + std::to_string(stamp);
            std::filesystem::copy_file(path, recovery, std::filesystem::copy_options::overwrite_existing, ec);
            PruneRecovery(path, 3);
        }
        std::filesystem::rename(temporary, path, ec);
        if (ec)
        {
            std::filesystem::remove(path, ec);
            ec.clear();
            std::filesystem::rename(temporary, path, ec);
        }
        return ec ? Result<void>::Failure({ EngineErrorCode::Io, "Failed to publish cooked manifest", ec.message(), MiniEngine::PathEncoding::ToUtf8(path) }) : Result<void>::Success();
    }

    [[nodiscard]] static Result<CookedAssetManifest> Load(const std::filesystem::path& path)
    {
        std::ifstream file(path, std::ios::binary);
        if (!file.is_open()) return Result<CookedAssetManifest>::Failure({ EngineErrorCode::NotFound, "Cooked manifest not found", {}, MiniEngine::PathEncoding::ToUtf8(path) });
        const nlohmann::json root = nlohmann::json::parse(file, nullptr, false);
        if (root.is_discarded() || !root.is_object())
            return Result<CookedAssetManifest>::Failure({ EngineErrorCode::Parse, "Invalid cooked manifest JSON", {}, MiniEngine::PathEncoding::ToUtf8(path) });

        try
        {
            if (root.value("format", std::string{}) != "MiniEngineCookedAssetManifest")
                return Result<CookedAssetManifest>::Failure({ EngineErrorCode::Parse, "Invalid cooked manifest format", {}, MiniEngine::PathEncoding::ToUtf8(path) });
            if (root.value("version", 0) > CurrentVersion)
                return Result<CookedAssetManifest>::Failure({ EngineErrorCode::Serialization, "Cooked manifest is newer than this runtime", {}, MiniEngine::PathEncoding::ToUtf8(path) });
            const auto assetsValue = root.find("assets");
            if (assetsValue == root.end() || !assetsValue->is_array())
                return Result<CookedAssetManifest>::Failure({ EngineErrorCode::Parse, "Cooked manifest assets must be an array", {}, MiniEngine::PathEncoding::ToUtf8(path) });

            CookedAssetManifest manifest;
            manifest.platform = root.value("platform", "windows-x64");
            manifest.profile = root.value("profile", "runtime");
            for (const auto& value : *assetsValue)
            {
                if (!value.is_object())
                    return Result<CookedAssetManifest>::Failure({ EngineErrorCode::Parse, "Cooked asset record must be an object", {}, MiniEngine::PathEncoding::ToUtf8(path) });
                CookedAssetRecord record;
                record.guid = value.value("guid", ""); record.type = value.value("type", "Unknown");
                record.sourcePath = value.value("sourcePath", ""); record.sourceHash = value.value("sourceHash", "");
                record.settingsHash = value.value("settingsHash", ""); record.outputPath = value.value("outputPath", "");
                record.outputHash = value.value("outputHash", ""); record.importerVersion = value.value("importerVersion", 1);
                record.dependencies = value.value("dependencies", std::vector<std::string>{});
                std::sort(record.dependencies.begin(), record.dependencies.end());
                manifest.assets.push_back(std::move(record));
            }
            std::sort(manifest.assets.begin(), manifest.assets.end(), [](const auto& a, const auto& b) { return a.guid < b.guid; });
            const Result<void> validation = manifest.Validate();
            return validation ? Result<CookedAssetManifest>::Success(std::move(manifest)) : Result<CookedAssetManifest>::Failure(validation.Error());
        }
        catch (const nlohmann::json::exception& error)
        {
            return Result<CookedAssetManifest>::Failure({ EngineErrorCode::Parse, "Invalid cooked manifest field", error.what(), MiniEngine::PathEncoding::ToUtf8(path) });
        }
    }

    [[nodiscard]] Result<std::filesystem::path> Resolve(const std::filesystem::path& cookedRoot, const std::string& guid) const
    {
        const auto it = std::find_if(assets.begin(), assets.end(), [&](const auto& asset) { return asset.guid == guid; });
        if (it == assets.end()) return Result<std::filesystem::path>::Failure({ EngineErrorCode::NotFound, "Cooked asset GUID not found", guid, {} });
        const std::filesystem::path candidate = (cookedRoot / it->outputPath).lexically_normal();
        const std::filesystem::path root = cookedRoot.lexically_normal();
        const auto relative = candidate.lexically_relative(root);
        const auto first = relative.begin();
        if (it->outputPath.empty() || relative.empty() || relative.is_absolute() ||
            (first != relative.end() && *first == std::filesystem::path(".."))) return Result<std::filesystem::path>::Failure({ EngineErrorCode::Asset, "Cooked path escapes package root", guid, MiniEngine::PathEncoding::ToUtf8(candidate) });
        return Result<std::filesystem::path>::Success(candidate);
    }

private:
    [[nodiscard]] nlohmann::json ToJson() const
    {
        std::vector<CookedAssetRecord> ordered = assets;
        std::sort(ordered.begin(), ordered.end(), [](const auto& a, const auto& b) { return a.guid < b.guid; });
        nlohmann::json rows = nlohmann::json::array();
        for (auto asset : ordered)
        {
            std::sort(asset.dependencies.begin(), asset.dependencies.end());
            rows.push_back({ {"guid",asset.guid},{"type",asset.type},{"sourcePath",asset.sourcePath},{"sourceHash",asset.sourceHash},{"settingsHash",asset.settingsHash},{"outputPath",asset.outputPath},{"outputHash",asset.outputHash},{"importerVersion",asset.importerVersion},{"dependencies",asset.dependencies} });
        }
        return { {"format","MiniEngineCookedAssetManifest"},{"version",CurrentVersion},{"platform",platform},{"profile",profile},{"assets",rows} };
    }

    bool HasCycle(const std::string& guid, std::set<std::string>& visiting, std::set<std::string>& visited) const
    {
        if (visited.contains(guid)) return false;
        if (!visiting.insert(guid).second) return true;
        const auto it = std::find_if(assets.begin(), assets.end(), [&](const auto& asset) { return asset.guid == guid; });
        if (it != assets.end()) for (const auto& dependency : it->dependencies) if (HasCycle(dependency, visiting, visited)) return true;
        visiting.erase(guid); visited.insert(guid); return false;
    }

    static void PruneRecovery(const std::filesystem::path& path, const std::size_t keep)
    {
        std::vector<std::filesystem::directory_entry> backups;
        std::error_code ec;
        for (const auto& entry : std::filesystem::directory_iterator(path.parent_path(), ec))
            if (entry.path().filename().string().rfind(path.filename().string() + ".recovery.", 0) == 0) backups.push_back(entry);
        std::sort(backups.begin(), backups.end(), [](const auto& a, const auto& b) { return a.last_write_time() > b.last_write_time(); });
        for (std::size_t index = keep; index < backups.size(); ++index) std::filesystem::remove(backups[index], ec);
    }
};
