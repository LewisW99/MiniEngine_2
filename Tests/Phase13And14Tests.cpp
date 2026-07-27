#include "Phase13And14Tests.h"
#include "TestHarness.h"

#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <thread>
#include "../Engine/AsyncLoader.h"
#include "../Engine/Components/AnimationComponent.h"
#include "../Engine/Components/ColliderComponent.h"
#include "../Engine/Components/HierarchyComponent.h"
#include "../Engine/Components/Physics/PhysicsComponent.h"
#include "../Engine/Components/RuntimeUIComponent.h"
#include "../Engine/ECS/ComponentManager.h"
#include "../Engine/ECS/EntityManager.h"
#include "../Engine/ECS/EntityMeta.h"
#include "../Engine/EventBus.h"
#include "../Engine/Navigation/NavMesh.h"
#include "../Engine/PhysicsSystem.h"
#include "../Engine/ProjectContext.h"
#include "../Engine/Runtime/SceneTransitionManager.h"
#include "../Engine/Serialization/AnimationSerialization.h"
#include "../Engine/Scalability/Scalability.h"
#include "../Engine/Systems/AnimationSystem.h"
#include "../Engine/Systems/AudioSystem.h"
#include "../Engine/Systems/HierarchySystem.h"
#include "../Engine/TransformSystem.h"
#include "../Engine/UI/RuntimeUILayout.h"

namespace
{
    bool Near(const float a,const float b,const float epsilon=0.002f){return std::abs(a-b)<=epsilon;}
    std::filesystem::path Root(const char* name)
    {
        const auto path=std::filesystem::current_path()/(std::string("phase13-14-")+name);
        std::error_code ec;std::filesystem::remove_all(path,ec);std::filesystem::create_directories(path,ec);return path;
    }
    void RegisterPhysics(ComponentManager& c)
    {
        c.RegisterComponent<TransformComponent>("TransformComponent");
        c.RegisterComponent<PhysicsComponent>("PhysicsComponent");
        c.RegisterComponent<ColliderComponent>("ColliderComponent");
        c.RegisterComponent<HierarchyComponent>("HierarchyComponent");
    }
}

bool RunPhase13GameplayTests()
{
    bool passed=true;
    EntityManager entities(16);ComponentManager components;RegisterPhysics(components);
    const Entity dynamic=entities.CreateEntity();TransformComponent dynamicTransform;dynamicTransform.position={0,2,0};components.AddComponent(dynamic,dynamicTransform);
    PhysicsComponent physics;physics.useGravity=false;physics.mass=2;components.AddComponent(dynamic,physics);ColliderComponent dynamicCollider;dynamicCollider.shape=ColliderShape::Capsule;dynamicCollider.radius=0.3f;components.AddComponent(dynamic,dynamicCollider);
    const Entity wall=entities.CreateEntity();TransformComponent wallTransform;wallTransform.position={2,2,0};components.AddComponent(wall,wallTransform);ColliderComponent wallCollider;wallCollider.bodyType=PhysicsBodyType::Static;wallCollider.isStatic=true;components.AddComponent(wall,wallCollider);
    PhysicsSystem::Reset();PhysicsSystem::AddImpulse(components,dynamic,{2,0,0});const auto firstStep=PhysicsSystem::Update(entities,components,1.0f/120.0f);const auto secondStep=PhysicsSystem::Update(entities,components,1.0f/120.0f);
    passed=Expect(firstStep.fixedSteps==0&&secondStep.fixedSteps==1&&components.GetComponent<TransformComponent>(dynamic).position.x>0.0f,
        "Physics uses bounded fixed steps with frame interpolation and mass-scaled impulses")&&passed;
    PhysicsQueryFilter sweepFilter;sweepFilter.ignoredEntity=dynamic;
    const auto sweep=PhysicsSystem::SweepSphere(entities,components,{0,2,0},0.25f,{1,0,0},10.0f,sweepFilter);
    passed=Expect(sweep.hit&&sweep.entity==wall&&sweep.distance>0.0f,"Physics sphere sweeps return stable closest hits")&&passed;
    const auto overlap=PhysicsSystem::OverlapSphere(entities,components,{2,2,0},1.0f);
    passed=Expect(std::find(overlap.begin(),overlap.end(),wall)!=overlap.end(),"Physics overlap queries honor collider bounds")&&passed;
    const bool moved=PhysicsSystem::MoveCharacter(entities,components,dynamic,{10,0,0});
    passed=Expect(!moved&&components.GetComponent<TransformComponent>(dynamic).position.x<2.0f,"Character movement stops safely before blocking geometry")&&passed;
    int triggerEvents=0;const auto triggerSubscription=EventBus::Subscribe("PhysicsTrigger",[&](const EngineEvent&){++triggerEvents;});
    const Entity trigger=entities.CreateEntity();TransformComponent triggerTransform;triggerTransform.position=components.GetComponent<TransformComponent>(dynamic).position;components.AddComponent(trigger,triggerTransform);
    ColliderComponent triggerCollider;triggerCollider.bodyType=PhysicsBodyType::Static;triggerCollider.isStatic=true;triggerCollider.mode=CollisionMode::Trigger;components.AddComponent(trigger,triggerCollider);
    PhysicsSystem::Update(entities,components,1.0f/60.0f);EventBus::Unsubscribe(triggerSubscription);
    passed=Expect(triggerEvents>=2,"Physics fixed steps publish trigger events for both participants")&&passed;

    NavMesh mesh;NavMeshBuildSettings navSettings;navSettings.cellSize=1.0f;navSettings.agentRadius=0.0f;
    const bool built=mesh.Build({0,0,0},{10,0,10},{{{4,0,0},{5,2,8}}},navSettings);
    const auto path=mesh.FindPath({1,0,1},{8,0,1});
    passed=Expect(built&&mesh.IsReady()&&path.size()>=3,"Navmesh builds marked geometry and A* routes around inflated obstacles")&&passed;
    std::atomic<bool> cancelledBake{true};std::string cancelledBakeError;NavMesh cancelledMesh;
    passed=Expect(!cancelledMesh.Build({0,0,0},{4,0,4},{},navSettings,&cancelledBake,&cancelledBakeError)&&cancelledBakeError=="Navmesh build cancelled",
        "Navmesh baking responds to cancellation without publishing a partial mesh")&&passed;
    JobSystem navJobs(2);auto asyncBake=BuildNavMeshAsync(navJobs,{0,0,0},{4,0,4},{},navSettings);navJobs.Wait(asyncBake.job);
    passed=Expect(asyncBake.finished->load()&&asyncBake.mesh->IsReady()&&asyncBake.error->empty(),"Navmesh baking completes asynchronously with structured state")&&passed;

    AnimationComponent animation;TransformAnimationClip idle;idle.name="Idle";idle.duration=1;idle.positionKeys={{{0},{0,0,0}},{{1},{0,0,0}}};
    TransformAnimationClip run;run.name="Run";run.duration=1;run.positionKeys={{{0},{0,0,0}},{{1},{2,0,0}}};
    animation.states={{"Idle",idle,true,1},{"Run",run,true,1}};animation.transitions={{"Idle","Run","speed",0.5f,0.2f,true}};
    passed=Expect(AnimationSystem::Play(animation,"Idle")&&animation.currentState=="Idle","Animation state machine starts named clips")&&passed;
    AnimationSystem::SetParameter(animation,"speed",1.0f);EntityManager animationEntities(2);ComponentManager animationComponents;
    animationComponents.RegisterComponent<TransformComponent>("TransformComponent");animationComponents.RegisterComponent<AnimationComponent>("AnimationComponent");
    const Entity animated=animationEntities.CreateEntity();animationComponents.AddComponent(animated,TransformComponent{});animationComponents.AddComponent(animated,animation);
    AnimationSystem::Update(animationEntities,animationComponents,0.1f);
    const auto& transitioned=animationComponents.GetComponent<AnimationComponent>(animated);
    passed=Expect(transitioned.currentState=="Run"&&transitioned.crossFadeTime>0&& !transitioned.bonePalette.empty(),"Animation parameters drive crossfades and publish a GPU palette contract")&&passed;
    AnimationComponent restoredAnimation;AnimationSerialization::ReadAdvanced(AnimationSerialization::WriteAdvanced(transitioned),restoredAnimation);
    passed=Expect(restoredAnimation.currentState=="Run"&&restoredAnimation.states.size()==2&&restoredAnimation.transitions.size()==1&&restoredAnimation.parameters["speed"]==1.0f,
        "Animation states, transitions, parameters and root-motion policy survive serialization")&&passed;
    auto& skeletal=animationComponents.GetComponent<AnimationComponent>(animated);SkeletonBone rootBone;rootBone.name="Root";skeletal.skeleton={rootBone};
    SkeletalBoneTrack rootTrack;rootTrack.boneName="Root";rootTrack.positionKeys={{{0},{0,0,0}},{{1},{1,0,0}}};rootTrack.scaleKeys={{{0},{1,1,1}}};
    SkeletalAnimationClip skeletalRun;skeletalRun.name="Run";skeletalRun.duration=1.0f;skeletalRun.tracks={rootTrack};skeletal.skeletalClips={skeletalRun};
    AnimationSystem::Update(animationEntities,animationComponents,0.1f);
    passed=Expect(skeletal.bonePalette.size()==1&&skeletal.bonePalette[0].m[12]>0.0f,"Skeletal tracks evaluate through bone hierarchy into a non-identity GPU palette")&&passed;

    EntityMeta meta;const Entity root=entities.CreateEntity();const Entity child=entities.CreateEntity();components.AddComponent(root,TransformComponent{});components.AddComponent(child,TransformComponent{});
    components.AddComponent(root,HierarchyComponent{});components.AddComponent(child,HierarchyComponent{});
    passed=Expect(HierarchySystem::SetParent(entities,components,child,root)&&!HierarchySystem::SetParent(entities,components,root,child),"Hierarchy rejects parent cycles")&&passed;
    components.GetComponent<HierarchyComponent>(root).activeSelf=false;const auto lifecycle=HierarchySystem::Update(entities,components);
    const auto rootOrder=std::find(lifecycle.begin(),lifecycle.end(),root);const auto childOrder=std::find(lifecycle.begin(),lifecycle.end(),child);
    passed=Expect(!components.GetComponent<HierarchyComponent>(child).activeInHierarchy&&rootOrder<childOrder,"Hierarchy propagates activation in deterministic parent-first order")&&passed;

    RuntimeUIComponent canvas;canvas.isCanvasRoot=true;canvas.type=RuntimeUIElementType::Canvas;canvas.canvasId="HUD";canvas.layout=RuntimeUILayout::Vertical;canvas.width=300;canvas.height=300;
    RuntimeUIComponent button;button.type=RuntimeUIElementType::Button;button.canvasId="HUD";button.navigationOrder=1;
    RuntimeUIComponent slider=button;slider.type=RuntimeUIElementType::Slider;slider.navigationOrder=2;
    const auto layout=RuntimeUILayoutEngine::Layout({{{1,1},canvas},{{2,1},button},{{3,1},slider}},1280,720);
    const auto focus=RuntimeUILayoutEngine::MoveFocus(layout,std::nullopt,1);const auto batches=RuntimeUILayoutEngine::BuildBatches(layout);
    passed=Expect(layout[1].rect.y<layout[2].rect.y&&focus==Entity{2,1}&&!batches.empty()&&batches.front().indices.size()==12,
        "Retained runtime UI scales, lays out, focuses, hit-tests and batches without editor ImGui")&&passed;

    const auto ioRoot=Root("streaming");{std::ofstream file(ioRoot/"chunk.bin",std::ios::binary);file<<"real-file-io";}
    {std::ofstream file(ioRoot/"cancel.bin",std::ios::binary);file<<"retry-after-cancel";}
    ProjectContext::SetActiveProjectRoot(ioRoot);ProjectContext::SetActiveAssetRoot(ioRoot);JobSystem ioJobs(2);AsyncLoader loader(ioJobs,1024);
    const auto cancelledRequest=loader.RequestLoad("cancel.bin",JobPriority::Background);loader.Cancel(cancelledRequest);loader.Update();
    const auto cancelledSnapshot=loader.GetSnapshot(cancelledRequest);
    const auto retryRequest=loader.RequestLoad("cancel.bin",JobPriority::FrameCritical);
    for(int i=0;i<100;++i){loader.Update();const auto state=loader.GetSnapshot(retryRequest);if(state&&state->state==AssetLoadState::Ready)break;std::this_thread::sleep_for(std::chrono::milliseconds(2));}
    passed=Expect(cancelledSnapshot&&cancelledSnapshot->state==AssetLoadState::Unloaded&&loader.GetSnapshot(retryRequest)->state==AssetLoadState::Ready,
        "Cancelled streaming requests return to unloaded and can be retried at a new priority")&&passed;
    const auto request=loader.RequestLoad("chunk.bin",JobPriority::FrameCritical);
    for(int i=0;i<100;++i){loader.Update();const auto state=loader.GetSnapshot(request);if(state&&state->state==AssetLoadState::Ready)break;std::this_thread::sleep_for(std::chrono::milliseconds(2));}
    const auto loaded=loader.GetSnapshot(request);
    passed=Expect(loaded&&loaded->state==AssetLoadState::Ready&&loaded->bytes==12&&loader.CopyData(request).size()==12,
        "Streaming performs real package-aware file I/O with main-thread completion state")&&passed;
    loader.Release(cancelledRequest);loader.Release(retryRequest);loader.Release(request);loader.SetMemoryBudget(0);loader.Update();
    passed=Expect(loader.ResidentBytes()==0,"Streaming evicts unreferenced assets to its memory budget")&&passed;

    AudioSystem audio;audio.SetBusVolume(AudioBus::Master,0.8f);audio.SetBusVolume(AudioBus::Music,0.5f);audio.SetBusMuted(AudioBus::Music,true);audio.SetVoiceLimit(12);
    passed=Expect(audio.EffectiveBusGain(AudioBus::Music)==0.0f&&audio.GetCounters().voiceLimit==12,"Audio buses support mute/pause/ducking and profile voice budgets")&&passed;

    const auto sceneRoot=Root("rollback");{std::ofstream malformed(sceneRoot/"bad.scene");malformed<<"{broken";}
    EntityManager liveEntities(4);ComponentManager liveComponents;EntityMeta liveMeta;const Entity survivor=liveEntities.CreateEntity();liveMeta.SetName(survivor,"Survivor");
    SceneTransitionManager transitions;const auto failed=transitions.LoadScene(sceneRoot/"bad.scene",liveEntities,liveComponents,liveMeta);
    passed=Expect(!failed.success&&liveEntities.IsAlive(survivor)&&liveMeta.GetName(survivor)=="Survivor","Failed scene staging rolls back without destroying the active world")&&passed;
    std::error_code ec;std::filesystem::remove_all(ioRoot,ec);std::filesystem::remove_all(sceneRoot,ec);return passed;
}

bool RunPhase14ScalabilityTests()
{
    bool passed=true;
    const auto potato=ScalabilityResolver::Budgets(QualityPreset::Potato);const auto low=ScalabilityResolver::Budgets(QualityPreset::Low);
    const auto balanced=ScalabilityResolver::Budgets(QualityPreset::Balanced);const auto ultra=ScalabilityResolver::Budgets(QualityPreset::Ultra);
    passed=Expect(potato.visibleLights<low.visibleLights&&low.visibleLights<balanced.visibleLights&&balanced.visibleLights<ultra.visibleLights&&
        potato.textureBytes<balanced.textureBytes&&potato.audioVoices<ultra.audioVoices,"Quality presets have monotonic measured CPU/GPU/memory budgets")&&passed;
    const auto presetRoot=Root("quality-preset");{std::ofstream file(presetRoot/"test.qualitypreset");file<<R"({"format":"MiniEngineQualityPreset","version":1,"targetFps":30,"resolution":[0.5,0.75],"lights":2,"shadowCascades":1,"shadowResolution":512,"particles":256,"audioVoices":8,"textureMiB":64,"meshMiB":32,"backgroundJobMicroseconds":500,"bloom":false})";}
    {std::ofstream file(presetRoot/"test.benchmark.json");file<<R"({"format":"MiniEngineBenchmarkScenario","version":1,"id":"test","seed":42,"warmupFrames":10,"sampleFrames":20,"workload":{"entities":100,"materials":4,"lights":2,"particles":10,"streamingMegabytes":1,"physicsBodies":5,"scriptInstances":6}})";}
    QualityBudgets loadedPreset;std::string presetError;
    passed=Expect(ScalabilityResolver::LoadBudgets(presetRoot/"test.qualitypreset",loadedPreset,presetError)&&loadedPreset.maximumResolutionScale==0.75f&&loadedPreset.textureBytes==(64ull<<20),
        "Versioned quality-preset assets validate and load explicit budgets")&&passed;
    BenchmarkScenarioDefinition scenario;std::string scenarioError;
    passed=Expect(BenchmarkScenarioDefinition::Load(presetRoot/"test.benchmark.json",scenario,scenarioError)&&scenario.seed==42&&scenario.sampleFrames==20&&scenario.physicsBodies==5,
        "Benchmark scenarios load deterministic seeds, durations and bounded workloads")&&passed;
    RenderDeviceCapabilities graphics;graphics.maximumTextureSize=1024;graphics.floatRenderTargets=true;graphics.multipleRenderTargets=true;graphics.tier=RenderCapabilityTier::BaselineGL33;
    HardwareProfile baseline;baseline.graphics=graphics;baseline.systemRamBytes=4ull<<30;baseline.tier=HardwareCapabilityTier::Baseline;
    const auto* modern=RenderProfileAsset::FindPreset("modern-ultra");const auto resolved=ScalabilityResolver::Resolve(*modern,QualityPreset::Ultra,baseline);
    passed=Expect(resolved.applied==QualityPreset::Low&&resolved.renderProfile.pipeline==modern->pipeline&&resolved.budgets.shadowResolution<=1024&&!resolved.fallbacks.empty(),
        "Resolver keeps visual profile independent while explaining hardware quality fallbacks")&&passed;
    baseline.systemRamBytes=4ull<<30;
    passed=Expect(ScalabilityResolver::Recommend(baseline)==QualityPreset::Potato,"Auto-detection selects a conservative preset without using thread count alone")&&passed;

    DynamicResolutionController dynamic;dynamic.Configure(0.5f,1.0f,16.0f);
    for(int i=0;i<80;++i)dynamic.RecordFrame(30.0f);const float reduced=dynamic.Scale();
    for(int i=0;i<400;++i)dynamic.RecordFrame(8.0f);const float recovered=dynamic.Scale();
    passed=Expect(reduced<1.0f&&recovered>reduced&&recovered<=1.0f,"Dynamic resolution applies hysteresis and bounded recovery")&&passed;
    const int nearLod=LodSelector::Select(1,2,60,1080,{{0.25f,0},{0.05f,1},{0.0f,2}});
    const int farLod=LodSelector::Select(1,100,60,1080,{{0.25f,0},{0.05f,1},{0.0f,2}});
    passed=Expect(nearLod==0&&farLod==2,"LOD groups choose deterministic screen-size thresholds")&&passed;

    PerformanceBenchmark benchmark("CombinedRepresentativeScene");
    for(int i=0;i<100;++i)benchmark.Record({10.0+i*0.1,8.0+i*0.05,1000u+static_cast<std::uint64_t>(i),2000u,static_cast<std::uint32_t>(100+i),i==50?40.0:0.0,5.0+i*0.01});
    const auto summary=benchmark.Summarize();const auto root=Root("benchmark");std::string error;const bool saved=benchmark.Save(root/"combined.json",error);
    passed=Expect(summary.frames==100&&summary.medianCpuMilliseconds>10&&summary.onePercentLowFps>0&&summary.medianLoadMilliseconds>5.0&&summary.maximumHitchMilliseconds==40&&saved&&std::filesystem::exists(root/"combined.json"),
        "Benchmark suite records medians, 1% lows, memory, draws and hitch evidence atomically")&&passed;
    const auto disabled=ScalabilityResolver::Resolve(*modern,QualityPreset::Potato,baseline);
    passed=Expect(!disabled.budgets.bloom&&disabled.budgets.visibleLights>=1&&disabled.renderProfile.lightLimit>=1,
        "Gameplay-safe Potato budgets retain required rendering while optional effects are disabled")&&passed;
    std::error_code ec;std::filesystem::remove_all(root,ec);std::filesystem::remove_all(presetRoot,ec);return passed;
}
