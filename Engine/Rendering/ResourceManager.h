#pragma once

#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include "RenderTypes.h"

class ResourceManager
{
public:
    static const Mesh* LoadMesh(const std::string& path);
    static const Mesh* GetMesh(const std::string& path);

    static GLuint LoadTexture(const std::string& path);
    static GLuint LoadTexture(const std::string& path, bool srgb);
    static GLuint GetTexture(const std::string& path);
    static GLuint GetTexture(const std::string& path, bool srgb);
    static GLuint GetCubeLut(const std::string& path, int* sizeOut = nullptr);

    static void Clear();

private:
    struct TextureResource
    {
        GLuint id = 0;

        TextureResource() = default;
        explicit TextureResource(const GLuint textureId) : id(textureId) {}
        ~TextureResource()
        {
            Release();
        }

        TextureResource(const TextureResource&) = delete;
        TextureResource& operator=(const TextureResource&) = delete;

        TextureResource(TextureResource&& other) noexcept
        {
            *this = std::move(other);
        }

        TextureResource& operator=(TextureResource&& other) noexcept
        {
            if (this != &other)
            {
                Release();
                id = std::exchange(other.id, 0);
            }

            return *this;
        }

        void Release() noexcept
        {
            if (id != 0)
            {
                glDeleteTextures(1, &id);
                id = 0;
            }
        }
    };

    static std::string NormalizePath(const std::string& path);
    static MeshData CreateBuiltinCube();
    static MeshData CreateBuiltinPlane();
    static MeshData CreateBuiltinSphere();
    static MeshData CreateBuiltinCapsule();
    static Mesh UploadMesh(const MeshData& meshData);

    static std::unordered_map<std::string, Mesh> s_Meshes;
    static std::unordered_map<std::string, TextureResource> s_Textures;
    static std::unordered_set<std::string> s_FailedMeshes;
    static std::unordered_set<std::string> s_FailedTextures;
};
