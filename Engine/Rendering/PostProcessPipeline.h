#pragma once

#include <filesystem>
#include <string>
#include <vector>
#include <glm/glm.hpp>
#include "../Components/PostProcessVolumeComponent.h"
#include "../Core/EngineResult.h"
#include "../ECS/Entity.h"

struct PostProcessVolumeSample
{
    Entity entity{};
    PostProcessVolumeComponent settings{};
    glm::vec3 center{ 0.0f };
    glm::vec3 extents{ 1.0f };
};

struct ResolvedPostProcess
{
    bool enabled = true;
    float gamma = 2.2f;
    float exposure = 1.0f;
    float contrast = 1.0f;
    float saturation = 1.0f;
    bool bloom = false;
    float bloomIntensity = 0.35f;
    float bloomThreshold = 1.0f;
    float bloomSoftKnee = 0.5f;
    bool vignette = false;
    float vignetteStrength = 0.25f;
    float chromaticAberration = 0.0f;
    bool colorGrading = false;
    std::string lutPath;
    float lutIntensity = 1.0f;
    ToneMappingMode toneMapping = ToneMappingMode::ACES;
    bool fxaa = true;
    std::vector<Entity> contributors;
};

struct PostProcessPass
{
    std::string name;
    int widthDivisor = 1;
    bool enabled = true;
};

struct CubeLut
{
    int size = 0;
    glm::vec3 domainMin{ 0.0f };
    glm::vec3 domainMax{ 1.0f };
    std::vector<glm::vec3> values;
    bool IsValid() const { return size >= 2 && values.size() == static_cast<std::size_t>(size * size * size); }
    glm::vec3 Sample(const glm::vec3& color) const;
};

class PostProcessPipeline
{
public:
    static ResolvedPostProcess Resolve(const ResolvedPostProcess& defaults,
        const std::vector<PostProcessVolumeSample>& volumes,
        const glm::vec3& cameraPosition);
    static std::vector<PostProcessPass> BuildPassPlan(const ResolvedPostProcess& settings,
        int width, int height, bool lowQuality);
    static glm::vec3 ToneMap(const glm::vec3& hdrColor, ToneMappingMode mode, float exposure);
    static Result<CubeLut> LoadCubeLut(const std::filesystem::path& path);
    static Result<std::filesystem::path> CookCubeLut(const std::filesystem::path& source,
        const std::filesystem::path& output);
    static CubeLut IdentityLut(int size);
    static bool IsOverridden(const PostProcessVolumeComponent& volume, PostProcessOverride property);
};
