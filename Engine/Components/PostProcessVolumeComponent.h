#pragma once

#include <string>

enum class ToneMappingMode
{
    None = 0,
    Reinhard,
    Filmic,
    ACES
};

struct PostProcessVolumeComponent
{
    bool enabled = true;
    bool isGlobal = false;
    float priority = 0.0f;
    float blendDistance = 5.0f;
    float blendWeight = 1.0f;
    bool bloom = false;
    float bloomIntensity = 0.35f;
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
    bool depthOfField = false;
    float focalDistance = 8.0f;
    float aperture = 2.8f;
};
