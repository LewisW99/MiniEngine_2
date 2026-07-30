#include "Phase25Tests.h"
#include "MiniTest.h"

#include "../Engine/Editor/Prefabs/PrefabWorkflow.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>

namespace
{
    nlohmann::json Prefab(const nlohmann::json& payload)
    {
        return {
            { "format", "MiniEnginePrefab" },
            { "version", MiniEngine::PrefabWorkflow::CurrentVersion },
            { "payload", payload },
            { "nested", nlohmann::json::array() },
            { "overrides", nlohmann::json::array() }
        };
    }
}

bool RunPhase25PrefabWorkflowTests()
{
    MiniTestSuite tests;
    tests.Add("Nested variants resolve deterministically with explicit override states", [] {
        MiniEngine::PrefabWorkflow::Library library;
        library["Assets/Prefabs/Weapon.prefab"] = Prefab({
            { "entity", { { "name", "Sword" }, { "entityId", "weapon-old" }, { "damage", 10 } } }
        });
        library["Assets/Prefabs/Character.prefab"] = Prefab({
            { "entity", { { "name", "Hero" }, { "health", 100 }, { "children", nlohmann::json::array({ nlohmann::json::object() }) } } }
        });
        library["Assets/Prefabs/HeroVariant.prefab"] = {
            { "format", "MiniEnginePrefab" }, { "version", 3 },
            { "base", "Assets/Prefabs/Character.prefab" },
            { "payload", { { "entity", { { "colour", "blue" } } } } },
            { "nested", nlohmann::json::array({
                { { "source", "Assets/Prefabs/Weapon.prefab" }, { "target", "/entity/children/0" } }
            }) },
            { "overrides", nlohmann::json::array({
                { { "id", "z-health" }, { "path", "/entity/health" }, { "value", 175 }, { "state", "Overridden" }, { "order", 20 } },
                { { "id", "a-health" }, { "path", "/entity/health" }, { "value", 150 }, { "state", "Overridden" }, { "order", 10 } },
                { { "id", "inherited-name" }, { "path", "/entity/name" }, { "value", "Ignored" }, { "state", "Inherited" }, { "order", 30 } }
            }) }
        };
        const auto first = MiniEngine::PrefabWorkflow::Resolve(library, "Assets/Prefabs/HeroVariant.prefab");
        const auto second = MiniEngine::PrefabWorkflow::Resolve(library, "Assets/Prefabs/HeroVariant.prefab");
        MiniRequire(first.success && second.success && first.resolved == second.resolved,
            "unchanged nested variant did not resolve byte-equivalently");
        MiniRequire(first.resolved["entity"]["health"] == 175 && first.resolved["entity"]["name"] == "Hero" &&
            first.resolved["entity"]["children"][0]["entity"]["damage"] == 10,
            "base, variant, deterministic override, or nested content was lost");
        MiniRequire(first.inheritanceChain.front() == "Assets/Prefabs/Character.prefab" &&
            first.inheritanceChain.back() == "Assets/Prefabs/HeroVariant.prefab",
            "variant inheritance chain was not explicit");
    });
    tests.Add("Field, component, entity, and whole-instance apply/revert scopes are transactional", [] {
        nlohmann::json source = {
            { "entities", { { "hero", { { "components", { { "Movement", { { "speed", 1.0 }, { "jump", 2.0 } } } } } } } } }
        };
        nlohmann::json instance = source;
        const std::vector<MiniEngine::PrefabOverride> overrides = {
            { "jump", "/entities/hero/components/Movement/jump", 4.0, MiniEngine::PrefabChangeState::Overridden, 2 },
            { "speed", "/entities/hero/components/Movement/speed", 3.0, MiniEngine::PrefabChangeState::Overridden, 1 },
            { "added", "/entities/hero/components/Movement/friction", 0.5, MiniEngine::PrefabChangeState::Added, 3 }
        };
        std::string error;
        MiniRequire(MiniEngine::PrefabWorkflow::ApplyOverrides(instance, overrides,
            MiniEngine::PrefabOverrideScope::Field, "/entities/hero/components/Movement/speed", error),
            "field-level override failed");
        MiniRequire(instance["entities"]["hero"]["components"]["Movement"]["speed"] == 3.0 &&
            !instance["entities"]["hero"]["components"]["Movement"].contains("friction"),
            "field scope leaked to sibling fields");
        MiniRequire(MiniEngine::PrefabWorkflow::ApplyOverrides(instance, overrides,
            MiniEngine::PrefabOverrideScope::Component, "/entities/hero/components/Movement", error),
            "component-level override failed");
        MiniRequire(instance["entities"]["hero"]["components"]["Movement"]["jump"] == 4.0 &&
            instance["entities"]["hero"]["components"]["Movement"]["friction"] == 0.5,
            "component-level apply omitted child overrides");
        MiniRequire(MiniEngine::PrefabWorkflow::RevertOverrides(instance, source,
            MiniEngine::PrefabOverrideScope::Component, "/entities/hero/components/Movement", error) && instance == source,
            "component-level revert was not exact");
        const auto unchanged = instance;
        const std::vector<MiniEngine::PrefabOverride> conflict = {
            { "conflict", "/entities/hero", {}, MiniEngine::PrefabChangeState::Conflicted, 0 }
        };
        MiniRequire(!MiniEngine::PrefabWorkflow::ApplyOverrides(instance, conflict,
            MiniEngine::PrefabOverrideScope::WholeInstance, {}, error) && instance == unchanged,
            "conflicted override partially mutated an instance");
    });
    tests.Add("Source, variant, and instance comparison reports inherited, added, removed, and conflict states", [] {
        const nlohmann::json source = { { "health", 100 }, { "name", "Base" }, { "legacy", true } };
        const nlohmann::json variant = { { "health", 150 }, { "name", "Base" }, { "legacy", true } };
        const nlohmann::json instance = { { "health", 175 }, { "name", "Base" }, { "extra", 1 } };
        const auto differences = MiniEngine::PrefabWorkflow::Compare(source, variant, instance);
        const auto stateFor = [&](const std::string& path) {
            const auto found = std::find_if(differences.begin(), differences.end(), [&](const auto& difference) {
                return difference.path == path;
            });
            MiniRequire(found != differences.end(), "comparison path was missing");
            return found->state;
        };
        MiniRequire(stateFor("/name") == MiniEngine::PrefabChangeState::Inherited,
            "unchanged field was not inherited");
        MiniRequire(stateFor("/extra") == MiniEngine::PrefabChangeState::Added,
            "instance-only field was not added");
        MiniRequire(stateFor("/legacy") == MiniEngine::PrefabChangeState::Removed,
            "missing instance field was not removed");
        MiniRequire(stateFor("/health") == MiniEngine::PrefabChangeState::Conflicted,
            "divergent source/variant/instance field was not conflicted");
    });
    tests.Add("Dependency cycles and missing sources fail without a partial resolved instance", [] {
        MiniEngine::PrefabWorkflow::Library library;
        library["A.prefab"] = Prefab(nlohmann::json::object());
        library["B.prefab"] = Prefab(nlohmann::json::object());
        library["A.prefab"]["base"] = "B.prefab";
        library["B.prefab"]["base"] = "A.prefab";
        const auto cycle = MiniEngine::PrefabWorkflow::Resolve(library, "A.prefab");
        MiniRequire(!cycle.success && cycle.resolved.is_null() && !cycle.errors.empty() &&
            cycle.errors.front().find("cycle") != std::string::npos,
            "prefab cycle returned partial content or no diagnostic");
        library["A.prefab"]["base"] = "Missing.prefab";
        const auto missing = MiniEngine::PrefabWorkflow::Resolve(library, "A.prefab");
        MiniRequire(!missing.success && missing.resolved.is_null() && !missing.errors.empty() &&
            missing.errors.front().find("Missing prefab source") != std::string::npos,
            "missing source returned partial content or no diagnostic");
    });
    tests.Add("Unpack requires confirmation and repairs internal entity references atomically", [] {
        nlohmann::json instance = {
            { "prefabSource", "Assets/Prefabs/Hero.prefab" },
            { "base", "Assets/Prefabs/Base.prefab" },
            { "overrides", nlohmann::json::array() },
            { "entity", { { "entityId", "old-root" }, { "targetEntity", "old-child" },
                { "children", nlohmann::json::array({ { { "entityId", "old-child" }, { "parentEntity", "old-root" } } }) } } }
        };
        const auto original = instance;
        std::string error;
        MiniRequire(!MiniEngine::PrefabWorkflow::Unpack(instance, false,
            { { "old-root", "new-root" }, { "old-child", "new-child" } }, error) && instance == original,
            "unconfirmed unpack mutated the prefab");
        MiniRequire(MiniEngine::PrefabWorkflow::Unpack(instance, true,
            { { "old-root", "new-root" }, { "old-child", "new-child" } }, error), "confirmed unpack failed");
        MiniRequire(!instance.contains("prefabSource") && !instance.contains("base") &&
            instance["prefabState"] == "Unpacked" && instance["entity"]["entityId"] == "new-root" &&
            instance["entity"]["targetEntity"] == "new-child" &&
            instance["entity"]["children"][0]["parentEntity"] == "new-root",
            "unpack did not remove prefab linkage and repair references");
    });
    tests.Add("Prefab migrations preview changes and publish a recoverable backup", [] {
        const auto root = std::filesystem::temp_directory_path() / "MiniEnginePhase25PrefabMigration";
        std::error_code ec;
        std::filesystem::remove_all(root, ec);
        std::filesystem::create_directories(root, ec);
        const auto path = root / "Legacy.prefab";
        const nlohmann::json legacy = {
            { "format", "MiniEnginePrefab" }, { "version", 2 }, { "payload", { { "entity", { { "name", "Legacy" } } } } }
        };
        {
            std::ofstream output(path);
            output << legacy.dump(2);
        }
        const auto preview = MiniEngine::PrefabWorkflow::PreviewMigration(path, legacy);
        MiniRequire(preview.valid && preview.sourceVersion == 2 && preview.targetVersion == 3 &&
            preview.migrated.contains("nested") && preview.migrated.contains("overrides") && !preview.changes.empty(),
            "migration preview omitted schema changes");
        std::string error;
        MiniRequire(MiniEngine::PrefabWorkflow::ApplyMigrationWithBackup(preview, error),
            "migration with backup failed");
        MiniRequire(std::filesystem::exists(preview.backupPath), "migration backup was not retained");
        std::ifstream migratedInput(path);
        const auto migrated = nlohmann::json::parse(migratedInput, nullptr, false);
        std::ifstream backupInput(preview.backupPath);
        const auto backup = nlohmann::json::parse(backupInput, nullptr, false);
        MiniRequire(!migrated.is_discarded() && migrated.value("version", 0) == 3 && backup == legacy,
            "migrated file or recoverable backup contents were incorrect");
        std::filesystem::remove_all(root, ec);
    });
    return tests.Run();
}
