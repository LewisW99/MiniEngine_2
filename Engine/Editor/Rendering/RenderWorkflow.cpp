#include "RenderWorkflow.h"

#include <algorithm>
#include <cmath>
#include <set>

namespace MiniEngine
{
MaterialWorkflowView RenderWorkflow::InspectMaterial(
    const MaterialComponent& material, const MaterialPreviewShape preview)
{
    MaterialWorkflowView view;
    view.preview = preview;
    view.colorSpaceLabels = {
        { "albedo", "sRGB" }, { "emission", "sRGB" }, { "normal", "Linear" },
        { "roughness", "Linear" }, { "metallic", "Linear" }, { "ambientOcclusion", "Linear" },
        { "height", "Linear" }
    };
    if (material.useTexture && material.albedoTexture.empty()) view.warnings.push_back("Albedo texture is enabled but missing.");
    if (material.useNormalMap && material.normalTexture.empty()) view.warnings.push_back("Normal mapping is enabled but missing a linear normal texture.");
    if (material.roughness < 0.0f || material.roughness > 1.0f) view.warnings.push_back("Roughness should remain in the 0..1 range.");
    if (material.metallic < 0.0f || material.metallic > 1.0f) view.warnings.push_back("Metallic should remain in the 0..1 range.");
    return view;
}

std::vector<ProfileControl> RenderWorkflow::ControlsForProfile(
    const RenderProfileAsset& profile, const int maximumTextureSize, const bool hdrSupported)
{
    const bool retro = profile.pipeline == RenderPipelineFamily::RetroForward;
    std::vector<ProfileControl> controls = {
        { "HDR", !retro, !profile.hdr || hdrSupported, "LDR sRGB", hdrSupported ? "HDR is supported." : "Device lacks HDR output." },
        { "PBR", !retro, !retro && profile.shading == RenderShadingModel::MetallicRoughnessPbr, "VertexLit", retro ? "Retro profiles use vertex-lit or unlit shading." : "Metallic/roughness shading." },
        { "RetroResolution", retro, retro, "Native", retro ? "Low-resolution target and upscale policy." : "Hidden for modern profiles." },
        { "AffineWarp", retro, retro && profile.affineWarpExperimental, "PerspectiveCorrect", "Experimental affine UV approximation." },
        { "PostProcessing", true, profile.postProcessing, "Direct output", profile.postProcessing ? "Profile post chain is enabled." : "Post processing is disabled by profile." },
        { "ShadowResolution", true, profile.shadowResolution <= maximumTextureSize,
            std::to_string(std::min(profile.shadowResolution, maximumTextureSize)), "Clamped to the device texture limit." }
    };
    return controls;
}

ShaderReachability RenderWorkflow::ResolveShaderReachability(
    const std::vector<MaterialComponent>& materials, const RenderProfileAsset& profile,
    const std::vector<std::string>& explicitPackageUsage, const PackageRenderProfile packageProfile)
{
    std::set<std::string> included{ "scene.vert", "scene.frag" };
    if (profile.shadowCascades > 0) { included.insert("shadow.vert"); included.insert("shadow.frag"); }
    if (profile.postProcessing) { included.insert("post.vert"); included.insert("post.frag"); }
    for (const auto& material : materials)
    {
        if (material.useNormalMap) included.insert("variant.normal-map");
        if (material.useEmissionMap || material.emissionStrength > 0.0f) included.insert("variant.emission");
        if (material.blendMode != MaterialBlendMode::Opaque) included.insert("variant.transparent");
        if (material.twoSided) included.insert("variant.two-sided");
    }
    included.insert(explicitPackageUsage.begin(), explicitPackageUsage.end());
    ShaderReachability result;
    const std::vector<std::string> known = {
        "scene.vert", "scene.frag", "shadow.vert", "shadow.frag", "post.vert", "post.frag",
        "particle.vert", "particle.frag", "debug.vert", "debug.frag", "variant.normal-map",
        "variant.emission", "variant.transparent", "variant.two-sided"
    };
    if (packageProfile == PackageRenderProfile::Development)
    {
        included.insert("debug.vert"); included.insert("debug.frag");
        included.insert("particle.vert"); included.insert("particle.frag");
    }
    for (const auto& variant : known)
    {
        if (included.contains(variant)) result.included.push_back(variant); else result.stripped.push_back(variant);
    }
    if (packageProfile == PackageRenderProfile::Shipping &&
        (std::find(result.included.begin(), result.included.end(), "debug.vert") != result.included.end() ||
         std::find(result.included.begin(), result.included.end(), "debug.frag") != result.included.end()))
        result.diagnostics.push_back("Shipping package unexpectedly includes editor debug shaders.");
    result.packageMetadata = {
        { "profile", packageProfile == PackageRenderProfile::Shipping ? "Shipping" : "Development" },
        { "renderProfile", profile.id }, { "includedShaderVariants", result.included },
        { "strippedShaderVariants", result.stripped }, { "fallbackDiagnostics", result.diagnostics }
    };
    return result;
}

LightingPreset RenderWorkflow::Preset(const std::string& name)
{
    if (name == "Potato") return { name, 4, 1, 512, 8 * 1024 * 1024 };
    if (name == "High") return { name, 16, 4, 2048, 128 * 1024 * 1024 };
    return { "Balanced", 8, 2, 1024, 32 * 1024 * 1024 };
}

LightingBudgetView RenderWorkflow::BuildLightingBudget(
    const std::vector<LightComponent>& lights, const LightingPreset& preset)
{
    LightingBudgetView view;
    for (std::size_t index = 0; index < lights.size(); ++index)
    {
        const auto& light = lights[index];
        const int resolution = std::min(light.shadowResolution, preset.shadowResolution);
        const std::size_t shadowBytes = light.castShadows && light.shadowMode != ShadowMode::None ?
            static_cast<std::size_t>(resolution) * static_cast<std::size_t>(resolution) * 4u *
                static_cast<std::size_t>(light.type == LightType::Directional ? preset.shadowCascades : 1) : 0;
        double cost = light.enabled ? 0.05 : 0.0;
        if (light.castShadows) cost += light.shadowMode == ShadowMode::Soft ? 0.45 : 0.25;
        if (light.type == LightType::Area) cost += 0.35;
        const bool inside = index < static_cast<std::size_t>(preset.lightLimit) && view.totalShadowBytes + shadowBytes <= preset.atlasBudgetBytes;
        view.lights.push_back({ index, cost, shadowBytes, inside,
            inside ? "Inside preset light/shadow budget" : "Culled or downgraded by preset budget" });
        view.totalShadowBytes += shadowBytes;
        view.estimatedMilliseconds += cost;
    }
    if (lights.size() > static_cast<std::size_t>(preset.lightLimit)) view.warnings.push_back("Light count exceeds the preset limit.");
    if (view.totalShadowBytes > preset.atlasBudgetBytes) view.warnings.push_back("Shadow atlas estimate exceeds the preset memory budget.");
    return view;
}

BakePreflight RenderWorkflow::PreflightBake(const std::size_t staticObjects, const std::size_t lights,
    const int atlasSize, const int rays, const std::string& inputHash)
{
    BakePreflight result;
    result.staticObjectCount = staticObjects;
    result.lightCount = lights;
    result.inputHash = inputHash;
    if (staticObjects == 0) result.warnings.push_back("No static geometry is eligible for baking.");
    if (lights == 0) result.warnings.push_back("No baked or mixed lights are eligible.");
    if (atlasSize < 128 || atlasSize > 8192) result.warnings.push_back("Atlas size must be between 128 and 8192.");
    if (rays < 1 || rays > 4096) result.warnings.push_back("Ray count must be between 1 and 4096.");
    result.estimatedSeconds = static_cast<double>(staticObjects) * static_cast<double>(std::max<std::size_t>(lights, 1)) *
        static_cast<double>(std::max(rays, 1)) / 50000.0;
    result.valid = staticObjects > 0 && lights > 0 && atlasSize >= 128 && atlasSize <= 8192 && rays >= 1 && rays <= 4096 && !inputHash.empty();
    return result;
}

BakeProgress RenderWorkflow::UpdateBakeProgress(const BakePreflight& preflight,
    const std::string& currentInputHash, const float progress, std::string step, const bool cancellationRequested)
{
    BakeProgress result;
    result.progress = std::clamp(progress, 0.0f, 1.0f);
    result.cancelled = cancellationRequested;
    result.stale = preflight.inputHash != currentInputHash;
    result.step = std::move(step);
    if (result.cancelled) result.explanation = "Bake cancellation requested; temporary output must not publish.";
    else if (result.stale) result.explanation = "Scene inputs changed; result is stale and requires rebake.";
    else result.explanation = "Bake matches the current input hash.";
    return result;
}

BakeComparison RenderWorkflow::CompareBakeSamples(
    const std::vector<glm::vec3>& previous, const std::vector<glm::vec3>& current, const float threshold)
{
    BakeComparison result;
    if (previous.size() != current.size() || previous.empty()) return result;
    double total = 0.0;
    for (std::size_t index = 0; index < previous.size(); ++index)
    {
        const glm::vec3 difference = glm::abs(previous[index] - current[index]);
        const double average = (difference.x + difference.y + difference.z) / 3.0;
        total += average;
        if (average > threshold) ++result.changedSamples;
    }
    result.meanAbsoluteDifference = total / static_cast<double>(previous.size());
    return result;
}

std::vector<PostContribution> RenderWorkflow::ExplainPostStack(
    const ResolvedPostProcess& resolved, const std::vector<PostProcessVolumeSample>& volumes)
{
    std::vector<PostContribution> result;
    const auto add = [&](const std::string& pass, const bool enabled, const float weight, const std::string& explanation) {
        if (!enabled) return;
        result.push_back({ pass, resolved.contributors, weight, explanation });
    };
    add("Exposure", true, resolved.exposure, "Resolved exposure multiplier.");
    add("Bloom", resolved.bloom, resolved.bloomIntensity, "Bloom threshold and intensity contribution.");
    add("ColorGrade", resolved.colorGrading, resolved.lutIntensity, "LUT contribution from resolved volumes.");
    add("Vignette", resolved.vignette, resolved.vignetteStrength, "Vignette contribution.");
    add("FXAA", resolved.fxaa, 1.0f, "Final antialiasing pass.");
    if (!volumes.empty() && result.empty()) result.push_back({ "DirectOutput", {}, 1.0f, "No enabled post-process contribution." });
    return result;
}

LutSplitPreview RenderWorkflow::PreviewLut(
    const CubeLut& lut, const glm::vec3& input, const float intensity, const float split)
{
    LutSplitPreview preview;
    preview.before = input;
    preview.split = std::clamp(split, 0.0f, 1.0f);
    preview.valid = lut.IsValid();
    preview.after = preview.valid ? glm::mix(input, lut.Sample(input), std::clamp(intensity, 0.0f, 1.0f)) : input;
    return preview;
}

std::vector<RenderProfileDifference> RenderWorkflow::CompareProfiles(
    const RenderProfileAsset& left, const RenderProfileAsset& right)
{
    std::vector<RenderProfileDifference> result;
    const auto add = [&](const std::string& name, const auto& a, const auto& b, const std::string& cost) {
        if (a == b) return;
        result.push_back({ name, std::to_string(a), std::to_string(b), cost });
    };
    add("Internal resolution", left.internalResolutionScale, right.internalResolutionScale, "Higher scale increases fill-rate cost.");
    add("Light limit", left.lightLimit, right.lightLimit, "More visible lights increase CPU/GPU lighting cost.");
    add("Shadow cascades", left.shadowCascades, right.shadowCascades, "Additional cascades consume atlas memory and draw calls.");
    add("Shadow resolution", left.shadowResolution, right.shadowResolution, "Resolution scales shadow memory quadratically.");
    if (left.pipeline != right.pipeline) result.push_back({ "Pipeline",
        left.pipeline == RenderPipelineFamily::ModernForward ? "Modern" : "Retro",
        right.pipeline == RenderPipelineFamily::ModernForward ? "Modern" : "Retro",
        "Retro uses a low-resolution target and reduced feature set." });
    return result;
}
}
