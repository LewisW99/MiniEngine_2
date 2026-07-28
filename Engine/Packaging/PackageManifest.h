#pragma once

#include "../Core/EngineResult.h"
#include "../Core/Sha256.h"
#include "SecurePath.h"
#include "../Core/PathEncoding.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <vector>

struct PackageFileRecord
{
    std::string path;
    std::string role;
    std::uint64_t bytes = 0;
    std::string sha256;
};

class PackageManifest
{
public:
    static constexpr int CurrentVersion = 1;
    static constexpr std::size_t MaximumFiles = 100000;
    static constexpr std::uintmax_t MaximumManifestBytes = 32ull * 1024ull * 1024ull;

    std::string engineVersion;
    std::string buildId;
    std::string configuration;
    std::string distribution;
    std::string platform = "windows-x64";
    std::string dependencyPolicy;
    std::vector<PackageFileRecord> files;

    static Result<PackageManifest> Build(
        const std::filesystem::path& packageRoot,
        std::string engineVersion,
        std::string configuration,
        std::string distribution,
        std::string dependencyPolicy)
    {
        PackageManifest manifest;
        manifest.engineVersion = std::move(engineVersion);
        manifest.configuration = std::move(configuration);
        manifest.distribution = std::move(distribution);
        manifest.dependencyPolicy = std::move(dependencyPolicy);
        std::error_code ec;
        for (const auto& entry : std::filesystem::recursive_directory_iterator(packageRoot, ec))
        {
            if (ec)
                return Result<PackageManifest>::Failure({ EngineErrorCode::Io,
                    "Failed to enumerate package", ec.message(), MiniEngine::PathEncoding::ToUtf8(packageRoot) });
            if (!entry.is_regular_file()) continue;
            const std::filesystem::path relative = std::filesystem::relative(entry.path(), packageRoot, ec);
            if (ec)
                return Result<PackageManifest>::Failure({ EngineErrorCode::Io,
                    "Failed to make package path relative", ec.message(), MiniEngine::PathEncoding::ToUtf8(entry.path()) });
            const std::string logical = MiniEngine::PathEncoding::ToUtf8(relative);
            if (IsVolatile(logical)) continue;
            const Result<std::string> hash = MiniEngineCrypto::Sha256File(entry.path());
            if (!hash) return Result<PackageManifest>::Failure(hash.Error());
            manifest.files.push_back({
                logical, RoleFor(relative), static_cast<std::uint64_t>(entry.file_size()), hash.Value()
            });
            if (manifest.files.size() > MaximumFiles)
                return Result<PackageManifest>::Failure({ EngineErrorCode::Asset,
                    "Package exceeds the manifest file-count limit", std::to_string(MaximumFiles), MiniEngine::PathEncoding::ToUtf8(packageRoot) });
        }
        std::sort(manifest.files.begin(), manifest.files.end(),
            [](const auto& left, const auto& right) { return left.path < right.path; });
        std::string identity = manifest.engineVersion + '\n' + manifest.configuration + '\n' +
            manifest.distribution + '\n' + manifest.platform + '\n' + manifest.dependencyPolicy + '\n';
        for (const auto& file : manifest.files)
            identity += file.path + '\n' + file.sha256 + '\n' + std::to_string(file.bytes) + '\n';
        manifest.buildId = "me-" + manifest.engineVersion + "-" +
            MiniEngineCrypto::Sha256Text(identity).substr(0, 20);
        return Result<PackageManifest>::Success(std::move(manifest));
    }

    Result<void> Validate(const std::filesystem::path& packageRoot, const bool verifyHashes = true) const
    {
        if (buildId.empty() || engineVersion.empty() || configuration.empty() ||
            distribution.empty() || platform.empty() || files.empty() || files.size() > MaximumFiles)
            return Result<void>::Failure({ EngineErrorCode::Parse,
                "Package manifest identity or file list is invalid", buildId, MiniEngine::PathEncoding::ToUtf8(packageRoot) });
        std::set<std::string> paths;
        for (const auto& file : files)
        {
            if (!paths.insert(file.path).second || file.sha256.size() != 64)
                return Result<void>::Failure({ EngineErrorCode::Parse,
                    "Package manifest has a duplicate path or invalid SHA-256", file.path, MiniEngine::PathEncoding::ToUtf8(packageRoot) });
            const Result<std::filesystem::path> resolved = SecurePath::ResolveContained(packageRoot, file.path, true);
            if (!resolved) return Result<void>::Failure(resolved.Error());
            std::error_code ec;
            if (std::filesystem::file_size(resolved.Value(), ec) != file.bytes || ec)
                return Result<void>::Failure({ EngineErrorCode::Asset,
                    "Package file size does not match manifest", file.path, MiniEngine::PathEncoding::ToUtf8(resolved.Value()) });
            if (verifyHashes)
            {
                const Result<std::string> actual = MiniEngineCrypto::Sha256File(resolved.Value());
                if (!actual) return Result<void>::Failure(actual.Error());
                if (actual.Value() != file.sha256)
                    return Result<void>::Failure({ EngineErrorCode::Asset,
                        "Package file hash does not match manifest", file.path, MiniEngine::PathEncoding::ToUtf8(resolved.Value()) });
            }
        }
        return Result<void>::Success();
    }

    Result<void> SaveAtomic(const std::filesystem::path& path) const
    {
        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(), ec);
        if (ec)
            return Result<void>::Failure({ EngineErrorCode::Io,
                "Failed to create package manifest directory", ec.message(), MiniEngine::PathEncoding::ToUtf8(path) });
        std::filesystem::path temporary = path;
        temporary += ".tmp";
        std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
        if (!output.is_open())
            return Result<void>::Failure({ EngineErrorCode::Io,
                "Failed to open temporary package manifest", {}, MiniEngine::PathEncoding::ToUtf8(temporary) });
        output << ToJson().dump(2);
        output.flush();
        if (!output.good())
            return Result<void>::Failure({ EngineErrorCode::Io,
                "Failed to flush package manifest", {}, MiniEngine::PathEncoding::ToUtf8(temporary) });
        output.close();
        std::filesystem::rename(temporary, path, ec);
        if (ec)
        {
            std::filesystem::remove(path, ec);
            ec.clear();
            std::filesystem::rename(temporary, path, ec);
        }
        return ec ? Result<void>::Failure({ EngineErrorCode::Io,
            "Failed to publish package manifest", ec.message(), MiniEngine::PathEncoding::ToUtf8(path) }) : Result<void>::Success();
    }

    static Result<PackageManifest> Load(const std::filesystem::path& path)
    {
        std::error_code ec;
        const std::uintmax_t bytes = std::filesystem::file_size(path, ec);
        if (ec || bytes > MaximumManifestBytes)
            return Result<PackageManifest>::Failure({ EngineErrorCode::Parse,
                "Package manifest is missing or exceeds its size limit", std::to_string(bytes), MiniEngine::PathEncoding::ToUtf8(path) });
        std::ifstream input(path, std::ios::binary);
        const nlohmann::json root = nlohmann::json::parse(input, nullptr, false);
        if (root.is_discarded() || !root.is_object() ||
            root.value("format", std::string{}) != "MiniEnginePackageManifest")
            return Result<PackageManifest>::Failure({ EngineErrorCode::Parse,
                "Invalid package manifest JSON or format", {}, MiniEngine::PathEncoding::ToUtf8(path) });
        if (root.value("version", 0) != CurrentVersion)
            return Result<PackageManifest>::Failure({ EngineErrorCode::Serialization,
                "Unsupported package manifest version", std::to_string(root.value("version", 0)), MiniEngine::PathEncoding::ToUtf8(path) });
        try
        {
            PackageManifest manifest;
            manifest.engineVersion = root.value("engineVersion", "");
            manifest.buildId = root.value("buildId", "");
            manifest.configuration = root.value("configuration", "");
            manifest.distribution = root.value("distribution", "");
            manifest.platform = root.value("platform", "");
            manifest.dependencyPolicy = root.value("dependencyPolicy", "");
            const auto values = root.find("files");
            if (values == root.end() || !values->is_array() || values->size() > MaximumFiles)
                return Result<PackageManifest>::Failure({ EngineErrorCode::Parse,
                    "Package manifest file list is invalid", {}, MiniEngine::PathEncoding::ToUtf8(path) });
            for (const auto& value : *values)
            {
                if (!value.is_object())
                    return Result<PackageManifest>::Failure({ EngineErrorCode::Parse,
                        "Package manifest file record is invalid", {}, MiniEngine::PathEncoding::ToUtf8(path) });
                manifest.files.push_back({
                    value.value("path", ""), value.value("role", ""),
                    value.value("bytes", 0ull), value.value("sha256", "")
                });
            }
            return Result<PackageManifest>::Success(std::move(manifest));
        }
        catch (const nlohmann::json::exception& error)
        {
            return Result<PackageManifest>::Failure({ EngineErrorCode::Parse,
                "Invalid package manifest field", error.what(), MiniEngine::PathEncoding::ToUtf8(path) });
        }
    }

private:
    static bool IsVolatile(const std::string& path)
    {
        return path.rfind("Logs/", 0) == 0 || path.rfind("Saves/", 0) == 0 ||
            path.rfind("RuntimeData/", 0) == 0 ||
            path == "Config/package_manifest.json" ||
            path == "Config/package_validation.json" ||
            path == "Config/install_manifest.json";
    }

    static std::string RoleFor(const std::filesystem::path& path)
    {
        const std::string top = path.begin() != path.end() ? path.begin()->generic_string() : "";
        if (path.extension() == ".exe") return "executable";
        if (path.extension() == ".dll") return "runtime-library";
        if (top == "Cooked") return "cooked-asset";
        if (top == "Scenes") return "scene";
        if (top == "Shaders") return "shader";
        if (top == "RenderProfiles" || top == "QualityPresets" || top == "Luts") return "render-data";
        if (top == "Config") return "runtime-config";
        if (top == "Assets") return "explicit-loose-asset";
        return "release-metadata";
    }

    nlohmann::json ToJson() const
    {
        nlohmann::json entries = nlohmann::json::array();
        for (const auto& file : files)
            entries.push_back({ {"path",file.path},{"role",file.role},{"bytes",file.bytes},{"sha256",file.sha256} });
        return {
            {"format","MiniEnginePackageManifest"},{"version",CurrentVersion},
            {"engineVersion",engineVersion},{"buildId",buildId},{"configuration",configuration},
            {"distribution",distribution},{"platform",platform},{"dependencyPolicy",dependencyPolicy},
            {"hashAlgorithm","SHA-256"},{"files",entries}
        };
    }
};
