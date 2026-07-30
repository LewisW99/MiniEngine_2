#pragma once

#include <nlohmann/json.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace MiniEngine
{
enum class PrefabChangeState { Inherited, Overridden, Added, Removed, Conflicted };
enum class PrefabOverrideScope { Field, Component, Entity, WholeInstance };

struct PrefabOverride
{
    std::string stableId;
    std::string path;
    nlohmann::json value;
    PrefabChangeState state = PrefabChangeState::Overridden;
    std::uint64_t order = 0;
};

struct PrefabResolution
{
    bool success = false;
    nlohmann::json resolved;
    std::vector<std::string> inheritanceChain;
    std::vector<std::string> nestedSources;
    std::vector<std::string> errors;
};

struct PrefabDifference
{
    std::string path;
    nlohmann::json sourceValue;
    nlohmann::json variantValue;
    nlohmann::json instanceValue;
    PrefabChangeState state = PrefabChangeState::Inherited;
};

struct PrefabMigrationPreview
{
    bool valid = false;
    int sourceVersion = 0;
    int targetVersion = 0;
    std::filesystem::path sourcePath;
    std::filesystem::path backupPath;
    nlohmann::json original;
    nlohmann::json migrated;
    std::vector<std::string> changes;
    std::string error;
};

class PrefabWorkflow
{
public:
    using Library = std::unordered_map<std::string, nlohmann::json>;
    using EntityIdRemap = std::unordered_map<std::string, std::string>;
    static constexpr int CurrentVersion = 3;

    [[nodiscard]] static PrefabResolution Resolve(const Library& library, const std::string& sourcePath);
    static bool ApplyOverrides(nlohmann::json& instance, const std::vector<PrefabOverride>& overrides,
        PrefabOverrideScope scope, const std::string& scopePath, std::string& error);
    static bool RevertOverrides(nlohmann::json& instance, const nlohmann::json& resolvedSource,
        PrefabOverrideScope scope, const std::string& scopePath, std::string& error);
    [[nodiscard]] static std::vector<PrefabDifference> Compare(
        const nlohmann::json& source, const nlohmann::json& variant, const nlohmann::json& instance);
    static bool Unpack(nlohmann::json& instance, bool confirmed, const EntityIdRemap& entityIdRemap,
        std::string& error);

    [[nodiscard]] static PrefabMigrationPreview PreviewMigration(
        const std::filesystem::path& sourcePath, const nlohmann::json& document);
    static bool ApplyMigrationWithBackup(const PrefabMigrationPreview& preview, std::string& error);

private:
    static bool ResolveRecursive(const Library& library, const std::string& sourcePath,
        std::vector<std::string>& stack, PrefabResolution& resolution, nlohmann::json& output);
    static void Merge(nlohmann::json& destination, const nlohmann::json& source);
    static bool ApplySingleOverride(nlohmann::json& target, const PrefabOverride& overrideValue,
        std::string& error);
    [[nodiscard]] static bool IsInScope(
        const std::string& path, PrefabOverrideScope scope, const std::string& scopePath);
    static void RepairEntityReferences(nlohmann::json& value, const EntityIdRemap& remap);
};
}
