#include "Phase26Tests.h"
#include "MiniTest.h"

#include "../Engine/Editor/Assets/AssetWorkflow.h"

#include <algorithm>
#include <chrono>
#include <string>
#include <vector>

bool RunPhase26AssetWorkflowTests()
{
    MiniTestSuite tests;
    tests.Add("Asset browser facets, recents, favorites, collections, and paging scale to 100k", [] {
        MiniEngine::AssetWorkflow workflow;
        std::vector<MiniEngine::AssetWorkflowRecord> records;
        records.reserve(100000);
        for (std::size_t index = 0; index < 100000; ++index)
        {
            MiniEngine::AssetWorkflowRecord record;
            record.guid = "asset-" + std::to_string(index);
            record.path = "Assets/Generated/Asset" + std::to_string(index) + (index % 2 == 0 ? ".png" : ".fbx");
            record.name = "Asset " + std::to_string(index);
            record.type = index % 2 == 0 ? "Texture" : "Model";
            record.tags = { index % 10 == 0 ? "Environment" : "Gameplay" };
            record.favorite = index % 100 == 0;
            record.lastOpened = index % 50 == 0 ? static_cast<std::uint64_t>(index + 1) : 0;
            records.push_back(std::move(record));
        }
        const auto begin = std::chrono::steady_clock::now();
        workflow.Replace(std::move(records));
        MiniEngine::AssetBrowserQuery query;
        query.text = "Asset";
        query.types = { "Texture" };
        query.tags = { "Environment" };
        query.favoritesOnly = true;
        workflow.SaveCollection("Favourite environment textures", query);
        const auto page = workflow.Search(query, 5, 32);
        MiniRequire(page.size() == 32, "virtualized asset query did not fill its page");
        MiniRequire(workflow.SavedCollections().contains("Favourite environment textures"), "saved collection was lost");
        MiniRequire(workflow.SetFavorite("asset-1", true) && workflow.MarkOpened("asset-1", 900001) &&
            workflow.SetTags("asset-1", { "Character", "Gameplay", "Character" }),
            "editor asset facets could not be updated");
        auto refreshed = *workflow.Find("asset-1");
        refreshed.favorite = false;
        refreshed.lastOpened = 0;
        refreshed.tags.clear();
        workflow.Replace({ refreshed });
        const auto* preserved = workflow.Find("asset-1");
        MiniRequire(preserved != nullptr && preserved->favorite && preserved->lastOpened == 900001 &&
            preserved->tags == std::vector<std::string>({ "Character", "Gameplay" }),
            "asset refresh discarded favourites, recents, or normalized tags");
        MiniRequire(std::chrono::steady_clock::now() - begin < std::chrono::seconds(8),
            "100k asset metadata query exceeded the bounded Debug budget");
    });
    tests.Add("Thumbnail queue enforces memory/GPU budgets, priority, and cancellation", [] {
        MiniEngine::AssetWorkflow workflow;
        workflow.ConfigureThumbnailBudgets(1024, 1024);
        MiniRequire(workflow.QueueThumbnail({ "low", 400, 400, 1, false }), "low-priority thumbnail was rejected");
        MiniRequire(workflow.QueueThumbnail({ "high", 600, 600, 10, false }), "high-priority thumbnail was rejected");
        MiniRequire(!workflow.QueueThumbnail({ "oversized", 2048, 1, 20, false }), "oversized thumbnail entered the queue");
        MiniRequire(workflow.CancelThumbnail("low"), "queued thumbnail did not cancel");
        const auto batch = workflow.TakeThumbnailBatch(4);
        MiniRequire(batch.size() == 1 && batch[0].guid == "high" && workflow.PendingThumbnailCount() == 0,
            "thumbnail cancellation, priority, or batch budgets were incorrect");
    });
    tests.Add("Import and reimport previews expose duplicates, settings, dependencies, outputs, and actionable errors", [] {
        MiniEngine::AssetWorkflow workflow;
        MiniEngine::AssetWorkflowRecord texture;
        texture.guid = "texture";
        texture.path = "Assets/Textures/Wood.png";
        texture.name = "Wood.png";
        texture.type = "Texture";
        texture.sourceHash = "source-a";
        texture.settingsHash = "settings-a";
        texture.dependencies = { "material" };
        texture.cookedOutputs = { "Cooked/Wood.tex" };
        workflow.Replace({ texture });
        const auto import = workflow.PreviewImport({ "C:/Drop/Wood.png", "C:/Drop/New.unsupported" },
            "Assets/Textures", { { "sRGB", "true" } });
        MiniRequire(!import.valid && import.duplicateCount == 1 && import.files[0].settings.at("sRGB") == "true" &&
            !import.files[1].actionableError.empty(), "import preview omitted duplicate/settings/error information");
        auto replacement = texture;
        replacement.sourceHash = "source-b";
        replacement.settingsHash = "settings-b";
        replacement.dependencies = { "shader" };
        replacement.cookedOutputs = { "Cooked/Wood-v2.tex" };
        const auto diff = workflow.PreviewReimport(replacement);
        MiniRequire(diff.sourceChanged && diff.settingsChanged && diff.addedDependencies == std::vector<std::string>{ "shader" } &&
            diff.removedDependencies == std::vector<std::string>{ "material" } && diff.addedOutputs.size() == 1 &&
            diff.removedOutputs.size() == 1, "reimport diff omitted dependency or cooked-output changes");
    });
    tests.Add("Dependency graph reports cycles, missing assets, reverse inclusion, and package reasons", [] {
        MiniEngine::AssetWorkflow workflow;
        MiniEngine::AssetWorkflowRecord root{ "root", "Assets/root.scene", "root", "Scene" };
        MiniEngine::AssetWorkflowRecord material{ "material", "Assets/m.material", "m", "Material" };
        MiniEngine::AssetWorkflowRecord texture{ "texture", "Assets/t.png", "t", "Texture" };
        root.dependencies = { "material" };
        material.dependencies = { "texture" };
        texture.dependencies = { "material", "missing" };
        workflow.Replace({ root, material, texture });
        const auto issues = workflow.ValidateDependencies();
        MiniRequire(std::any_of(issues.begin(), issues.end(), [](const auto& issue) { return issue.code == "ASSET_CYCLE"; }) &&
            std::any_of(issues.begin(), issues.end(), [](const auto& issue) { return issue.code == "ASSET_MISSING"; }),
            "cycle or missing dependency was not visible before cooking");
        const auto reason = workflow.WhyIncluded("texture", { "root" });
        MiniRequire(reason.included && reason.chain == std::vector<std::string>({ "root", "material", "texture" }) &&
            reason.explanation.find("material") != std::string::npos, "package inclusion reason was not traceable");
    });
    tests.Add("Move/rename publication is previewed, stale-safe, and rolls back interruption", [] {
        MiniEngine::AssetWorkflow workflow;
        MiniEngine::AssetWorkflowRecord texture{ "texture", "Assets/Textures/Old.png", "Old.png", "Texture" };
        MiniEngine::AssetWorkflowRecord material{ "material", "Assets/Materials/M.material", "M.material", "Material" };
        material.dependencies = { "texture" };
        workflow.Replace({ texture, material });
        const auto plan = workflow.PreviewMove("texture", "Assets/Textures/New.png");
        MiniRequire(plan.valid && plan.referencingGuids == std::vector<std::string>{ "material" },
            "move preview omitted reference-update scope");
        std::string error;
        MiniRequire(!workflow.ApplyMove(plan, [](const auto&) { return false; }, error) &&
            workflow.Find("texture")->path == "Assets/Textures/Old.png", "interrupted move did not roll back");
        MiniRequire(workflow.ApplyMove(plan, [](const auto&) { return true; }, error) &&
            workflow.Find("texture")->path == "Assets/Textures/New.png", "validated move was not published");
        MiniRequire(!workflow.ApplyMove(plan, [](const auto&) { return true; }, error), "stale move preview was reused");
    });
    tests.Add("Failed worker jobs quarantine with actionable retry and bulk settings remain dry-run", [] {
        MiniEngine::AssetWorkflow workflow;
        workflow.Replace({
            { "a", "Assets/a.png", "a", "Texture" },
            { "b", "Assets/b.fbx", "b", "Model" }
        });
        workflow.Quarantine({ "job-1", "C:/Drop/bad.fbx", "Import.Scale", "Invalid mesh scale", 0 });
        MiniRequire(workflow.Quarantined().size() == 1 && !workflow.RetryQuarantined("job-1", [](const auto&) { return false; }) &&
            workflow.Quarantined()[0].attempts == 1, "failed retry did not remain quarantined");
        MiniRequire(workflow.RetryQuarantined("job-1", [](const auto&) { return true; }) && workflow.Quarantined().empty(),
            "successful retry did not leave quarantine");
        const auto bulk = workflow.PreviewBulkSettings({ "a", "b", "missing" }, { { "GenerateMips", "true" } });
        MiniRequire(bulk.dryRun && bulk.guids.size() == 2 && bulk.warnings.size() == 2,
            "bulk dry-run omitted mixed-type or missing-asset warnings");
    });
    return tests.Run();
}
