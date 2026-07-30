#pragma once

#include "../../Components/LightComponent.h"
#include "../../Components/MaterialComponent.h"
#include "../../Components/PostProcessVolumeComponent.h"
#include "../../Lighting/RuntimeLighting.h"
#include "../../Rendering/PostProcessPipeline.h"
#include "../../Rendering/RenderProfileAsset.h"

#include <nlohmann/json.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace MiniEngine
{
enum class MaterialPreviewShape { Sphere, Scene };
enum class PackageRenderProfile { Development, Shipping };

struct MaterialWorkflowView
{
    MaterialPreviewShape preview = MaterialPreviewShape::Sphere;
    std::unordered_map<std::string, std::string> colorSpaceLabels;
    std::vector<std::string> warnings;
};

struct ProfileControl
{
    std::string id;
    bool visible = true;
    bool supported = true;
    std::string fallback;
    std::string explanation;
};

struct ShaderReachability
{
    std::vector<std::string> included;
    std::vector<std::string> stripped;
    std::vector<std::string> diagnostics;
    nlohmann::json packageMetadata;
};

struct LightingPreset
{
    std::string name;
    int lightLimit = 8;
    int shadowCascades = 2;
    int shadowResolution = 1024;
    std::size_t atlasBudgetBytes = 32 * 1024 * 1024;
};

struct LightBudgetItem
{
    std::size_t index = 0;
    double estimatedMilliseconds = 0.0;
    std::size_t shadowBytes = 0;
    bool insideBudget = true;
    std::string explanation;
};

struct LightingBudgetView
{
    std::vector<LightBudgetItem> lights;
    std::size_t totalShadowBytes = 0;
    double estimatedMilliseconds = 0.0;
    std::vector<std::string> warnings;
};

struct BakePreflight
{
    bool valid = false;
    std::size_t staticObjectCount = 0;
    std::size_t lightCount = 0;
    double estimatedSeconds = 0.0;
    std::string inputHash;
    std::vector<std::string> warnings;
};

struct BakeProgress
{
    float progress = 0.0f;
    bool cancelled = false;
    bool stale = false;
    std::string step;
    std::string explanation;
};

struct BakeComparison
{
    double meanAbsoluteDifference = 0.0;
    std::size_t changedSamples = 0;
};

struct PostContribution
{
    std::string pass;
    std::vector<Entity> contributors;
    float weight = 0.0f;
    std::string explanation;
};

struct LutSplitPreview
{
    glm::vec3 before{ 0.0f };
    glm::vec3 after{ 0.0f };
    float split = 0.5f;
    bool valid = false;
};

struct RenderProfileDifference
{
    std::string setting;
    std::string left;
    std::string right;
    std::string costHint;
};

class RenderWorkflow
{
public:
    [[nodiscard]] static MaterialWorkflowView InspectMaterial(
        const MaterialComponent& material, MaterialPreviewShape preview);
    [[nodiscard]] static std::vector<ProfileControl> ControlsForProfile(
        const RenderProfileAsset& profile, int maximumTextureSize, bool hdrSupported);
    [[nodiscard]] static ShaderReachability ResolveShaderReachability(
        const std::vector<MaterialComponent>& materials, const RenderProfileAsset& profile,
        const std::vector<std::string>& explicitPackageUsage, PackageRenderProfile packageProfile);

    [[nodiscard]] static LightingPreset Preset(const std::string& name);
    [[nodiscard]] static LightingBudgetView BuildLightingBudget(
        const std::vector<LightComponent>& lights, const LightingPreset& preset);
    [[nodiscard]] static BakePreflight PreflightBake(std::size_t staticObjects, std::size_t lights,
        int atlasSize, int rays, const std::string& inputHash);
    [[nodiscard]] static BakeProgress UpdateBakeProgress(const BakePreflight& preflight,
        const std::string& currentInputHash, float progress, std::string step, bool cancellationRequested);
    [[nodiscard]] static BakeComparison CompareBakeSamples(
        const std::vector<glm::vec3>& previous, const std::vector<glm::vec3>& current, float threshold);

    [[nodiscard]] static std::vector<PostContribution> ExplainPostStack(
        const ResolvedPostProcess& resolved, const std::vector<PostProcessVolumeSample>& volumes);
    [[nodiscard]] static LutSplitPreview PreviewLut(
        const CubeLut& lut, const glm::vec3& input, float intensity, float split);
    [[nodiscard]] static std::vector<RenderProfileDifference> CompareProfiles(
        const RenderProfileAsset& left, const RenderProfileAsset& right);
};
}
