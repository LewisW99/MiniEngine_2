#include "Phase7And8Tests.h"
#include "TestHarness.h"
#include "../Engine/Components/MaterialComponent.h"
#include "../Engine/Components/MeshComponent.h"
#include "../Engine/Components/RuntimeUIComponent.h"
#include "../Engine/ECS/ComponentManager.h"
#include "../Engine/ECS/EntityManager.h"
#include "../Engine/Editor/Design/VisualGraphEditorModel.h"
#include "../Engine/EventBus.h"
#include "../Engine/Rendering/RenderFoundation.h"
#include "../Engine/Rendering/RenderProfileAsset.h"
#include "../Engine/Scripting/VisualGraphLanguage.h"
#include "../Engine/TransformSystem.h"
#include <algorithm>
#include <filesystem>
#include <set>
#include <optional>
#include <string>
#include <utility>
#include <vector>

bool RunPhase7VisualGraphTests()
{
    nlohmann::json graph = {
        {"format", "MiniEngineVisualGraph"}, {"version", 2}, {"guid", "phase7-test"},
        {"kind", "EntityBehaviour"}, {"variables", nlohmann::json::array()},
        {"nodes", nlohmann::json::array()}, {"links", nlohmann::json::array()},
        {"dependencies", nlohmann::json::array()}
    };
    graph["variables"].push_back({{"name", "speed"}, {"type", "Float"}, {"default", 2.0}});
    graph["nodes"].push_back({{"guid", "update"}, {"type", "Event.Update"}, {"next", "branch"}});
    graph["nodes"].push_back({{"guid", "branch"}, {"type", "Flow.Branch"},
        {"inputs", {{"condition", true}}}, {"trueNext", "move"}, {"falseNext", "log"}});
    graph["nodes"].push_back({{"guid", "move"}, {"type", "Entity.Translate"},
        {"inputs", {{"delta", {1.0, 0.0, 0.0}}, {"deltaTime", true}}}});
    graph["nodes"].push_back({{"guid", "log"}, {"type", "Debug.Log"},
        {"inputs", {{"message", "not moving"}}}});
    auto compiled = VisualGraphCompiler::Compile(graph);
    bool passed = Expect(std::none_of(compiled.diagnostics.begin(), compiled.diagnostics.end(), [](const auto& d){return d.severity==VisualDiagnosticSeverity::Error;}) && compiled.eventEntries.contains("OnUpdate"),
        "Visual graph compiler produces an event-indexed typed IR");
    EntityManager entities(8); ComponentManager components; components.RegisterComponent<TransformComponent>("TransformComponent");
    const Entity entity=entities.CreateEntity();components.AddComponent(entity,TransformComponent{});VisualGraphInstance instance;
    const auto execution=VisualGraphVm::Execute(compiled,instance,"OnUpdate",entity,0.5f,&entities,&components,100);
    passed=Expect(execution.success&&components.GetComponent<TransformComponent>(entity).position.x==0.5f,
        "Visual graph VM executes deterministic branch and transform bytecode")&&passed;

    auto invalid=graph;invalid["links"].push_back({{"guid","bad-type"},{"kind","Data"},{"fromNode","update"},{"toNode","move"},{"fromType","String"},{"toType","Vec3"}});
    const auto invalidCompiled=VisualGraphCompiler::Compile(invalid);
    passed=Expect(std::any_of(invalidCompiled.diagnostics.begin(),invalidCompiled.diagnostics.end(),[](const auto& d){return d.code=="VG008"&&d.nodeGuid=="update";}),
        "Invalid visual pin conversions produce stable source-linked diagnostics")&&passed;
    auto cycle=graph;cycle["nodes"][2]["next"]="branch";const auto cycleCompiled=VisualGraphCompiler::Compile(cycle);
    passed=Expect(std::any_of(cycleCompiled.diagnostics.begin(),cycleCompiled.diagnostics.end(),[](const auto& d){return d.code=="VG015";}),
        "Unbounded visual execution cycles are rejected")&&passed;
    nlohmann::json legacy={{"version",1},{"events",{{"OnUpdate",nlohmann::json::array({{{"type","Translate"},{"delta",{1,0,0}}}})}}}};
    std::vector<std::string> notes;std::string migrationError;
    passed=Expect(VisualGraphCompiler::Migrate(legacy,notes,migrationError)&&legacy.value("version",0)==2&&!notes.empty(),
        "Version 1 sequential graphs migrate to version 2 node assets")&&passed;
    const auto bytes=compiled.Serialize(true);CompiledVisualGraph restored;std::string bytecodeError;
    passed=Expect(CompiledVisualGraph::Deserialize(bytes,restored,bytecodeError)&&restored.instructions.size()==compiled.instructions.size(),
        "Cooked visual graph bytecode loads without authoring JSON")&&passed;

    nlohmann::json runaway = {
        {"format", "MiniEngineVisualGraph"}, {"version", 2}, {"guid", "budget"},
        {"nodes", nlohmann::json::array()}, {"links", nlohmann::json::array()}
    };
    runaway["nodes"].push_back({{"guid", "start"}, {"type", "Event.Update"}, {"next", "loop"}});
    runaway["nodes"].push_back({{"guid", "loop"}, {"type", "Flow.While"},
        {"inputs", {{"maxIterations", 1000}}}, {"next", nlohmann::json::array({"body"})}});
    runaway["nodes"].push_back({{"guid", "body"}, {"type", "Debug.Log"}});
    const auto runawayGraph=VisualGraphCompiler::Compile(runaway);VisualGraphInstance runawayState;const auto runawayResult=VisualGraphVm::Execute(runawayGraph,runawayState,"OnUpdate",entity,0,&entities,&components,20);
    passed=Expect(!runawayResult.success&&runawayResult.message.find("budget")!=std::string::npos,
        "Visual graph instruction budget stops runaway loops")&&passed;
    bool registryCompiles=true;for(const auto& definition:VisualNodeRegistry::Definitions()) registryCompiles=VisualNodeRegistry::Find(definition.stableTypeId)!=nullptr&&registryCompiles;
    passed=Expect(registryCompiles&&VisualNodeRegistry::Definitions().size()>=60,
        "RC visual node catalogue uses stable compiler-resolved type IDs")&&passed;

    components.RegisterComponent<RuntimeUIComponent>("RuntimeUIComponent");
    const Entity scoreEntity=entities.CreateEntity();RuntimeUIComponent scoreUi;scoreUi.canvasId="Score";scoreUi.text="0";components.AddComponent(scoreEntity,scoreUi);
    CompiledVisualGraph uiGraph;uiGraph.eventEntries["SetScore"]=0;uiGraph.instructions.push_back({"ui-node","UI.SetProperty",{{"property","Score"},{"value",42}}, {}});
    VisualGraphInstance uiState;const auto uiResult=VisualGraphVm::Execute(uiGraph,uiState,"SetScore",entity,0,&entities,&components,20);
    passed=Expect(uiResult.success&&components.GetComponent<RuntimeUIComponent>(scoreEntity).text=="42",
        "Visual graph UI property nodes update runtime UI through stable canvas IDs")&&passed;
    bool luaBridgePublished=false;const auto luaSubscription=EventBus::Subscribe("VisualCallLua",[&](const EngineEvent& event){luaBridgePublished=event.message=="OnGraphGameStarted";});
    CompiledVisualGraph luaGraph;luaGraph.eventEntries["Start"]=0;luaGraph.instructions.push_back({"lua-node","Lua.CallApproved",{{"function","OnGraphGameStarted"}}, {}});
    VisualGraphInstance luaState;VisualGraphVm::Execute(luaGraph,luaState,"Start",entity,0,&entities,&components,20);EventBus::Unsubscribe(luaSubscription);
    passed=Expect(luaBridgePublished,"Visual graph approved Lua calls cross the runtime event boundary")&&passed;

    VisualGraphEditorModel editor;editor.Load({{"format","MiniEngineVisualGraph"},{"version",2},{"nodes",nlohmann::json::array()},{"links",nlohmann::json::array()}});editor.SetView(20,30,9);
    passed=Expect(editor.Zoom()==3.0f&&editor.AddNode("a","Event.Update",0,0)&&editor.AddNode("b","Debug.Log",100,0)&&editor.Link("l","a","b"),
        "Graph editor model supports bounded pan/zoom, palette nodes, and links")&&passed;
    editor.Select("b",false);const auto copied=editor.CopySelection();editor.Paste(copied,"-copy");editor.DeleteSelection();
    passed=Expect(editor.Undo()&&editor.Redo(),"Graph editor mutations support copy/paste/delete undo and redo")&&passed;
    editor.AddComment("note","Begin Play logic",-20.0f,-40.0f);editor.MoveComment("note",10.0f,15.0f);editor.Select("a",true);
    const auto noteCopy=editor.CopySelection();
    passed=Expect(editor.Paste(noteCopy,"-duplicate")&&editor.Document()["comments"].size()==2,
        "Blueprint-style notes are movable, selectable, copyable and persist in the graph document")&&passed;
    const std::filesystem::path editorPath=std::filesystem::current_path()/"visual-editor-model-roundtrip.visualgraph";std::string editorError;
    VisualGraphEditorModel reopened;const bool editorRoundTrip=editor.SaveFile(editorPath,editorError)&&reopened.LoadFile(editorPath,editorError);std::error_code editorEc;std::filesystem::remove(editorPath,editorEc);
    passed=Expect(editorRoundTrip&&reopened.Document()["links"][0].value("fromPin","")=="Then"&&reopened.Document()["links"][0].value("toPin","")=="Exec",
        "Named execution pins and editor layout survive atomic visual-graph save and reopen")&&passed;
    return passed;
}

bool RunPhase8RendererFoundationTests()
{
    RenderDevice device;const auto texture=device.Create({RenderResourceType::Texture,RenderFormat::Rgba16Float,128,128,0,"Hdr",true});
    bool passed=Expect(device.IsAlive(texture)&&device.LiveCount(RenderResourceType::Texture)==1,
        "Render device creates typed labelled resources");
    passed=Expect(device.Destroy(texture)&&!device.IsAlive(texture),"Render device rejects stale generational handles after destruction")&&passed;
    const auto reused=device.Create({RenderResourceType::Texture,RenderFormat::Rgba8Srgb,64,64,0,"Reused",true});
    passed=Expect(reused.index==texture.index&&reused.generation!=texture.generation,"Render device advances generations when slots are reused")&&passed;
    device.Clear();passed=Expect(device.TotalLiveCount()==0,"Render device reports no live resources after clear")&&passed;

    RenderDeviceCapabilities low;low.majorVersion=3;low.minorVersion=3;low.maximumColorAttachments=1;low=RenderDeviceCapabilities::Resolve(low);
    passed=Expect(low.tier==RenderCapabilityTier::BaselineGL33&&!low.fallbacks.empty(),"Capability resolver selects documented baseline fallbacks")&&passed;
    RenderDeviceCapabilities high;high.majorVersion=4;high.minorVersion=5;high.maximumColorAttachments=8;high.multipleRenderTargets=true;high.floatRenderTargets=true;high.timerQueries=true;high.computeShaders=true;high=RenderDeviceCapabilities::Resolve(high);
    passed=Expect(high.tier==RenderCapabilityTier::EnhancedGL43Plus,"Capability resolver selects enhanced implementation from measured features")&&passed;

    RenderGraph passes;passes.DeclareResource("hdr",RenderFormat::Rgba16Float);passes.DeclareResource("final",RenderFormat::Rgba8Srgb,false);passes.AddPass({"Opaque",{}, {"hdr"}});passes.AddPass({"Post",{"hdr"},{"final"}});passes.Resize(0,0);
    passed=Expect(passes.Compile(high)&&passes.ActivePassNames()==std::vector<std::string>({"Opaque","Post"})&&passes.Extent()==std::pair<std::uint32_t,std::uint32_t>{1,1},
        "Render graph validates dependencies, orders passes, and safely clamps minimised extents")&&passed;
    RenderGraph invalid;invalid.DeclareResource("a",RenderFormat::Rgba8Srgb);invalid.AddPass({"Missing",{"unknown"},{"a"}});
    passed=Expect(!invalid.Compile(low)&&!invalid.Diagnostics().empty(),"Render graph reports invalid pass resources")&&passed;

    const auto source=ShaderPreprocessor::Process("main.vert","#include \"common.glsl\"\nuniform mat4 u_ViewProj;\nvoid main(){}",{"RETRO_PROFILE"},[](const std::string& path)->std::optional<std::string>{return path=="common.glsl"?std::optional<std::string>("uniform vec3 u_Color;"):std::nullopt;});
    passed=Expect(source.success&&source.source.find("RETRO_PROFILE")!=std::string::npos&&source.dependencies.size()==2,
        "Shader preprocessor resolves includes, variants, and source mappings")&&passed;
    ShaderVariantCache cache;ShaderVariantKey key{"scene",{"RETRO_PROFILE"}};auto validator=[](const std::string& text,std::string& error){if(text.find("COMPILE_ERROR")!=std::string::npos){error="line 1: compile error";return false;}return true;};
    const auto good=cache.Update(key,source,validator);ShaderSourceResult bad=source;bad.source="COMPILE_ERROR";const auto fallback=cache.Update(key,bad,validator);std::string uniformError;
    passed=Expect(good.valid&&fallback.valid&&fallback.diagnostic.find("last valid")!=std::string::npos&&cache.ValidateUniforms(key.Hash(),{"u_ViewProj","u_Color"},uniformError),
        "Shader cache reflects uniforms and preserves the last valid hot-reload variant")&&passed;

    EntityManager entities(8);ComponentManager components;components.RegisterComponent<TransformComponent>("TransformComponent");components.RegisterComponent<MeshComponent>("MeshComponent");components.RegisterComponent<MaterialComponent>("MaterialComponent");
    auto add=[&](float x,bool transparent){Entity e=entities.CreateEntity();TransformComponent t;t.position.x=x;components.AddComponent(e,t);components.AddComponent(e,MeshComponent{"builtin://cube"});MaterialComponent m;if(transparent){m.opacity=0.5f;m.blendMode=MaterialBlendMode::Transparent;}components.AddComponent(e,m);return e;};
    add(2,false);add(8,true);add(20,false);const auto frame=RenderFrameExtractor::Extract(entities,components,{0,0,0},10);
    passed=Expect(frame.extractedObjects==3&&frame.visibleObjects==2&&frame.opaque.size()==1&&frame.transparent.size()==1&&frame.uploadBytes==2*sizeof(glm::mat4),
        "Frame extraction iterates component population, culls bounds, separates passes, and tracks uploads")&&passed;
    return passed;
}


bool RunPhase9ModernProfileTests()
{
    const auto& presets = RenderProfileAsset::Presets();
    const auto modernCount = std::count_if(presets.begin(), presets.end(), [](const auto& profile) {
        return profile.pipeline == RenderPipelineFamily::ModernForward;
    });
    std::set<std::string> ids;
    bool allValid = true;
    bool allRoundTrip = true;
    for (const auto& preset : presets)
    {
        ids.insert(preset.id);
        allValid = preset.Validate().IsValid() && allValid;
        RenderProfileAsset restored;
        std::string error;
        allRoundTrip = RenderProfileAsset::FromJson(preset.ToJson(), restored, error) &&
            restored.ToJson() == preset.ToJson() && allRoundTrip;
    }
    bool passed = Expect(modernCount == 4 && ids.size() == presets.size() && allValid && allRoundTrip,
        "Phase 9 profiles provide four unique, valid, versioned modern presets with lossless JSON round trips");

    const auto* balanced = RenderProfileAsset::FindPreset("modern-balanced");
    passed = Expect(balanced != nullptr && balanced->shading == RenderShadingModel::MetallicRoughnessPbr &&
        balanced->hdr && balanced->postProcessing && balanced->mipmaps && balanced->linearFiltering,
        "Modern Balanced selects the supported PBR, HDR, post-processing and texture policies") && passed;

    RenderProfileAsset invalid = *balanced;
    invalid.id.clear();
    invalid.internalResolutionScale = 0.0f;
    passed = Expect(!invalid.Validate().IsValid(), "Render profile validation rejects missing stable IDs and unsafe resolutions") && passed;

    const std::filesystem::path profilePath = std::filesystem::current_path() / "phase9-profile-roundtrip.renderprofile";
    RenderProfileAsset saved = *balanced;
    saved.id = "phase9-roundtrip";
    saved.name = "Phase 9 Round Trip";
    std::string saveError;
    RenderProfileAsset loaded;
    const bool savedAndLoaded = saved.Save(profilePath, saveError) && RenderProfileAsset::Load(profilePath, loaded, saveError);
    std::error_code ec;
    std::filesystem::remove(profilePath, ec);
    passed = Expect(savedAndLoaded && loaded.ToJson() == saved.ToJson(),
        "Editable render profile copies save and reopen without machine-specific paths") && passed;

    EntityManager entities(8);
    ComponentManager components;
    components.RegisterComponent<TransformComponent>("TransformComponent");
    components.RegisterComponent<MeshComponent>("MeshComponent");
    components.RegisterComponent<MaterialComponent>("MaterialComponent");
    auto addMaterial = [&](const MaterialBlendMode mode, const float distance) {
        const Entity entity = entities.CreateEntity();
        TransformComponent transform;
        transform.position.x = distance;
        components.AddComponent(entity, transform);
        components.AddComponent(entity, MeshComponent{"builtin://cube"});
        MaterialComponent material;
        material.blendMode = mode;
        material.opacity = mode == MaterialBlendMode::Opaque || mode == MaterialBlendMode::Cutout ? 1.0f : 0.5f;
        components.AddComponent(entity, material);
    };
    addMaterial(MaterialBlendMode::Opaque, 1.0f);
    addMaterial(MaterialBlendMode::Cutout, 2.0f);
    addMaterial(MaterialBlendMode::Transparent, 5.0f);
    addMaterial(MaterialBlendMode::Overlay, 3.0f);
    const auto frame = RenderFrameExtractor::Extract(entities, components, {0, 0, 0}, 20.0f);
    passed = Expect(frame.opaque.size() == 2 && frame.transparent.size() == 2 &&
        frame.opaque[0].renderQueue == 0 && frame.opaque[1].renderQueue == 1 &&
        frame.transparent[0].renderQueue == 2 && frame.transparent[1].renderQueue == 3,
        "Material extraction deterministically separates Opaque, Cutout, Transparent and Overlay queues") && passed;
    return passed;
}

bool RunPhase10RetroProfileTests()
{
    const auto& presets = RenderProfileAsset::Presets();
    const auto retroCount = std::count_if(presets.begin(), presets.end(), [](const auto& profile) {
        return profile.pipeline == RenderPipelineFamily::RetroForward;
    });
    bool passed = Expect(retroCount == 5 && RenderProfileAsset::FindPreset("psx-authentic") != nullptr &&
        RenderProfileAsset::FindPreset("psx-clean") != nullptr && RenderProfileAsset::FindPreset("low-poly-unlit") != nullptr &&
        RenderProfileAsset::FindPreset("pixel-3d") != nullptr && RenderProfileAsset::FindPreset("early-3d-smooth") != nullptr,
        "Phase 10 provides all five reproducible Retro PSX profile presets");

    RenderProfileAsset authentic = *RenderProfileAsset::FindPreset("psx-authentic");
    const auto integerViewport = authentic.ResolveViewport(1920, 1080);
    passed = Expect(integerViewport == std::array<int, 4>{320, 60, 1280, 960},
        "Integer-nearest retro upscaling letterboxes without fractional source pixels") && passed;
    authentic.upscale = RenderUpscaleMode::AspectNearest;
    const auto aspectViewport = authentic.ResolveViewport(1920, 1080);
    passed = Expect(aspectViewport == std::array<int, 4>{240, 0, 1440, 1080},
        "Aspect-nearest retro upscaling preserves the authored aspect ratio") && passed;

    const int originalWidth = authentic.retroWidth;
    const bool originalDither = authentic.orderedDithering;
    authentic.quality = RenderQualityTier::Ultra;
    passed = Expect(authentic.pipeline == RenderPipelineFamily::RetroForward && authentic.retroWidth == originalWidth &&
        authentic.orderedDithering == originalDither,
        "Machine quality can change without replacing the selected retro rendering style") && passed;

    authentic.affineWarpExperimental = true;
    const auto validation = authentic.Validate();
    passed = Expect(validation.IsValid() && std::any_of(validation.warnings.begin(), validation.warnings.end(), [](const auto& warning) {
        return warning.find("experimental") != std::string::npos;
    }), "Experimental affine UV behavior is explicit and produces a compatibility warning") && passed;

    RenderProfileAsset diskProfile;
    std::string loadError;
    const std::filesystem::path runtimeProfilePath = std::filesystem::path("RenderProfiles") / "psx-authentic.renderprofile";
    const std::filesystem::path repositoryProfilePath = std::filesystem::path("Engine") / "RenderProfiles" / "psx-authentic.renderprofile";
    const bool diskLoaded = RenderProfileAsset::Load(std::filesystem::exists(runtimeProfilePath) ? runtimeProfilePath : repositoryProfilePath, diskProfile, loadError);
    passed = Expect(diskLoaded && diskProfile.pipeline == RenderPipelineFamily::RetroForward &&
        diskProfile.retroWidth == 320 && diskProfile.retroHeight == 240,
        "Packaged Retro PSX profile assets reopen with their authored low-resolution semantics") && passed;
    return passed;
}
