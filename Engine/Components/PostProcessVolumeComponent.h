#pragma once

#include <string>

enum class ToneMappingMode
{
    None = 0,
    Reinhard,
    Filmic,
    ACES
};

enum class PostProcessOverride : unsigned int
{
    None = 0u,
    Exposure = 1u << 0u,
    Contrast = 1u << 1u,
    Saturation = 1u << 2u,
    Bloom = 1u << 3u,
    ToneMapping = 1u << 4u,
    Lut = 1u << 5u,
    Vignette = 1u << 6u,
    ChromaticAberration = 1u << 7u,
    Fxaa = 1u << 8u,
    All = (1u << 9u) - 1u
};

constexpr PostProcessOverride operator|(const PostProcessOverride lhs, const PostProcessOverride rhs)
{
    return static_cast<PostProcessOverride>(static_cast<unsigned int>(lhs) | static_cast<unsigned int>(rhs));
}

struct PostProcessVolumeComponent
{
    bool enabled = true;
    bool isGlobal = false;
    float priority = 0.0f;
    float blendDistance = 5.0f;
    float blendWeight = 1.0f;
    unsigned int overrides = static_cast<unsigned int>(PostProcessOverride::All);
    bool bloom = false;
    float bloomIntensity = 0.35f;
    float bloomThreshold = 1.0f;
    float bloomSoftKnee = 0.5f;
    float exposure = 1.0f;
    float contrast = 1.0f;
    float saturation = 1.0f;
    bool vignette = false;
    float vignetteStrength = 0.25f;
    float chromaticAberration = 0.0f;
    bool colorGrading = false;
    std::string lutPath;
    float lutIntensity = 1.0f;
    ToneMappingMode toneMapping = ToneMappingMode::Reinhard;
    bool fxaa = true;
    bool depthOfField = false;
    float focalDistance = 8.0f;
    float aperture = 2.8f;
};
