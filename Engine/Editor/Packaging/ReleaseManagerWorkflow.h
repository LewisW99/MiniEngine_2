#pragma once

#include "../../Core/EngineResult.h"
#include "../../Packaging/PackageManifest.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace MiniEngine
{
    enum class ReleaseBuildProfile
    {
        Development,
        Shipping
    };

    struct ContentPolicy
    {
        bool includeScripts = false;
        bool includeDebugUi = false;
        bool includeImportSources = false;
        bool includeLooseAssets = false;
        bool requireSignedUpdates = false;
        bool publishSymbolsSeparately = true;
        std::string description;
    };

    enum class PackageIssueSeverity
    {
        Information,
        Warning,
        Error
    };

    struct PackagePreflightIssue
    {
        std::string id;
        PackageIssueSeverity severity = PackageIssueSeverity::Information;
        std::string message;
        std::string logicalPath;
        std::string navigationTarget;
    };

    struct PackageFileExplanation
    {
        std::string logicalPath;
        bool included = false;
        std::string role;
        std::string reason;
    };

    enum class PackageDiffKind
    {
        Added,
        Removed,
        Changed,
        Unchanged
    };

    struct PackageDiffEntry
    {
        PackageDiffKind kind = PackageDiffKind::Unchanged;
        std::string path;
        std::string beforeHash;
        std::string afterHash;
        std::uint64_t beforeBytes = 0;
        std::uint64_t afterBytes = 0;
        std::string beforeRole;
        std::string afterRole;
    };

    struct PackageDiffReport
    {
        std::string beforeBuildId;
        std::string afterBuildId;
        std::vector<PackageDiffEntry> files;
        std::int64_t byteDelta = 0;
        std::size_t dllChanges = 0;
        std::size_t shaderChanges = 0;
        std::size_t cookedAssetChanges = 0;
    };

    struct SymbolPublicationStatus
    {
        std::string buildId;
        bool published = false;
        std::filesystem::path repositoryRelativePath;
        std::string detail;
    };

    struct UpdateChannelStatus
    {
        std::string channel;
        bool manifestPresent = false;
        bool signatureValid = false;
        std::vector<std::string> retainedVersions;
        std::vector<std::string> rollbackHistory;
        std::string detail;
    };

    struct ReleaseCommandPreview
    {
        std::string editorEquivalent;
        std::string localCommand;
        std::string ciCommand;
    };

    struct ExternalSmokePlan
    {
        std::filesystem::path sourcePackage;
        std::filesystem::path externalPackage;
        std::filesystem::path executable;
    };

    class ReleaseManagerWorkflow
    {
    public:
        static ContentPolicy Policy(ReleaseBuildProfile profile);
        static std::vector<PackagePreflightIssue> Preflight(
            const PackageManifest& manifest,
            ReleaseBuildProfile profile,
            bool dependencyGraphValid,
            const std::vector<std::string>& dependencyErrors,
            bool signaturePolicyValid);
        static PackageFileExplanation Explain(
            const std::string& logicalPath,
            const PackageManifest& manifest,
            ReleaseBuildProfile profile);
        static PackageDiffReport Diff(
            const PackageManifest& before,
            const PackageManifest& after);
        static SymbolPublicationStatus InspectSymbols(
            const std::filesystem::path& projectRoot,
            const PackageManifest& manifest);
        static Result<UpdateChannelStatus> InspectUpdateChannel(
            const std::filesystem::path& projectRoot,
            const std::filesystem::path& relativeManifestPath);
        static ReleaseCommandPreview Commands(
            const std::string& projectRelativePath,
            ReleaseBuildProfile profile);
        static Result<ExternalSmokePlan> PrepareExternalSmoke(
            const std::filesystem::path& packageRoot,
            const std::filesystem::path& externalRoot,
            const PackageManifest& manifest);
        static bool IsObviousDebugRuntime(const std::string& logicalPath);
    };
}
