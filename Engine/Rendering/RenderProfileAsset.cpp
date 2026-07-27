#include "pch.h"
#include "RenderProfileAsset.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <optional>

namespace
{
    const char* PipelineName(const RenderPipelineFamily value)
    {
        return value == RenderPipelineFamily::RetroForward ? "RetroForward" : "ModernForward";
    }

    const char* QualityName(const RenderQualityTier value)
    {
        switch (value)
        {
        case RenderQualityTier::Low: return "Low";
        case RenderQualityTier::High: return "High";
        case RenderQualityTier::Ultra: return "Ultra";
        default: return "Balanced";
        }
    }

    const char* ShadingName(const RenderShadingModel value)
    {
        switch (value)
        {
        case RenderShadingModel::VertexLit: return "VertexLit";
        case RenderShadingModel::Unlit: return "Unlit";
        default: return "MetallicRoughnessPBR";
        }
    }

    std::optional<RenderPipelineFamily> ParsePipeline(const std::string& value)
    {
        if (value == "ModernForward") return RenderPipelineFamily::ModernForward;
        if (value == "RetroForward") return RenderPipelineFamily::RetroForward;
        return std::nullopt;
    }

    std::optional<RenderQualityTier> ParseQuality(const std::string& value)
    {
        if (value == "Low") return RenderQualityTier::Low;
        if (value == "Balanced") return RenderQualityTier::Balanced;
        if (value == "High") return RenderQualityTier::High;
        if (value == "Ultra") return RenderQualityTier::Ultra;
        return std::nullopt;
    }

    std::optional<RenderShadingModel> ParseShading(const std::string& value)
    {
        if (value == "MetallicRoughnessPBR") return RenderShadingModel::MetallicRoughnessPbr;
        if (value == "VertexLit") return RenderShadingModel::VertexLit;
        if (value == "Unlit") return RenderShadingModel::Unlit;
        return std::nullopt;
    }

    RenderProfileAsset Modern(const char* id, const char* name, const RenderQualityTier quality,
        const int lights, const int cascades, const int shadowResolution, const float scale, const char* cost)
    {
        RenderProfileAsset profile;
        profile.id = id;
        profile.name = name;
        profile.quality = quality;
        profile.lightLimit = lights;
        profile.shadowCascades = cascades;
        profile.shadowResolution = shadowResolution;
        profile.shadowStyle = "PCF";
        profile.internalResolutionScale = scale;
        profile.textureResolutionLimit = 2048;
        profile.cost = cost;
        return profile;
    }

    RenderProfileAsset Retro(const char* id, const char* name, const RenderQualityTier quality,
        const int width, const int height, const int textureLimit, const RenderShadingModel shading,
        const bool snap, const float snapStrength, const int levels, const bool dither,
        const RenderDitherMatrix matrix, const bool fog, const bool flatShading, const char* cost)
    {
        RenderProfileAsset profile;
        profile.id = id;
        profile.name = name;
        profile.pipeline = RenderPipelineFamily::RetroForward;
        profile.quality = quality;
        profile.shading = shading;
        profile.hdr = false;
        profile.postProcessing = false;
        profile.linearFiltering = false;
        profile.mipmaps = false;
        profile.retroWidth = width;
        profile.retroHeight = height;
        profile.textureResolutionLimit = textureLimit;
        profile.vertexSnapping = snap;
        profile.vertexSnapStrength = snapStrength;
        profile.colorQuantization = levels < 256;
        profile.colorLevels = levels;
        profile.orderedDithering = dither;
        profile.ditherMatrix = matrix;
        profile.distanceFog = fog;
        profile.fog = fog;
        profile.flatShading = flatShading;
        profile.lightLimit = quality == RenderQualityTier::Low ? 1 : 4;
        profile.shadowCascades = 0;
        profile.shadowResolution = 0;
        profile.shadowStyle = "BlobOrNone";
        profile.postProcessChain = { "RetroQuantize", "NearestUpscale" };
        profile.cost = cost;
        return profile;
    }

    std::vector<RenderProfileAsset> FallbackPresets()
    {
        return {
            Modern("modern-low", "Modern Low", RenderQualityTier::Low, 2, 1, 512, 0.75f, "Low"),
            Modern("modern-balanced", "Modern Balanced", RenderQualityTier::Balanced, 8, 2, 1024, 1.0f, "Medium"),
            Modern("modern-high", "Modern High", RenderQualityTier::High, 16, 3, 2048, 1.0f, "High"),
            Modern("modern-ultra", "Modern Ultra", RenderQualityTier::Ultra, 32, 4, 4096, 1.0f, "Very High"),
            Retro("psx-authentic", "PSX Authentic", RenderQualityTier::Balanced, 320, 240, 256,
                RenderShadingModel::VertexLit, true, 1.8f, 24, true, RenderDitherMatrix::Bayer4x4, true, false, "Low"),
            Retro("psx-clean", "PSX Clean", RenderQualityTier::High, 426, 240, 512,
                RenderShadingModel::VertexLit, true, 0.75f, 48, true, RenderDitherMatrix::Bayer4x4, true, false, "Low"),
            Retro("low-poly-unlit", "Low-Poly Unlit", RenderQualityTier::Low, 640, 360, 256,
                RenderShadingModel::Unlit, false, 1.0f, 256, false, RenderDitherMatrix::Bayer2x2, false, true, "Very Low"),
            Retro("pixel-3d", "Pixel 3D", RenderQualityTier::Balanced, 320, 180, 512,
                RenderShadingModel::MetallicRoughnessPbr, false, 1.0f, 64, true, RenderDitherMatrix::Bayer4x4, false, false, "Medium"),
            Retro("early-3d-smooth", "Early-3D Smooth", RenderQualityTier::Balanced, 640, 480, 1024,
                RenderShadingModel::VertexLit, false, 1.0f, 96, false, RenderDitherMatrix::Bayer4x4, true, false, "Low")
        };
    }
}

RenderProfileValidation RenderProfileAsset::Validate() const
{
    RenderProfileValidation validation;
    if (version == 0 || version > CurrentVersion) validation.errors.push_back("Unsupported render profile version");
    if (id.empty()) validation.errors.push_back("Profile id is required");
    if (name.empty()) validation.errors.push_back("Profile name is required");
    if (internalResolutionScale <= 0.0f || internalResolutionScale > 2.0f) validation.errors.push_back("Internal resolution scale must be in (0,2]");
    if (lightLimit < 0 || lightLimit > 64) validation.errors.push_back("Light limit must be between 0 and 64");
    if (shadowCascades < 0 || shadowCascades > 4) validation.errors.push_back("Shadow cascades must be between 0 and 4");
    if (shadowResolution < 0 || shadowResolution > 8192) validation.errors.push_back("Shadow resolution must be between 0 and 8192");
    if (colorOutput != "sRGB" && colorOutput != "Linear" && colorOutput != "HDR10") validation.errors.push_back("Colour output must be sRGB, Linear, or HDR10");
    if (static_cast<int>(upscale) < 0 || static_cast<int>(upscale) > 2) validation.errors.push_back("Unknown upscale policy");
    const int matrix = static_cast<int>(ditherMatrix);
    if (matrix != 2 && matrix != 4 && matrix != 8) validation.errors.push_back("Dither matrix must be 2, 4, or 8");
    if (pipeline == RenderPipelineFamily::RetroForward)
    {
        if (retroWidth < 64 || retroHeight < 64) validation.errors.push_back("Retro resolution must be at least 64x64");
        if (textureResolutionLimit < 32 || textureResolutionLimit > 4096) validation.errors.push_back("Texture limit must be between 32 and 4096");
        if (colorLevels < 2 || colorLevels > 256) validation.errors.push_back("Color levels must be between 2 and 256");
        if (affineWarpExperimental) validation.warnings.push_back("Affine warp is experimental and intentionally approximate");
    }
    if (shading != RenderShadingModel::MetallicRoughnessPbr && pipeline == RenderPipelineFamily::ModernForward)
        validation.warnings.push_back("Modern profile is not using the PBR material model");
    return validation;
}

std::array<int, 4> RenderProfileAsset::ResolveViewport(const int targetWidth, const int targetHeight) const
{
    const int targetW = std::max(targetWidth, 1);
    const int targetH = std::max(targetHeight, 1);
    if (pipeline != RenderPipelineFamily::RetroForward || upscale == RenderUpscaleMode::Stretch)
        return { 0, 0, targetW, targetH };

    const float fit = std::min(static_cast<float>(targetW) / std::max(retroWidth, 1),
        static_cast<float>(targetH) / std::max(retroHeight, 1));
    float scale = fit;
    if (upscale == RenderUpscaleMode::IntegerNearest && fit >= 1.0f) scale = std::max(1.0f, std::floor(fit));
    const int width = std::max(1, static_cast<int>(std::floor(retroWidth * scale)));
    const int height = std::max(1, static_cast<int>(std::floor(retroHeight * scale)));
    return { (targetW - width) / 2, (targetH - height) / 2, width, height };
}

nlohmann::json RenderProfileAsset::ToJson() const
{
    return {
        { "format", "MiniEngineRenderProfile" }, { "version", version }, { "id", id }, { "name", name },
        { "pipeline", PipelineName(pipeline) }, { "quality", QualityName(quality) }, { "shading", ShadingName(shading) },
        { "internalResolutionScale", internalResolutionScale }, { "lightLimit", lightLimit },
        { "shadowPolicy", { { "cascades", shadowCascades }, { "resolution", shadowResolution }, { "style", shadowStyle } } },
        { "postProcessing", postProcessing }, { "postProcessChain", postProcessChain },
        { "colorPolicy", { { "output", colorOutput }, { "hdr", hdr } } },
        { "hdr", hdr }, { "debugOverrides", allowDebugOverrides },
        { "texturePolicy", { { "mipmaps", mipmaps }, { "linearFiltering", linearFiltering }, { "resolutionLimit", textureResolutionLimit } } },
        { "fog", fog },
        { "retro", { { "width", retroWidth }, { "height", retroHeight }, { "upscale", static_cast<int>(upscale) },
            { "vertexSnapping", vertexSnapping }, { "vertexSnapStrength", vertexSnapStrength },
            { "affineWarpExperimental", affineWarpExperimental }, { "colorQuantization", colorQuantization },
            { "colorLevels", colorLevels }, { "orderedDithering", orderedDithering },
            { "ditherMatrix", static_cast<int>(ditherMatrix) }, { "distanceFog", distanceFog }, { "flatShading", flatShading } } },
        { "cost", cost }
    };
}

bool RenderProfileAsset::FromJson(const nlohmann::json& json, RenderProfileAsset& output, std::string& error)
{
    try
    {
        if (!json.is_object() || json.value("format", "") != "MiniEngineRenderProfile")
        {
            error = "Not a MiniEngine render profile";
            return false;
        }
        const auto pipeline = ParsePipeline(json.value("pipeline", ""));
        const auto quality = ParseQuality(json.value("quality", ""));
        const auto shading = ParseShading(json.value("shading", ""));
        if (!pipeline || !quality || !shading)
        {
            error = "Render profile contains an unknown pipeline, quality, or shading value";
            return false;
        }

        RenderProfileAsset profile;
        profile.version = json.value("version", 0u);
        profile.id = json.value("id", "");
        profile.name = json.value("name", "");
        profile.pipeline = *pipeline;
        profile.quality = *quality;
        profile.shading = *shading;
        profile.internalResolutionScale = json.value("internalResolutionScale", 1.0f);
        profile.lightLimit = json.value("lightLimit", 8);
        profile.postProcessing = json.value("postProcessing", true);
        profile.postProcessChain = json.value("postProcessChain", std::vector<std::string>{});
        profile.hdr = json.value("hdr", true);
        profile.fog = json.value("fog", true);
        profile.allowDebugOverrides = json.value("debugOverrides", true);
        profile.cost = json.value("cost", "Medium");

        const auto color = json.value("colorPolicy", nlohmann::json::object());
        profile.colorOutput = color.value("output", "sRGB");
        profile.hdr = color.value("hdr", profile.hdr);
        const auto shadows = json.value("shadowPolicy", nlohmann::json::object());
        profile.shadowCascades = shadows.value("cascades", 2);
        profile.shadowResolution = shadows.value("resolution", 1024);
        profile.shadowStyle = shadows.value("style", "BlobOrNone");
        const auto texture = json.value("texturePolicy", nlohmann::json::object());
        profile.mipmaps = texture.value("mipmaps", true);
        profile.linearFiltering = texture.value("linearFiltering", true);
        profile.textureResolutionLimit = texture.value("resolutionLimit", 256);
        const auto retro = json.value("retro", nlohmann::json::object());
        profile.retroWidth = retro.value("width", 320);
        profile.retroHeight = retro.value("height", 240);
        profile.upscale = static_cast<RenderUpscaleMode>(retro.value("upscale", 1));
        profile.vertexSnapping = retro.value("vertexSnapping", false);
        profile.vertexSnapStrength = retro.value("vertexSnapStrength", 1.0f);
        profile.affineWarpExperimental = retro.value("affineWarpExperimental", false);
        profile.colorQuantization = retro.value("colorQuantization", false);
        profile.colorLevels = retro.value("colorLevels", 32);
        profile.orderedDithering = retro.value("orderedDithering", false);
        profile.ditherMatrix = static_cast<RenderDitherMatrix>(retro.value("ditherMatrix", 4));
        profile.distanceFog = retro.value("distanceFog", false);
        profile.flatShading = retro.value("flatShading", false);

        const auto validation = profile.Validate();
        if (!validation.IsValid())
        {
            error = validation.errors.front();
            return false;
        }
        output = std::move(profile);
        error.clear();
        return true;
    }
    catch (const nlohmann::json::exception& exception)
    {
        error = std::string("Invalid render profile field: ") + exception.what();
        return false;
    }
}

bool RenderProfileAsset::Save(const std::filesystem::path& path, std::string& error) const
{
    const auto validation = Validate();
    if (!validation.IsValid())
    {
        error = validation.errors.front();
        return false;
    }
    std::error_code filesystemError;
    std::filesystem::create_directories(path.parent_path(), filesystemError);
    std::ofstream file(path, std::ios::trunc);
    if (!file)
    {
        error = "Could not write render profile";
        return false;
    }
    file << ToJson().dump(2) << '\n';
    error.clear();
    return true;
}

bool RenderProfileAsset::Load(const std::filesystem::path& path, RenderProfileAsset& output, std::string& error)
{
    std::ifstream file(path);
    if (!file)
    {
        error = "Could not open render profile: " + path.generic_string();
        return false;
    }
    const auto json = nlohmann::json::parse(file, nullptr, false);
    if (json.is_discarded())
    {
        error = "Render profile JSON is invalid";
        return false;
    }
    return FromJson(json, output, error);
}

const std::vector<RenderProfileAsset>& RenderProfileAsset::Presets()
{
    static const std::vector<RenderProfileAsset> presets = [] {
        std::vector<RenderProfileAsset> loaded = FallbackPresets();
        for (auto& fallback : loaded)
        {
            RenderProfileAsset asset;
            std::string error;
            const std::filesystem::path fileName = fallback.id + ".renderprofile";
            const std::filesystem::path runtimePath = std::filesystem::path("RenderProfiles") / fileName;
            const std::filesystem::path repositoryPath = std::filesystem::path("Engine") / "RenderProfiles" / fileName;
            const std::filesystem::path path = std::filesystem::exists(runtimePath) ? runtimePath : repositoryPath;
            if (Load(path, asset, error) && asset.id == fallback.id) fallback = std::move(asset);
        }
        return loaded;
    }();
    return presets;
}

const RenderProfileAsset* RenderProfileAsset::FindPreset(const std::string& id)
{
    const auto& presets = Presets();
    const auto found = std::find_if(presets.begin(), presets.end(), [&](const auto& profile) { return profile.id == id; });
    return found == presets.end() ? nullptr : &*found;
}
