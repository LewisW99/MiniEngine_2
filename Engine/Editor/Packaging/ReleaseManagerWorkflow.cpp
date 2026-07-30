#include "ReleaseManagerWorkflow.h"

#include "../../Packaging/SecurePath.h"
#include "../../Core/PathEncoding.h"
#include "../../Core/Sha256.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <map>
#include <nlohmann/json.hpp>
#include <set>

namespace
{
    std::string Lower(std::string value)
    {
        std::transform(value.begin(), value.end(), value.begin(), [](const unsigned char character) {
            return static_cast<char>(std::tolower(character));
        });
        return value;
    }

    bool IsShader(const PackageFileRecord& record)
    {
        return record.role == "shader" || std::filesystem::path(record.path).extension() == ".shader";
    }

    bool IsCooked(const PackageFileRecord& record)
    {
        return record.role == "cooked-asset" || record.path.rfind("Cooked/", 0) == 0;
    }
}

namespace MiniEngine
{
    ContentPolicy ReleaseManagerWorkflow::Policy(const ReleaseBuildProfile profile)
    {
        if (profile == ReleaseBuildProfile::Shipping)
        {
            return {
                false, false, false, false, true, true,
                "Shipping cooks referenced content, strips source/import/debug-only files, "
                "requires a valid update signature policy, and publishes symbols separately."
            };
        }
        return {
            true, true, false, true, false, true,
            "Development keeps project scripts, explicit loose assets, and debug UI while "
            "still excluding editor/import-only files and publishing symbols separately."
        };
    }

    std::vector<PackagePreflightIssue> ReleaseManagerWorkflow::Preflight(
        const PackageManifest& manifest,
        const ReleaseBuildProfile profile,
        const bool dependencyGraphValid,
        const std::vector<std::string>& dependencyErrors,
        const bool signaturePolicyValid)
    {
        std::vector<PackagePreflightIssue> issues;
        if (manifest.buildId.empty() || manifest.files.empty())
        {
            issues.push_back({
                "manifest-empty", PackageIssueSeverity::Error,
                "The package manifest has no build identity or files.",
                "Config/package_manifest.json", "project.build-settings"
            });
        }
        if (!dependencyGraphValid)
        {
            if (dependencyErrors.empty())
            {
                issues.push_back({
                    "dependency-invalid", PackageIssueSeverity::Error,
                    "Asset dependencies contain a missing reference or cycle.",
                    {}, "project.asset-workflow"
                });
            }
            for (const std::string& error : dependencyErrors)
            {
                issues.push_back({
                    "dependency-invalid", PackageIssueSeverity::Error,
                    error, {}, "project.asset-workflow"
                });
            }
        }

        std::set<std::string> paths;
        for (const PackageFileRecord& file : manifest.files)
        {
            if (file.path.empty() || !paths.insert(file.path).second)
            {
                issues.push_back({
                    "manifest-path", PackageIssueSeverity::Error,
                    "The package manifest contains an empty or duplicate path.",
                    file.path, "project.build-settings"
                });
            }
            if (profile == ReleaseBuildProfile::Shipping && IsObviousDebugRuntime(file.path))
            {
                issues.push_back({
                    "debug-runtime", PackageIssueSeverity::Error,
                    "Shipping package contains an obvious debug runtime DLL.",
                    file.path, "project.build-settings"
                });
            }
        }
        if (profile == ReleaseBuildProfile::Shipping && !signaturePolicyValid)
        {
            issues.push_back({
                "signature-policy", PackageIssueSeverity::Error,
                "Shipping update publication requires a valid signature policy.",
                "Config/update_manifest.json", "project.release-manager"
            });
        }
        if (issues.empty())
        {
            issues.push_back({
                "ready", PackageIssueSeverity::Information,
                "Manifest, dependency graph, content policy, and signature policy are ready.",
                {}, "project.release-manager"
            });
        }
        return issues;
    }

    PackageFileExplanation ReleaseManagerWorkflow::Explain(
        const std::string& logicalPath,
        const PackageManifest& manifest,
        const ReleaseBuildProfile profile)
    {
        const auto found = std::find_if(manifest.files.begin(), manifest.files.end(),
            [&](const PackageFileRecord& record) { return record.path == logicalPath; });
        if (found != manifest.files.end())
        {
            return {
                logicalPath, true, found->role,
                "Included by the deterministic package manifest as " + found->role +
                " for build " + manifest.buildId + "."
            };
        }

        const std::string lowered = Lower(logicalPath);
        const ContentPolicy policy = Policy(profile);
        if (lowered.find("/editor/") != std::string::npos ||
            lowered.rfind("editor/", 0) == 0)
            return { logicalPath, false, "editor-only", "Excluded because the player cannot depend on Editor." };
        if (lowered.ends_with(".pdb"))
            return { logicalPath, false, "symbol", "Excluded from the package and published separately by build ID." };
        if (lowered.ends_with(".lua") && !policy.includeScripts)
            return { logicalPath, false, "development-script", "Excluded by the Shipping source-script policy." };
        if (lowered.find("/source/") != std::string::npos ||
            lowered.ends_with(".blend") || lowered.ends_with(".psd"))
            return { logicalPath, false, "import-source", "Excluded because import-only source files are not runtime content." };
        return { logicalPath, false, "unreferenced", "Not referenced by cooked content and not explicitly included as a loose asset." };
    }

    PackageDiffReport ReleaseManagerWorkflow::Diff(
        const PackageManifest& before,
        const PackageManifest& after)
    {
        PackageDiffReport report;
        report.beforeBuildId = before.buildId;
        report.afterBuildId = after.buildId;
        std::map<std::string, const PackageFileRecord*> left;
        std::map<std::string, const PackageFileRecord*> right;
        for (const auto& record : before.files) left[record.path] = &record;
        for (const auto& record : after.files) right[record.path] = &record;
        std::set<std::string> paths;
        for (const auto& [path, record] : left) { (void)record; paths.insert(path); }
        for (const auto& [path, record] : right) { (void)record; paths.insert(path); }

        for (const std::string& path : paths)
        {
            const auto beforeEntry = left.find(path);
            const auto afterEntry = right.find(path);
            PackageDiffEntry entry;
            entry.path = path;
            if (beforeEntry == left.end())
            {
                entry.kind = PackageDiffKind::Added;
                entry.afterHash = afterEntry->second->sha256;
                entry.afterBytes = afterEntry->second->bytes;
                entry.afterRole = afterEntry->second->role;
            }
            else if (afterEntry == right.end())
            {
                entry.kind = PackageDiffKind::Removed;
                entry.beforeHash = beforeEntry->second->sha256;
                entry.beforeBytes = beforeEntry->second->bytes;
                entry.beforeRole = beforeEntry->second->role;
            }
            else
            {
                entry.beforeHash = beforeEntry->second->sha256;
                entry.afterHash = afterEntry->second->sha256;
                entry.beforeBytes = beforeEntry->second->bytes;
                entry.afterBytes = afterEntry->second->bytes;
                entry.beforeRole = beforeEntry->second->role;
                entry.afterRole = afterEntry->second->role;
                entry.kind = entry.beforeHash == entry.afterHash &&
                    entry.beforeBytes == entry.afterBytes &&
                    entry.beforeRole == entry.afterRole
                    ? PackageDiffKind::Unchanged : PackageDiffKind::Changed;
            }
            report.byteDelta += static_cast<std::int64_t>(entry.afterBytes) -
                static_cast<std::int64_t>(entry.beforeBytes);
            const PackageFileRecord effective{
                path,
                entry.afterRole.empty() ? entry.beforeRole : entry.afterRole,
                entry.afterBytes,
                entry.afterHash
            };
            if (entry.kind != PackageDiffKind::Unchanged)
            {
                if (Lower(path).ends_with(".dll")) ++report.dllChanges;
                if (IsShader(effective)) ++report.shaderChanges;
                if (IsCooked(effective)) ++report.cookedAssetChanges;
            }
            report.files.push_back(std::move(entry));
        }
        return report;
    }

    SymbolPublicationStatus ReleaseManagerWorkflow::InspectSymbols(
        const std::filesystem::path& projectRoot,
        const PackageManifest& manifest)
    {
        SymbolPublicationStatus status;
        status.buildId = manifest.buildId;
        status.repositoryRelativePath = std::filesystem::path("Build") / "Symbols" / manifest.buildId;
        const auto resolved = SecurePath::ResolveContained(projectRoot, status.repositoryRelativePath, false);
        if (!resolved)
        {
            status.detail = resolved.Error().message;
            return status;
        }
        std::error_code error;
        if (std::filesystem::is_directory(resolved.Value(), error))
        {
            status.published = std::any_of(
                std::filesystem::directory_iterator(resolved.Value(), error),
                std::filesystem::directory_iterator{},
                [](const auto& entry) { return entry.is_regular_file() && entry.path().extension() == ".pdb"; });
        }
        status.detail = status.published
            ? "Symbols are published separately for this build ID."
            : "No separate symbol bundle exists for this build ID.";
        return status;
    }

    Result<UpdateChannelStatus> ReleaseManagerWorkflow::InspectUpdateChannel(
        const std::filesystem::path& projectRoot,
        const std::filesystem::path& relativeManifestPath)
    {
        const auto resolved = SecurePath::ResolveContained(projectRoot, relativeManifestPath, true);
        if (!resolved) return Result<UpdateChannelStatus>::Failure(resolved.Error());
        std::ifstream input(resolved.Value(), std::ios::binary);
        const nlohmann::json root = nlohmann::json::parse(input, nullptr, false);
        const auto payloadEntry = root.is_object() ? root.find("payload") : root.end();
        const auto signatureEntry = root.is_object() ? root.find("signature") : root.end();
        if (root.is_discarded() || !root.is_object() || payloadEntry == root.end() ||
            signatureEntry == root.end() || !payloadEntry->is_object() || !signatureEntry->is_object() ||
            payloadEntry->value("format", std::string{}) != "MiniEngineSignedUpdateManifest" ||
            payloadEntry->value("version", 0) != 1 ||
            signatureEntry->value("algorithm", std::string{}) != "RSA-PSS-SHA256" ||
            signatureEntry->value("keyId", std::string{}).empty() ||
            signatureEntry->value("value", std::string{}).empty())
        {
            return Result<UpdateChannelStatus>::Failure({
                EngineErrorCode::Parse, "Signed update manifest is malformed or unsupported", {},
                MiniEngine::PathEncoding::ToUtf8(resolved.Value())
            });
        }

        UpdateChannelStatus status;
        status.manifestPresent = true;
        status.channel = payloadEntry->value("channel", "stable");
        const std::string buildId = payloadEntry->value("buildId", "");
        const std::string keyId = signatureEntry->value("keyId", "");
        const Result<std::string> manifestHash = MiniEngineCrypto::Sha256File(resolved.Value());

        std::filesystem::path receiptPath = resolved.Value().parent_path() /
            (resolved.Value().stem().string() + ".verification.json");
        std::ifstream receiptInput(receiptPath, std::ios::binary);
        const nlohmann::json receipt = nlohmann::json::parse(receiptInput, nullptr, false);
        status.signatureValid = manifestHash && receipt.is_object() &&
            receipt.value("format", std::string{}) == "MiniEngineUpdateManifestVerification" &&
            receipt.value("version", 0) == 1 && receipt.value("valid", false) &&
            receipt.value("buildId", std::string{}) == buildId &&
            receipt.value("keyId", std::string{}) == keyId &&
            receipt.value("manifestSha256", std::string{}) == manifestHash.Value();

        if (const auto retained = root.find("retainedVersions");
            retained != root.end() && retained->is_array())
            for (const auto& value : *retained) if (value.is_string()) status.retainedVersions.push_back(value.get<std::string>());
        if (const auto history = root.find("rollbackHistory");
            history != root.end() && history->is_array())
            for (const auto& value : *history) if (value.is_string()) status.rollbackHistory.push_back(value.get<std::string>());
        status.detail = status.signatureValid
            ? "Signature was verified against a trusted key; the build-bound receipt matches this manifest."
            : "Signed manifest is present, but no matching trusted-key verification receipt exists.";
        return Result<UpdateChannelStatus>::Success(std::move(status));
    }
    ReleaseCommandPreview ReleaseManagerWorkflow::Commands(
        const std::string& projectRelativePath,
        const ReleaseBuildProfile profile)
    {
        const std::string profileName =
            profile == ReleaseBuildProfile::Shipping ? "Shipping" : "Development";
        ReleaseCommandPreview preview;
        preview.editorEquivalent = "Build > Release Manager > Publish " + profileName;
        preview.localCommand =
            ".\\x64\\Release\\Demo.exe --build-project \"" + projectRelativePath + "\"";
        preview.ciCommand =
            "powershell -NoProfile -File tools/release-readiness.ps1 "
            "-ProjectPath \"" + projectRelativePath + "\"";
        return preview;
    }

    Result<ExternalSmokePlan> ReleaseManagerWorkflow::PrepareExternalSmoke(
        const std::filesystem::path& packageRoot,
        const std::filesystem::path& externalRoot,
        const PackageManifest& manifest)
    {
        if (manifest.buildId.empty())
        {
            return Result<ExternalSmokePlan>::Failure({
                EngineErrorCode::Parse, "Cannot stage a package without a build ID", {},
                MiniEngine::PathEncoding::ToUtf8(packageRoot)
            });
        }
        ExternalSmokePlan plan;
        plan.sourcePackage = packageRoot;
        plan.externalPackage = externalRoot / manifest.buildId;
        std::error_code error;
        std::filesystem::remove_all(plan.externalPackage, error);
        error.clear();
        std::filesystem::create_directories(plan.externalPackage, error);
        if (!error)
        {
            std::filesystem::copy(packageRoot, plan.externalPackage,
                std::filesystem::copy_options::recursive |
                std::filesystem::copy_options::overwrite_existing, error);
        }
        if (error)
        {
            return Result<ExternalSmokePlan>::Failure({
                EngineErrorCode::Io, "Could not stage the package outside its build tree",
                error.message(), MiniEngine::PathEncoding::ToUtf8(plan.externalPackage)
            });
        }
        for (const PackageFileRecord& file : manifest.files)
        {
            if (file.role == "executable")
            {
                const auto executable = SecurePath::ResolveContained(plan.externalPackage, file.path, true);
                if (executable)
                {
                    plan.executable = executable.Value();
                    break;
                }
            }
        }
        if (plan.executable.empty())
        {
            return Result<ExternalSmokePlan>::Failure({
                EngineErrorCode::Asset, "Staged package does not contain a declared executable", {},
                MiniEngine::PathEncoding::ToUtf8(plan.externalPackage)
            });
        }
        return Result<ExternalSmokePlan>::Success(std::move(plan));
    }

    bool ReleaseManagerWorkflow::IsObviousDebugRuntime(const std::string& logicalPath)
    {
        const std::string filename = Lower(std::filesystem::path(logicalPath).filename().string());
        if (!filename.ends_with(".dll")) return false;
        static const std::set<std::string> known{
            "sdl2d.dll", "glew32d.dll", "zlibd.dll", "assimp-vc143-mtd.dll",
            "assimp-vc145-mtd.dll", "fmtd.dll"
        };
        if (known.contains(filename)) return true;
        const std::string stem = std::filesystem::path(filename).stem().string();
        return (!stem.empty() && stem.back() == 'd') ||
            stem.ends_with("_d") || stem.ends_with("-debug") || stem.ends_with("mtd");
    }
}
