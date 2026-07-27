#include "pch.h"
#include "ResourceManager.h"

#include <cstddef>
#include <cstdint>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <vector>
#include <glm/geometric.hpp>
#include "../AssetDatabase/AssetImporter.h"
#include "../ProjectContext.h"
#include "PostProcessPipeline.h"

std::unordered_map<std::string, Mesh> ResourceManager::s_Meshes;
std::unordered_map<std::string, ResourceManager::TextureResource> ResourceManager::s_Textures;
std::unordered_set<std::string> ResourceManager::s_FailedMeshes;
std::unordered_set<std::string> ResourceManager::s_FailedTextures;

const Mesh* ResourceManager::LoadMesh(const std::string& path)
{
    const std::string key = NormalizePath(path);
    if (const auto failed = s_FailedMeshes.find(key); failed != s_FailedMeshes.end())
    {
        return nullptr;
    }

    if (const auto it = s_Meshes.find(key); it != s_Meshes.end())
    {
        return &it->second;
    }

    MeshData meshData;
    if (key == "builtin://cube")
    {
        meshData = CreateBuiltinCube();
    }
    else if (key == "builtin://plane")
    {
        meshData = CreateBuiltinPlane();
    }
    else if (key == "builtin://sphere")
    {
        meshData = CreateBuiltinSphere();
    }
    else if (key == "builtin://capsule")
    {
        meshData = CreateBuiltinCapsule();
    }
    else
    {
        meshData = AssetImporter::ImportModel(key);
    }

    if (!meshData.IsValid())
    {
        if (key.rfind("builtin://", 0) == 0)
        {
            std::cerr << "[ResourceManager] Failed to create builtin mesh: " << key << "\n";
        }
        else
        {
            std::cerr << "[ResourceManager] Failed to load mesh resource: " << key;
            if (!AssetImporter::GetLastError().empty())
            {
                std::cerr << " | " << AssetImporter::GetLastError();
            }
            std::cerr << "\n";
        }

        s_FailedMeshes.insert(key);
        return nullptr;
    }

    auto [it, inserted] = s_Meshes.emplace(key, UploadMesh(meshData));
    if (!inserted || !it->second.IsValid())
    {
        std::cerr << "[ResourceManager] Failed to upload mesh resource: " << key << "\n";
        s_FailedMeshes.insert(key);
        return nullptr;
    }

    s_FailedMeshes.erase(key);
    return &it->second;
}

const Mesh* ResourceManager::GetMesh(const std::string& path)
{
    const std::string key = NormalizePath(path);
    if (const auto it = s_Meshes.find(key); it != s_Meshes.end())
    {
        return &it->second;
    }

    return LoadMesh(key);
}

GLuint ResourceManager::LoadTexture(const std::string& path)
{
    return LoadTexture(path, false);
}

GLuint ResourceManager::LoadTexture(const std::string& path, const bool srgb)
{
    const std::string sourceKey = NormalizePath(path);
    if (sourceKey.empty()) return 0;
    const std::string cacheKey = sourceKey + (srgb ? "|srgb" : "|linear");
    if (const auto it = s_Textures.find(cacheKey); it != s_Textures.end()) return it->second.id;
    if (s_FailedTextures.contains(cacheKey)) return 0;
    const ImportedTexture texture = AssetImporter::LoadTextureData(sourceKey, true);
    if (!texture.IsValid()) { s_FailedTextures.insert(cacheKey); return 0; }
    GLuint textureId = 0; glGenTextures(1, &textureId); glBindTexture(GL_TEXTURE_2D, textureId);
    const GLenum format = texture.channels == 4 ? GL_RGBA : GL_RGB;
    const GLint internalFormat = srgb ? (texture.channels == 4 ? GL_SRGB8_ALPHA8 : GL_SRGB8) : static_cast<GLint>(format);
    glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, texture.width, texture.height, 0, format, GL_UNSIGNED_BYTE, texture.pixels.data());
    glGenerateMipmap(GL_TEXTURE_2D); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); glBindTexture(GL_TEXTURE_2D, 0);
    s_Textures.emplace(cacheKey, TextureResource{textureId}); return textureId;
}

GLuint ResourceManager::GetTexture(const std::string& path)
{
    return GetTexture(path, false);
}

GLuint ResourceManager::GetTexture(const std::string& path, const bool srgb)
{
    const std::string sourceKey = NormalizePath(path); const std::string cacheKey = sourceKey + (srgb ? "|srgb" : "|linear");
    if (const auto it = s_Textures.find(cacheKey); it != s_Textures.end()) return it->second.id;
    return LoadTexture(sourceKey, srgb);
}

GLuint ResourceManager::GetCubeLut(const std::string& path, int* const sizeOut)
{
    if (sizeOut != nullptr) *sizeOut = 0;
    const std::string sourceKey = NormalizePath(path);
    if (sourceKey.empty()) return 0;
    const std::string cacheKey = sourceKey + "|cube-lut";
    if (const auto it = s_Textures.find(cacheKey); it != s_Textures.end())
    {
        if (sizeOut != nullptr)
        {
            glBindTexture(GL_TEXTURE_2D, it->second.id);
            GLint width = 0; glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &width);
            glBindTexture(GL_TEXTURE_2D, 0);
            *sizeOut = static_cast<int>(std::lround(std::sqrt(static_cast<double>(width))));
        }
        return it->second.id;
    }
    auto loaded = PostProcessPipeline::LoadCubeLut(sourceKey);
    if (!loaded)
    {
        std::cerr << "[ResourceManager] " << loaded.Error().message << "\n";
        return 0;
    }
    const CubeLut& lut = loaded.Value();
    GLuint textureId = 0; glGenTextures(1, &textureId); glBindTexture(GL_TEXTURE_2D, textureId);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB16F, lut.size * lut.size, lut.size, 0, GL_RGB, GL_FLOAT, lut.values.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0); s_Textures.emplace(cacheKey, TextureResource{ textureId });
    if (sizeOut != nullptr) *sizeOut = lut.size;
    return textureId;
}

void ResourceManager::Clear()
{
    for (auto& [path, mesh] : s_Meshes)
    {
        mesh.Release();
    }
    s_Meshes.clear();
    s_FailedMeshes.clear();
    s_FailedTextures.clear();

    for (auto& [path, texture] : s_Textures)
    {
        texture.Release();
    }
    s_Textures.clear();
}

std::string ResourceManager::NormalizePath(const std::string& path)
{
    if (path.empty())
    {
        return "builtin://cube";
    }

    if (path.rfind("builtin://", 0) == 0)
    {
        return path;
    }

    std::filesystem::path resolvedPath(path);
    if (!resolvedPath.is_absolute())
    {
        resolvedPath = ProjectContext::ResolveAssetPath(resolvedPath);
    }

    std::error_code ec;
    const auto canonicalPath = std::filesystem::weakly_canonical(resolvedPath, ec);
    return ec ? resolvedPath.lexically_normal().generic_string() : canonicalPath.generic_string();
}

MeshData ResourceManager::CreateBuiltinCube()
{
    MeshData mesh;
    mesh.vertices = {
        {{ 0.5f, -0.5f, -0.5f }, { 1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f }},
        {{ 0.5f,  0.5f, -0.5f }, { 1.0f, 0.0f, 0.0f }, { 1.0f, 0.0f }},
        {{ 0.5f,  0.5f,  0.5f }, { 1.0f, 0.0f, 0.0f }, { 1.0f, 1.0f }},
        {{ 0.5f, -0.5f,  0.5f }, { 1.0f, 0.0f, 0.0f }, { 0.0f, 1.0f }},

        {{ -0.5f, -0.5f,  0.5f }, { -1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f }},
        {{ -0.5f,  0.5f,  0.5f }, { -1.0f, 0.0f, 0.0f }, { 1.0f, 0.0f }},
        {{ -0.5f,  0.5f, -0.5f }, { -1.0f, 0.0f, 0.0f }, { 1.0f, 1.0f }},
        {{ -0.5f, -0.5f, -0.5f }, { -1.0f, 0.0f, 0.0f }, { 0.0f, 1.0f }},

        {{ -0.5f,  0.5f, -0.5f }, { 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f }},
        {{ -0.5f,  0.5f,  0.5f }, { 0.0f, 1.0f, 0.0f }, { 0.0f, 1.0f }},
        {{ 0.5f,  0.5f,  0.5f }, { 0.0f, 1.0f, 0.0f }, { 1.0f, 1.0f }},
        {{ 0.5f,  0.5f, -0.5f }, { 0.0f, 1.0f, 0.0f }, { 1.0f, 0.0f }},

        {{ -0.5f, -0.5f,  0.5f }, { 0.0f, -1.0f, 0.0f }, { 0.0f, 0.0f }},
        {{ -0.5f, -0.5f, -0.5f }, { 0.0f, -1.0f, 0.0f }, { 0.0f, 1.0f }},
        {{ 0.5f, -0.5f, -0.5f }, { 0.0f, -1.0f, 0.0f }, { 1.0f, 1.0f }},
        {{ 0.5f, -0.5f,  0.5f }, { 0.0f, -1.0f, 0.0f }, { 1.0f, 0.0f }},

        {{ -0.5f, -0.5f,  0.5f }, { 0.0f, 0.0f, 1.0f }, { 0.0f, 0.0f }},
        {{ 0.5f, -0.5f,  0.5f }, { 0.0f, 0.0f, 1.0f }, { 1.0f, 0.0f }},
        {{ 0.5f,  0.5f,  0.5f }, { 0.0f, 0.0f, 1.0f }, { 1.0f, 1.0f }},
        {{ -0.5f,  0.5f,  0.5f }, { 0.0f, 0.0f, 1.0f }, { 0.0f, 1.0f }},

        {{ 0.5f, -0.5f, -0.5f }, { 0.0f, 0.0f, -1.0f }, { 0.0f, 0.0f }},
        {{ -0.5f, -0.5f, -0.5f }, { 0.0f, 0.0f, -1.0f }, { 1.0f, 0.0f }},
        {{ -0.5f,  0.5f, -0.5f }, { 0.0f, 0.0f, -1.0f }, { 1.0f, 1.0f }},
        {{ 0.5f,  0.5f, -0.5f }, { 0.0f, 0.0f, -1.0f }, { 0.0f, 1.0f }}
    };

    mesh.indices = {
        0, 1, 2, 2, 3, 0,
        4, 5, 6, 6, 7, 4,
        8, 9, 10, 10, 11, 8,
        12, 13, 14, 14, 15, 12,
        16, 17, 18, 18, 19, 16,
        20, 21, 22, 22, 23, 20
    };

    return mesh;
}

MeshData ResourceManager::CreateBuiltinPlane()
{
    MeshData mesh;
    mesh.vertices = {
        {{ -0.5f, 0.0f, -0.5f }, { 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f }},
        {{  0.5f, 0.0f, -0.5f }, { 0.0f, 1.0f, 0.0f }, { 1.0f, 0.0f }},
        {{  0.5f, 0.0f,  0.5f }, { 0.0f, 1.0f, 0.0f }, { 1.0f, 1.0f }},
        {{ -0.5f, 0.0f,  0.5f }, { 0.0f, 1.0f, 0.0f }, { 0.0f, 1.0f }}
    };
    mesh.indices = { 0, 1, 2, 2, 3, 0 };
    return mesh;
}

MeshData ResourceManager::CreateBuiltinSphere()
{
    constexpr int segments = 24;
    constexpr int rings = 12;
    constexpr float radius = 0.5f;
    constexpr float pi = 3.14159265358979323846f;

    MeshData mesh;
    mesh.vertices.reserve((segments + 1) * (rings + 1));
    mesh.indices.reserve(segments * rings * 6);

    for (int ring = 0; ring <= rings; ++ring)
    {
        const float v = static_cast<float>(ring) / static_cast<float>(rings);
        const float phi = v * pi;
        const float y = std::cos(phi);
        const float radial = std::sin(phi);

        for (int segment = 0; segment <= segments; ++segment)
        {
            const float u = static_cast<float>(segment) / static_cast<float>(segments);
            const float theta = u * pi * 2.0f;
            const glm::vec3 normal{
                radial * std::cos(theta),
                y,
                radial * std::sin(theta)
            };
            mesh.vertices.push_back({
                normal * radius,
                normal,
                { u, v }
                });
        }
    }

    for (int ring = 0; ring < rings; ++ring)
    {
        for (int segment = 0; segment < segments; ++segment)
        {
            const std::uint32_t a = static_cast<std::uint32_t>(ring * (segments + 1) + segment);
            const std::uint32_t b = a + static_cast<std::uint32_t>(segments + 1);
            mesh.indices.insert(mesh.indices.end(), { a, b, a + 1, a + 1, b, b + 1 });
        }
    }

    return mesh;
}

MeshData ResourceManager::CreateBuiltinCapsule()
{
    constexpr int segments = 24;
    constexpr int hemisphereRings = 6;
    constexpr float radius = 0.35f;
    constexpr float halfHeight = 0.45f;
    constexpr float pi = 3.14159265358979323846f;

    struct ProfileRing
    {
        float y = 0.0f;
        float radius = 0.0f;
        float centerY = 0.0f;
    };

    std::vector<ProfileRing> profile;
    profile.reserve(hemisphereRings * 2 + 2);
    for (int ring = 0; ring <= hemisphereRings; ++ring)
    {
        const float t = static_cast<float>(ring) / static_cast<float>(hemisphereRings);
        const float angle = -pi * 0.5f + t * (pi * 0.5f);
        profile.push_back({
            -halfHeight + std::sin(angle) * radius,
            std::cos(angle) * radius,
            -halfHeight
            });
    }
    for (int ring = 1; ring <= hemisphereRings; ++ring)
    {
        const float t = static_cast<float>(ring) / static_cast<float>(hemisphereRings);
        const float angle = t * (pi * 0.5f);
        profile.push_back({
            halfHeight + std::sin(angle) * radius,
            std::cos(angle) * radius,
            halfHeight
            });
    }

    MeshData mesh;
    mesh.vertices.reserve(profile.size() * (segments + 1));
    mesh.indices.reserve((profile.size() - 1) * segments * 6);

    for (std::size_t ring = 0; ring < profile.size(); ++ring)
    {
        const ProfileRing& profileRing = profile[ring];
        const float v = profile.size() > 1
            ? static_cast<float>(ring) / static_cast<float>(profile.size() - 1)
            : 0.0f;
        for (int segment = 0; segment <= segments; ++segment)
        {
            const float u = static_cast<float>(segment) / static_cast<float>(segments);
            const float theta = u * pi * 2.0f;
            const glm::vec3 position{
                profileRing.radius * std::cos(theta),
                profileRing.y,
                profileRing.radius * std::sin(theta)
            };
            glm::vec3 normal{
                position.x,
                position.y - profileRing.centerY,
                position.z
            };
            if (glm::length(normal) <= 0.0001f)
            {
                normal = glm::vec3(0.0f, profileRing.y < 0.0f ? -1.0f : 1.0f, 0.0f);
            }
            else
            {
                normal = glm::normalize(normal);
            }

            mesh.vertices.push_back({
                position,
                normal,
                { u, v }
                });
        }
    }

    for (std::size_t ring = 0; ring + 1 < profile.size(); ++ring)
    {
        for (int segment = 0; segment < segments; ++segment)
        {
            const std::uint32_t a = static_cast<std::uint32_t>(ring * (segments + 1) + segment);
            const std::uint32_t b = a + static_cast<std::uint32_t>(segments + 1);
            mesh.indices.insert(mesh.indices.end(), { a, b, a + 1, a + 1, b, b + 1 });
        }
    }

    return mesh;
}

Mesh ResourceManager::UploadMesh(const MeshData& meshData)
{
    Mesh mesh;
    mesh.indexCount = static_cast<GLsizei>(meshData.indices.size());

    glGenVertexArrays(1, &mesh.vao);
    glGenBuffers(1, &mesh.vbo);
    glGenBuffers(1, &mesh.ebo);

    glBindVertexArray(mesh.vao);

    glBindBuffer(GL_ARRAY_BUFFER, mesh.vbo);
    glBufferData(GL_ARRAY_BUFFER,
        static_cast<GLsizeiptr>(meshData.vertices.size() * sizeof(Vertex)),
        meshData.vertices.data(),
        GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, mesh.ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,
        static_cast<GLsizeiptr>(meshData.indices.size() * sizeof(std::uint32_t)),
        meshData.indices.data(),
        GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, position)));
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, normal)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, uv)));
    glEnableVertexAttribArray(2);
    glVertexAttribIPointer(3, 4, GL_INT, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, boneIndices)));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(4, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, boneWeights)));
    glEnableVertexAttribArray(4);

    mesh.boneNames = meshData.boneNames;
    mesh.inverseBindPoses = meshData.inverseBindPoses;

    glBindVertexArray(0);
    return mesh;
}
