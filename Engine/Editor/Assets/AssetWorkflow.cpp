#include "AssetWorkflow.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <queue>
#include <set>
#include <unordered_set>

namespace MiniEngine
{
std::string AssetWorkflow::Lower(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(), [](const unsigned char character) {
        return static_cast<char>(std::tolower(character));
    });
    return value;
}

bool AssetWorkflow::IsConfinedAssetPath(const std::string& path)
{
    const std::filesystem::path value(path);
    if (value.empty() || value.is_absolute() || value.generic_string().rfind("Assets/", 0) != 0) return false;
    for (const auto& part : value) if (part == "..") return false;
    return true;
}

std::string AssetWorkflow::DetectType(const std::string& path)
{
    const std::string extension = Lower(std::filesystem::path(path).extension().string());
    if (extension == ".png" || extension == ".jpg" || extension == ".jpeg" || extension == ".dds") return "Texture";
    if (extension == ".fbx" || extension == ".obj" || extension == ".gltf" || extension == ".glb") return "Model";
    if (extension == ".wav" || extension == ".ogg" || extension == ".mp3") return "Audio";
    if (extension == ".lua") return "Script";
    if (extension == ".prefab") return "Prefab";
    if (extension == ".scene") return "Scene";
    if (extension == ".material") return "Material";
    if (extension == ".cube") return "LUT";
    return "Unknown";
}

void AssetWorkflow::Replace(std::vector<AssetWorkflowRecord> values)
{
    auto previous = std::move(records);
    records.clear();
    order.clear();
    order.reserve(values.size());
    records.reserve(values.size());
    for (auto& value : values)
    {
        if (value.guid.empty() || records.contains(value.guid)) continue;
        if (const auto found = previous.find(value.guid); found != previous.end())
        {
            value.favorite = found->second.favorite;
            value.lastOpened = found->second.lastOpened;
            if (value.tags.empty()) value.tags = std::move(found->second.tags);
        }
        order.push_back(value.guid);
        records.emplace(value.guid, std::move(value));
    }
    ++revision;
}

const AssetWorkflowRecord* AssetWorkflow::Find(const std::string& guid) const
{
    const auto found = records.find(guid);
    return found == records.end() ? nullptr : &found->second;
}

std::vector<std::string> AssetWorkflow::Search(
    const AssetBrowserQuery& query, const std::size_t offset, const std::size_t maximumResults) const
{
    const std::string text = Lower(query.text);
    std::vector<const AssetWorkflowRecord*> matches;
    matches.reserve(std::min<std::size_t>(order.size(), maximumResults == 0 ? order.size() : maximumResults + offset));
    for (const auto& guid : order)
    {
        const auto& asset = records.at(guid);
        const std::string searchable = Lower(asset.name + " " + asset.path + " " + asset.type);
        if (!text.empty() && searchable.find(text) == std::string::npos) continue;
        if (!query.types.empty() && std::none_of(query.types.begin(), query.types.end(), [&](const auto& type) {
            return Lower(type) == Lower(asset.type);
        })) continue;
        if (!query.tags.empty() && std::any_of(query.tags.begin(), query.tags.end(), [&](const auto& tag) {
            return std::none_of(asset.tags.begin(), asset.tags.end(), [&](const auto& candidate) { return Lower(tag) == Lower(candidate); });
        })) continue;
        if (query.favoritesOnly && !asset.favorite) continue;
        if (query.recentsOnly && asset.lastOpened == 0) continue;
        matches.push_back(&asset);
    }
    if (query.recentsOnly) std::stable_sort(matches.begin(), matches.end(), [](const auto* left, const auto* right) {
        return left->lastOpened > right->lastOpened;
    });
    std::vector<std::string> result;
    for (std::size_t index = std::min(offset, matches.size()); index < matches.size(); ++index)
    {
        result.push_back(matches[index]->guid);
        if (maximumResults != 0 && result.size() >= maximumResults) break;
    }
    return result;
}

bool AssetWorkflow::SetFavorite(const std::string& guid, const bool favorite)
{
    const auto found = records.find(guid);
    if (found == records.end()) return false;
    found->second.favorite = favorite;
    ++revision;
    return true;
}

bool AssetWorkflow::MarkOpened(const std::string& guid, const std::uint64_t sequence)
{
    const auto found = records.find(guid);
    if (found == records.end()) return false;
    found->second.lastOpened = sequence;
    ++revision;
    return true;
}

bool AssetWorkflow::SetTags(const std::string& guid, std::vector<std::string> tags)
{
    const auto found = records.find(guid);
    if (found == records.end()) return false;
    std::sort(tags.begin(), tags.end());
    tags.erase(std::unique(tags.begin(), tags.end()), tags.end());
    found->second.tags = std::move(tags);
    ++revision;
    return true;
}

void AssetWorkflow::SaveCollection(std::string name, AssetBrowserQuery query)
{
    savedCollections[std::move(name)] = std::move(query);
}

const std::unordered_map<std::string, AssetBrowserQuery>& AssetWorkflow::SavedCollections() const noexcept
{
    return savedCollections;
}

void AssetWorkflow::ConfigureThumbnailBudgets(const std::size_t memoryBytes, const std::size_t gpuBytes)
{
    thumbnailMemoryBudget = memoryBytes;
    thumbnailGpuBudget = gpuBytes;
}

bool AssetWorkflow::QueueThumbnail(AssetThumbnailJob job)
{
    if (job.guid.empty() || job.memoryBytes > thumbnailMemoryBudget || job.gpuBytes > thumbnailGpuBudget) return false;
    const auto found = std::find_if(thumbnailJobs.begin(), thumbnailJobs.end(), [&](const auto& value) { return value.guid == job.guid; });
    if (found == thumbnailJobs.end()) thumbnailJobs.push_back(std::move(job)); else *found = std::move(job);
    return true;
}

bool AssetWorkflow::CancelThumbnail(const std::string& guid)
{
    const auto found = std::find_if(thumbnailJobs.begin(), thumbnailJobs.end(), [&](const auto& value) { return value.guid == guid; });
    if (found == thumbnailJobs.end()) return false;
    found->cancelled = true;
    return true;
}

std::vector<AssetThumbnailJob> AssetWorkflow::TakeThumbnailBatch(const std::size_t maximumJobs)
{
    thumbnailJobs.erase(std::remove_if(thumbnailJobs.begin(), thumbnailJobs.end(), [](const auto& job) { return job.cancelled; }), thumbnailJobs.end());
    std::stable_sort(thumbnailJobs.begin(), thumbnailJobs.end(), [](const auto& left, const auto& right) {
        return left.priority > right.priority;
    });
    std::vector<AssetThumbnailJob> result;
    std::size_t memory = 0;
    std::size_t gpu = 0;
    auto job = thumbnailJobs.begin();
    while (job != thumbnailJobs.end() && (maximumJobs == 0 || result.size() < maximumJobs))
    {
        if (memory + job->memoryBytes > thumbnailMemoryBudget || gpu + job->gpuBytes > thumbnailGpuBudget) { ++job; continue; }
        memory += job->memoryBytes;
        gpu += job->gpuBytes;
        result.push_back(*job);
        job = thumbnailJobs.erase(job);
    }
    return result;
}

AssetImportPreview AssetWorkflow::PreviewImport(const std::vector<std::string>& sourcePaths,
    const std::string& destination, const std::unordered_map<std::string, std::string>& settings) const
{
    AssetImportPreview preview;
    const std::string normalizedDestination = std::filesystem::path(destination).generic_string();
    for (const auto& source : sourcePaths)
    {
        AssetImportFilePreview file;
        file.sourcePath = source;
        file.destinationPath = (std::filesystem::path(normalizedDestination) / std::filesystem::path(source).filename()).generic_string();
        file.type = DetectType(source);
        file.settings = settings;
        file.duplicate = std::any_of(records.begin(), records.end(), [&](const auto& entry) {
            return Lower(entry.second.path) == Lower(file.destinationPath);
        });
        if (file.duplicate) ++preview.duplicateCount;
        if (!IsConfinedAssetPath(file.destinationPath)) file.actionableError = "Choose a destination under Assets/.";
        else if (file.type == "Unknown") file.actionableError = "Choose an importer or supported file type.";
        preview.files.push_back(std::move(file));
    }
    preview.valid = !preview.files.empty() && std::all_of(preview.files.begin(), preview.files.end(), [](const auto& file) {
        return file.actionableError.empty() && !file.duplicate;
    });
    return preview;
}

AssetReimportDiff AssetWorkflow::PreviewReimport(const AssetWorkflowRecord& replacement) const
{
    AssetReimportDiff diff;
    diff.guid = replacement.guid;
    const auto* current = Find(replacement.guid);
    if (current == nullptr) return diff;
    diff.sourceChanged = current->sourceHash != replacement.sourceHash;
    diff.settingsChanged = current->settingsHash != replacement.settingsHash;
    for (const auto& value : replacement.dependencies)
        if (std::find(current->dependencies.begin(), current->dependencies.end(), value) == current->dependencies.end()) diff.addedDependencies.push_back(value);
    for (const auto& value : current->dependencies)
        if (std::find(replacement.dependencies.begin(), replacement.dependencies.end(), value) == replacement.dependencies.end()) diff.removedDependencies.push_back(value);
    for (const auto& value : replacement.cookedOutputs)
        if (std::find(current->cookedOutputs.begin(), current->cookedOutputs.end(), value) == current->cookedOutputs.end()) diff.addedOutputs.push_back(value);
    for (const auto& value : current->cookedOutputs)
        if (std::find(replacement.cookedOutputs.begin(), replacement.cookedOutputs.end(), value) == replacement.cookedOutputs.end()) diff.removedOutputs.push_back(value);
    return diff;
}

std::vector<AssetDependencyIssue> AssetWorkflow::ValidateDependencies() const
{
    std::vector<AssetDependencyIssue> result;
    std::unordered_map<std::string, int> marks;
    std::vector<std::string> stack;
    const auto visit = [&](const auto& self, const std::string& guid) -> void {
        marks[guid] = 1;
        stack.push_back(guid);
        const auto* asset = Find(guid);
        if (asset != nullptr) for (const auto& dependency : asset->dependencies)
        {
            if (!records.contains(dependency))
            {
                auto chain = stack; chain.push_back(dependency);
                result.push_back({ "ASSET_MISSING", guid, std::move(chain), "Missing dependency " + dependency });
            }
            else if (marks[dependency] == 1)
            {
                auto begin = std::find(stack.begin(), stack.end(), dependency);
                std::vector<std::string> chain(begin, stack.end()); chain.push_back(dependency);
                result.push_back({ "ASSET_CYCLE", guid, std::move(chain), "Dependency cycle detected" });
            }
            else if (marks[dependency] == 0) self(self, dependency);
        }
        stack.pop_back();
        marks[guid] = 2;
    };
    for (const auto& guid : order) if (marks[guid] == 0) visit(visit, guid);
    return result;
}

AssetInclusionReason AssetWorkflow::WhyIncluded(
    const std::string& guid, const std::vector<std::string>& packageRoots) const
{
    std::queue<std::string> pending;
    std::unordered_map<std::string, std::string> previous;
    for (const auto& root : packageRoots) if (records.contains(root)) { pending.push(root); previous[root] = {}; }
    while (!pending.empty())
    {
        const auto current = pending.front(); pending.pop();
        if (current == guid)
        {
            std::vector<std::string> chain;
            for (std::string cursor = current; !cursor.empty(); cursor = previous[cursor]) chain.push_back(cursor);
            std::reverse(chain.begin(), chain.end());
            return { true, chain, chain.size() == 1 ? "Explicit package root" : "Referenced by " + chain[chain.size() - 2] };
        }
        for (const auto& dependency : records.at(current).dependencies)
            if (records.contains(dependency) && !previous.contains(dependency)) { previous[dependency] = current; pending.push(dependency); }
    }
    return { false, {}, "Asset is not reachable from package roots" };
}

AssetMovePlan AssetWorkflow::PreviewMove(const std::string& guid, const std::string& destinationPath) const
{
    AssetMovePlan plan;
    plan.revision = revision;
    plan.guid = guid;
    const auto* asset = Find(guid);
    if (asset == nullptr) { plan.error = "Asset is missing"; return plan; }
    plan.sourcePath = asset->path;
    plan.destinationPath = std::filesystem::path(destinationPath).generic_string();
    if (!IsConfinedAssetPath(plan.destinationPath)) { plan.error = "Destination must stay under Assets/"; return plan; }
    if (std::any_of(records.begin(), records.end(), [&](const auto& entry) {
        return entry.first != guid && Lower(entry.second.path) == Lower(plan.destinationPath);
    })) { plan.error = "Destination already exists"; return plan; }
    for (const auto& [candidateGuid, candidate] : records)
        if (std::find(candidate.dependencies.begin(), candidate.dependencies.end(), guid) != candidate.dependencies.end())
            plan.referencingGuids.push_back(candidateGuid);
    std::sort(plan.referencingGuids.begin(), plan.referencingGuids.end());
    plan.valid = true;
    return plan;
}

bool AssetWorkflow::ApplyMove(const AssetMovePlan& plan,
    const std::function<bool(const AssetMovePlan&)>& publisher, std::string& error)
{
    const auto current = PreviewMove(plan.guid, plan.destinationPath);
    if (!plan.valid || plan.revision != revision || !current.valid || current.sourcePath != plan.sourcePath ||
        current.referencingGuids != plan.referencingGuids)
    {
        error = "Asset move preview is stale or invalid";
        return false;
    }
    auto candidate = records;
    candidate[plan.guid].path = plan.destinationPath;
    candidate[plan.guid].name = std::filesystem::path(plan.destinationPath).filename().string();
    if (publisher && !publisher(plan)) { error = "Asset move publisher failed; in-memory state was rolled back"; return false; }
    records = std::move(candidate);
    ++revision;
    error.clear();
    return true;
}

void AssetWorkflow::Quarantine(AssetWorkerFailure failure)
{
    const auto found = std::find_if(quarantine.begin(), quarantine.end(), [&](const auto& value) { return value.jobId == failure.jobId; });
    if (found == quarantine.end()) quarantine.push_back(std::move(failure)); else *found = std::move(failure);
}

bool AssetWorkflow::RetryQuarantined(
    const std::string& jobId, const std::function<bool(const AssetWorkerFailure&)>& retry)
{
    const auto found = std::find_if(quarantine.begin(), quarantine.end(), [&](const auto& value) { return value.jobId == jobId; });
    if (found == quarantine.end()) return false;
    ++found->attempts;
    if (!retry || !retry(*found)) return false;
    quarantine.erase(found);
    return true;
}

AssetBulkSettingsPreview AssetWorkflow::PreviewBulkSettings(const std::vector<std::string>& guids,
    std::unordered_map<std::string, std::string> settings) const
{
    AssetBulkSettingsPreview preview;
    preview.settings = std::move(settings);
    std::set<std::string> types;
    for (const auto& guid : guids)
    {
        const auto* asset = Find(guid);
        if (asset == nullptr) { preview.warnings.push_back("Missing asset " + guid); continue; }
        preview.guids.push_back(guid);
        types.insert(asset->type);
    }
    if (types.size() > 1) preview.warnings.push_back("Selection contains multiple importer types; unsupported settings will be ignored.");
    return preview;
}
}
