#include "Phase31Tests.h"
#include "MiniTest.h"

#include "../Engine/Editor/World/WorldStreamingWorkflow.h"

#include <algorithm>

bool RunPhase31WorldStreamingWorkflowTests()
{
    MiniTestSuite tests;
    tests.Add("Chunk dependency preview finds missing references and cycles before loading", [] {
        const std::vector<StreamingChunkDescriptor> chunks{
            { "Hub", "Chunks/Hub.chunk", "World", 0, 0, 10, 10, 1024, 10, { "Arena" } },
            { "Arena", "Chunks/Arena.chunk", "World", 10, 0, 20, 10, 2048, 5, { "Hub", "Missing" } }
        };
        const auto report = MiniEngine::WorldStreamingWorkflow::ValidateDependencies(chunks);
        MiniRequire(report.missing.size() == 1 && !report.cycles.empty(),
            "chunk dependency preview omitted missing or cyclic references");
    });
    tests.Add("Spatial map prioritizes nearby and explicitly important chunks", [] {
        const std::vector<StreamingChunkDescriptor> chunks{
            { "Near", "Chunks/Near.chunk", "World", 0, 0, 10, 10, 1024, 0, {} },
            { "Far", "Chunks/Far.chunk", "World", 500, 500, 510, 510, 1024, 100, {} }
        };
        const auto map = MiniEngine::WorldStreamingWorkflow::BuildSpatialMap(chunks, 2, 2, 50);
        MiniRequire(map.size() == 2 && map.front().descriptor.id == "Near" &&
            map.front().insideLoadRadius && !map.back().insideLoadRadius,
            "spatial chunk priority ignored load bounds or distance");
    });
    tests.Add("Chunk and asset-group memory budgets expose pressure and high-water marks", [] {
        const std::vector<StreamingChunkDescriptor> chunks{
            { "A", "Chunks/A.chunk", "Geometry", 0, 0, 1, 1, 80, 0, {} },
            { "B", "Chunks/B.chunk", "Audio", 1, 0, 2, 1, 40, 0, {} }
        };
        const auto report = MiniEngine::WorldStreamingWorkflow::InspectMemory(
            chunks, { "A", "B" }, 100, 140);
        MiniRequire(report.estimatedResidentBytes == 120 && report.groupBytes.at("Geometry") == 80 &&
            report.warnings.size() == 2, "streaming memory report omitted group, budget, or high-water pressure");
    });
    tests.Add("Cancelled or incomplete streaming generations never publish partial state", [] {
        WorldChunk ready;
        ready.name = "A";
        ready.desired = true;
        ready.loaded = true;
        ready.state = AssetLoadState::Ready;
        WorldChunk loading;
        loading.name = "B";
        loading.desired = true;
        loading.state = AssetLoadState::Loading;
        const auto incomplete = MiniEngine::WorldStreamingWorkflow::PublishIfComplete(4, { ready, loading }, false);
        const auto cancelled = MiniEngine::WorldStreamingWorkflow::PublishIfComplete(5, { ready }, true);
        const auto complete = MiniEngine::WorldStreamingWorkflow::PublishIfComplete(6, { ready }, false);
        MiniRequire(!incomplete.published && !cancelled.published && complete.published &&
            complete.readyChunks == std::vector<std::string>{ "A" },
            "streaming publication exposed partial or cancelled state");
    });
    tests.Add("Persistent entity handoff is deterministic across chunk order", [] {
        const PersistentEntityState current{ "player", Entity{ 1, 2 }, "Hub", 4 };
        const PersistentEntityState newer{ "player", Entity{ 8, 3 }, "Arena", 5 };
        const PersistentEntityState tieWinner{ "camera", Entity{ 2, 1 }, "Arena", 1 };
        const PersistentEntityState tieLoser{ "camera", Entity{ 3, 1 }, "Hub", 1 };
        const auto handoff = PersistentEntityHandoff::Resolve(
            { current, tieLoser }, { newer, tieWinner });
        const auto player = std::find_if(handoff.accepted.begin(), handoff.accepted.end(),
            [](const auto& value) { return value.stableId == "player"; });
        const auto camera = std::find_if(handoff.accepted.begin(), handoff.accepted.end(),
            [](const auto& value) { return value.stableId == "camera"; });
        MiniRequire(player != handoff.accepted.end() && player->ownerChunk == "Arena" &&
            camera != handoff.accepted.end() && camera->ownerChunk == "Arena",
            "persistent handoff winner depended on load order");
    });
    tests.Add("Streaming scheduler budgets scale with the active hardware profile", [] {
        const auto potato = ResolveStreamingBudget(QualityPreset::Potato);
        const auto ultra = ResolveStreamingBudget(QualityPreset::Ultra);
        MiniRequire(potato.concurrentLoads == 1 && potato.backgroundMicroseconds < ultra.backgroundMicroseconds &&
            potato.memoryBytes < ultra.memoryBytes, "background streaming budget did not scale by quality profile");
    });
    tests.Add("Origin rebasing is enabled only after measured precision evidence", [] {
        const auto stable = AssessOriginRebasing(10'000.0, 0.001, 0.01);
        const auto imprecise = AssessOriginRebasing(100'000.0, 0.05, 0.01);
        MiniRequire(!stable.recommended && imprecise.recommended &&
            stable.explanation.find("fixed origin") != std::string::npos,
            "origin-rebasing decision ignored measured precision evidence");
    });
    tests.Add("Large-world fixture completes 100 bounded lifecycle cycles and releases memory", [] {
        const auto budget = ResolveStreamingBudget(QualityPreset::Potato);
        std::size_t peak = 0;
        std::size_t resident = 1;
        MiniRequire(MiniEngine::WorldStreamingWorkflow::RunBoundedLifecycleFixture(
            256, 100, budget, peak, resident) && peak <= budget.memoryBytes && resident == 0,
            "bounded large-world lifecycle failed to return within its post-unload envelope");
    });
    return tests.Run();
}

