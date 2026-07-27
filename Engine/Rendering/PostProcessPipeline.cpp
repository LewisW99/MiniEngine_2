#include "pch.h"
#include "PostProcessPipeline.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace
{
    float VolumeWeight(const PostProcessVolumeSample& volume, const glm::vec3& camera)
    {
        float weight = std::clamp(volume.settings.blendWeight, 0.0f, 1.0f);
        if (volume.settings.isGlobal) return weight;
        const glm::vec3 distance = glm::max(glm::abs(camera - volume.center) - glm::max(volume.extents, glm::vec3(0.001f)), glm::vec3(0.0f));
        const float outside = glm::length(distance);
        const float radius = std::max(volume.settings.blendDistance, 0.001f);
        return weight * std::clamp(1.0f - outside / radius, 0.0f, 1.0f);
    }

    glm::vec3 LinearSample(const CubeLut& lut, const int r, const int g, const int b)
    {
        const int size = lut.size;
        const std::size_t index = static_cast<std::size_t>((b * size + g) * size + r);
        return lut.values[index];
    }
}

bool PostProcessPipeline::IsOverridden(const PostProcessVolumeComponent& volume, const PostProcessOverride property)
{
    return (volume.overrides & static_cast<unsigned int>(property)) != 0u;
}

ResolvedPostProcess PostProcessPipeline::Resolve(const ResolvedPostProcess& defaults,
    const std::vector<PostProcessVolumeSample>& volumes,
    const glm::vec3& cameraPosition)
{
    ResolvedPostProcess resolved = defaults;
    struct Weighted { const PostProcessVolumeSample* volume = nullptr; float weight = 0.0f; };
    std::vector<Weighted> active;
    active.reserve(volumes.size());
    for (const auto& volume : volumes)
    {
        if (!volume.settings.enabled) continue;
        const float weight = VolumeWeight(volume, cameraPosition);
        if (weight > 0.0001f) active.push_back({ &volume, weight });
    }
    std::stable_sort(active.begin(), active.end(), [](const Weighted& lhs, const Weighted& rhs) {
        if (lhs.volume->settings.priority != rhs.volume->settings.priority)
            return lhs.volume->settings.priority < rhs.volume->settings.priority;
        return lhs.volume->entity.id < rhs.volume->entity.id;
    });

    for (const Weighted& item : active)
    {
        const auto& value = item.volume->settings;
        const float weight = std::clamp(item.weight, 0.0f, 1.0f);
        resolved.contributors.push_back(item.volume->entity);
        if (IsOverridden(value, PostProcessOverride::Exposure)) resolved.exposure = glm::mix(resolved.exposure, std::max(value.exposure, 0.0f), weight);
        if (IsOverridden(value, PostProcessOverride::Contrast)) resolved.contrast = glm::mix(resolved.contrast, std::max(value.contrast, 0.0f), weight);
        if (IsOverridden(value, PostProcessOverride::Saturation)) resolved.saturation = glm::mix(resolved.saturation, std::max(value.saturation, 0.0f), weight);
        if (IsOverridden(value, PostProcessOverride::Bloom))
        {
            if (weight >= 0.5f) resolved.bloom = value.bloom;
            resolved.bloomIntensity = glm::mix(resolved.bloomIntensity, std::max(value.bloomIntensity, 0.0f), weight);
            resolved.bloomThreshold = glm::mix(resolved.bloomThreshold, std::max(value.bloomThreshold, 0.0f), weight);
            resolved.bloomSoftKnee = glm::mix(resolved.bloomSoftKnee, std::clamp(value.bloomSoftKnee, 0.0f, 1.0f), weight);
        }
        if (IsOverridden(value, PostProcessOverride::ToneMapping) && weight >= 0.5f) resolved.toneMapping = value.toneMapping;
        if (IsOverridden(value, PostProcessOverride::Lut))
        {
            if (weight >= 0.5f) { resolved.colorGrading = value.colorGrading; resolved.lutPath = value.lutPath; }
            resolved.lutIntensity = glm::mix(resolved.lutIntensity, std::clamp(value.lutIntensity, 0.0f, 1.0f), weight);
        }
        if (IsOverridden(value, PostProcessOverride::Vignette))
        {
            if (weight >= 0.5f) resolved.vignette = value.vignette;
            resolved.vignetteStrength = glm::mix(resolved.vignetteStrength, std::max(value.vignetteStrength, 0.0f), weight);
        }
        if (IsOverridden(value, PostProcessOverride::ChromaticAberration))
            resolved.chromaticAberration = glm::mix(resolved.chromaticAberration, std::clamp(value.chromaticAberration, 0.0f, 0.03f), weight);
        if (IsOverridden(value, PostProcessOverride::Fxaa) && weight >= 0.5f) resolved.fxaa = value.fxaa;
    }
    return resolved;
}

std::vector<PostProcessPass> PostProcessPipeline::BuildPassPlan(const ResolvedPostProcess& settings,
    const int width, const int height, const bool lowQuality)
{
    std::vector<PostProcessPass> passes{ { "HdrScene", 1, settings.enabled } };
    if (!settings.enabled || width <= 0 || height <= 0) return passes;
    if (settings.bloom && !lowQuality)
    {
        int divisor = 2;
        for (int level = 0; level < 5 && width / divisor >= 16 && height / divisor >= 16; ++level, divisor *= 2)
            passes.push_back({ "BloomDownsample" + std::to_string(level), divisor, true });
        for (std::size_t level = passes.size(); level > 1; --level)
            passes.push_back({ "BloomUpsample" + std::to_string(level - 2), passes[level - 1].widthDivisor, true });
    }
    passes.push_back({ "ExposureToneMap", 1, true });
    if (settings.colorGrading && !settings.lutPath.empty()) passes.push_back({ "ColorGradeLut", 1, true });
    if (settings.vignette || settings.chromaticAberration > 0.0f) passes.push_back({ "LensEffects", 1, true });
    if (settings.fxaa) passes.push_back({ "Fxaa", 1, true });
    passes.push_back({ "SrgbOutput", 1, true });
    return passes;
}

glm::vec3 PostProcessPipeline::ToneMap(const glm::vec3& hdrColor, const ToneMappingMode mode, const float exposure)
{
    const glm::vec3 color = glm::max(hdrColor * std::max(exposure, 0.0f), glm::vec3(0.0f));
    switch (mode)
    {
    case ToneMappingMode::None: return glm::clamp(color, glm::vec3(0.0f), glm::vec3(1.0f));
    case ToneMappingMode::Reinhard: return color / (color + glm::vec3(1.0f));
    case ToneMappingMode::Filmic:
    {
        const glm::vec3 x = glm::max(color - glm::vec3(0.004f), glm::vec3(0.0f));
        return glm::clamp((x * (6.2f * x + 0.5f)) / (x * (6.2f * x + 1.7f) + 0.06f), glm::vec3(0.0f), glm::vec3(1.0f));
    }
    case ToneMappingMode::ACES:
    default:
        return glm::clamp((color * (2.51f * color + 0.03f)) / (color * (2.43f * color + 0.59f) + 0.14f), glm::vec3(0.0f), glm::vec3(1.0f));
    }
}

CubeLut PostProcessPipeline::IdentityLut(const int size)
{
    CubeLut lut;
    lut.size = std::clamp(size, 2, 64);
    lut.values.reserve(static_cast<std::size_t>(lut.size * lut.size * lut.size));
    const float denominator = static_cast<float>(lut.size - 1);
    for (int b = 0; b < lut.size; ++b)
        for (int g = 0; g < lut.size; ++g)
            for (int r = 0; r < lut.size; ++r)
                lut.values.emplace_back(r / denominator, g / denominator, b / denominator);
    return lut;
}

Result<CubeLut> PostProcessPipeline::LoadCubeLut(const std::filesystem::path& path)
{
    std::ifstream file(path);
    if (!file.is_open()) return Result<CubeLut>::Failure({ EngineErrorCode::NotFound, "Cannot open LUT: " + path.generic_string(), "PostProcessPipeline", path.generic_string() });
    CubeLut lut;
    std::string line;
    int declaredSize = 0;
    while (std::getline(file, line))
    {
        const std::size_t comment = line.find('#');
        if (comment != std::string::npos) line.erase(comment);
        std::istringstream stream(line);
        std::string keyword;
        if (!(stream >> keyword)) continue;
        if (keyword == "TITLE") continue;
        if (keyword == "LUT_3D_SIZE")
        {
            if (!(stream >> declaredSize) || declaredSize < 2 || declaredSize > 64)
                return Result<CubeLut>::Failure({ EngineErrorCode::Asset, "LUT_3D_SIZE must be between 2 and 64.", "PostProcessPipeline", path.generic_string() });
            lut.size = declaredSize;
            continue;
        }
        if (keyword == "DOMAIN_MIN" || keyword == "DOMAIN_MAX")
        {
            glm::vec3 value;
            if (!(stream >> value.x >> value.y >> value.z))
                return Result<CubeLut>::Failure({ EngineErrorCode::Asset, "Invalid LUT domain declaration.", "PostProcessPipeline", path.generic_string() });
            if (keyword == "DOMAIN_MIN") lut.domainMin = value; else lut.domainMax = value;
            continue;
        }
        if (keyword.rfind("LUT_", 0) == 0)
            return Result<CubeLut>::Failure({ EngineErrorCode::Asset, "Unsupported LUT syntax: " + keyword, "PostProcessPipeline", path.generic_string() });
        std::istringstream values(line);
        glm::vec3 color;
        if (!(values >> color.r >> color.g >> color.b))
            return Result<CubeLut>::Failure({ EngineErrorCode::Asset, "Invalid LUT sample row.", "PostProcessPipeline", path.generic_string() });
        lut.values.push_back(color);
    }
    if (!lut.IsValid())
        return Result<CubeLut>::Failure({ EngineErrorCode::Asset, "LUT sample count does not match LUT_3D_SIZE.", "PostProcessPipeline", path.generic_string() });
    if (glm::any(glm::lessThanEqual(lut.domainMax, lut.domainMin)))
        return Result<CubeLut>::Failure({ EngineErrorCode::Asset, "LUT domain maximum must exceed minimum.", "PostProcessPipeline", path.generic_string() });
    return Result<CubeLut>::Success(std::move(lut));
}

glm::vec3 CubeLut::Sample(const glm::vec3& color) const
{
    if (!IsValid()) return color;
    const glm::vec3 normalized = glm::clamp((color - domainMin) / (domainMax - domainMin), glm::vec3(0.0f), glm::vec3(1.0f));
    const glm::vec3 coordinate = normalized * static_cast<float>(size - 1);
    const glm::ivec3 low = glm::ivec3(glm::floor(coordinate));
    const glm::ivec3 high = glm::min(low + glm::ivec3(1), glm::ivec3(size - 1));
    const glm::vec3 t = glm::fract(coordinate);
    const glm::vec3 c00 = glm::mix(LinearSample(*this, low.x, low.y, low.z), LinearSample(*this, high.x, low.y, low.z), t.x);
    const glm::vec3 c10 = glm::mix(LinearSample(*this, low.x, high.y, low.z), LinearSample(*this, high.x, high.y, low.z), t.x);
    const glm::vec3 c01 = glm::mix(LinearSample(*this, low.x, low.y, high.z), LinearSample(*this, high.x, low.y, high.z), t.x);
    const glm::vec3 c11 = glm::mix(LinearSample(*this, low.x, high.y, high.z), LinearSample(*this, high.x, high.y, high.z), t.x);
    return glm::mix(glm::mix(c00, c10, t.y), glm::mix(c01, c11, t.y), t.z);
}

Result<std::filesystem::path> PostProcessPipeline::CookCubeLut(const std::filesystem::path& source,
    const std::filesystem::path& output)
{
    auto loaded = LoadCubeLut(source);
    if (!loaded) return Result<std::filesystem::path>::Failure(loaded.Error());
    std::error_code ec;
    std::filesystem::create_directories(output.parent_path(), ec);
    if (ec) return Result<std::filesystem::path>::Failure({ EngineErrorCode::Io, ec.message(), "PostProcessPipeline", output.generic_string() });
    const std::filesystem::path temporary = output.string() + ".tmp";
    std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
    if (!file.is_open()) return Result<std::filesystem::path>::Failure({ EngineErrorCode::Io, "Cannot write cooked LUT.", "PostProcessPipeline", output.generic_string() });
    const CubeLut& lut = loaded.Value();
    const std::uint32_t magic = 0x544c454du;
    const std::uint32_t version = 1;
    const std::uint32_t size = static_cast<std::uint32_t>(lut.size);
    file.write(reinterpret_cast<const char*>(&magic), sizeof(magic));
    file.write(reinterpret_cast<const char*>(&version), sizeof(version));
    file.write(reinterpret_cast<const char*>(&size), sizeof(size));
    file.write(reinterpret_cast<const char*>(&lut.domainMin), sizeof(lut.domainMin));
    file.write(reinterpret_cast<const char*>(&lut.domainMax), sizeof(lut.domainMax));
    file.write(reinterpret_cast<const char*>(lut.values.data()), static_cast<std::streamsize>(lut.values.size() * sizeof(glm::vec3)));
    file.close();
    if (!file.good()) { std::filesystem::remove(temporary, ec); return Result<std::filesystem::path>::Failure({ EngineErrorCode::Io, "Failed while writing cooked LUT.", "PostProcessPipeline", output.generic_string() }); }
    std::filesystem::rename(temporary, output, ec);
    if (ec) { std::filesystem::remove(output, ec); ec.clear(); std::filesystem::rename(temporary, output, ec); }
    if (ec) return Result<std::filesystem::path>::Failure({ EngineErrorCode::Io, "Cannot publish cooked LUT: " + ec.message(), "PostProcessPipeline", output.generic_string() });
    return Result<std::filesystem::path>::Success(output);
}
