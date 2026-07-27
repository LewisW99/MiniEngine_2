#pragma once
#include <nlohmann/json.hpp>
#include <cstdint>
#include <array>
#include <filesystem>
#include <string>
#include <vector>

enum class RenderPipelineFamily { ModernForward, RetroForward };
enum class RenderQualityTier { Low, Balanced, High, Ultra };
enum class RenderShadingModel { MetallicRoughnessPbr, VertexLit, Unlit };
enum class RenderUpscaleMode { Stretch, IntegerNearest, AspectNearest };
enum class RenderDitherMatrix { Bayer2x2=2, Bayer4x4=4, Bayer8x8=8 };

struct RenderProfileValidation
{
    std::vector<std::string> errors;
    std::vector<std::string> warnings;
    bool IsValid() const { return errors.empty(); }
};

struct RenderProfileAsset
{
    static constexpr std::uint32_t CurrentVersion=1;
    std::uint32_t version=CurrentVersion;
    std::string id="modern-balanced";
    std::string name="Modern Balanced";
    RenderPipelineFamily pipeline=RenderPipelineFamily::ModernForward;
    RenderQualityTier quality=RenderQualityTier::Balanced;
    RenderShadingModel shading=RenderShadingModel::MetallicRoughnessPbr;
    float internalResolutionScale=1.0f;
    int lightLimit=8;
    int shadowCascades=2;
    int shadowResolution=1024;
    bool postProcessing=true;
    bool hdr=true;
    bool mipmaps=true;
    bool linearFiltering=true;
    bool fog=true;
    std::string colorOutput="sRGB";
    bool allowDebugOverrides=true;
    std::vector<std::string> postProcessChain{"ToneMap","ColorGrade","Vignette"};

    int retroWidth=320;
    int retroHeight=240;
    RenderUpscaleMode upscale=RenderUpscaleMode::IntegerNearest;
    int textureResolutionLimit=256;
    bool vertexSnapping=false;
    float vertexSnapStrength=1.0f;
    bool affineWarpExperimental=false;
    bool colorQuantization=false;
    int colorLevels=32;
    bool orderedDithering=false;
    RenderDitherMatrix ditherMatrix=RenderDitherMatrix::Bayer4x4;
    bool distanceFog=false;
    bool flatShading=false;
    std::string shadowStyle="BlobOrNone";
    std::string cost="Medium";

    RenderProfileValidation Validate() const;
    std::array<int,4> ResolveViewport(int targetWidth, int targetHeight) const;
    nlohmann::json ToJson() const;
    static bool FromJson(const nlohmann::json& json,RenderProfileAsset& out,std::string& error);
    bool Save(const std::filesystem::path& path,std::string& error) const;
    static bool Load(const std::filesystem::path& path,RenderProfileAsset& out,std::string& error);
    static const std::vector<RenderProfileAsset>& Presets();
    static const RenderProfileAsset* FindPreset(const std::string& id);
};
