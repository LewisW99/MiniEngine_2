#include "PrefabWorkflow.h"

#include "../../Serialization/AtomicJsonFile.h"

#include <algorithm>
#include <fstream>
#include <set>
#include <sstream>

namespace MiniEngine
{
namespace
{
    using json = nlohmann::json;

    std::string DecodePointerToken(std::string token)
    {
        for (std::size_t offset = 0; (offset = token.find('~', offset)) != std::string::npos;)
        {
            if (offset + 1 >= token.size()) break;
            if (token[offset + 1] == '0') token.replace(offset, 2, "~");
            else if (token[offset + 1] == '1') token.replace(offset, 2, "/");
            ++offset;
        }
        return token;
    }

    bool RemoveAtPointer(json& target, const std::string& path, std::string& error)
    {
        if (path.empty() || path == "/") { error = "Root removal is not a valid prefab override"; return false; }
        const auto slash = path.rfind('/');
        if (slash == std::string::npos) { error = "Override path must be a JSON pointer"; return false; }
        try
        {
            json* parent = &target;
            if (slash != 0) parent = &target.at(json::json_pointer(path.substr(0, slash)));
            const std::string token = DecodePointerToken(path.substr(slash + 1));
            if (parent->is_object()) parent->erase(token);
            else if (parent->is_array())
            {
                const auto index = static_cast<std::size_t>(std::stoull(token));
                if (index >= parent->size()) { error = "Removed array element is missing"; return false; }
                parent->erase(parent->begin() + static_cast<json::difference_type>(index));
            }
            else { error = "Override removal parent is not a container"; return false; }
        }
        catch (const std::exception& exception)
        {
            error = std::string("Invalid removal path: ") + exception.what();
            return false;
        }
        return true;
    }

    void Flatten(const json& value, const std::string& path, std::unordered_map<std::string, json>& output)
    {
        if (value.is_object())
        {
            if (value.empty()) output[path] = value;
            for (auto entry = value.begin(); entry != value.end(); ++entry)
            {
                std::string token = entry.key();
                std::size_t offset = 0;
                while ((offset = token.find('~', offset)) != std::string::npos) { token.replace(offset, 1, "~0"); offset += 2; }
                offset = 0;
                while ((offset = token.find('/', offset)) != std::string::npos) { token.replace(offset, 1, "~1"); offset += 2; }
                Flatten(entry.value(), path + "/" + token, output);
            }
            return;
        }
        if (value.is_array())
        {
            if (value.empty()) output[path] = value;
            for (std::size_t index = 0; index < value.size(); ++index)
                Flatten(value[index], path + "/" + std::to_string(index), output);
            return;
        }
        output[path.empty() ? "/" : path] = value;
    }

    json MissingValue()
    {
        return json{ { "$missing", true } };
    }
}

void PrefabWorkflow::Merge(nlohmann::json& destination, const nlohmann::json& source)
{
    if (!destination.is_object() || !source.is_object()) { destination = source; return; }
    for (auto entry = source.begin(); entry != source.end(); ++entry)
    {
        if (destination.contains(entry.key()) && destination[entry.key()].is_object() && entry.value().is_object())
            Merge(destination[entry.key()], entry.value());
        else destination[entry.key()] = entry.value();
    }
}

bool PrefabWorkflow::IsInScope(
    const std::string& path, const PrefabOverrideScope scope, const std::string& scopePath)
{
    if (scope == PrefabOverrideScope::WholeInstance) return true;
    if (scopePath.empty()) return false;
    if (scope == PrefabOverrideScope::Field) return path == scopePath;
    return path == scopePath || (path.size() > scopePath.size() && path.rfind(scopePath + "/", 0) == 0);
}

bool PrefabWorkflow::ApplySingleOverride(
    nlohmann::json& target, const PrefabOverride& overrideValue, std::string& error)
{
    if (overrideValue.path.empty() || overrideValue.path.front() != '/')
    {
        error = "Prefab override paths must be absolute JSON pointers";
        return false;
    }
    if (overrideValue.state == PrefabChangeState::Inherited) return true;
    if (overrideValue.state == PrefabChangeState::Conflicted)
    {
        error = "Conflicted prefab overrides must be resolved before apply";
        return false;
    }
    if (overrideValue.state == PrefabChangeState::Removed)
        return RemoveAtPointer(target, overrideValue.path, error);
    try
    {
        target[nlohmann::json::json_pointer(overrideValue.path)] = overrideValue.value;
    }
    catch (const std::exception& exception)
    {
        error = std::string("Invalid prefab override path: ") + exception.what();
        return false;
    }
    return true;
}

bool PrefabWorkflow::ApplyOverrides(nlohmann::json& instance, const std::vector<PrefabOverride>& overrides,
    const PrefabOverrideScope scope, const std::string& scopePath, std::string& error)
{
    auto ordered = overrides;
    std::sort(ordered.begin(), ordered.end(), [](const auto& left, const auto& right) {
        if (left.order != right.order) return left.order < right.order;
        return left.stableId < right.stableId;
    });
    nlohmann::json candidate = instance;
    for (const auto& overrideValue : ordered)
    {
        if (!IsInScope(overrideValue.path, scope, scopePath)) continue;
        if (!ApplySingleOverride(candidate, overrideValue, error)) return false;
    }
    instance = std::move(candidate);
    error.clear();
    return true;
}

bool PrefabWorkflow::ResolveRecursive(const Library& library, const std::string& sourcePath,
    std::vector<std::string>& stack, PrefabResolution& resolution, nlohmann::json& output)
{
    if (std::find(stack.begin(), stack.end(), sourcePath) != stack.end())
    {
        std::ostringstream cycle;
        cycle << "Prefab dependency cycle: ";
        for (const auto& source : stack) cycle << source << " -> ";
        cycle << sourcePath;
        resolution.errors.push_back(cycle.str());
        return false;
    }
    const auto found = library.find(sourcePath);
    if (found == library.end())
    {
        resolution.errors.push_back("Missing prefab source: " + sourcePath);
        return false;
    }
    const auto& document = found->second;
    if (!document.is_object() || document.value("format", "") != "MiniEnginePrefab")
    {
        resolution.errors.push_back("Invalid prefab document: " + sourcePath);
        return false;
    }
    const int version = document.value("version", 0);
    if (version > CurrentVersion)
    {
        resolution.errors.push_back("Unsupported future prefab version in " + sourcePath);
        return false;
    }
    stack.push_back(sourcePath);
    nlohmann::json candidate = nlohmann::json::object();
    const std::string base = document.value("base", "");
    if (!base.empty())
    {
        if (!ResolveRecursive(library, base, stack, resolution, candidate)) { stack.pop_back(); return false; }
    }
    if (document.contains("payload")) Merge(candidate, document["payload"]);
    if (document.contains("nested") && document["nested"].is_array())
    {
        std::vector<nlohmann::json> nested = document["nested"].get<std::vector<nlohmann::json>>();
        std::sort(nested.begin(), nested.end(), [](const auto& left, const auto& right) {
            if (left.value("target", "") != right.value("target", ""))
                return left.value("target", "") < right.value("target", "");
            return left.value("source", "") < right.value("source", "");
        });
        for (const auto& entry : nested)
        {
            const std::string nestedSource = entry.value("source", "");
            const std::string target = entry.value("target", "");
            if (nestedSource.empty() || target.empty() || target.front() != '/')
            {
                resolution.errors.push_back("Invalid nested prefab declaration in " + sourcePath);
                stack.pop_back();
                return false;
            }
            nlohmann::json nestedValue;
            if (!ResolveRecursive(library, nestedSource, stack, resolution, nestedValue)) { stack.pop_back(); return false; }
            try { candidate[nlohmann::json::json_pointer(target)] = std::move(nestedValue); }
            catch (const std::exception& exception)
            {
                resolution.errors.push_back(std::string("Invalid nested prefab target: ") + exception.what());
                stack.pop_back();
                return false;
            }
            resolution.nestedSources.push_back(nestedSource);
        }
    }
    std::vector<PrefabOverride> overrides;
    if (document.contains("overrides") && document["overrides"].is_array())
    {
        for (const auto& entry : document["overrides"])
        {
            PrefabOverride overrideValue;
            overrideValue.stableId = entry.value("id", "");
            overrideValue.path = entry.value("path", "");
            overrideValue.value = entry.value("value", nlohmann::json{});
            overrideValue.order = entry.value("order", std::uint64_t{ 0 });
            const std::string state = entry.value("state", "Overridden");
            if (state == "Inherited") overrideValue.state = PrefabChangeState::Inherited;
            else if (state == "Added") overrideValue.state = PrefabChangeState::Added;
            else if (state == "Removed") overrideValue.state = PrefabChangeState::Removed;
            else if (state == "Conflicted") overrideValue.state = PrefabChangeState::Conflicted;
            overrides.push_back(std::move(overrideValue));
        }
    }
    std::string error;
    if (!ApplyOverrides(candidate, overrides, PrefabOverrideScope::WholeInstance, {}, error))
    {
        resolution.errors.push_back(sourcePath + ": " + error);
        stack.pop_back();
        return false;
    }
    stack.pop_back();
    resolution.inheritanceChain.push_back(sourcePath);
    output = std::move(candidate);
    return true;
}

PrefabResolution PrefabWorkflow::Resolve(const Library& library, const std::string& sourcePath)
{
    PrefabResolution resolution;
    std::vector<std::string> stack;
    nlohmann::json output;
    resolution.success = ResolveRecursive(library, sourcePath, stack, resolution, output);
    if (resolution.success) resolution.resolved = std::move(output);
    return resolution;
}

bool PrefabWorkflow::RevertOverrides(nlohmann::json& instance, const nlohmann::json& resolvedSource,
    const PrefabOverrideScope scope, const std::string& scopePath, std::string& error)
{
    if (scope == PrefabOverrideScope::WholeInstance)
    {
        instance = resolvedSource;
        error.clear();
        return true;
    }
    if (scopePath.empty() || scopePath.front() != '/') { error = "Revert scope must be a JSON pointer"; return false; }
    nlohmann::json candidate = instance;
    try
    {
        candidate[nlohmann::json::json_pointer(scopePath)] = resolvedSource.at(nlohmann::json::json_pointer(scopePath));
    }
    catch (const std::exception& exception)
    {
        error = std::string("Cannot revert missing prefab scope: ") + exception.what();
        return false;
    }
    instance = std::move(candidate);
    error.clear();
    return true;
}

std::vector<PrefabDifference> PrefabWorkflow::Compare(
    const nlohmann::json& source, const nlohmann::json& variant, const nlohmann::json& instance)
{
    std::unordered_map<std::string, nlohmann::json> sourceValues;
    std::unordered_map<std::string, nlohmann::json> variantValues;
    std::unordered_map<std::string, nlohmann::json> instanceValues;
    Flatten(source, {}, sourceValues);
    Flatten(variant, {}, variantValues);
    Flatten(instance, {}, instanceValues);
    std::set<std::string> paths;
    for (const auto& [path, value] : sourceValues) { (void)value; paths.insert(path); }
    for (const auto& [path, value] : variantValues) { (void)value; paths.insert(path); }
    for (const auto& [path, value] : instanceValues) { (void)value; paths.insert(path); }
    std::vector<PrefabDifference> result;
    for (const auto& path : paths)
    {
        const auto sourceValue = sourceValues.contains(path) ? sourceValues[path] : MissingValue();
        const auto variantValue = variantValues.contains(path) ? variantValues[path] : MissingValue();
        const auto instanceValue = instanceValues.contains(path) ? instanceValues[path] : MissingValue();
        PrefabChangeState state = PrefabChangeState::Inherited;
        if (instanceValue == variantValue) state = PrefabChangeState::Inherited;
        else if (!instanceValues.contains(path)) state = PrefabChangeState::Removed;
        else if (!variantValues.contains(path)) state = PrefabChangeState::Added;
        else if (sourceValue != variantValue && instanceValue != sourceValue) state = PrefabChangeState::Conflicted;
        else state = PrefabChangeState::Overridden;
        result.push_back({ path, sourceValue, variantValue, instanceValue, state });
    }
    return result;
}

void PrefabWorkflow::RepairEntityReferences(nlohmann::json& value, const EntityIdRemap& remap)
{
    if (value.is_object())
    {
        for (auto entry = value.begin(); entry != value.end(); ++entry)
        {
            if ((entry.key() == "entityId" || entry.key() == "targetEntity" || entry.key() == "parentEntity") &&
                (entry.value().is_string() || entry.value().is_number_integer() || entry.value().is_number_unsigned()))
            {
                const std::string oldId = entry.value().is_string() ? entry.value().get<std::string>() : entry.value().dump();
                const auto found = remap.find(oldId);
                if (found != remap.end()) entry.value() = found->second;
            }
            else RepairEntityReferences(entry.value(), remap);
        }
    }
    else if (value.is_array()) for (auto& entry : value) RepairEntityReferences(entry, remap);
}

bool PrefabWorkflow::Unpack(nlohmann::json& instance, const bool confirmed,
    const EntityIdRemap& entityIdRemap, std::string& error)
{
    if (!confirmed) { error = "Unpack requires explicit confirmation because the prefab link will be removed"; return false; }
    nlohmann::json candidate = instance;
    if (!candidate.is_object()) { error = "Prefab instance must be an object"; return false; }
    candidate.erase("base");
    candidate.erase("nested");
    candidate.erase("overrides");
    candidate.erase("prefabSource");
    candidate["prefabState"] = "Unpacked";
    RepairEntityReferences(candidate, entityIdRemap);
    instance = std::move(candidate);
    error.clear();
    return true;
}

PrefabMigrationPreview PrefabWorkflow::PreviewMigration(
    const std::filesystem::path& sourcePath, const nlohmann::json& document)
{
    PrefabMigrationPreview preview;
    preview.sourcePath = sourcePath;
    preview.original = document;
    preview.migrated = document;
    if (!document.is_object()) { preview.error = "Prefab migration source is not an object"; return preview; }
    preview.sourceVersion = document.value("version", 0);
    preview.targetVersion = CurrentVersion;
    preview.backupPath = sourcePath.string() + ".v" + std::to_string(preview.sourceVersion) + ".bak";
    if (preview.sourceVersion > CurrentVersion) { preview.error = "Future prefab versions cannot be migrated"; return preview; }
    int version = preview.sourceVersion;
    while (version < CurrentVersion)
    {
        if (version == 0)
        {
            preview.migrated["format"] = "MiniEnginePrefab";
            preview.migrated["payload"] = preview.migrated.value("entity", nlohmann::json::object());
            preview.migrated.erase("entity");
            preview.changes.push_back("Wrapped legacy entity data in payload");
            version = 1;
        }
        else if (version == 1)
        {
            if (!preview.migrated.contains("componentVersions")) preview.migrated["componentVersions"] = nlohmann::json::object();
            preview.changes.push_back("Added component version table");
            version = 2;
        }
        else if (version == 2)
        {
            if (!preview.migrated.contains("nested")) preview.migrated["nested"] = nlohmann::json::array();
            if (!preview.migrated.contains("overrides")) preview.migrated["overrides"] = nlohmann::json::array();
            preview.changes.push_back("Added nested prefab and explicit override tables");
            version = 3;
        }
        else { preview.error = "No prefab migration step is registered"; return preview; }
        preview.migrated["version"] = version;
    }
    preview.migrated["format"] = "MiniEnginePrefab";
    preview.valid = true;
    return preview;
}

bool PrefabWorkflow::ApplyMigrationWithBackup(const PrefabMigrationPreview& preview, std::string& error)
{
    if (!preview.valid || preview.sourceVersion > preview.targetVersion)
    {
        error = preview.error.empty() ? "Prefab migration preview is invalid" : preview.error;
        return false;
    }
    if (!AtomicJsonFile::Save(preview.backupPath, preview.original))
    {
        error = "Could not create prefab migration backup";
        return false;
    }
    if (!AtomicJsonFile::Save(preview.sourcePath, preview.migrated))
    {
        error = "Could not publish migrated prefab; original backup was retained";
        return false;
    }
    error.clear();
    return true;
}
}
