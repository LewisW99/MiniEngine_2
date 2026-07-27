#pragma once

#include <string>
#include <glm/glm.hpp>

enum class MaterialBlendMode
{
    Opaque = 0,
    Cutout,
    Transparent,
    Additive,
    Overlay
};

struct MaterialComponent
{
    glm::vec3 albedo{ 0.4f, 0.8f, 0.6f };
    float specular = 0.5f;
    float shininess = 32.0f;
    std::string albedoTexture{};
    bool useTexture = false;
    std::string normalTexture{};
    std::string roughnessTexture{};
    std::string metallicTexture{};
    std::string ambientOcclusionTexture{};
    std::string emissionTexture{};
    std::string heightTexture{};
    bool useNormalMap = false;
    bool useRoughnessMap = false;
    bool useMetallicMap = false;
    bool useAmbientOcclusionMap = false;
    bool useEmissionMap = false;
    bool useHeightMap = false;
    glm::vec2 tiling{ 1.0f, 1.0f };
    glm::vec2 offset{ 0.0f, 0.0f };
    glm::vec3 tint{ 1.0f, 1.0f, 1.0f };
    float roughness = 0.5f;
    float metallic = 0.0f;
    float ambientOcclusion = 1.0f;
    float emissionStrength = 0.0f;
    float opacity = 1.0f;
    MaterialBlendMode blendMode = MaterialBlendMode::Opaque;
    bool twoSided = false;
};
