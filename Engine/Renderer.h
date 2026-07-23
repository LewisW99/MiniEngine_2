#pragma once

#include <string>
#include "Components/LightComponent.h"
#include "Components/MaterialComponent.h"
#include "Components/MeshComponent.h"
#include "Components/ColliderComponent.h"
#include "Components/NavWaypointComponent.h"
#include "ECS/ComponentManager.h"
#include "ECS/EntityManager.h"
#include "Math/MathConversions.h"
#include "Rendering/Camera.h"
#include "Rendering/RenderTypes.h"
#include "Shader.h"
#include "TransformSystem.h"
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <utility>

class Renderer
{
public:
    enum class RenderProfile
    {
        Modern = 0,
        RetroPSX
    };

    enum class ViewMode
    {
        Lit = 0,
        Unlit,
        ReflectionsDebug,
        Wireframe,
        NormalsDebug
    };

    struct RenderStats
    {
        uint32_t drawCalls = 0;
        uint32_t triangleCount = 0;
        uint32_t submittedMeshCount = 0;
        uint32_t visibleMeshCount = 0;
        uint32_t textureBinds = 0;
        uint32_t materialSwitches = 0;
        int renderTargetWidth = 0;
        int renderTargetHeight = 0;
        bool gpuTimingAvailable = false;
        double gpuFrameTimeMs = 0.0;
        int liveFramebuffers = 0;
        int liveRenderbuffers = 0;
        int liveTextures = 0;
        int liveVertexArrays = 0;
        int liveBuffers = 0;
        int liveQueries = 0;
    };

    struct RetroRenderSettings
    {
        bool enabled = false;
        int internalWidth = 320;
        int internalHeight = 240;
        bool nearestTextureFiltering = true;
        bool disableMipmaps = true;
        bool vertexSnapping = false;
        bool affineTextureWarping = false;
        bool colorBanding = true;
        bool orderedDithering = true;
        bool distanceFog = false;
        float vertexSnapStrength = 1.0f;
        int colorLevels = 32;
        float fogStart = 12.0f;
        float fogEnd = 45.0f;
        glm::vec3 fogColor{ 0.18f, 0.18f, 0.2f };
    };

    ~Renderer();

    bool snapGridVisible = false;
    bool editorMode = false;
    bool collisionDebugVisible = false;
    bool collisionGroundedVisible = true;
    bool collisionVelocityVisible = true;
    bool navigationDebugVisible = true;
    bool lightGizmoVisible = true;
    bool postProcessingEnabled = true;
    float snapStep = 1.0f;
    float gamma = 2.2f;
    float exposure = 1.0f;
    float contrast = 1.0f;
    float saturation = 1.0f;
    bool vignette = true;
    float vignetteStrength = 0.25f;
    float chromaticAberration = 0.0f;
    ViewMode viewMode = ViewMode::Lit;
    RenderProfile renderProfile = RenderProfile::Modern;
    RetroRenderSettings retroSettings{};

    void Init();
    void Shutdown();
    void RenderToTexture(const EntityManager& entities,
        const ComponentManager& comps,
        const Camera& cam,
        int width,
        int height,
        Entity selectedEntity);
    void RenderToScreen(const EntityManager& entities,
        const ComponentManager& comps,
        const Camera& cam,
        int width,
        int height);
    void DrawRenderable(const TransformComponent& transform,
        const MeshComponent& mesh,
        const MaterialComponent* material);

    GLuint GetSceneTextureID() const { return m_SceneTexture.id; }
    const RenderStats& GetStats() const { return m_Stats; }

private:
    struct UniformLocations
    {
        GLint model = -1;
        GLint viewProj = -1;
        GLint albedo = -1;
        GLint tint = -1;
        GLint specular = -1;
        GLint shininess = -1;
        GLint lightDir = -1;
        GLint lightColor = -1;
        GLint cameraPos = -1;
        GLint useTexture = -1;
        GLint albedoTexture = -1;
        GLint materialTiling = -1;
        GLint materialOffset = -1;
        GLint opacity = -1;
        GLint renderMode = -1;
        GLint retroEnabled = -1;
        GLint vertexSnapping = -1;
        GLint vertexSnapStrength = -1;
        GLint internalResolution = -1;
        GLint colorBanding = -1;
        GLint orderedDithering = -1;
        GLint colorLevels = -1;
        GLint distanceFog = -1;
        GLint fogStart = -1;
        GLint fogEnd = -1;
        GLint fogColor = -1;
    };

    struct PostUniformLocations
    {
        GLint sceneTexture = -1;
        GLint gamma = -1;
        GLint exposure = -1;
        GLint contrast = -1;
        GLint saturation = -1;
        GLint vignette = -1;
        GLint vignetteStrength = -1;
        GLint chromaticAberration = -1;
        GLint retroEnabled = -1;
        GLint colorBanding = -1;
        GLint orderedDithering = -1;
        GLint colorLevels = -1;
    };

    struct DebugUniformLocations
    {
        GLint model = -1;
        GLint viewProj = -1;
        GLint color = -1;
    };

    struct ParticleUniformLocations
    {
        GLint viewProj = -1;
    };

    struct PostProcessSettings
    {
        bool enabled = true;
        float gamma = 2.2f;
        float exposure = 1.0f;
        float contrast = 1.0f;
        float saturation = 1.0f;
        bool vignette = true;
        float vignetteStrength = 0.25f;
        float chromaticAberration = 0.0f;
    };

    struct LightState
    {
        glm::vec3 direction{ 0.0f, -1.0f, 0.0f };
        glm::vec3 color{ 1.0f, 1.0f, 1.0f };
    };

    struct GLFramebuffer
    {
        GLuint id = 0;
        ~GLFramebuffer() { Release(); }
        GLFramebuffer() = default;
        GLFramebuffer(const GLFramebuffer&) = delete;
        GLFramebuffer& operator=(const GLFramebuffer&) = delete;
        GLFramebuffer(GLFramebuffer&& other) noexcept { *this = std::move(other); }
        GLFramebuffer& operator=(GLFramebuffer&& other) noexcept
        {
            if (this != &other)
            {
                Release();
                id = std::exchange(other.id, 0);
            }
            return *this;
        }
        void Ensure()
        {
            if (id == 0)
            {
                glGenFramebuffers(1, &id);
#ifdef _DEBUG
                if (id != 0) { ++s_LiveCount; }
#endif
            }
        }
        void Release() noexcept
        {
            if (id != 0)
            {
                glDeleteFramebuffers(1, &id);
                id = 0;
#ifdef _DEBUG
                --s_LiveCount;
#endif
            }
        }
#ifdef _DEBUG
        static int LiveCount() { return s_LiveCount; }
        inline static int s_LiveCount = 0;
#endif
        operator GLuint() const { return id; }
    };

    struct GLRenderbuffer
    {
        GLuint id = 0;
        ~GLRenderbuffer() { Release(); }
        GLRenderbuffer() = default;
        GLRenderbuffer(const GLRenderbuffer&) = delete;
        GLRenderbuffer& operator=(const GLRenderbuffer&) = delete;
        GLRenderbuffer(GLRenderbuffer&& other) noexcept { *this = std::move(other); }
        GLRenderbuffer& operator=(GLRenderbuffer&& other) noexcept
        {
            if (this != &other)
            {
                Release();
                id = std::exchange(other.id, 0);
            }
            return *this;
        }
        void Ensure()
        {
            if (id == 0)
            {
                glGenRenderbuffers(1, &id);
#ifdef _DEBUG
                if (id != 0) { ++s_LiveCount; }
#endif
            }
        }
        void Release() noexcept
        {
            if (id != 0)
            {
                glDeleteRenderbuffers(1, &id);
                id = 0;
#ifdef _DEBUG
                --s_LiveCount;
#endif
            }
        }
#ifdef _DEBUG
        static int LiveCount() { return s_LiveCount; }
        inline static int s_LiveCount = 0;
#endif
        operator GLuint() const { return id; }
    };

    struct GLTexture
    {
        GLuint id = 0;
        ~GLTexture() { Release(); }
        GLTexture() = default;
        GLTexture(const GLTexture&) = delete;
        GLTexture& operator=(const GLTexture&) = delete;
        GLTexture(GLTexture&& other) noexcept { *this = std::move(other); }
        GLTexture& operator=(GLTexture&& other) noexcept
        {
            if (this != &other)
            {
                Release();
                id = std::exchange(other.id, 0);
            }
            return *this;
        }
        void Ensure()
        {
            if (id == 0)
            {
                glGenTextures(1, &id);
#ifdef _DEBUG
                if (id != 0) { ++s_LiveCount; }
#endif
            }
        }
        void Release() noexcept
        {
            if (id != 0)
            {
                glDeleteTextures(1, &id);
                id = 0;
#ifdef _DEBUG
                --s_LiveCount;
#endif
            }
        }
#ifdef _DEBUG
        static int LiveCount() { return s_LiveCount; }
        inline static int s_LiveCount = 0;
#endif
        operator GLuint() const { return id; }
    };

    struct GLVertexArray
    {
        GLuint id = 0;
        ~GLVertexArray() { Release(); }
        GLVertexArray() = default;
        GLVertexArray(const GLVertexArray&) = delete;
        GLVertexArray& operator=(const GLVertexArray&) = delete;
        GLVertexArray(GLVertexArray&& other) noexcept { *this = std::move(other); }
        GLVertexArray& operator=(GLVertexArray&& other) noexcept
        {
            if (this != &other)
            {
                Release();
                id = std::exchange(other.id, 0);
            }
            return *this;
        }
        void Ensure()
        {
            if (id == 0)
            {
                glGenVertexArrays(1, &id);
#ifdef _DEBUG
                if (id != 0) { ++s_LiveCount; }
#endif
            }
        }
        void Release() noexcept
        {
            if (id != 0)
            {
                glDeleteVertexArrays(1, &id);
                id = 0;
#ifdef _DEBUG
                --s_LiveCount;
#endif
            }
        }
#ifdef _DEBUG
        static int LiveCount() { return s_LiveCount; }
        inline static int s_LiveCount = 0;
#endif
        operator GLuint() const { return id; }
    };

    struct GLBuffer
    {
        GLuint id = 0;
        ~GLBuffer() { Release(); }
        GLBuffer() = default;
        GLBuffer(const GLBuffer&) = delete;
        GLBuffer& operator=(const GLBuffer&) = delete;
        GLBuffer(GLBuffer&& other) noexcept { *this = std::move(other); }
        GLBuffer& operator=(GLBuffer&& other) noexcept
        {
            if (this != &other)
            {
                Release();
                id = std::exchange(other.id, 0);
            }
            return *this;
        }
        void Ensure()
        {
            if (id == 0)
            {
                glGenBuffers(1, &id);
#ifdef _DEBUG
                if (id != 0) { ++s_LiveCount; }
#endif
            }
        }
        void Release() noexcept
        {
            if (id != 0)
            {
                glDeleteBuffers(1, &id);
                id = 0;
#ifdef _DEBUG
                --s_LiveCount;
#endif
            }
        }
#ifdef _DEBUG
        static int LiveCount() { return s_LiveCount; }
        inline static int s_LiveCount = 0;
#endif
        operator GLuint() const { return id; }
    };

    struct GLQuery
    {
        GLuint id = 0;
        ~GLQuery() { Release(); }
        GLQuery() = default;
        GLQuery(const GLQuery&) = delete;
        GLQuery& operator=(const GLQuery&) = delete;
        GLQuery(GLQuery&& other) noexcept { *this = std::move(other); }
        GLQuery& operator=(GLQuery&& other) noexcept
        {
            if (this != &other)
            {
                Release();
                id = std::exchange(other.id, 0);
            }
            return *this;
        }
        void Ensure()
        {
            if (id == 0)
            {
                glGenQueries(1, &id);
#ifdef _DEBUG
                if (id != 0) { ++s_LiveCount; }
#endif
            }
        }
        void Release() noexcept
        {
            if (id != 0)
            {
                glDeleteQueries(1, &id);
                id = 0;
#ifdef _DEBUG
                --s_LiveCount;
#endif
            }
        }
#ifdef _DEBUG
        static int LiveCount() { return s_LiveCount; }
        inline static int s_LiveCount = 0;
#endif
        operator GLuint() const { return id; }
    };

    struct MaterialSignature
    {
        bool valid = false;
        bool useTexture = false;
        GLuint textureId = 0;
        glm::vec3 albedo{ 0.0f, 0.0f, 0.0f };
        glm::vec3 tint{ 1.0f, 1.0f, 1.0f };
        glm::vec2 tiling{ 1.0f, 1.0f };
        glm::vec2 offset{ 0.0f, 0.0f };
        float specular = 0.0f;
        float shininess = 0.0f;
        float opacity = 1.0f;
        ViewMode viewMode = ViewMode::Lit;
    };

    Shader shader;
    Shader debugShader;
    Shader postShader;
    Shader particleShader;
    UniformLocations uniforms{};
    DebugUniformLocations debugUniforms{};
    ParticleUniformLocations particleUniforms{};
    PostUniformLocations postUniforms{};
    GLFramebuffer m_FBO;
    GLTexture m_SceneTexture;
    GLRenderbuffer m_RBO;
    GLFramebuffer m_RetroFBO;
    GLTexture m_RetroTexture;
    GLRenderbuffer m_RetroRBO;
    GLuint m_CurrentTexture = 0;
    GLuint m_ActiveFramebuffer = 0;
    GLVertexArray m_PostQuadVao;
    GLBuffer m_PostQuadVbo;
    GLVertexArray m_GridVao;
    GLBuffer m_GridVbo;
    GLVertexArray m_ParticleVao;
    GLBuffer m_ParticleVbo;
    GLQuery m_GpuFrameQuery;
    glm::mat4 m_CurrentViewProj{ 1.0f };
    RenderStats m_Stats{};
    PostProcessSettings m_ResolvedPost{};
    MaterialSignature m_CurrentMaterialSignature{};
    int m_FramebufferWidth = 0;
    int m_FramebufferHeight = 0;
    int m_RetroWidth = 0;
    int m_RetroHeight = 0;
    bool m_IsInitialized = false;
    bool m_GpuTimingSupported = false;
    bool m_GpuQueryActive = false;
    bool m_GpuQueryPending = false;
    double m_LastGpuFrameTimeMs = 0.0;

    void EnsureFramebufferSize(int width, int height);
    void EnsureRetroFramebufferSize(int width, int height);
    void BeginFrame(GLuint framebuffer, int width, int height);
    void SetupCamera(const Camera& cam, bool drawEditorGrid);
    void ResolvePostProcessVolumes(const EntityManager& entities, const ComponentManager& comps, const Camera& cam);
    void DrawEditorGrid(const Camera& cam);
    void SetupLighting(const EntityManager& entities, const ComponentManager& comps, const Camera& cam);
    void RenderScene(const EntityManager& entities, const ComponentManager& comps, Entity selectedEntity = {}, bool drawDebugOverlays = true);
    void DrawEditorDebugOverlays(const EntityManager& entities, const ComponentManager& comps, const Camera& cam, Entity selectedEntity, GLuint framebuffer, int width, int height);
    void DrawPhysicsDebug(const EntityManager& entities, const ComponentManager& comps, Entity selectedEntity, const glm::mat4& viewProj);
    void DrawNavigationDebug(const EntityManager& entities, const ComponentManager& comps, Entity selectedEntity, const glm::mat4& viewProj);
    void DrawLightDebug(const EntityManager& entities, const ComponentManager& comps, Entity selectedEntity, const glm::mat4& viewProj);
    void DrawParticleEffects(const EntityManager& entities, const ComponentManager& comps, const glm::mat4& viewProj);
    void PresentToScreen(int width, int height);
    void EndFrame();
    void BeginGpuFrameTiming();
    void EndGpuFrameTiming();
    bool IsRetroActive() const;
    bool IsMaterialSwitch(const MaterialComponent& material, bool usingTexture, GLuint textureId) const;
    void StoreMaterialSignature(const MaterialComponent& material, bool usingTexture, GLuint textureId);
    LightState ResolveLight(const EntityManager& entities, const ComponentManager& comps) const;
    static glm::mat4 BuildModelMatrix(const TransformComponent& transform);
    static MaterialComponent DefaultMaterial();
};
