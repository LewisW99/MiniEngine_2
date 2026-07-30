#include "../Editor.h"

#include "Managers/ProjectManager.h"
#include "../../Engine/Components/AudioSourceComponent.h"
#include "../../Engine/Components/ColliderComponent.h"
#include "../../Engine/Components/DialogueComponent.h"
#include "../../Engine/Components/NavAgentComponent.h"
#include "../../Engine/Components/RuntimeUIComponent.h"
#include "../../Engine/Physics/PhysicsContracts.h"
#include "../../Engine/Editor/Physics/PhysicsNavigationWorkflow.h"
#include "../../Engine/Editor/Gameplay/MediaUIWorkflow.h"
#include "../../Engine/Editor/World/WorldStreamingWorkflow.h"
#include "../../Engine/Serialization/AtomicJsonFile.h"
#include "../../Engine/TransformSystem.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <filesystem>
#include <numeric>
#include <string>
#include <vector>

namespace
{
    const char* LoadStateName(const AssetLoadState state)
    {
        switch (state)
        {
        case AssetLoadState::Queued: return "Queued";
        case AssetLoadState::Loading: return "Loading";
        case AssetLoadState::Ready: return "Ready";
        case AssetLoadState::Failed: return "Failed";
        case AssetLoadState::Unloading: return "Unloading";
        default: return "Unloaded";
        }
    }

    QualityPreset ActiveQuality(const Renderer* renderer)
    {
        if (renderer == nullptr) return QualityPreset::Potato;
        switch (renderer->GetActiveRenderProfile().quality)
        {
        case RenderQualityTier::Low: return QualityPreset::Low;
        case RenderQualityTier::High: return QualityPreset::High;
        case RenderQualityTier::Ultra: return QualityPreset::Ultra;
        default: return QualityPreset::Balanced;
        }
    }

    template <typename Value>
    bool SaveProjectAsset(const std::filesystem::path& relativePath, const Value& value)
    {
        if (!ProjectManager::HasActiveProject()) return false;
        return AtomicJsonFile::Save(ProjectManager::GetActive().rootPath / relativePath, value.ToJson(), 2);
    }
}

void Editor::DrawPhysicsNavigationPanel()
{
    bool open = panelRegistry.IsOpen("physics-navigation");
    ImGui::SetNextWindowSize(ImVec2(700.0f, 620.0f), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Physics & Navigation", &open))
    {
        ImGui::End();
        panelRegistry.SetOpen("physics-navigation", open);
        return;
    }
    panelRegistry.SetOpen("physics-navigation", open);

    const auto capabilities = PhysicsSystem::GetBackendCapabilities();
    ImGui::Text("Backend: %s", PhysicsSystem::GetBackendName());
    ImGui::SameLine();
    ImGui::TextDisabled("| deterministic=%s | sweeps=%s | joints=%s",
        capabilities.deterministic ? "yes" : "no",
        capabilities.supportsSweeps ? "yes" : "no",
        capabilities.supportsJoints ? "yes" : "no");
    ImGui::TextDisabled("Preview mode is read-only; simulation state is never advanced from this panel.");

    if (ImGui::BeginTabBar("PhysicsNavigationTabs"))
    {
        if (ImGui::BeginTabItem("Colliders & Queries"))
        {
            const auto colliders = MiniEngine::PhysicsNavigationWorkflow::CaptureColliders(*entityMgr, *compMgr);
            ImGui::Text("Colliders: %zu", colliders.size());
            if (renderer != nullptr)
            {
                ImGui::Checkbox("Collider handles", &renderer->collisionDebugVisible);
                ImGui::SameLine();
                ImGui::Checkbox("Contacts", &renderer->collisionGroundedVisible);
                ImGui::SameLine();
                ImGui::Checkbox("Velocity", &renderer->collisionVelocityVisible);
            }

            if (ImGui::BeginTable("ColliderHandles", 5,
                ImGuiTableFlags_RowBg | ImGuiTableFlags_Borders | ImGuiTableFlags_ScrollY,
                ImVec2(0.0f, 190.0f)))
            {
                ImGui::TableSetupColumn("Handle");
                ImGui::TableSetupColumn("Mode");
                ImGui::TableSetupColumn("Layer");
                ImGui::TableSetupColumn("Contacts");
                ImGui::TableSetupColumn("Triggers");
                ImGui::TableHeadersRow();
                ImGuiListClipper clipper;
                clipper.Begin(static_cast<int>(colliders.size()));
                while (clipper.Step())
                {
                    for (int index = clipper.DisplayStart; index < clipper.DisplayEnd; ++index)
                    {
                        const auto& collider = colliders[static_cast<std::size_t>(index)];
                        ImGui::TableNextRow();
                        ImGui::TableNextColumn();
                        ImGui::Text("%u:%u", collider.handle.slot, collider.handle.generation);
                        ImGui::TableNextColumn();
                        ImGui::TextUnformatted(collider.mode == CollisionMode::Trigger ? "Trigger" :
                            collider.mode == CollisionMode::Blocking ? "Blocking" : "None");
                        ImGui::TableNextColumn(); ImGui::Text("0x%08X", collider.layer);
                        ImGui::TableNextColumn(); ImGui::Text("%zu", collider.contacts);
                        ImGui::TableNextColumn(); ImGui::Text("%zu", collider.triggers);
                    }
                }
                ImGui::EndTable();
            }

            static MiniEngine::CollisionLayerModel layers;
            static int firstLayer = 0;
            static int secondLayer = 1;
            ImGui::SeparatorText("Layer / mask preview");
            ImGui::SliderInt("First layer", &firstLayer, 0, 31);
            ImGui::SliderInt("Second layer", &secondLayer, 0, 31);
            bool pair = layers.PairEnabled(static_cast<std::uint32_t>(firstLayer),
                static_cast<std::uint32_t>(secondLayer));
            if (ImGui::Checkbox("Pair collides", &pair))
                layers.SetPair(static_cast<std::uint32_t>(firstLayer),
                    static_cast<std::uint32_t>(secondLayer), pair);

            static float origin[3]{ 0.0f, 1.0f, 0.0f };
            static float direction[3]{ 0.0f, 0.0f, 1.0f };
            static float distance = 100.0f;
            static int queryMask = -1;
            static bool includeTriggers = false;
            static MiniEngine::PhysicsQueryDebugView query;
            ImGui::SeparatorText("Query debugger");
            ImGui::InputFloat3("Origin", origin);
            ImGui::InputFloat3("Direction", direction);
            ImGui::DragFloat("Distance", &distance, 0.25f, 0.01f, 10000.0f);
            ImGui::InputInt("Layer mask", &queryMask);
            ImGui::Checkbox("Include triggers", &includeTriggers);
            if (ImGui::Button("Preview raycast"))
            {
                PhysicsQueryFilter filter;
                filter.layerMask = static_cast<std::uint32_t>(queryMask);
                filter.includeTriggers = includeTriggers;
                query = MiniEngine::PhysicsNavigationWorkflow::PreviewRaycast(
                    *entityMgr, *compMgr,
                    { origin[0], origin[1], origin[2] },
                    { direction[0], direction[1], direction[2] },
                    std::max(distance, 0.01f), filter);
            }
            if (!query.explanation.empty()) ImGui::TextWrapped("%s", query.explanation.c_str());

            PhysicsSystem::StepStats timing;
            timing.interpolationAlpha = 0.0f;
            const auto fixedStep = MiniEngine::PhysicsNavigationWorkflow::InspectFixedStep(timing);
            ImGui::TextDisabled("Fixed step %.3f ms | max catch-up %d | interpolation %.2f",
                fixedStep.fixedStepSeconds * 1000.0f, fixedStep.maximumFixedSteps,
                fixedStep.interpolationAlpha);
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Materials & Controller"))
        {
            static PhysicsMaterialAsset material;
            static CharacterControllerPreset controller;
            ImGui::SeparatorText("Physics material asset");
            ImGui::DragFloat("Static friction", &material.staticFriction, 0.01f, 0.0f, 4.0f);
            ImGui::DragFloat("Dynamic friction", &material.dynamicFriction, 0.01f, 0.0f, 4.0f);
            ImGui::DragFloat("Restitution", &material.restitution, 0.01f, 0.0f, 1.0f);
            ImGui::DragFloat("Density", &material.density, 0.1f, 0.01f, 100000.0f);
            for (const auto& error : material.Validate()) ImGui::TextColored(ImVec4(1, 0.45f, 0.3f, 1), "%s", error.c_str());
            if (ImGui::Button("Save default physics material"))
            {
                statusText = SaveProjectAsset("Assets/Physics/default.physicsmaterial", material)
                    ? "Saved physics material" : "Could not save physics material";
                statusTimer = 2.0f;
            }

            ImGui::SeparatorText("Character-controller preset");
            ImGui::DragFloat("Radius", &controller.radius, 0.01f, 0.01f, 10.0f);
            ImGui::DragFloat("Height", &controller.height, 0.01f, 0.01f, 20.0f);
            ImGui::DragFloat("Slope limit", &controller.slopeLimitDegrees, 0.5f, 0.0f, 89.0f);
            ImGui::DragFloat("Step offset", &controller.stepOffset, 0.01f, 0.0f, 10.0f);
            ImGui::DragFloat("Move speed", &controller.movementSpeed, 0.05f, 0.0f, 100.0f);
            ImGui::DragFloat("Jump impulse", &controller.jumpImpulse, 0.05f, 0.0f, 100.0f);
            for (const auto& error : controller.Validate()) ImGui::TextColored(ImVec4(1, 0.45f, 0.3f, 1), "%s", error.c_str());
            if (ImGui::Button("Save human controller preset"))
            {
                statusText = SaveProjectAsset("Assets/Physics/human.controllerpreset", controller)
                    ? "Saved controller preset" : "Could not save controller preset";
                statusTimer = 2.0f;
            }
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Navmesh"))
        {
            static float minimum[3]{ -25.0f, -2.0f, -25.0f };
            static float maximum[3]{ 25.0f, 10.0f, 25.0f };
            static NavMeshBuildSettings settings;
            static MiniEngine::NavBakePreview bake;
            static NavMesh previewMesh;
            static MiniEngine::NavPathPreview path;
            ImGui::InputFloat3("Bake minimum", minimum);
            ImGui::InputFloat3("Bake maximum", maximum);
            ImGui::DragFloat("Cell size", &settings.cellSize, 0.01f, 0.05f, 4.0f);
            ImGui::DragFloat("Agent radius", &settings.agentRadius, 0.01f, 0.01f, 5.0f);
            ImGui::DragFloat("Agent height", &settings.agentHeight, 0.01f, 0.1f, 10.0f);

            std::vector<MiniEngine::NavSourcePreview> sources;
            std::vector<NavMeshObstacle> obstacles;
            for (EntityID id = 0; id < entityMgr->GetMaxEntities(); ++id)
            {
                const Entity entity = entityMgr->GetEntity(id);
                if (!entityMgr->IsAlive(entity) || !compMgr->HasComponent<TransformComponent>(entity) ||
                    !compMgr->HasComponent<ColliderComponent>(entity)) continue;
                const auto& transform = compMgr->GetComponent<TransformComponent>(entity);
                const auto& collider = compMgr->GetComponent<ColliderComponent>(entity);
                const Vec3 half = collider.halfExtents;
                MiniEngine::NavSourcePreview source;
                source.id = meta.GetName(entity);
                if (source.id.empty()) source.id = "Entity " + std::to_string(entity.id);
                source.minimum = { transform.position.x - half.x, transform.position.y - half.y, transform.position.z - half.z };
                source.maximum = { transform.position.x + half.x, transform.position.y + half.y, transform.position.z + half.z };
                sources.push_back(source);
                if (collider.mode == CollisionMode::Blocking)
                    obstacles.push_back({ source.minimum, source.maximum });
            }

            if (ImGui::Button("Run read-only bake preview"))
            {
                const Vec3 min{ minimum[0], minimum[1], minimum[2] };
                const Vec3 max{ maximum[0], maximum[1], maximum[2] };
                bake = MiniEngine::PhysicsNavigationWorkflow::PreviewNavBake(
                    min, max, sources, obstacles, settings);
                std::string ignored;
                previewMesh.Build(min, max, obstacles, settings, nullptr, &ignored);
            }
            ImGui::SameLine();
            if (renderer != nullptr) ImGui::Checkbox("Tile/link overlay", &renderer->navigationDebugVisible);
            ImGui::Text("Sources %zu | tiles %zu | diagnostics %zu",
                bake.sources.size(), bake.tiles.size(), bake.diagnostics.size());
            for (const auto& diagnostic : bake.diagnostics)
                ImGui::TextColored(ImVec4(1, 0.55f, 0.25f, 1), "%s", diagnostic.c_str());

            static float pathStart[3]{ -20.0f, 0.0f, -20.0f };
            static float pathEnd[3]{ 20.0f, 0.0f, 20.0f };
            ImGui::InputFloat3("Path start", pathStart);
            ImGui::InputFloat3("Path end", pathEnd);
            if (ImGui::Button("Preview path query"))
                path = MiniEngine::PhysicsNavigationWorkflow::PreviewPath(
                    previewMesh, { pathStart[0], pathStart[1], pathStart[2] },
                    { pathEnd[0], pathEnd[1], pathEnd[2] }, settings.agentRadius, settings.agentHeight);
            ImGui::Text("Agent overlay: radius %.2f, height %.2f | path points %zu",
                path.agentRadius, path.agentHeight, path.points.size());
            if (!path.blockedExplanation.empty())
                ImGui::TextColored(ImVec4(1, 0.45f, 0.3f, 1), "%s", path.blockedExplanation.c_str());
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
    ImGui::End();
}

void Editor::DrawMediaUIWorkflowPanel()
{
    bool open = panelRegistry.IsOpen("media-ui");
    ImGui::SetNextWindowSize(ImVec2(720.0f, 650.0f), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Audio, Dialogue & Runtime UI", &open))
    {
        ImGui::End();
        panelRegistry.SetOpen("media-ui", open);
        return;
    }
    panelRegistry.SetOpen("media-ui", open);
    const MediaUIBudget budget = ResolveMediaUIBudget(ActiveQuality(renderer));

    if (ImGui::BeginTabBar("MediaUiTabs"))
    {
        if (ImGui::BeginTabItem("Audio Mixer"))
        {
            std::array<std::size_t, 6> voices{};
            std::array<std::size_t, 6> streams{};
            for (EntityID id = 0; id < entityMgr->GetMaxEntities(); ++id)
            {
                const Entity entity = entityMgr->GetEntity(id);
                if (!entityMgr->IsAlive(entity) || !compMgr->HasComponent<AudioSourceComponent>(entity)) continue;
                const auto& audio = compMgr->GetComponent<AudioSourceComponent>(entity);
                const std::size_t bus = std::clamp<std::size_t>(static_cast<std::size_t>(audio.bus), 0, voices.size() - 1);
                if (audio.playing || audio.requestPlay) ++voices[bus];
                if (audio.streaming) ++streams[bus];
            }
            constexpr std::array<const char*, 6> names{ "Master", "Music", "SFX", "UI", "Ambience", "Voice" };
            ImGui::Text("Quality budget: %zu voices, %zu streaming voices", budget.audioVoices, budget.streamedVoices);
            for (std::size_t index = 0; index < names.size(); ++index)
            {
                ImGui::PushID(static_cast<int>(index));
                ImGui::Text("%s", names[index]);
                ImGui::SameLine(110.0f);
                const float fraction = static_cast<float>(voices[index]) /
                    static_cast<float>(std::max<std::size_t>(budget.audioVoices, 1));
                ImGui::ProgressBar(std::clamp(fraction, 0.0f, 1.0f), ImVec2(180.0f, 0.0f));
                ImGui::SameLine();
                ImGui::Text("%zu active | %zu streaming", voices[index], streams[index]);
                ImGui::PopID();
            }
            const std::size_t totalVoices = std::accumulate(voices.begin(), voices.end(), std::size_t{ 0 });
            const std::size_t totalStreams = std::accumulate(streams.begin(), streams.end(), std::size_t{ 0 });
            if (totalVoices > budget.audioVoices || totalStreams > budget.streamedVoices)
                ImGui::TextColored(ImVec4(1, 0.45f, 0.3f, 1), "Low-end audio budget exceeded; lowest-priority voices will be stolen.");
            ImGui::TextDisabled("Device loss uses AudioSystem's silent fallback and retries without stopping gameplay.");

            if (selectedEntity && entityMgr->IsAlive(selectedEntity) &&
                compMgr->HasComponent<AudioSourceComponent>(selectedEntity) &&
                compMgr->HasComponent<TransformComponent>(selectedEntity))
            {
                const auto& source = compMgr->GetComponent<AudioSourceComponent>(selectedEntity);
                const auto& transform = compMgr->GetComponent<TransformComponent>(selectedEntity);
                const Vec3 listener = camera != nullptr
                    ? Vec3{ camera->position.x, camera->position.y, camera->position.z } : Vec3{};
                const auto preview = MiniEngine::MediaUIWorkflow::PreviewSpatialAudio(
                    source, transform.position, listener);
                ImGui::SeparatorText("Selected spatial source");
                ImGui::Text("Distance %.2f | attenuation %.2f | min %.2f | max %.2f",
                    preview.distance, preview.attenuation, source.minDistance, source.maxDistance);
                ImGui::TextWrapped("%s", preview.diagnostic.c_str());
            }
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Dialogue & Events"))
        {
            DialogueDocument document;
            document.id = "scene-dialogue";
            for (EntityID id = 0; id < entityMgr->GetMaxEntities(); ++id)
            {
                const Entity entity = entityMgr->GetEntity(id);
                if (!entityMgr->IsAlive(entity) || !compMgr->HasComponent<DialogueComponent>(entity)) continue;
                const auto& dialogue = compMgr->GetComponent<DialogueComponent>(entity);
                for (const auto& entry : dialogue.entries)
                {
                    DialogueAuthoringEntry authoring;
                    authoring.id = static_cast<std::uint32_t>(std::max(entry.id, 0));
                    authoring.speaker = entry.speaker;
                    authoring.localizationKey = entry.localizationKey;
                    authoring.previewText = entry.text;
                    authoring.nextId = static_cast<std::uint32_t>(std::max(entry.nextEntryId, 0));
                    authoring.event.eventName = entry.eventName;
                    authoring.event.target = !entry.visualGraphEvent.empty()
                        ? GameplayEventTarget::VisualGraph : !entry.luaFunction.empty()
                        ? GameplayEventTarget::Lua : GameplayEventTarget::Engine;
                    authoring.event.handler = !entry.visualGraphEvent.empty()
                        ? entry.visualGraphEvent : entry.luaFunction;
                    if (document.entryId == 0) document.entryId = authoring.id;
                    document.entries.push_back(std::move(authoring));
                }
            }
            const auto diagnostics = MiniEngine::MediaUIWorkflow::ValidateDialogue(document);
            ImGui::Text("Dialogue rows: %zu | validation issues: %zu",
                document.entries.size(), diagnostics.size());
            for (const auto& diagnostic : diagnostics)
                ImGui::TextColored(ImVec4(1, 0.45f, 0.3f, 1), "%s", diagnostic.c_str());

            std::vector<GameplayEventBinding> events{
                { "Audio.Play", GameplayEventTarget::Engine, {} },
                { "Audio.Stop", GameplayEventTarget::Engine, {} },
                { "UI.Clicked", GameplayEventTarget::Engine, {} }
            };
            for (const auto& entry : document.entries)
                if (!entry.event.eventName.empty()) events.push_back(entry.event);
            for (EntityID id = 0; id < entityMgr->GetMaxEntities(); ++id)
            {
                const Entity entity = entityMgr->GetEntity(id);
                if (!entityMgr->IsAlive(entity) || !compMgr->HasComponent<RuntimeUIComponent>(entity)) continue;
                const auto& ui = compMgr->GetComponent<RuntimeUIComponent>(entity);
                if (!ui.buttonEvent.empty()) events.push_back({ ui.buttonEvent,
                    ui.luaFunction.empty() ? GameplayEventTarget::Engine : GameplayEventTarget::Lua,
                    ui.luaFunction });
            }
            static char search[96]{};
            ImGui::InputTextWithHint("##SharedEventSearch", "Search events...", search, IM_ARRAYSIZE(search));
            const auto matches = MiniEngine::MediaUIWorkflow::SearchEvents(events, search);
            ImGui::BeginChild("SharedEventPicker", ImVec2(0.0f, 220.0f), true);
            for (const auto& event : matches)
            {
                ImGui::Text("%s", event.eventName.c_str());
                if (!event.handler.empty()) { ImGui::SameLine(); ImGui::TextDisabled("-> %s", event.handler.c_str()); }
            }
            ImGui::EndChild();
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Runtime UI"))
        {
            static RuntimeUISafeArea safeArea{ 48, 24, 48, 24 };
            static RuntimeUIStyleAsset style;
            ImGui::DragFloat("Safe left", &safeArea.left, 1.0f, 0.0f, 500.0f);
            ImGui::DragFloat("Safe top", &safeArea.top, 1.0f, 0.0f, 500.0f);
            ImGui::DragFloat("Safe right", &safeArea.right, 1.0f, 0.0f, 500.0f);
            ImGui::DragFloat("Safe bottom", &safeArea.bottom, 1.0f, 0.0f, 500.0f);
            std::vector<RuntimeUIElement> elements;
            for (EntityID id = 0; id < entityMgr->GetMaxEntities(); ++id)
            {
                const Entity entity = entityMgr->GetEntity(id);
                if (entityMgr->IsAlive(entity) && compMgr->HasComponent<RuntimeUIComponent>(entity))
                    elements.push_back({ entity, compMgr->GetComponent<RuntimeUIComponent>(entity), {} });
            }
            const auto view = MiniEngine::MediaUIWorkflow::InspectRuntimeUI(
                std::move(elements), 1920, 1080, safeArea, budget);
            ImGui::Text("Hierarchy %zu | vertices %zu/%zu | budget %s",
                view.hierarchy.size(), view.vertexCount, budget.uiVertices, view.insideBudget ? "OK" : "OVER");
            ImGui::Text("Safe area: %.0f,%.0f - %.0fx%.0f",
                view.safeRect.x, view.safeRect.y, view.safeRect.width, view.safeRect.height);
            for (const auto& item : view.hierarchy)
                ImGui::BulletText("%s | canvas %s | order %d",
                    item.component.text.c_str(), item.component.canvasId.c_str(), item.component.navigationOrder);
            for (const auto& diagnostic : view.diagnostics)
                ImGui::TextColored(ImVec4(1, 0.55f, 0.25f, 1), "%s", diagnostic.c_str());
            ImGui::SeparatorText("Style asset");
            ImGui::ColorEdit4("Normal", &style.normal.r);
            ImGui::ColorEdit4("Hovered", &style.hovered.r);
            ImGui::ColorEdit4("Pressed", &style.pressed.r);
            ImGui::ColorEdit4("Text", &style.text.r);
            ImGui::DragFloat("Padding", &style.padding, 0.25f, 0.0f, 128.0f);
            if (ImGui::Button("Save default UI style") && ProjectManager::HasActiveProject())
            {
                const auto path = ProjectManager::GetActive().rootPath / "Assets/UI/default.uistyle";
                statusText = AtomicJsonFile::Save(path, MiniEngine::MediaUIWorkflow::SerializeStyle(style), 2)
                    ? "Saved runtime UI style" : "Could not save runtime UI style";
                statusTimer = 2.0f;
            }
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
    ImGui::End();
}

void Editor::DrawWorldStreamingPanel()
{
    bool open = panelRegistry.IsOpen("world-streaming");
    ImGui::SetNextWindowSize(ImVec2(760.0f, 620.0f), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("World Streaming", &open))
    {
        ImGui::End();
        panelRegistry.SetOpen("world-streaming", open);
        return;
    }
    panelRegistry.SetOpen("world-streaming", open);
    if (streamer == nullptr)
    {
        ImGui::TextDisabled("Streaming manager is unavailable.");
        ImGui::End();
        return;
    }

    const auto chunks = streamer->Snapshot();
    const auto active = streamer->GetActiveChunkNames();
    std::vector<StreamingChunkDescriptor> descriptors;
    descriptors.reserve(chunks.size());
    for (const auto& chunk : chunks)
    {
        descriptors.push_back({
            chunk.name, chunk.virtualPath, chunk.assetGroup,
            chunk.minimumX, chunk.minimumZ, chunk.maximumX, chunk.maximumZ,
            chunk.estimatedBytes, chunk.priority, chunk.dependencies
        });
    }
    const auto dependencyReport = MiniEngine::WorldStreamingWorkflow::ValidateDependencies(descriptors);
    const auto memory = MiniEngine::WorldStreamingWorkflow::InspectMemory(
        descriptors, active, streamer->MemoryBudget(), streamer->HighWaterBytes());

    ImGui::Text("Progress %.0f%% | resident %.2f MiB | high-water %.2f MiB | budget %.2f MiB",
        streamer->Progress() * 100.0f,
        static_cast<double>(streamer->ResidentBytes()) / (1024.0 * 1024.0),
        static_cast<double>(streamer->HighWaterBytes()) / (1024.0 * 1024.0),
        static_cast<double>(streamer->MemoryBudget()) / (1024.0 * 1024.0));
    ImGui::Text("Background slice: %zu us | active chunks: %zu | pending dependencies: %zu",
        streamer->BackgroundMicroseconds(), active.size(), dependencyReport.missing.size());
    for (const auto& warning : memory.warnings)
        ImGui::TextColored(ImVec4(1, 0.45f, 0.3f, 1), "%s", warning.c_str());
    for (const auto& missing : dependencyReport.missing)
        ImGui::TextColored(ImVec4(1, 0.55f, 0.25f, 1), "Missing: %s", missing.c_str());

    if (ImGui::Button("Apply active hardware budget"))
    {
        streamer->ConfigureBudget(ResolveStreamingBudget(ActiveQuality(renderer)));
        statusText = "Applied streaming budget";
        statusTimer = 2.0f;
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel pending loads")) streamer->CancelAll();

    if (ImGui::BeginTable("StreamingChunks", 7,
        ImGuiTableFlags_RowBg | ImGuiTableFlags_Borders | ImGuiTableFlags_ScrollY,
        ImVec2(0.0f, 280.0f)))
    {
        ImGui::TableSetupColumn("Chunk");
        ImGui::TableSetupColumn("State");
        ImGui::TableSetupColumn("Priority");
        ImGui::TableSetupColumn("Group");
        ImGui::TableSetupColumn("Est. MiB");
        ImGui::TableSetupColumn("Attempts");
        ImGui::TableSetupColumn("Action");
        ImGui::TableHeadersRow();
        for (const auto& chunk : chunks)
        {
            ImGui::PushID(chunk.name.c_str());
            ImGui::TableNextRow();
            ImGui::TableNextColumn(); ImGui::TextUnformatted(chunk.name.c_str());
            ImGui::TableNextColumn(); ImGui::TextUnformatted(LoadStateName(chunk.state));
            ImGui::TableNextColumn(); ImGui::Text("%d", chunk.priority);
            ImGui::TableNextColumn(); ImGui::TextUnformatted(chunk.assetGroup.c_str());
            ImGui::TableNextColumn(); ImGui::Text("%.2f", static_cast<double>(chunk.estimatedBytes) / (1024.0 * 1024.0));
            ImGui::TableNextColumn(); ImGui::Text("%zu", chunk.attempts);
            ImGui::TableNextColumn();
            if (chunk.state == AssetLoadState::Failed && ImGui::SmallButton("Retry"))
                streamer->Retry(chunk.name);
            if (!chunk.error.empty() && ImGui::IsItemHovered()) ImGui::SetTooltip("%s", chunk.error.c_str());
            ImGui::PopID();
        }
        ImGui::EndTable();
    }

    static double maximumDistance = 10'000.0;
    static double measuredError = 0.001;
    static double allowedError = 0.01;
    ImGui::SeparatorText("Origin precision evidence");
    ImGui::InputDouble("Maximum tested distance", &maximumDistance);
    ImGui::InputDouble("Measured position error", &measuredError, 0.0001, 0.001, "%.6f");
    ImGui::InputDouble("Allowed gameplay error", &allowedError, 0.0001, 0.001, "%.6f");
    const auto origin = AssessOriginRebasing(maximumDistance, measuredError, allowedError);
    ImGui::TextColored(origin.recommended ? ImVec4(1, 0.55f, 0.25f, 1) : ImVec4(0.4f, 0.9f, 0.55f, 1),
        "%s", origin.recommended ? "Origin rebasing recommended" : "Fixed origin retained");
    ImGui::TextWrapped("%s", origin.explanation.c_str());

    static std::uint64_t previewGeneration = 1;
    const auto publication = MiniEngine::WorldStreamingWorkflow::PublishIfComplete(
        previewGeneration, chunks, false);
    ImGui::Text("Generation %llu publication: %s",
        static_cast<unsigned long long>(publication.generation),
        publication.published ? "complete" : "waiting (partial state hidden)");
    ImGui::End();
}

