#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace MiniEngine
{
struct AssetWorkflowRecord
{
    std::string guid;
    std::string path;
    std::string name;
    std::string type;
    std::vector<std::string> tags;
    std::vector<std::string> dependencies;
    std::vector<std::string> cookedOutputs;
    std::string sourceHash;
    std::string settingsHash;
    bool favorite = false;
    std::uint64_t lastOpened = 0;
};

struct AssetBrowserQuery
{
    std::string text;
    std::vector<std::string> types;
    std::vector<std::string> tags;
    bool favoritesOnly = false;
    bool recentsOnly = false;
};

struct AssetThumbnailJob
{
    std::string guid;
    std::size_t memoryBytes = 0;
    std::size_t gpuBytes = 0;
    int priority = 0;
    bool cancelled = false;
};

struct AssetImportFilePreview
{
    std::string sourcePath;
    std::string destinationPath;
    std::string type;
    std::unordered_map<std::string, std::string> settings;
    std::vector<std::string> dependencies;
    bool duplicate = false;
    std::string actionableError;
};

struct AssetImportPreview
{
    std::vector<AssetImportFilePreview> files;
    std::size_t duplicateCount = 0;
    bool valid = false;
};

struct AssetReimportDiff
{
    std::string guid;
    bool sourceChanged = false;
    bool settingsChanged = false;
    std::vector<std::string> addedDependencies;
    std::vector<std::string> removedDependencies;
    std::vector<std::string> addedOutputs;
    std::vector<std::string> removedOutputs;
};

struct AssetDependencyIssue
{
    std::string code;
    std::string guid;
    std::vector<std::string> chain;
    std::string message;
};

struct AssetInclusionReason
{
    bool included = false;
    std::vector<std::string> chain;
    std::string explanation;
};

struct AssetMovePlan
{
    std::uint64_t revision = 0;
    std::string guid;
    std::string sourcePath;
    std::string destinationPath;
    std::vector<std::string> referencingGuids;
    std::string error;
    bool valid = false;
};

struct AssetWorkerFailure
{
    std::string jobId;
    std::string sourcePath;
    std::string actionableSetting;
    std::string message;
    std::uint32_t attempts = 0;
};

struct AssetBulkSettingsPreview
{
    std::vector<std::string> guids;
    std::unordered_map<std::string, std::string> settings;
    bool dryRun = true;
    std::vector<std::string> warnings;
};

class AssetWorkflow
{
public:
    void Replace(std::vector<AssetWorkflowRecord> records);
    [[nodiscard]] std::uint64_t Revision() const noexcept { return revision; }
    [[nodiscard]] const AssetWorkflowRecord* Find(const std::string& guid) const;
    [[nodiscard]] std::vector<std::string> Search(
        const AssetBrowserQuery& query, std::size_t offset, std::size_t maximumResults) const;
    bool SetFavorite(const std::string& guid, bool favorite);
    bool MarkOpened(const std::string& guid, std::uint64_t sequence);
    bool SetTags(const std::string& guid, std::vector<std::string> tags);
    void SaveCollection(std::string name, AssetBrowserQuery query);
    [[nodiscard]] const std::unordered_map<std::string, AssetBrowserQuery>& SavedCollections() const noexcept;

    void ConfigureThumbnailBudgets(std::size_t memoryBytes, std::size_t gpuBytes);
    bool QueueThumbnail(AssetThumbnailJob job);
    bool CancelThumbnail(const std::string& guid);
    [[nodiscard]] std::vector<AssetThumbnailJob> TakeThumbnailBatch(std::size_t maximumJobs);
    [[nodiscard]] std::size_t PendingThumbnailCount() const noexcept { return thumbnailJobs.size(); }

    [[nodiscard]] AssetImportPreview PreviewImport(const std::vector<std::string>& sourcePaths,
        const std::string& destination, const std::unordered_map<std::string, std::string>& settings) const;
    [[nodiscard]] AssetReimportDiff PreviewReimport(const AssetWorkflowRecord& replacement) const;
    [[nodiscard]] std::vector<AssetDependencyIssue> ValidateDependencies() const;
    [[nodiscard]] AssetInclusionReason WhyIncluded(
        const std::string& guid, const std::vector<std::string>& packageRoots) const;

    [[nodiscard]] AssetMovePlan PreviewMove(const std::string& guid, const std::string& destinationPath) const;
    bool ApplyMove(const AssetMovePlan& plan, const std::function<bool(const AssetMovePlan&)>& publisher,
        std::string& error);

    void Quarantine(AssetWorkerFailure failure);
    [[nodiscard]] const std::vector<AssetWorkerFailure>& Quarantined() const noexcept { return quarantine; }
    bool RetryQuarantined(const std::string& jobId, const std::function<bool(const AssetWorkerFailure&)>& retry);
    [[nodiscard]] AssetBulkSettingsPreview PreviewBulkSettings(const std::vector<std::string>& guids,
        std::unordered_map<std::string, std::string> settings) const;

private:
    std::unordered_map<std::string, AssetWorkflowRecord> records;
    std::vector<std::string> order;
    std::unordered_map<std::string, AssetBrowserQuery> savedCollections;
    std::vector<AssetThumbnailJob> thumbnailJobs;
    std::vector<AssetWorkerFailure> quarantine;
    std::size_t thumbnailMemoryBudget = 64 * 1024 * 1024;
    std::size_t thumbnailGpuBudget = 64 * 1024 * 1024;
    std::uint64_t revision = 0;

    [[nodiscard]] static std::string Lower(std::string value);
    [[nodiscard]] static bool IsConfinedAssetPath(const std::string& path);
    [[nodiscard]] static std::string DetectType(const std::string& path);
};
}
