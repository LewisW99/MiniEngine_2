#pragma once

#include <algorithm>
#include <string>
#include "Components/AnimationComponent.h"
#include "Components/LightComponent.h"
#include "Components/MaterialComponent.h"
#include "Components/MeshComponent.h"
#include "Components/StaticSceneComponent.h"
#include "Components/ColliderComponent.h"
#include "Components/NavWaypointComponent.h"
#include "ECS/ComponentManager.h"
#include "ECS/EntityManager.h"
#include "Math/MathConversions.h"
#include "Rendering/Camera.h"
#include "Rendering/RenderTypes.h"
#include "Rendering/RenderFoundation.h"
#include "Rendering/RenderProfileAsset.h"
#include "Rendering/PostProcessPipeline.h"
#include "Lighting/RuntimeLighting.h"
#include "Shader.h"
#include "TransformSystem.h"
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <utility>
#include <unordered_map>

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
        NormalsDebug,
        OverdrawDebug,
        VertexDensityDebug,
        TextureResolutionDebug,
        ColorBandDebug
    };

    struct RenderStats
    {
        uint32_t drawCalls = 0;
        uint32_t triangleCount = 0;
        uint32_t submittedMeshCount = 0;
        uint32_t visibleMeshCount = 0;
        uint32_t textureBinds = 0;
        uint32_t materialSwitches = 0;
        uint32_t stateChanges = 0;
        uint32_t consideredLights = 0;
        uint32_t selectedLights = 0;
        uint32_t rangeCulledLights = 0;
        uint32_t frustumCulledLights = 0;
        uint32_t budgetCulledLights = 0;
        uint32_t shadowAtlasSlices = 0;
        std::uint64_t uploadBytes = 0;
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
        bool flatShading = false;
        float vertexSnapStrength = 1.0f;
        int colorLevels = 32;
        int ditherMatrix = 4;
        int shadingModel = 0;
        int upscaleMode = 1;
        int textureResolutionLimit = 256;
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
        const MaterialComponent* material,
        const StaticSceneComponent* staticScene = nullptr,
        const AnimationComponent* animation = nullptr);

    GLuint GetSceneTextureID() const { return m_SceneTexture.id; }
    const RenderStats& GetStats() const { return m_Stats; }
    const RenderDeviceCapabilities& GetCapabilities() const { return m_Capabilities; }
    const RenderGraph& GetRenderGraph() const { return m_RenderGraph; }
    const RenderFrameSnapshot& GetFrameSnapshot() const { return m_FrameSnapshot; }
    bool ApplyRenderProfile(const RenderProfileAsset& profile, std::string* errorOut = nullptr);
    const RenderProfileAsset& GetActiveRenderProfile() const { return m_ActiveRenderProfile; }
    void SetDynamicResolutionScale(float scale) { m_ActiveRenderProfile.internalResolutionScale = std::clamp(scale, 0.25f, 2.0f); }
    void SetParticleBudget(std::size_t count) { m_ParticleBudget = std::max<std::size_t>(1, count); }
    const RuntimeLightingFrame& GetLightingFrame() const { return m_LightingFrame; }
    const std::vector<PostProcessPass>& GetPostProcessPasses() const { return m_PostProcessPasses; }
    const ResolvedPostProcess& GetResolvedPostProcess() const { return m_ResolvedPost; }
    GLuint GetShadowAtlasTextureID() const { return m_ShadowAtlasTexture.id; }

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
        GLint lightCount = -1;
        GLint lightPositionType = -1;
        GLint lightDirectionRange = -1;
        GLint lightColorIntensity = -1;
        GLint lightSpotAngles = -1;
        GLint ambientColor = -1;
        GLint cameraPos = -1;
        GLint useTexture = -1;
        GLint albedoTexture = -1;
        GLint normalTexture = -1;
        GLint roughnessTexture = -1;
        GLint metallicTexture = -1;
        GLint ambientOcclusionTexture = -1;
        GLint emissionTexture = -1;
        GLint environmentTexture = -1;
        GLint useEnvironmentMap = -1;
        GLint useNormalMap = -1;
        GLint useRoughnessMap = -1;
        GLint useMetallicMap = -1;
        GLint useAmbientOcclusionMap = -1;
        GLint useEmissionMap = -1;
        GLint roughness = -1;
        GLint metallic = -1;
        GLint ambientOcclusion = -1;
        GLint emissionStrength = -1;
        GLint blendMode = -1;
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
        GLint affineWarp = -1;
        GLint ditherMatrix = -1;
        GLint shadingModel = -1;
        GLint flatShading = -1;
        GLint useLightmap = -1;
        GLint lightmapTexture = -1;
        GLint lightmapUvScale = -1;
        GLint lightmapUvOffset = -1;
        GLint bakedLighting = -1;
        GLint shadowAtlas = -1;
        GLint shadowCount = -1;
        GLint shadowMatrices = -1;
        GLint shadowRects = -1;
        GLint shadowMeta = -1;
        GLint skinningEnabled = -1;
        GLint bones = -1;
        GLint shadowFilter = -1;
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
        GLint toneMapping = -1;
        GLint bloomEnabled = -1;
        GLint bloomIntensity = -1;
        GLint bloomThreshold = -1;
        GLint bloomSoftKnee = -1;
        GLint bloomLevels = -1;
        GLint fxaa = -1;
        GLint inverseResolution = -1;
        GLint lutTexture = -1;
        GLint useLut = -1;
        GLint lutIntensity = -1;
        GLint lutSize = -1;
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

    struct ShadowUniformLocations
    {
        GLint model = -1;
        GLint lightViewProj = -1;
        GLint skinningEnabled = -1;
        GLint bones = -1;
    };

    using PostProcessSettings = ResolvedPostProcess;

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
        float roughness = 0.5f;
        float metallic = 0.0f;
        float ambientOcclusion = 1.0f;
        float emissionStrength = 0.0f;
        float opacity = 1.0f;
        MaterialBlendMode blendMode = MaterialBlendMode::Opaque;
        bool twoSided = false;
        std::string normalTexture;
        std::string roughnessTexture;
        std::string metallicTexture;
        std::string ambientOcclusionTexture;
        std::string emissionTexture;
        ViewMode viewMode = ViewMode::Lit;
    };

    Shader shader;
    Shader debugShader;
    bool debugShaderAvailable = false;
    Shader postShader;
    Shader particleShader;
    Shader shadowShader;
    UniformLocations uniforms{};
    DebugUniformLocations debugUniforms{};
    ParticleUniformLocations particleUniforms{};
    ShadowUniformLocations shadowUniforms{};
    PostUniformLocations postUniforms{};
    GLFramebuffer m_FBO;
    GLTexture m_SceneTexture;
    GLRenderbuffer m_RBO;
    GLFramebuffer m_RetroFBO;
    GLTexture m_RetroTexture;
    GLRenderbuffer m_RetroRBO;
    GLFramebuffer m_ShadowAtlasFBO;
    GLTexture m_ShadowAtlasTexture;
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
    glm::vec3 m_CurrentCameraPosition{ 0.0f };
    float m_CurrentCameraFarPlane = 1000.0f;
    RenderDeviceCapabilities m_Capabilities{};
    RenderGraph m_RenderGraph{};
    RenderProfileAsset m_ActiveRenderProfile{};
    RenderFrameSnapshot m_FrameSnapshot{};
    RenderStats m_Stats{};
    PostProcessSettings m_ResolvedPost{};
    std::vector<PostProcessPass> m_PostProcessPasses;
    RuntimeLightingFrame m_LightingFrame{};
    static constexpr std::size_t MaximumShadowSlices = 16;
    std::array<glm::mat4, MaximumShadowSlices> m_ShadowMatrices{};
    std::array<glm::vec4, MaximumShadowSlices> m_ShadowRects{};
    std::array<glm::vec4, MaximumShadowSlices> m_ShadowMeta{};
    std::array<GLint, MaximumShadowSlices> m_ShadowFilters{};
    std::size_t m_ShadowSliceCount = 0;
    std::unordered_map<EntityKey, std::uint64_t> m_StaticShadowCache;
    std::uint64_t m_ShadowLayoutHash = 0;
    glm::vec3 m_CurrentAmbientColor{ 0.18f, 0.20f, 0.24f };
    glm::vec3 m_CurrentSkyColor{ 0.10f, 0.12f, 0.25f };
    glm::vec3 m_CurrentFogColor{ 0.18f, 0.18f, 0.20f };
    std::string m_CurrentEnvironmentTexture;
    float m_CurrentFogStart = 12.0f;
    float m_CurrentFogEnd = 45.0f;
    bool m_CurrentFogEnabled = false;
    MaterialSignature m_CurrentMaterialSignature{};
    int m_FramebufferWidth = 0;
    int m_FramebufferHeight = 0;
    int m_RetroWidth = 0;
    int m_RetroHeight = 0;
    int m_ShadowAtlasExtent = 0;
    bool m_IsInitialized = false;
    bool m_GpuTimingSupported = false;
    bool m_GpuQueryActive = false;
    bool m_GpuQueryPending = false;
    double m_LastGpuFrameTimeMs = 0.0;
    std::size_t m_ParticleBudget = 4096;

    void EnsureFramebufferSize(int width, int height);
    void EnsureRetroFramebufferSize(int width, int height);
    void EnsureShadowAtlasSize(int extent);
    void RenderShadowAtlas(const EntityManager& entities, const ComponentManager& comps, const Camera& cam);
    void BeginFrame(GLuint framebuffer, int width, int height);
    void SetupCamera(const Camera& cam, bool drawEditorGrid);
    void ResolvePostProcessVolumes(const EntityManager& entities, const ComponentManager& comps, const Camera& cam);
    void ResolveEnvironment(const EntityManager& entities, const ComponentManager& comps);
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
    static glm::mat4 BuildModelMatrix(const TransformComponent& transform);
    static MaterialComponent DefaultMaterial();
};
