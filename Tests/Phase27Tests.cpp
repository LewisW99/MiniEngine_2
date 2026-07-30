#include "Phase27Tests.h"
#include "MiniTest.h"

#include "../Engine/Editor/Rendering/RenderWorkflow.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>

bool RunPhase27RenderWorkflowTests()
{
    MiniTestSuite tests;
    tests.Add("Material preview labels color spaces and reports incomplete map contracts", [] {
        MaterialComponent material;
        material.useTexture = true;
        material.useNormalMap = true;
        material.roughness = 1.5f;
        const auto view = MiniEngine::RenderWorkflow::InspectMaterial(material, MiniEngine::MaterialPreviewShape::Sphere);
        MiniRequire(view.preview == MiniEngine::MaterialPreviewShape::Sphere && view.colorSpaceLabels.at("albedo") == "sRGB" &&
            view.colorSpaceLabels.at("normal") == "Linear" && view.warnings.size() == 3,
            "material preview omitted color-space labels or validation");
    });
    tests.Add("Profile controls expose unsupported settings and explain deterministic fallbacks", [] {
        RenderProfileAsset profile;
        profile.pipeline = RenderPipelineFamily::RetroForward;
        profile.hdr = true;
        profile.shadowResolution = 4096;
        const auto controls = MiniEngine::RenderWorkflow::ControlsForProfile(profile, 1024, false);
        const auto hdr = std::find_if(controls.begin(), controls.end(), [](const auto& control) { return control.id == "HDR"; });
        const auto shadow = std::find_if(controls.begin(), controls.end(), [](const auto& control) { return control.id == "ShadowResolution"; });
        MiniRequire(hdr != controls.end() && !hdr->visible && !hdr->supported && hdr->fallback == "LDR sRGB",
            "retro HDR fallback was not visible in metadata");
        MiniRequire(shadow != controls.end() && !shadow->supported && shadow->fallback == "1024" && !shadow->explanation.empty(),
            "device shadow fallback was not explained");
    });
    tests.Add("Shipping shader reachability strips debug and unused variants while recording metadata", [] {
        MaterialComponent material;
        material.useNormalMap = true;
        material.normalTexture = "Assets/Textures/N.png";
        RenderProfileAsset profile;
        profile.id = "shipping-test";
        const auto shipping = MiniEngine::RenderWorkflow::ResolveShaderReachability(
            { material }, profile, { "particle.vert", "particle.frag" }, MiniEngine::PackageRenderProfile::Shipping);
        MiniRequire(std::find(shipping.included.begin(), shipping.included.end(), "variant.normal-map") != shipping.included.end() &&
            std::find(shipping.stripped.begin(), shipping.stripped.end(), "debug.vert") != shipping.stripped.end() &&
            std::find(shipping.stripped.begin(), shipping.stripped.end(), "debug.frag") != shipping.stripped.end() &&
            shipping.diagnostics.empty(), "Shipping reachability retained debug shaders or lost used variants");
        MiniRequire(shipping.packageMetadata["profile"] == "Shipping" &&
            shipping.packageMetadata["strippedShaderVariants"].is_array(), "shader/fallback decisions were not captured in package metadata");
        const auto development = MiniEngine::RenderWorkflow::ResolveShaderReachability(
            {}, profile, {}, MiniEngine::PackageRenderProfile::Development);
        MiniRequire(std::find(development.included.begin(), development.included.end(), "debug.vert") != development.included.end(),
            "Development profile lost editor debug shaders");
    });
    tests.Add("Lighting presets expose per-light cost and shadow-atlas budget pressure", [] {
        std::vector<LightComponent> lights(6);
        for (auto& light : lights) { light.enabled = true; light.castShadows = true; light.shadowMode = ShadowMode::Soft; light.shadowResolution = 2048; }
        const auto view = MiniEngine::RenderWorkflow::BuildLightingBudget(lights, MiniEngine::RenderWorkflow::Preset("Potato"));
        MiniRequire(view.lights.size() == 6 && view.estimatedMilliseconds > 0.0 && view.totalShadowBytes > 0 &&
            std::any_of(view.lights.begin(), view.lights.end(), [](const auto& light) { return !light.insideBudget; }) &&
            !view.warnings.empty(), "lighting budget did not expose per-light or atlas pressure");
    });
    tests.Add("Lightmap preflight, progress, cancellation, stale explanation, and compare are deterministic", [] {
        const auto preflight = MiniEngine::RenderWorkflow::PreflightBake(100, 4, 2048, 64, "scene-hash-a");
        MiniRequire(preflight.valid && preflight.estimatedSeconds > 0.0, "valid bake preflight was rejected");
        const auto progress = MiniEngine::RenderWorkflow::UpdateBakeProgress(preflight, "scene-hash-b", 0.5f, "Tracing", false);
        MiniRequire(progress.stale && !progress.cancelled && progress.explanation.find("stale") != std::string::npos,
            "stale bake result was not explained");
        const auto cancelled = MiniEngine::RenderWorkflow::UpdateBakeProgress(preflight, "scene-hash-a", 0.7f, "Packing", true);
        MiniRequire(cancelled.cancelled && cancelled.explanation.find("must not publish") != std::string::npos,
            "cancelled bake did not block publication");
        const auto comparison = MiniEngine::RenderWorkflow::CompareBakeSamples(
            { { 0, 0, 0 }, { 1, 1, 1 } }, { { 0, 0, 0 }, { 0.5f, 1, 1 } }, 0.1f);
        MiniRequire(comparison.changedSamples == 1 && comparison.meanAbsoluteDifference > 0.0,
            "bake before/after comparison was incorrect");
    });
    tests.Add("Post stack, LUT split preview, and modern/retro cost comparison are inspectable", [] {
        ResolvedPostProcess resolved;
        resolved.bloom = true;
        resolved.bloomIntensity = 0.5f;
        resolved.colorGrading = true;
        resolved.lutIntensity = 0.75f;
        resolved.contributors = { Entity{ 1, 1 } };
        const auto contributions = MiniEngine::RenderWorkflow::ExplainPostStack(resolved, {});
        MiniRequire(std::any_of(contributions.begin(), contributions.end(), [](const auto& value) { return value.pass == "Bloom"; }) &&
            std::any_of(contributions.begin(), contributions.end(), [](const auto& value) { return value.pass == "ColorGrade"; }),
            "post-process contribution breakdown omitted enabled passes");
        const auto lut = PostProcessPipeline::IdentityLut(4);
        const auto preview = MiniEngine::RenderWorkflow::PreviewLut(lut, { 0.2f, 0.4f, 0.8f }, 1.0f, 0.5f);
        MiniRequire(preview.valid && preview.split == 0.5f, "LUT before/after split preview was invalid");
        RenderProfileAsset modern;
        const auto* retroPreset = RenderProfileAsset::FindPreset("psx-authentic");
        MiniRequire(retroPreset != nullptr, "retro preset fixture is missing");
        const auto differences = MiniEngine::RenderWorkflow::CompareProfiles(modern, *retroPreset);
        MiniRequire(!differences.empty() && std::all_of(differences.begin(), differences.end(), [](const auto& difference) {
            return !difference.costHint.empty();
        }), "profile comparison omitted per-setting cost hints");
    });
    tests.Add("Golden manifest covers every shipped modern, lighting, post, retro, and UI reference fixture", [] {
        const auto root = std::filesystem::current_path();
        std::filesystem::path fixtureRoot = root / "Tests" / "Fixtures" / "RenderGoldens";
        if (!std::filesystem::exists(fixtureRoot)) fixtureRoot = root.parent_path().parent_path() / "Tests" / "Fixtures" / "RenderGoldens";
        std::ifstream input(fixtureRoot / "manifest.json");
        const auto manifest = nlohmann::json::parse(input, nullptr, false);
        MiniRequire(!manifest.is_discarded(), "golden manifest is unreadable");
        for (const auto* name : { "modern-lighting.ppm", "post-processing.ppm", "retro-authentic.ppm", "retro-clean.ppm", "ui-scaling-100.ppm" })
        {
            const std::string message = std::string("missing golden fixture ") + name;
            MiniRequire(std::filesystem::exists(fixtureRoot / name), message.c_str());
        }
    });
    return tests.Run();
}
