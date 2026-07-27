#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>
#include <GL/glew.h>
#include <glm/glm.hpp>

struct Vertex
{
    glm::vec3 position{ 0.0f, 0.0f, 0.0f };
    glm::vec3 normal{ 0.0f, 1.0f, 0.0f };
    glm::vec2 uv{ 0.0f, 0.0f };
    glm::ivec4 boneIndices{ -1, -1, -1, -1 };
    glm::vec4 boneWeights{ 0.0f, 0.0f, 0.0f, 0.0f };
};

struct MeshData
{
    struct SubMesh
    {
        std::uint32_t indexOffset = 0;
        std::uint32_t indexCount = 0;
        std::uint32_t materialIndex = 0;
        std::string name;
    };

    std::vector<Vertex> vertices;
    std::vector<std::uint32_t> indices;
    std::vector<SubMesh> subMeshes;
    std::vector<std::string> boneNames;
    std::vector<glm::mat4> inverseBindPoses;

    bool IsValid() const
    {
        return !vertices.empty() && !indices.empty();
    }
};

struct Mesh
{
    GLuint vao = 0;
    GLuint vbo = 0;
    GLuint ebo = 0;
    GLsizei indexCount = 0;
    std::vector<std::string> boneNames;
    std::vector<glm::mat4> inverseBindPoses;

    Mesh() = default;
    ~Mesh()
    {
        Release();
    }

    Mesh(const Mesh&) = delete;
    Mesh& operator=(const Mesh&) = delete;

    Mesh(Mesh&& other) noexcept
    {
        *this = std::move(other);
    }

    Mesh& operator=(Mesh&& other) noexcept
    {
        if (this != &other)
        {
            Release();
            vao = std::exchange(other.vao, 0);
            vbo = std::exchange(other.vbo, 0);
            ebo = std::exchange(other.ebo, 0);
            indexCount = std::exchange(other.indexCount, 0);
            boneNames = std::move(other.boneNames);
            inverseBindPoses = std::move(other.inverseBindPoses);
        }

        return *this;
    }

    bool IsValid() const
    {
        return vao != 0 && indexCount > 0;
    }

    void Release() noexcept
    {
        if (ebo != 0)
        {
            glDeleteBuffers(1, &ebo);
            ebo = 0;
        }

        if (vbo != 0)
        {
            glDeleteBuffers(1, &vbo);
            vbo = 0;
        }

        if (vao != 0)
        {
            glDeleteVertexArrays(1, &vao);
            vao = 0;
        }

        indexCount = 0;
    }
};
