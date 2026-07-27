#include "Phase11And12Tests.h"
#include "TestHarness.h"

#include <atomic>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include "../Engine/AssetDatabase/AssetDatabase.h"
#include "../Engine/Assets/CookedAssetFormat.h"
#include "../Engine/Components/EnvironmentComponent.h"
#include "../Engine/Components/LightComponent.h"
#include "../Engine/Components/MeshComponent.h"
#include "../Engine/Components/PostProcessVolumeComponent.h"
#include "../Engine/Components/StaticSceneComponent.h"
#include "../Engine/ECS/ComponentManager.h"
#include "../Engine/ECS/EntityManager.h"
#include "../Engine/ECS/EntityMeta.h"
#include "../Engine/Lighting/LightmapBaker.h"
#include "../Engine/Lighting/RuntimeLighting.h"
#include "../Engine/Rendering/PostProcessPipeline.h"
#include "../Engine/TransformSystem.h"

namespace
{
    std::filesystem::path TestRoot(const char* name)
    {
        const auto path = std::filesystem::current_path() / (std::string("phase11-12-") + name);
        std::error_code ec; std::filesystem::remove_all(path, ec); std::filesystem::create_directories(path, ec); return path;
    }

    bool Near(const float lhs, const float rhs, const float epsilon = 0.0005f) { return std::abs(lhs - rhs) <= epsilon; }
    bool Near(const glm::vec3& lhs, const glm::vec3& rhs, const float epsilon = 0.0005f) { return glm::length(lhs - rhs) <= epsilon; }

    void RegisterLighting(ComponentManager& components)
    {
        components.RegisterComponent<TransformComponent>("TransformComponent");
        components.RegisterComponent<LightComponent>("LightComponent");
        components.RegisterComponent<EnvironmentComponent>("EnvironmentComponent");
        components.RegisterComponent<MeshComponent>("MeshComponent");
        components.RegisterComponent<StaticSceneComponent>("StaticSceneComponent");
    }
}

bool RunPhase11LightingTests()
{
    bool passed = true;
    passed = Expect(Near(RuntimeLighting::DistanceAttenuation(0.0f, 10.0f), 1.0f) &&
        RuntimeLighting::DistanceAttenuation(10.0f, 10.0f) == 0.0f &&
        RuntimeLighting::DistanceAttenuation(5.0f, 10.0f) > RuntimeLighting::DistanceAttenuation(9.0f, 10.0f),
        "Runtime point-light attenuation is smooth, finite, and range bounded") && passed;
    passed = Expect(RuntimeLighting::SpotAttenuation({0,0,-1},{0,0,-1},0.9f,0.7f) > 0.99f &&
        RuntimeLighting::SpotAttenuation({1,0,0},{0,0,-1},0.9f,0.7f) == 0.0f,
        "Spot-light inner and outer cone attenuation uses transform direction") && passed;
    passed = Expect(Near(RuntimeLighting::DirectionFromTransform({0,0,-1},{0,90,0}), {-1,0,0}),
        "Light directions inherit entity transform rotation") && passed;
    passed = Expect(RuntimeLighting::ClampShadowResolution(3000, 2048, 4096) == 2048 &&
        RuntimeLighting::ClampShadowResolution(1024, 4096, 512) == 512,
        "Shadow resolution never exceeds profile or device budgets") && passed;

    EntityManager entities(32); ComponentManager components; RegisterLighting(components);
    const Entity environment = entities.CreateEntity(); EnvironmentComponent env; env.ambientColor = {0.1f,0.2f,0.3f}; components.AddComponent(environment, env);
    auto addLight = [&](const LightType type, const glm::vec3& position, const float intensity, const bool shadows)
    {
        const Entity entity = entities.CreateEntity(); TransformComponent transform; transform.position = {position.x,position.y,position.z}; components.AddComponent(entity, transform);
        LightComponent light; light.type=type; light.intensity=intensity; light.range=12.0f; light.castShadows=shadows; light.shadowMode=shadows?ShadowMode::Soft:ShadowMode::None; components.AddComponent(entity,light); return entity;
    };
    const Entity directional = addLight(LightType::Directional,{100,0,0},1.0f,true);
    addLight(LightType::Point,{0,0,-2},3.0f,false); addLight(LightType::Spot,{0,0,-4},2.0f,true); addLight(LightType::Point,{200,0,0},50.0f,false); addLight(LightType::Point,{30,0,0},1.0f,false);
    const Entity baked = addLight(LightType::Point,{1,0,0},100.0f,false); components.GetComponent<LightComponent>(baked).mode=LightMode::Baked;
    const auto first=RuntimeLighting::BuildFrame(entities,components,{0,0,0},{0,0,-1},60.0f,16.0f/9.0f,50,2,3,1024,4096);
    const auto second=RuntimeLighting::BuildFrame(entities,components,{0,0,0},{0,0,-1},60.0f,16.0f/9.0f,50,2,3,1024,4096);
    passed=Expect(first.lights.size()==2&&first.lights.front().entity==directional&&first.culledByRange==1&&first.culledByFrustum==1&&first.culledByBudget==1&&first.ambient.r>=0.1f,
        "Baseline light culling keeps a stable main directional and quality-limited nearby lights")&&passed;
    passed=Expect(first.lights[0].entity==second.lights[0].entity&&first.lights[1].entity==second.lights[1].entity,
        "Equal scene inputs produce stable light importance ordering")&&passed;
    passed=Expect(first.shadowAtlas.size()==3&&first.shadowAtlasSize<=4096,
        "Directional cascades allocate bounded deterministic shadow-atlas slices")&&passed;

    const std::filesystem::path root=TestRoot("bake"); EntityManager bakeEntities(8); ComponentManager bakeComponents; RegisterLighting(bakeComponents); EntityMeta meta;
    const Entity receiver=bakeEntities.CreateEntity(); TransformComponent receiverTransform; receiverTransform.scale={4,1,4}; bakeComponents.AddComponent(receiver,receiverTransform); bakeComponents.AddComponent(receiver,MeshComponent{"builtin://cube"}); StaticSceneComponent scene;scene.lightmapSize=32;bakeComponents.AddComponent(receiver,scene);meta.SetName(receiver,"Receiver");
    const Entity lightEntity=bakeEntities.CreateEntity();TransformComponent lightTransform;lightTransform.position={0,4,0};bakeComponents.AddComponent(lightEntity,lightTransform);LightComponent bakeLight;bakeLight.type=LightType::Point;bakeLight.mode=LightMode::Baked;bakeLight.range=10;bakeLight.intensity=5;bakeComponents.AddComponent(lightEntity,bakeLight);
    LightmapBakeSettings settings;settings.outputDirectory=root;settings.sceneName="Geometry";settings.maxAtlasSize=64;settings.minTileSize=16;settings.maxTileSize=32;settings.ambientOcclusionRays=5;
    std::vector<float> progress;settings.progress=[&](float value,const std::string&){progress.push_back(value);};
    const auto bake=LightmapBaker::BakeScene(bakeEntities,bakeComponents,meta,settings);const auto cached=LightmapBaker::BakeScene(bakeEntities,bakeComponents,meta,settings);
    nlohmann::json manifest;{std::ifstream file(bake.manifestPath);file>>manifest;}
    passed=Expect(bake.success&&!bake.cacheHit&&cached.success&&cached.cacheHit&&bake.inputHash==cached.inputHash&&manifest.value("geometryAware",false)&&manifest.value("version",0)==2,
        "Geometry-aware direct-light/AO bake publishes a deterministic incremental cache")&&passed;
    passed=Expect(!progress.empty()&&progress.back()==1.0f&&bakeComponents.GetComponent<StaticSceneComponent>(receiver).lightmapPath==bake.atlasPath.generic_string(),
        "Bake reports progress and runtime lightmap metadata references the atlas")&&passed;
    LightmapBakeSettings cancel=settings;cancel.forceRebuild=true;cancel.sceneName="Cancelled";cancel.cancellationRequested=[](){return true;};const auto cancelled=LightmapBaker::BakeScene(bakeEntities,bakeComponents,meta,cancel);
    passed=Expect(!cancelled.success&&cancelled.cancelled&&!std::filesystem::exists(cancelled.manifestPath),
        "Cancelled bakes never publish a partial cache manifest")&&passed;
    std::error_code ec;std::filesystem::remove_all(root,ec);return passed;
}

bool RunPhase12PostProcessTests()
{
    bool passed=true;const glm::vec3 hdr{4.0f,2.0f,1.0f};
    const glm::vec3 linear=PostProcessPipeline::ToneMap(hdr,ToneMappingMode::None,1.0f);const glm::vec3 reinhard=PostProcessPipeline::ToneMap(hdr,ToneMappingMode::Reinhard,1.0f);const glm::vec3 aces=PostProcessPipeline::ToneMap(hdr,ToneMappingMode::ACES,1.0f);
    passed=Expect(linear==glm::vec3(1.0f)&&Near(reinhard.r,0.8f)&&aces.r<=1.0f&&aces.r>aces.b,
        "Linear clamp, Reinhard, and ACES-style tone mappers are mathematically bounded")&&passed;
    passed=Expect(PostProcessPipeline::ToneMap({0.25f,0.5f,0.75f},ToneMappingMode::None,1.0f)==glm::vec3(0.25f,0.5f,0.75f),
        "Identity linear path leaves in-range ungraded colour unchanged")&&passed;

    ResolvedPostProcess defaults;defaults.exposure=1;defaults.saturation=1;defaults.bloom=false;defaults.toneMapping=ToneMappingMode::ACES;
    PostProcessVolumeSample global;global.entity={4,0};global.settings.isGlobal=true;global.settings.priority=0;global.settings.blendWeight=1;global.settings.exposure=2;global.settings.overrides=static_cast<unsigned int>(PostProcessOverride::Exposure);
    PostProcessVolumeSample local;local.entity={5,0};local.settings.isGlobal=false;local.center={0,0,0};local.extents={1,1,1};local.settings.blendDistance=2;local.settings.priority=10;local.settings.blendWeight=1;local.settings.saturation=0;local.settings.overrides=static_cast<unsigned int>(PostProcessOverride::Saturation);
    const auto resolved=PostProcessPipeline::Resolve(defaults,{local,global},{0,0,0});
    passed=Expect(resolved.exposure==2.0f&&resolved.saturation==0.0f&&resolved.contributors==std::vector<Entity>({global.entity,local.entity})&&resolved.toneMapping==ToneMappingMode::ACES,
        "Post-process volumes blend deterministically by priority and only override flagged properties")&&passed;
    ResolvedPostProcess bloom=defaults;bloom.bloom=true;bloom.colorGrading=true;bloom.lutPath="grade.cube";bloom.fxaa=true;
    const auto high=PostProcessPipeline::BuildPassPlan(bloom,1920,1080,false);const auto low=PostProcessPipeline::BuildPassPlan(bloom,640,360,true);
    const auto hasBloom=[](const auto& passes){return std::any_of(passes.begin(),passes.end(),[](const auto& pass){return pass.name.find("Bloom")!=std::string::npos;});};
    passed=Expect(hasBloom(high)&&!hasBloom(low)&&high.back().name=="SrgbOutput"&&low.back().name=="SrgbOutput",
        "Explicit post chain builds bloom down/up tiers and cleanly skips them on low quality")&&passed;

    const std::filesystem::path root=TestRoot("lut");const std::filesystem::path cubePath=root/"identity.cube";{
        std::ofstream file(cubePath);file<<"TITLE \"Identity\"\nLUT_3D_SIZE 2\nDOMAIN_MIN 0 0 0\nDOMAIN_MAX 1 1 1\n";
        for(int b=0;b<2;++b)for(int g=0;g<2;++g)for(int r=0;r<2;++r)file<<r<<" "<<g<<" "<<b<<"\n";}
    auto lut=PostProcessPipeline::LoadCubeLut(cubePath);passed=Expect(lut&&lut.Value().IsValid()&&Near(lut.Value().Sample({0.25f,0.5f,0.75f}),{0.25f,0.5f,0.75f}),
        "Neutral .cube LUT parses and trilinearly preserves identity colour")&&passed;
    const auto cooked=PostProcessPipeline::CookCubeLut(cubePath,root/"Cooked"/"identity.melut");passed=Expect(cooked&&std::filesystem::file_size(cooked.Value())>32,
        "Cube LUT cooking publishes versioned package-ready binary data atomically")&&passed;
    AssetDatabase database; database.SetRootPath(root); database.Scan(root.generic_string());
    const auto& assets = database.GetAssets();
    const auto imported = std::find_if(assets.begin(), assets.end(), [](const AssetInfo& asset){ return asset.type == AssetType::Lut; });
    passed=Expect(imported!=assets.end()&&imported->thumbnailStatus.find("ready")!=std::string::npos&&
        CookedAssetFormat::KindFromType("LUT",cubePath)==CookedAssetKind::ColorLut,
        "LUT assets import with preview thumbnails and map to a versioned packaged colour-LUT payload")&&passed;
    {std::ofstream invalid(root/"invalid.cube");invalid<<"LUT_3D_SIZE 65\n";}passed=Expect(!PostProcessPipeline::LoadCubeLut(root/"invalid.cube"),"Invalid LUT size is rejected with a recoverable asset error")&&passed;
    std::error_code ec;std::filesystem::remove_all(root,ec);return passed;
}
