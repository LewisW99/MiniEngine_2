#include "pch.h"
#include "Renderer.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <vector>
#include "Components/EnvironmentComponent.h"
#include "Components/ParticleEffectComponent.h"
#include "Components/Physics/PhysicsComponent.h"
#include "Components/PostProcessVolumeComponent.h"
#include "Rendering/ResourceManager.h"
#include "Systems/RenderSystem.h"

namespace
{
    glm::mat4 BuildDebugBoxModel(
        const glm::vec3& center,
        const glm::vec3& scale)
    {
        glm::mat4 model(1.0f);
        model = glm::translate(model, center);
        model = glm::scale(model, scale);
        return model;
    }

    glm::mat4 BuildVelocityIndicatorModel(
        const glm::vec3& origin,
        const glm::vec3& velocity)
    {
        const float speed = glm::length(velocity);
        if (speed <= 0.0001f)
        {
            return glm::mat4(1.0f);
        }

        const glm::vec3 direction = velocity / speed;
        const glm::vec3 up = std::abs(glm::dot(direction, glm::vec3(0.0f, 1.0f, 0.0f))) > 0.95f
            ? glm::vec3(1.0f, 0.0f, 0.0f)
            : glm::vec3(0.0f, 1.0f, 0.0f);
        const glm::vec3 right = glm::normalize(glm::cross(up, direction));
        const glm::vec3 forward = glm::normalize(glm::cross(direction, right));

        glm::mat4 rotation(1.0f);
        rotation[0] = glm::vec4(right, 0.0f);
        rotation[1] = glm::vec4(direction, 0.0f);
        rotation[2] = glm::vec4(forward, 0.0f);

        glm::mat4 model(1.0f);
        model = glm::translate(model, origin + direction * (speed * 0.5f));
        model *= rotation;
        model = glm::scale(model, glm::vec3(0.05f, speed, 0.05f));
        return model;
    }

    constexpr float kEditorGridHalfSize = 20.0f;
    constexpr float kEditorGridHeight = 0.01f;

    float StableUnitRandom(std::uint32_t seed)
    {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        return static_cast<float>(seed & 0x00FFFFFFu) / static_cast<float>(0x00FFFFFFu);
    }

    glm::vec3 StableDirection(const std::uint32_t seed, const float spreadDegrees)
    {
        constexpr float pi = 3.14159265358979323846f;
        const float yaw = StableUnitRandom(seed * 1664525u + 1013904223u) * pi * 2.0f;
        const float spread = glm::radians(std::clamp(spreadDegrees, 0.0f, 180.0f));
        const float cone = StableUnitRandom(seed * 747796405u + 2891336453u) * spread;
        const float radial = std::sin(cone);
        return glm::normalize(glm::vec3(
            std::cos(yaw) * radial,
            std::cos(cone),
            std::sin(yaw) * radial));
    }

    float RendererTimeSeconds()
    {
        static const auto start = std::chrono::steady_clock::now();
        return std::chrono::duration<float>(std::chrono::steady_clock::now() - start).count();
    }

    void __stdcall MiniEngineGlDebugCallback(GLenum, GLenum type, GLuint id, GLenum severity,
        GLsizei, const GLchar* message, const void*)
    {
        if (severity == GL_DEBUG_SEVERITY_NOTIFICATION) return;
        std::cerr << "[OpenGL] id=" << id << " type=" << type << " severity=" << severity
            << ": " << (message != nullptr ? message : "unknown") << "\n";
    }

    void LabelGlObject(const GLenum identifier, const GLuint object, const char* label)
    {
        if (object != 0 && GLEW_KHR_debug) glObjectLabel(identifier, object, -1, label);
    }
}

Renderer::~Renderer()
{
    Shutdown();
}

void Renderer::Init()
{
    if (!shader.CompileFiles("scene.vert", "scene.frag"))
    {
        throw std::runtime_error("Failed to load shader sources: " + shader.LastDiagnostic());
    }

    debugShaderAvailable = debugShader.CompileFiles("debug.vert", "debug.frag");
    if (!debugShaderAvailable)
    {
        std::cerr << "[Renderer] Optional editor debug shaders are unavailable: "
            << debugShader.LastDiagnostic() << "\n";
    }

    if (!particleShader.CompileFiles("particle.vert", "particle.frag"))
    {
        throw std::runtime_error("Failed to load particleShader sources: " + particleShader.LastDiagnostic());
    }

    if (!postShader.CompileFiles("post.vert", "post.frag"))
    {
        throw std::runtime_error("Failed to load postShader sources: " + postShader.LastDiagnostic());
    }
    if (!shadowShader.CompileFiles("shadow.vert", "shadow.frag"))
    {
        throw std::runtime_error("Failed to load shadowShader sources: " + shadowShader.LastDiagnostic());
    }

    uniforms.model = glGetUniformLocation(shader.id, "u_Model");
    uniforms.viewProj = glGetUniformLocation(shader.id, "u_ViewProj");
    uniforms.albedo = glGetUniformLocation(shader.id, "u_Albedo");
    uniforms.tint = glGetUniformLocation(shader.id, "u_Tint");
    uniforms.specular = glGetUniformLocation(shader.id, "u_Specular");
    uniforms.shininess = glGetUniformLocation(shader.id, "u_Shininess");
    uniforms.lightDir = glGetUniformLocation(shader.id, "u_LightDir");
    uniforms.lightColor = glGetUniformLocation(shader.id, "u_LightColor");
    uniforms.lightCount = glGetUniformLocation(shader.id, "u_LightCount");
    uniforms.lightPositionType = glGetUniformLocation(shader.id, "u_LightPositionType[0]");
    uniforms.lightDirectionRange = glGetUniformLocation(shader.id, "u_LightDirectionRange[0]");
    uniforms.lightColorIntensity = glGetUniformLocation(shader.id, "u_LightColorIntensity[0]");
    uniforms.lightSpotAngles = glGetUniformLocation(shader.id, "u_LightSpotAngles[0]");
    uniforms.ambientColor = glGetUniformLocation(shader.id, "u_AmbientColor");
    uniforms.cameraPos = glGetUniformLocation(shader.id, "u_CameraPos");
    uniforms.useTexture = glGetUniformLocation(shader.id, "u_UseTexture");
    uniforms.albedoTexture = glGetUniformLocation(shader.id, "u_AlbedoTex");
    uniforms.normalTexture = glGetUniformLocation(shader.id, "u_NormalTex");
    uniforms.roughnessTexture = glGetUniformLocation(shader.id, "u_RoughnessTex");
    uniforms.metallicTexture = glGetUniformLocation(shader.id, "u_MetallicTex");
    uniforms.ambientOcclusionTexture = glGetUniformLocation(shader.id, "u_AmbientOcclusionTex");
    uniforms.emissionTexture = glGetUniformLocation(shader.id, "u_EmissionTex");
    uniforms.environmentTexture = glGetUniformLocation(shader.id, "u_EnvironmentTex");
    uniforms.useEnvironmentMap = glGetUniformLocation(shader.id, "u_UseEnvironmentMap");
    uniforms.useNormalMap = glGetUniformLocation(shader.id, "u_UseNormalMap");
    uniforms.useRoughnessMap = glGetUniformLocation(shader.id, "u_UseRoughnessMap");
    uniforms.useMetallicMap = glGetUniformLocation(shader.id, "u_UseMetallicMap");
    uniforms.useAmbientOcclusionMap = glGetUniformLocation(shader.id, "u_UseAmbientOcclusionMap");
    uniforms.useEmissionMap = glGetUniformLocation(shader.id, "u_UseEmissionMap");
    uniforms.roughness = glGetUniformLocation(shader.id, "u_Roughness");
    uniforms.metallic = glGetUniformLocation(shader.id, "u_Metallic");
    uniforms.ambientOcclusion = glGetUniformLocation(shader.id, "u_AmbientOcclusion");
    uniforms.emissionStrength = glGetUniformLocation(shader.id, "u_EmissionStrength");
    uniforms.blendMode = glGetUniformLocation(shader.id, "u_BlendMode");
    uniforms.materialTiling = glGetUniformLocation(shader.id, "u_MaterialTiling");
    uniforms.materialOffset = glGetUniformLocation(shader.id, "u_MaterialOffset");
    uniforms.opacity = glGetUniformLocation(shader.id, "u_Opacity");
    uniforms.renderMode = glGetUniformLocation(shader.id, "u_RenderMode");
    uniforms.retroEnabled = glGetUniformLocation(shader.id, "u_RetroEnabled");
    uniforms.vertexSnapping = glGetUniformLocation(shader.id, "u_VertexSnapping");
    uniforms.vertexSnapStrength = glGetUniformLocation(shader.id, "u_VertexSnapStrength");
    uniforms.internalResolution = glGetUniformLocation(shader.id, "u_InternalResolution");
    uniforms.colorBanding = glGetUniformLocation(shader.id, "u_ColorBanding");
    uniforms.orderedDithering = glGetUniformLocation(shader.id, "u_OrderedDithering");
    uniforms.colorLevels = glGetUniformLocation(shader.id, "u_ColorLevels");
    uniforms.distanceFog = glGetUniformLocation(shader.id, "u_DistanceFog");
    uniforms.fogStart = glGetUniformLocation(shader.id, "u_FogStart");
    uniforms.fogEnd = glGetUniformLocation(shader.id, "u_FogEnd");
    uniforms.fogColor = glGetUniformLocation(shader.id, "u_FogColor");
    uniforms.affineWarp = glGetUniformLocation(shader.id, "u_AffineWarp");
    uniforms.ditherMatrix = glGetUniformLocation(shader.id, "u_DitherMatrix");
    uniforms.shadingModel = glGetUniformLocation(shader.id, "u_ShadingModel");
    uniforms.flatShading = glGetUniformLocation(shader.id, "u_FlatShading");
    uniforms.useLightmap = glGetUniformLocation(shader.id, "u_UseLightmap");
    uniforms.lightmapTexture = glGetUniformLocation(shader.id, "u_LightmapTex");
    uniforms.lightmapUvScale = glGetUniformLocation(shader.id, "u_LightmapUvScale");
    uniforms.lightmapUvOffset = glGetUniformLocation(shader.id, "u_LightmapUvOffset");
    uniforms.bakedLighting = glGetUniformLocation(shader.id, "u_BakedLighting");
    uniforms.shadowAtlas = glGetUniformLocation(shader.id, "u_ShadowAtlas");
    uniforms.shadowCount = glGetUniformLocation(shader.id, "u_ShadowCount");
    uniforms.shadowMatrices = glGetUniformLocation(shader.id, "u_ShadowMatrices[0]");
    uniforms.shadowRects = glGetUniformLocation(shader.id, "u_ShadowRects[0]");
    uniforms.shadowMeta = glGetUniformLocation(shader.id, "u_ShadowMeta[0]");
    uniforms.shadowFilter = glGetUniformLocation(shader.id, "u_ShadowFilter[0]");
    uniforms.skinningEnabled = glGetUniformLocation(shader.id, "u_SkinningEnabled");
    uniforms.bones = glGetUniformLocation(shader.id, "u_Bones[0]");
    debugUniforms.model = glGetUniformLocation(debugShader.id, "u_Model");
    debugUniforms.viewProj = glGetUniformLocation(debugShader.id, "u_ViewProj");
    debugUniforms.color = glGetUniformLocation(debugShader.id, "u_Color");
    particleUniforms.viewProj = glGetUniformLocation(particleShader.id, "u_ViewProj");
    shadowUniforms.model = glGetUniformLocation(shadowShader.id, "u_Model");
    shadowUniforms.lightViewProj = glGetUniformLocation(shadowShader.id, "u_LightViewProj");
    shadowUniforms.skinningEnabled = glGetUniformLocation(shadowShader.id, "u_SkinningEnabled");
    shadowUniforms.bones = glGetUniformLocation(shadowShader.id, "u_Bones[0]");
    postUniforms.sceneTexture = glGetUniformLocation(postShader.id, "u_SceneTexture");
    postUniforms.gamma = glGetUniformLocation(postShader.id, "u_Gamma");
    postUniforms.exposure = glGetUniformLocation(postShader.id, "u_Exposure");
    postUniforms.contrast = glGetUniformLocation(postShader.id, "u_Contrast");
    postUniforms.saturation = glGetUniformLocation(postShader.id, "u_Saturation");
    postUniforms.vignette = glGetUniformLocation(postShader.id, "u_Vignette");
    postUniforms.vignetteStrength = glGetUniformLocation(postShader.id, "u_VignetteStrength");
    postUniforms.chromaticAberration = glGetUniformLocation(postShader.id, "u_ChromaticAberration");
    postUniforms.retroEnabled = glGetUniformLocation(postShader.id, "u_RetroEnabled");
    postUniforms.colorBanding = glGetUniformLocation(postShader.id, "u_ColorBanding");
    postUniforms.orderedDithering = glGetUniformLocation(postShader.id, "u_OrderedDithering");
    postUniforms.colorLevels = glGetUniformLocation(postShader.id, "u_ColorLevels");
    postUniforms.toneMapping = glGetUniformLocation(postShader.id, "u_ToneMapping");
    postUniforms.bloomEnabled = glGetUniformLocation(postShader.id, "u_BloomEnabled");
    postUniforms.bloomIntensity = glGetUniformLocation(postShader.id, "u_BloomIntensity");
    postUniforms.bloomThreshold = glGetUniformLocation(postShader.id, "u_BloomThreshold");
    postUniforms.bloomSoftKnee = glGetUniformLocation(postShader.id, "u_BloomSoftKnee");
    postUniforms.bloomLevels = glGetUniformLocation(postShader.id, "u_BloomLevels");
    postUniforms.fxaa = glGetUniformLocation(postShader.id, "u_Fxaa");
    postUniforms.inverseResolution = glGetUniformLocation(postShader.id, "u_InverseResolution");
    postUniforms.lutTexture = glGetUniformLocation(postShader.id, "u_LutTexture");
    postUniforms.useLut = glGetUniformLocation(postShader.id, "u_UseLut");
    postUniforms.lutIntensity = glGetUniformLocation(postShader.id, "u_LutIntensity");
    postUniforms.lutSize = glGetUniformLocation(postShader.id, "u_LutSize");

    shader.Use();
    glUniform1i(uniforms.albedoTexture, 0);
    glUniform1i(uniforms.normalTexture, 1);
    glUniform1i(uniforms.roughnessTexture, 2);
    glUniform1i(uniforms.metallicTexture, 3);
    glUniform1i(uniforms.ambientOcclusionTexture, 4);
    glUniform1i(uniforms.emissionTexture, 5);
    glUniform1i(uniforms.environmentTexture, 6);
    glUniform1i(uniforms.lightmapTexture, 7);
    glUniform1i(uniforms.shadowAtlas, 8);
    postShader.Use();
    glUniform1i(postUniforms.sceneTexture, 0);
    glUniform1i(postUniforms.lutTexture, 1);

    const float quadVertices[] = {
        -1.0f, -1.0f, 0.0f, 0.0f,
         1.0f, -1.0f, 1.0f, 0.0f,
        -1.0f,  1.0f, 0.0f, 1.0f,
        -1.0f,  1.0f, 0.0f, 1.0f,
         1.0f, -1.0f, 1.0f, 0.0f,
         1.0f,  1.0f, 1.0f, 1.0f
    };

    m_PostQuadVao.Ensure();
    m_PostQuadVbo.Ensure();
    glBindVertexArray(m_PostQuadVao);
    glBindBuffer(GL_ARRAY_BUFFER, m_PostQuadVbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quadVertices), quadVertices, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 4, reinterpret_cast<void*>(0));
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 4, reinterpret_cast<void*>(sizeof(float) * 2));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);

    m_GridVao.Ensure();
    m_GridVbo.Ensure();
    glBindVertexArray(m_GridVao);
    glBindBuffer(GL_ARRAY_BUFFER, m_GridVbo);
    glBufferData(GL_ARRAY_BUFFER, 0, nullptr, GL_DYNAMIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(glm::vec3), reinterpret_cast<void*>(0));
    glEnableVertexAttribArray(0);
    glBindVertexArray(0);

    struct ParticleVertex
    {
        glm::vec3 position;
        glm::vec4 color;
        float size;
    };

    m_ParticleVao.Ensure();
    m_ParticleVbo.Ensure();
    glBindVertexArray(m_ParticleVao);
    glBindBuffer(GL_ARRAY_BUFFER, m_ParticleVbo);
    glBufferData(GL_ARRAY_BUFFER, 0, nullptr, GL_DYNAMIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(ParticleVertex), reinterpret_cast<void*>(offsetof(ParticleVertex, position)));
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(ParticleVertex), reinterpret_cast<void*>(offsetof(ParticleVertex, color)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, sizeof(ParticleVertex), reinterpret_cast<void*>(offsetof(ParticleVertex, size)));
    glEnableVertexAttribArray(2);
    glBindVertexArray(0);

    m_GpuTimingSupported = (GLEW_VERSION_3_3 || GLEW_ARB_timer_query);

    RenderDeviceCapabilities reported;
    glGetIntegerv(GL_MAJOR_VERSION, &reported.majorVersion);
    glGetIntegerv(GL_MINOR_VERSION, &reported.minorVersion);
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &reported.maximumTextureSize);
    glGetIntegerv(GL_MAX_UNIFORM_BLOCK_SIZE, &reported.maximumUniformBufferBytes);
    glGetIntegerv(GL_MAX_COLOR_ATTACHMENTS, &reported.maximumColorAttachments);
    reported.multipleRenderTargets = reported.maximumColorAttachments >= 2;
    reported.floatRenderTargets = GLEW_ARB_texture_float || GLEW_VERSION_3_0;
    reported.timerQueries = m_GpuTimingSupported;
    reported.computeShaders = GLEW_VERSION_4_3 || GLEW_ARB_compute_shader;
    m_Capabilities = RenderDeviceCapabilities::Resolve(reported);

    m_RenderGraph.DeclareResource("ShadowDepth", RenderFormat::Depth24Stencil8);
    m_RenderGraph.DeclareResource("SceneHdr", RenderFormat::Rgba16Float);
    m_RenderGraph.DeclareResource("PostProcessed", RenderFormat::Rgba8Srgb);
    m_RenderGraph.DeclareResource("Backbuffer", RenderFormat::Rgba8Srgb, false);
    m_RenderGraph.AddPass({ "Shadow", {}, { "ShadowDepth" } });
    m_RenderGraph.AddPass({ "Opaque", { "ShadowDepth" }, { "SceneHdr" } });
    m_RenderGraph.AddPass({ "Transparent", { "SceneHdr" }, {} });
    m_RenderGraph.AddPass({ "DebugSelection", { "SceneHdr" }, {} });
    m_RenderGraph.AddPass({ "PostProcess", { "SceneHdr" }, { "PostProcessed" } });
    m_RenderGraph.AddPass({ "UiComposite", { "PostProcessed" }, { "Backbuffer" } });
    if (!m_RenderGraph.Compile(m_Capabilities))
        for (const auto& diagnostic : m_RenderGraph.Diagnostics()) std::cerr << "[RenderGraph] " << diagnostic.pass << ": " << diagnostic.message << "\n";

#ifdef _DEBUG
    if (GLEW_KHR_debug)
    {
        glEnable(GL_DEBUG_OUTPUT);
        glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
        glDebugMessageCallback(MiniEngineGlDebugCallback, nullptr);
    }
#endif
    LabelGlObject(GL_VERTEX_ARRAY, m_PostQuadVao.id, "MiniEngine.PostProcessQuad.VAO");
    LabelGlObject(GL_BUFFER, m_PostQuadVbo.id, "MiniEngine.PostProcessQuad.VBO");
    LabelGlObject(GL_PROGRAM, shader.id, "MiniEngine.Scene.Program");
    LabelGlObject(GL_PROGRAM, postShader.id, "MiniEngine.PostProcess.Program");
    std::string profileError;
    ApplyRenderProfile(*RenderProfileAsset::FindPreset("modern-balanced"), &profileError);
    m_IsInitialized = true;
    std::cout << "[Renderer] " << m_Capabilities.Report() << "\n";
    std::cout << "[Renderer] Ready for linear HDR offscreen rendering.\n";
}

void Renderer::Shutdown()
{
    if (!m_IsInitialized)
    {
        return;
    }

    ResourceManager::Clear();

    m_ShadowAtlasTexture.Release();
    m_ShadowAtlasFBO.Release();
    shadowShader.Release();
    m_RetroRBO.Release();
    m_RetroTexture.Release();
    m_RetroFBO.Release();
    m_RBO.Release();
    m_SceneTexture.Release();
    m_FBO.Release();
    shader.Release();
    debugShader.Release();
    postShader.Release();
    particleShader.Release();
    m_PostQuadVbo.Release();
    m_PostQuadVao.Release();
    m_GridVbo.Release();
    m_GridVao.Release();
    m_ParticleVbo.Release();
    m_ParticleVao.Release();
    m_GpuFrameQuery.Release();

    m_CurrentTexture = 0;
    m_CurrentMaterialSignature = {};
    m_FramebufferWidth = 0;
    m_FramebufferHeight = 0;
    m_RetroWidth = 0;
    m_RetroHeight = 0;
    m_ShadowAtlasExtent = 0;
    m_ShadowSliceCount = 0;
    m_StaticShadowCache.clear();
    m_ShadowLayoutHash = 0;
    m_GpuQueryActive = false;
    m_GpuQueryPending = false;
    m_LastGpuFrameTimeMs = 0.0;
    m_IsInitialized = false;
}

void Renderer::EnsureFramebufferSize(const int width, const int height)
{
    if (width <= 0 || height <= 0)
    {
        return;
    }

    if (m_FBO.id != 0 && m_SceneTexture.id != 0 && m_RBO.id != 0 &&
        m_FramebufferWidth == width && m_FramebufferHeight == height)
    {
        return;
    }

    m_FBO.Ensure();

    glBindFramebuffer(GL_FRAMEBUFFER, m_FBO);

    m_SceneTexture.Ensure();

    glBindTexture(GL_TEXTURE_2D, m_SceneTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, width, height, 0, GL_RGBA, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_SceneTexture, 0);

    m_RBO.Ensure();

    glBindRenderbuffer(GL_RENDERBUFFER, m_RBO);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, width, height);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, m_RBO);
    m_FramebufferWidth = width;
    m_FramebufferHeight = height;
    LabelGlObject(GL_FRAMEBUFFER, m_FBO.id, "MiniEngine.SceneHdr.Framebuffer");
    LabelGlObject(GL_TEXTURE, m_SceneTexture.id, "MiniEngine.SceneHdr.Color");
    LabelGlObject(GL_RENDERBUFFER, m_RBO.id, "MiniEngine.SceneHdr.DepthStencil");

    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
    {
        std::cerr << "[Renderer] Framebuffer incomplete!\n";
    }

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Renderer::EnsureRetroFramebufferSize(const int width, const int height)
{
    if (width <= 0 || height <= 0)
    {
        return;
    }

    if (m_RetroFBO.id != 0 && m_RetroTexture.id != 0 && m_RetroRBO.id != 0 &&
        m_RetroWidth == width && m_RetroHeight == height)
    {
        return;
    }

    m_RetroFBO.Ensure();

    glBindFramebuffer(GL_FRAMEBUFFER, m_RetroFBO);

    m_RetroTexture.Ensure();

    glBindTexture(GL_TEXTURE_2D, m_RetroTexture);
    if (m_RetroWidth != width || m_RetroHeight != height)
    {
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, width, height, 0, GL_RGB, GL_UNSIGNED_BYTE, nullptr);
        m_RetroWidth = width;
        m_RetroHeight = height;
    }
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_RetroTexture, 0);

    m_RetroRBO.Ensure();

    glBindRenderbuffer(GL_RENDERBUFFER, m_RetroRBO);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, width, height);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, m_RetroRBO);

    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
    {
        std::cerr << "[Renderer] Retro framebuffer incomplete!\n";
    }

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Renderer::EnsureShadowAtlasSize(const int extent)
{
    if (extent <= 0)
    {
        m_ShadowAtlasTexture.Release(); m_ShadowAtlasFBO.Release(); m_ShadowAtlasExtent = 0; return;
    }
    if (m_ShadowAtlasTexture.id != 0 && m_ShadowAtlasFBO.id != 0 && m_ShadowAtlasExtent == extent) return;
    m_ShadowAtlasFBO.Ensure(); m_ShadowAtlasTexture.Ensure();
    m_StaticShadowCache.clear(); m_ShadowLayoutHash = 0;
    glBindTexture(GL_TEXTURE_2D, m_ShadowAtlasTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, extent, extent, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    const float border[4] = {1.0f,1.0f,1.0f,1.0f}; glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, border);
    glBindFramebuffer(GL_FRAMEBUFFER, m_ShadowAtlasFBO); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, m_ShadowAtlasTexture, 0);
    glDrawBuffer(GL_NONE); glReadBuffer(GL_NONE); m_ShadowAtlasExtent = extent;
    LabelGlObject(GL_FRAMEBUFFER, m_ShadowAtlasFBO.id, "MiniEngine.ShadowAtlas.Framebuffer");
    LabelGlObject(GL_TEXTURE, m_ShadowAtlasTexture.id, "MiniEngine.ShadowAtlas.Depth");
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) std::cerr << "[Renderer] Shadow atlas framebuffer incomplete!\n";
    glBindFramebuffer(GL_FRAMEBUFFER, m_ActiveFramebuffer);
}

void Renderer::RenderShadowAtlas(const EntityManager& entities, const ComponentManager& comps, const Camera& cam)
{
    m_ShadowSliceCount = 0;
    EnsureShadowAtlasSize(m_LightingFrame.shadowAtlasSize);
    if (m_ShadowAtlasExtent <= 0 || m_LightingFrame.shadowAtlas.empty()) return;
    auto hashBytes=[](std::uint64_t& hash,const void* data,const std::size_t size){const auto* bytes=static_cast<const unsigned char*>(data);for(std::size_t i=0;i<size;++i){hash^=bytes[i];hash*=1099511628211ull;}};
    std::uint64_t layoutHash=1469598103934665603ull;
    for(const auto& entry:m_LightingFrame.shadowAtlas){hashBytes(layoutHash,&entry.light,sizeof(entry.light));hashBytes(layoutHash,&entry.x,sizeof(entry.x));hashBytes(layoutHash,&entry.y,sizeof(entry.y));hashBytes(layoutHash,&entry.size,sizeof(entry.size));hashBytes(layoutHash,&entry.cascade,sizeof(entry.cascade));}
    if(layoutHash!=m_ShadowLayoutHash){m_StaticShadowCache.clear();m_ShadowLayoutHash=layoutHash;}
    std::uint64_t geometryHash=1469598103934665603ull;
    for(EntityID id=0;id<entities.GetMaxEntities();++id){const Entity entity=entities.GetEntity(id);if(!entities.IsAlive(entity)||!comps.HasComponent<TransformComponent>(entity)||!comps.HasComponent<MeshComponent>(entity))continue;const auto& transform=comps.GetComponent<TransformComponent>(entity);hashBytes(geometryHash,&entity,sizeof(entity));hashBytes(geometryHash,&transform.position,sizeof(transform.position));hashBytes(geometryHash,&transform.rotation,sizeof(transform.rotation));hashBytes(geometryHash,&transform.scale,sizeof(transform.scale));const auto& path=comps.GetComponent<MeshComponent>(entity).meshPath;hashBytes(geometryHash,path.data(),path.size());if(comps.HasComponent<AnimationComponent>(entity)){const auto& palette=comps.GetComponent<AnimationComponent>(entity).bonePalette;if(!palette.empty())hashBytes(geometryHash,palette.data(),palette.size()*sizeof(Mat4));}}
    glBindFramebuffer(GL_FRAMEBUFFER, m_ShadowAtlasFBO); glEnable(GL_DEPTH_TEST); glEnable(GL_SCISSOR_TEST); glColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);
    glEnable(GL_CULL_FACE); glCullFace(GL_FRONT); shadowShader.Use();
    for (const ShadowAtlasEntry& entry : m_LightingFrame.shadowAtlas)
    {
        if (m_ShadowSliceCount >= MaximumShadowSlices) break;
        const auto lightIterator = std::find_if(m_LightingFrame.lights.begin(), m_LightingFrame.lights.end(), [&](const RuntimeLight& light){return light.entity==entry.light;});
        if (lightIterator == m_LightingFrame.lights.end()) continue;
        const std::size_t lightIndex = static_cast<std::size_t>(std::distance(m_LightingFrame.lights.begin(), lightIterator));
        const RuntimeLight& light = *lightIterator; glm::mat4 lightViewProj(1.0f);
        if (light.type == LightType::Directional)
        {
            const int cascadeCount = std::max(1, static_cast<int>(std::count_if(m_LightingFrame.shadowAtlas.begin(),m_LightingFrame.shadowAtlas.end(),[&](const ShadowAtlasEntry& value){return value.light==entry.light;})));
            const float fractions[3]={0.12f,0.35f,1.0f}; const float splitFar=cam.farPlane*fractions[std::clamp(entry.cascade,0,2)];
            const float splitNear=entry.cascade==0?cam.nearPlane:cam.farPlane*fractions[std::clamp(entry.cascade-1,0,2)];
            const float radius=std::max(splitFar*0.65f,4.0f); const glm::vec3 center=cam.position+cam.forward*((splitNear+splitFar)*0.5f);
            const glm::vec3 up=std::abs(glm::dot(light.direction,glm::vec3(0,1,0)))>0.95f?glm::vec3(1,0,0):glm::vec3(0,1,0);
            const glm::mat4 view=glm::lookAt(center-light.direction*radius*2.0f,center,up);
            const float texelWorld=(radius*2.0f)/static_cast<float>(std::max(entry.size,1));
            glm::vec4 lightCenter=view*glm::vec4(center,1.0f);lightCenter.x=std::floor(lightCenter.x/texelWorld)*texelWorld;lightCenter.y=std::floor(lightCenter.y/texelWorld)*texelWorld;
            const glm::mat4 projection=glm::ortho(-radius-lightCenter.x,radius-lightCenter.x,-radius-lightCenter.y,radius-lightCenter.y,0.1f,radius*5.0f);
            lightViewProj=projection*view; (void)cascadeCount;
        }
        else if (light.type == LightType::Spot)
        {
            const glm::vec3 up=std::abs(glm::dot(light.direction,glm::vec3(0,1,0)))>0.95f?glm::vec3(1,0,0):glm::vec3(0,1,0);
            const float outerDegrees=glm::degrees(std::acos(std::clamp(light.outerCos,-1.0f,1.0f)))*2.0f;
            lightViewProj=glm::perspective(glm::radians(std::clamp(outerDegrees,1.0f,179.0f)),1.0f,0.05f,std::max(light.range,0.1f))*glm::lookAt(light.position,light.position+light.direction,up);
        }
        else continue;
        std::uint64_t shadowSignature=geometryHash;hashBytes(shadowSignature,&lightViewProj,sizeof(lightViewProj));hashBytes(shadowSignature,&entry.x,sizeof(entry.x));hashBytes(shadowSignature,&entry.y,sizeof(entry.y));hashBytes(shadowSignature,&entry.size,sizeof(entry.size));
        const EntityKey cacheKey=ToEntityKey(entry.light)^(static_cast<EntityKey>(entry.cascade+1)<<56u);
        const auto cached=m_StaticShadowCache.find(cacheKey);const bool cacheHit=entry.cached&&light.type==LightType::Spot&&cached!=m_StaticShadowCache.end()&&cached->second==shadowSignature;
        if(!cacheHit)
        {
            glViewport(entry.x,entry.y,entry.size,entry.size);glScissor(entry.x,entry.y,entry.size,entry.size);glClear(GL_DEPTH_BUFFER_BIT);
            glUniformMatrix4fv(shadowUniforms.lightViewProj,1,GL_FALSE,glm::value_ptr(lightViewProj));
            for(EntityID id=0;id<entities.GetMaxEntities();++id)
            {
                const Entity entity=entities.GetEntity(id);if(!entities.IsAlive(entity)||!comps.HasComponent<TransformComponent>(entity)||!comps.HasComponent<MeshComponent>(entity))continue;
                const Mesh* mesh=ResourceManager::GetMesh(comps.GetComponent<MeshComponent>(entity).meshPath);if(mesh==nullptr||!mesh->IsValid())continue;
                const glm::mat4 model=BuildModelMatrix(comps.GetComponent<TransformComponent>(entity));glUniformMatrix4fv(shadowUniforms.model,1,GL_FALSE,glm::value_ptr(model));
                const AnimationComponent* animation=comps.HasComponent<AnimationComponent>(entity)?&comps.GetComponent<AnimationComponent>(entity):nullptr;
                const std::size_t boneCount=animation!=nullptr?std::min<std::size_t>(animation->bonePalette.size(),64):0;glUniform1i(shadowUniforms.skinningEnabled,boneCount>0?1:0);
                if(boneCount>0)glUniformMatrix4fv(shadowUniforms.bones,static_cast<GLsizei>(boneCount),GL_FALSE,animation->bonePalette.front().m);
                glBindVertexArray(mesh->vao);glDrawElements(GL_TRIANGLES,mesh->indexCount,GL_UNSIGNED_INT,nullptr);
            }
            if(entry.cached&&light.type==LightType::Spot)m_StaticShadowCache[cacheKey]=shadowSignature;
        }
        const std::size_t slice=m_ShadowSliceCount++;m_ShadowMatrices[slice]=lightViewProj;
        m_ShadowRects[slice]=glm::vec4(static_cast<float>(entry.x)/m_ShadowAtlasExtent,static_cast<float>(entry.y)/m_ShadowAtlasExtent,static_cast<float>(entry.size)/m_ShadowAtlasExtent,static_cast<float>(entry.size)/m_ShadowAtlasExtent);
        m_ShadowMeta[slice]=glm::vec4(static_cast<float>(lightIndex),static_cast<float>(entry.cascade),light.shadowBias,light.shadowNormalBias);
        m_ShadowFilters[slice]=entry.filtering==ShadowMode::Soft?1:0;
    }
    glCullFace(GL_BACK);glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);glDisable(GL_SCISSOR_TEST);glBindFramebuffer(GL_FRAMEBUFFER,m_ActiveFramebuffer);
    glViewport(0,0,m_Stats.renderTargetWidth,m_Stats.renderTargetHeight);shader.Use();
    glUniformMatrix4fv(uniforms.viewProj,1,GL_FALSE,glm::value_ptr(m_CurrentViewProj));glUniform3fv(uniforms.cameraPos,1,glm::value_ptr(cam.position));
}

void Renderer::RenderToTexture(const EntityManager& entities,
    const ComponentManager& comps,
    const Camera& cam,
    const int width,
    const int height,
    const Entity selectedEntity)
{
    if (width <= 0 || height <= 0)
    {
        return;
    }

    m_RenderGraph.Resize(static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height));
    ResolvePostProcessVolumes(entities, comps, cam);
    if (IsRetroActive())
    {
        EnsureFramebufferSize(width, height);
        const int internalWidth = std::max(retroSettings.internalWidth, 1);
        const int internalHeight = std::max(retroSettings.internalHeight, 1);
        EnsureRetroFramebufferSize(internalWidth, internalHeight);

        BeginFrame(m_RetroFBO, internalWidth, internalHeight);
        SetupCamera(cam, false);
        SetupLighting(entities, comps, cam);
        RenderScene(entities, comps, selectedEntity, false);
        EndFrame();

        glBindFramebuffer(GL_READ_FRAMEBUFFER, m_RetroFBO);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, m_FBO);
        glBlitFramebuffer(
            0, 0, internalWidth, internalHeight,
            0, 0, width, height,
            GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT,
            GL_NEAREST);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        DrawEditorDebugOverlays(entities, comps, cam, selectedEntity, m_FBO, width, height);
        return;
    }

    const int renderWidth = std::max(1, static_cast<int>(std::lround(width * m_ActiveRenderProfile.internalResolutionScale)));
    const int renderHeight = std::max(1, static_cast<int>(std::lround(height * m_ActiveRenderProfile.internalResolutionScale)));
    EnsureFramebufferSize(renderWidth, renderHeight);
    BeginFrame(m_FBO, renderWidth, renderHeight);
    SetupCamera(cam, true);
    SetupLighting(entities, comps, cam);
    RenderScene(entities, comps, selectedEntity);
    EndFrame();
}

void Renderer::RenderToScreen(const EntityManager& entities,
    const ComponentManager& comps,
    const Camera& cam,
    const int width,
    const int height)
{
    if (width <= 0 || height <= 0)
    {
        return;
    }

    if (IsRetroActive())
    {
        ResolvePostProcessVolumes(entities, comps, cam);
        const int internalWidth = std::max(retroSettings.internalWidth, 1);
        const int internalHeight = std::max(retroSettings.internalHeight, 1);
        EnsureRetroFramebufferSize(internalWidth, internalHeight);

        BeginFrame(m_RetroFBO, internalWidth, internalHeight);
        SetupCamera(cam, false);
        SetupLighting(entities, comps, cam);
        RenderScene(entities, comps, {}, false);
        EndFrame();

        glBindFramebuffer(GL_READ_FRAMEBUFFER, m_RetroFBO);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
        glViewport(0, 0, width, height);
        glDisable(GL_DEPTH_TEST);
        const auto retroViewport = m_ActiveRenderProfile.ResolveViewport(width, height);
        glBlitFramebuffer(
            0, 0, internalWidth, internalHeight,
            retroViewport[0], retroViewport[1], retroViewport[0] + retroViewport[2], retroViewport[1] + retroViewport[3],
            GL_COLOR_BUFFER_BIT,
            GL_NEAREST);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        return;
    }

    ResolvePostProcessVolumes(entities, comps, cam);
    const int renderWidth = std::max(1, static_cast<int>(std::lround(width * m_ActiveRenderProfile.internalResolutionScale)));
    const int renderHeight = std::max(1, static_cast<int>(std::lround(height * m_ActiveRenderProfile.internalResolutionScale)));
    EnsureFramebufferSize(renderWidth, renderHeight);
    BeginFrame(m_FBO, renderWidth, renderHeight);
    SetupCamera(cam, true);
    SetupLighting(entities, comps, cam);
    RenderScene(entities, comps);
    EndFrame();
    PresentToScreen(width, height);
}

void Renderer::DrawRenderable(const TransformComponent& transform,
    const MeshComponent& meshComponent,
    const MaterialComponent* material,
    const StaticSceneComponent* staticScene,
    const AnimationComponent* animation)
{
    const Mesh* mesh = ResourceManager::GetMesh(meshComponent.meshPath);
    if (mesh == nullptr || !mesh->IsValid())
    {
        return;
    }

    const MaterialComponent fallback = DefaultMaterial();
    const MaterialComponent& activeMaterial = material != nullptr ? *material : fallback;
    const glm::mat4 model = BuildModelMatrix(transform);

    glUniformMatrix4fv(uniforms.model, 1, GL_FALSE, glm::value_ptr(model));
    const std::size_t boneCount = animation != nullptr ? std::min<std::size_t>(animation->bonePalette.size(), 64) : 0;
    glUniform1i(uniforms.skinningEnabled, boneCount > 0 ? 1 : 0);
    if (boneCount > 0)
    {
        glUniformMatrix4fv(uniforms.bones, static_cast<GLsizei>(boneCount), GL_FALSE, animation->bonePalette.front().m);
    }
    glUniform3fv(uniforms.albedo, 1, glm::value_ptr(activeMaterial.albedo));
    glUniform3fv(uniforms.tint, 1, glm::value_ptr(activeMaterial.tint));
    glUniform1f(uniforms.specular, activeMaterial.specular);
    glUniform1f(uniforms.shininess, activeMaterial.shininess);
    glUniform2fv(uniforms.materialTiling, 1, glm::value_ptr(activeMaterial.tiling));
    glUniform2fv(uniforms.materialOffset, 1, glm::value_ptr(activeMaterial.offset));
    glUniform1f(uniforms.opacity, activeMaterial.opacity);
    glUniform1f(uniforms.roughness, activeMaterial.roughness);
    glUniform1f(uniforms.metallic, activeMaterial.metallic);
    glUniform1f(uniforms.ambientOcclusion, activeMaterial.ambientOcclusion);
    glUniform1f(uniforms.emissionStrength, activeMaterial.emissionStrength);
    glUniform1i(uniforms.blendMode, static_cast<int>(activeMaterial.blendMode));

    GLuint textureId = 0;
    const bool shouldUseTexture = activeMaterial.useTexture && !activeMaterial.albedoTexture.empty();
    if (shouldUseTexture)
    {
        textureId = ResourceManager::GetTexture(activeMaterial.albedoTexture, true);
    }

    const bool usingTexture = textureId != 0;
    ++m_Stats.submittedMeshCount;
    if (IsMaterialSwitch(activeMaterial, usingTexture, textureId))
    {
        ++m_Stats.materialSwitches;
        StoreMaterialSignature(activeMaterial, usingTexture, textureId);
    }

    glUniform1i(uniforms.useTexture, usingTexture ? 1 : 0);
    const ViewMode effectiveViewMode = m_ActiveRenderProfile.allowDebugOverrides ? viewMode : ViewMode::Lit;
    glUniform1i(uniforms.renderMode, static_cast<int>(effectiveViewMode));
    const bool retroActive = renderProfile == RenderProfile::RetroPSX && retroSettings.enabled;
    glUniform1i(uniforms.retroEnabled, retroActive ? 1 : 0);
    glUniform1i(uniforms.vertexSnapping, retroSettings.vertexSnapping ? 1 : 0);
    glUniform1f(uniforms.vertexSnapStrength, std::max(retroSettings.vertexSnapStrength, 0.001f));
    glUniform2f(
        uniforms.internalResolution,
        static_cast<float>(std::max(retroSettings.internalWidth, 1)),
        static_cast<float>(std::max(retroSettings.internalHeight, 1)));
    glUniform1i(uniforms.colorBanding, retroSettings.colorBanding ? 1 : 0);
    glUniform1i(uniforms.orderedDithering, retroSettings.orderedDithering ? 1 : 0);
    glUniform1i(uniforms.colorLevels, std::max(retroSettings.colorLevels, 2));
    glUniform1i(uniforms.distanceFog, m_CurrentFogEnabled ? 1 : 0);
    glUniform1i(uniforms.affineWarp, retroSettings.affineTextureWarping ? 1 : 0);
    glUniform1i(uniforms.ditherMatrix, retroSettings.ditherMatrix);
    glUniform1i(uniforms.shadingModel, retroActive ? retroSettings.shadingModel : 0);
    glUniform1i(uniforms.flatShading, retroActive && retroSettings.flatShading ? 1 : 0);
    glUniform1f(uniforms.fogStart, m_CurrentFogStart);
    glUniform1f(uniforms.fogEnd, std::max(m_CurrentFogEnd, m_CurrentFogStart + 0.001f));
    glUniform3fv(uniforms.fogColor, 1, glm::value_ptr(m_CurrentFogColor));

    if (usingTexture)
    {
        glActiveTexture(GL_TEXTURE0);
        if (m_CurrentTexture != textureId)
        {
            glBindTexture(GL_TEXTURE_2D, textureId);
            m_CurrentTexture = textureId;
            ++m_Stats.textureBinds;

            const bool nearest = !m_ActiveRenderProfile.linearFiltering;
            const bool noMipmaps = !m_ActiveRenderProfile.mipmaps;
            const GLint minFilter = noMipmaps
                ? (nearest ? GL_NEAREST : GL_LINEAR)
                : (nearest ? GL_NEAREST_MIPMAP_NEAREST : GL_LINEAR_MIPMAP_LINEAR);
            const GLint magFilter = nearest ? GL_NEAREST : GL_LINEAR;
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, minFilter);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, magFilter);
        }
    }
    else if (m_CurrentTexture != 0)
    {
        glBindTexture(GL_TEXTURE_2D, 0);
        m_CurrentTexture = 0;
        ++m_Stats.textureBinds;
    }

    auto bindMaterialMap = [&](const int unit, const std::string& path, const bool enabled, const bool srgb, const GLint useUniform)
    {
        const GLuint id = enabled && !path.empty() ? ResourceManager::GetTexture(path, srgb) : 0;
        glUniform1i(useUniform, id != 0 ? 1 : 0); glActiveTexture(GL_TEXTURE0 + unit); glBindTexture(GL_TEXTURE_2D, id);
        if (id != 0)
        {
            const bool nearest = !m_ActiveRenderProfile.linearFiltering;
            const bool noMipmaps = !m_ActiveRenderProfile.mipmaps;
            const GLint minFilter = noMipmaps ? (nearest ? GL_NEAREST : GL_LINEAR) :
                (nearest ? GL_NEAREST_MIPMAP_NEAREST : GL_LINEAR_MIPMAP_LINEAR);
            const GLint magFilter = nearest ? GL_NEAREST : GL_LINEAR;
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, minFilter); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, magFilter); ++m_Stats.textureBinds;
        }
    };
    bindMaterialMap(1, activeMaterial.normalTexture, activeMaterial.useNormalMap, false, uniforms.useNormalMap);
    bindMaterialMap(2, activeMaterial.roughnessTexture, activeMaterial.useRoughnessMap, false, uniforms.useRoughnessMap);
    bindMaterialMap(3, activeMaterial.metallicTexture, activeMaterial.useMetallicMap, false, uniforms.useMetallicMap);
    bindMaterialMap(4, activeMaterial.ambientOcclusionTexture, activeMaterial.useAmbientOcclusionMap, false, uniforms.useAmbientOcclusionMap);
    bindMaterialMap(5, activeMaterial.emissionTexture, activeMaterial.useEmissionMap, true, uniforms.useEmissionMap);
    const GLuint environmentTexture = m_CurrentEnvironmentTexture.empty() ? 0 : ResourceManager::GetTexture(m_CurrentEnvironmentTexture, true);
    glUniform1i(uniforms.useEnvironmentMap, environmentTexture != 0 ? 1 : 0);
    glActiveTexture(GL_TEXTURE6);
    glBindTexture(GL_TEXTURE_2D, environmentTexture);
    if (environmentTexture != 0) ++m_Stats.textureBinds;
    const bool useLightmap = staticScene != nullptr && staticScene->receiveLightmap && !staticScene->lightmapPath.empty();
    const GLuint lightmapTexture = useLightmap ? ResourceManager::GetTexture(staticScene->lightmapPath, false) : 0;
    glUniform1i(uniforms.useLightmap, lightmapTexture != 0 ? 1 : 0);
    glUniform2fv(uniforms.lightmapUvScale, 1, glm::value_ptr(staticScene != nullptr ? staticScene->lightmapUvScale : glm::vec2(1.0f)));
    glUniform2fv(uniforms.lightmapUvOffset, 1, glm::value_ptr(staticScene != nullptr ? staticScene->lightmapUvOffset : glm::vec2(0.0f)));
    const glm::vec3 bakedLighting = staticScene != nullptr ? staticScene->bakedLighting : glm::vec3(1.0f);
    glUniform3fv(uniforms.bakedLighting, 1, glm::value_ptr(bakedLighting));
    glActiveTexture(GL_TEXTURE7); glBindTexture(GL_TEXTURE_2D, lightmapTexture);
    if (lightmapTexture != 0) ++m_Stats.textureBinds;
    glActiveTexture(GL_TEXTURE0);
    if (activeMaterial.twoSided) glDisable(GL_CULL_FACE); else { glEnable(GL_CULL_FACE); glCullFace(GL_BACK); }

    const bool transparent = activeMaterial.opacity < 0.999f ||
        activeMaterial.blendMode == MaterialBlendMode::Transparent ||
        activeMaterial.blendMode == MaterialBlendMode::Additive ||
        activeMaterial.blendMode == MaterialBlendMode::Overlay;
    if (transparent)
    {
        glEnable(GL_BLEND);
        if (activeMaterial.blendMode == MaterialBlendMode::Additive)
        {
            glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        }
        else
        {
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        }
    }

    const bool overlay = activeMaterial.blendMode == MaterialBlendMode::Overlay;
    if (overlay) glDisable(GL_DEPTH_TEST);
    glBindVertexArray(mesh->vao);
    glDrawElements(GL_TRIANGLES, mesh->indexCount, GL_UNSIGNED_INT, nullptr);
    if (overlay) glEnable(GL_DEPTH_TEST);
    if (transparent)
    {
        glDisable(GL_BLEND);
    }
    ++m_Stats.drawCalls;
    ++m_Stats.visibleMeshCount;
    m_Stats.triangleCount += static_cast<uint32_t>(mesh->indexCount / 3);
}

void Renderer::BeginFrame(const GLuint framebuffer, const int width, const int height)
{
    m_Stats = {};
    m_Stats.renderTargetWidth = width;
    m_Stats.renderTargetHeight = height;
    m_Stats.gpuTimingAvailable = m_GpuTimingSupported;
    m_Stats.gpuFrameTimeMs = m_LastGpuFrameTimeMs;
#ifdef _DEBUG
    m_Stats.liveFramebuffers = GLFramebuffer::LiveCount();
    m_Stats.liveRenderbuffers = GLRenderbuffer::LiveCount();
    m_Stats.liveTextures = GLTexture::LiveCount();
    m_Stats.liveVertexArrays = GLVertexArray::LiveCount();
    m_Stats.liveBuffers = GLBuffer::LiveCount();
    m_Stats.liveQueries = GLQuery::LiveCount();
#endif
    m_CurrentMaterialSignature = {};
    m_ActiveFramebuffer = framebuffer;
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glViewport(0, 0, width, height);
    glEnable(GL_DEPTH_TEST);
    glClearColor(m_CurrentSkyColor.r, m_CurrentSkyColor.g, m_CurrentSkyColor.b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    shader.Use();
    m_CurrentTexture = 0;
    BeginGpuFrameTiming();
}

void Renderer::SetupCamera(const Camera& cam, const bool drawEditorGrid)
{
    const glm::mat4 view = glm::lookAt(cam.position, cam.position + cam.forward, cam.up);
    const glm::mat4 proj = glm::perspective(glm::radians(cam.fov), cam.aspect, cam.nearPlane, cam.farPlane);
    const glm::mat4 viewProj = proj * view;
    m_CurrentViewProj = viewProj;
    m_CurrentCameraPosition = cam.position;
    m_CurrentCameraFarPlane = cam.farPlane;

    glUniformMatrix4fv(uniforms.viewProj, 1, GL_FALSE, glm::value_ptr(viewProj));
    glUniform3fv(uniforms.cameraPos, 1, glm::value_ptr(cam.position));

    if (drawEditorGrid && editorMode && snapGridVisible && debugShaderAvailable)
    {
        DrawEditorGrid(cam);
    }
}

void Renderer::ResolvePostProcessVolumes(
    const EntityManager& entities,
    const ComponentManager& comps,
    const Camera& cam)
{
    ResolvedPostProcess defaults;
    defaults.enabled = postProcessingEnabled;
    defaults.gamma = gamma;
    defaults.exposure = exposure;
    defaults.contrast = contrast;
    defaults.saturation = saturation;
    defaults.vignette = vignette;
    defaults.vignetteStrength = vignetteStrength;
    defaults.chromaticAberration = chromaticAberration;
    defaults.toneMapping = ToneMappingMode::ACES;
    defaults.fxaa = true;
    std::vector<PostProcessVolumeSample> volumes;
    for (EntityID id = 0; id < entities.GetMaxEntities(); ++id)
    {
        const Entity entity = entities.GetEntity(id);
        if (!entities.IsAlive(entity) || !comps.HasComponent<PostProcessVolumeComponent>(entity)) continue;
        PostProcessVolumeSample sample;
        sample.entity = entity;
        sample.settings = comps.GetComponent<PostProcessVolumeComponent>(entity);
        if (comps.HasComponent<TransformComponent>(entity))
        {
            const auto& transform = comps.GetComponent<TransformComponent>(entity);
            sample.center = ToGlm(transform.position);
            sample.extents = glm::abs(ToGlm(transform.scale));
        }
        volumes.push_back(std::move(sample));
    }
    m_ResolvedPost = PostProcessPipeline::Resolve(defaults, volumes, cam.position);
    const bool lowQuality = m_ActiveRenderProfile.quality == RenderQualityTier::Low || IsRetroActive();
    m_PostProcessPasses = PostProcessPipeline::BuildPassPlan(m_ResolvedPost,
        std::max(m_FramebufferWidth, 1), std::max(m_FramebufferHeight, 1), lowQuality);
    ResolveEnvironment(entities, comps);
}

void Renderer::ResolveEnvironment(const EntityManager& entities, const ComponentManager& comps)
{
    m_CurrentAmbientColor = { 0.18f, 0.20f, 0.24f };
    m_CurrentSkyColor = { 0.10f, 0.12f, 0.25f };
    m_CurrentFogColor = retroSettings.fogColor;
    m_CurrentEnvironmentTexture.clear();
    m_CurrentFogStart = retroSettings.fogStart;
    m_CurrentFogEnd = retroSettings.fogEnd;
    bool environmentFog = false;
    float environmentExposure = 1.0f;
    if (comps.IsComponentRegistered<EnvironmentComponent>())
    {
        for (EntityID id = 0; id < entities.GetMaxEntities(); ++id)
        {
            const Entity entity = entities.GetEntity(id);
            if (!entities.IsAlive(entity) || !comps.HasComponent<EnvironmentComponent>(entity)) continue;
            const auto& environment = comps.GetComponent<EnvironmentComponent>(entity);
            m_CurrentAmbientColor = environment.ambientColor;
            m_CurrentSkyColor = environment.skyColor;
            m_CurrentFogColor = environment.fogColor;
            m_CurrentEnvironmentTexture = environment.skyboxPath;
            m_CurrentFogStart = environment.fogStart;
            m_CurrentFogEnd = environment.fogEnd;
            environmentFog = environment.globalFog;
            environmentExposure = environment.exposure;
            break;
        }
    }
    m_CurrentFogEnabled = IsRetroActive() ? m_ActiveRenderProfile.distanceFog : (m_ActiveRenderProfile.fog && environmentFog);
    m_ResolvedPost.exposure *= std::max(environmentExposure, 0.0f);
}

void Renderer::DrawEditorGrid(const Camera& cam)
{
    if (m_GridVao == 0 || m_GridVbo == 0)
    {
        return;
    }

    const float step = std::max(snapStep, 0.1f);
    const float originX = std::floor(cam.position.x / step) * step;
    const float originZ = std::floor(cam.position.z / step) * step;

    std::vector<glm::vec3> vertices;
    vertices.reserve(180);

    for (float x = -kEditorGridHalfSize; x <= kEditorGridHalfSize; x += step)
    {
        const float worldX = originX + x;
        if (std::abs(worldX - originX) <= 0.0001f)
        {
            continue;
        }

        vertices.emplace_back(worldX, kEditorGridHeight, originZ - kEditorGridHalfSize);
        vertices.emplace_back(worldX, kEditorGridHeight, originZ + kEditorGridHalfSize);
    }

    for (float z = -kEditorGridHalfSize; z <= kEditorGridHalfSize; z += step)
    {
        const float worldZ = originZ + z;
        if (std::abs(worldZ - originZ) <= 0.0001f)
        {
            continue;
        }

        vertices.emplace_back(originX - kEditorGridHalfSize, kEditorGridHeight, worldZ);
        vertices.emplace_back(originX + kEditorGridHalfSize, kEditorGridHeight, worldZ);
    }

    const GLsizei gridVertexCount = static_cast<GLsizei>(vertices.size());
    vertices.emplace_back(originX - kEditorGridHalfSize, 0.0f, originZ);
    vertices.emplace_back(originX + kEditorGridHalfSize, 0.0f, originZ);
    vertices.emplace_back(originX, 0.0f, originZ - kEditorGridHalfSize);
    vertices.emplace_back(originX, 0.0f, originZ + kEditorGridHalfSize);

    debugShader.Use();
    const glm::mat4 identity(1.0f);
    glUniformMatrix4fv(debugUniforms.model, 1, GL_FALSE, glm::value_ptr(identity));
    glUniformMatrix4fv(debugUniforms.viewProj, 1, GL_FALSE, glm::value_ptr(m_CurrentViewProj));

    glBindVertexArray(m_GridVao);
    glBindBuffer(GL_ARRAY_BUFFER, m_GridVbo);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(glm::vec3), vertices.data(), GL_DYNAMIC_DRAW);

    glDisable(GL_DEPTH_TEST);
    glLineWidth(1.0f);
    if (gridVertexCount > 0)
    {
        glUniform3f(debugUniforms.color, 0.45f, 0.45f, 0.52f);
        glDrawArrays(GL_LINES, 0, gridVertexCount);
    }

    glUniform3f(debugUniforms.color, 0.65f, 0.15f, 0.15f);
    glDrawArrays(GL_LINES, gridVertexCount, 2);
    glUniform3f(debugUniforms.color, 0.15f, 0.65f, 0.15f);
    glDrawArrays(GL_LINES, gridVertexCount + 2, 2);
    glEnable(GL_DEPTH_TEST);

    glBindVertexArray(0);
    shader.Use();
    glUniformMatrix4fv(uniforms.viewProj, 1, GL_FALSE, glm::value_ptr(m_CurrentViewProj));
    glUniform3fv(uniforms.cameraPos, 1, glm::value_ptr(cam.position));
}

void Renderer::DrawParticleEffects(
    const EntityManager& entities,
    const ComponentManager& comps,
    const glm::mat4& viewProj)
{
    struct ParticleVertex
    {
        glm::vec3 position{ 0.0f, 0.0f, 0.0f };
        glm::vec4 color{ 1.0f, 1.0f, 1.0f, 1.0f };
        float size = 1.0f;
    };

    std::vector<ParticleVertex> vertices;
    const float timeSeconds = RendererTimeSeconds();
    std::size_t remainingParticles = m_ParticleBudget;

    for (EntityID id = 0; id < entities.GetMaxEntities(); ++id)
    {
        const Entity entity = entities.GetEntity(id);
        if (!entities.IsAlive(entity) ||
            !comps.HasComponent<TransformComponent>(entity) ||
            !comps.HasComponent<ParticleEffectComponent>(entity))
        {
            continue;
        }

        if (remainingParticles == 0) break;
        const auto& particle = comps.GetComponent<ParticleEffectComponent>(entity);
        if (!particle.enabled || (!particle.previewPlaying && !particle.playOnStart))
        {
            continue;
        }

        const auto& transform = comps.GetComponent<TransformComponent>(entity);
        const glm::vec3 origin(transform.position.x, transform.position.y, transform.position.z);
        const float duration = std::max(particle.duration, 0.05f);
        const int requestedParticleCount = std::clamp(
            static_cast<int>(std::ceil(std::max(particle.emissionRate, 1.0f) * duration)),
            1,
            512);
        const int particleCount = static_cast<int>(std::min<std::size_t>(
            static_cast<std::size_t>(requestedParticleCount), remainingParticles));
        remainingParticles -= static_cast<std::size_t>(particleCount);

        vertices.reserve(vertices.size() + static_cast<std::size_t>(particleCount));
        for (int index = 0; index < particleCount; ++index)
        {
            const float phase = static_cast<float>(index) / static_cast<float>(particleCount);
            float age = std::fmod(timeSeconds + phase * duration, duration);
            if (!particle.looping && timeSeconds > duration)
            {
                age = duration;
            }

            const float t = std::clamp(age / duration, 0.0f, 1.0f);
            const std::uint32_t seed = entity.id * 9781u + static_cast<std::uint32_t>(index) * 6271u + 31u;
            const glm::vec3 direction = StableDirection(seed, particle.spreadAngle);
            const float speedJitter = 0.65f + StableUnitRandom(seed + 19u) * 0.7f;
            const glm::vec3 drift = direction * particle.speed * speedJitter * age;
            const glm::vec3 gravity = glm::vec3(0.0f, -0.35f * age * age, 0.0f);

            ParticleVertex vertex;
            vertex.position = origin + drift + gravity;
            vertex.color = glm::mix(particle.startColor, particle.endColor, t);
            vertex.size = std::max(glm::mix(particle.startSize, particle.endSize, t) * 80.0f, 1.0f);
            vertices.push_back(vertex);
        }
    }

    if (vertices.empty())
    {
        return;
    }

    particleShader.Use();
    glUniformMatrix4fv(particleUniforms.viewProj, 1, GL_FALSE, glm::value_ptr(viewProj));
    glBindVertexArray(m_ParticleVao);
    glBindBuffer(GL_ARRAY_BUFFER, m_ParticleVbo);
    glBufferData(
        GL_ARRAY_BUFFER,
        static_cast<GLsizeiptr>(vertices.size() * sizeof(ParticleVertex)),
        vertices.data(),
        GL_DYNAMIC_DRAW);

    glEnable(GL_PROGRAM_POINT_SIZE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glDrawArrays(GL_POINTS, 0, static_cast<GLsizei>(vertices.size()));
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glBindVertexArray(0);
    shader.Use();
    glUniformMatrix4fv(uniforms.viewProj, 1, GL_FALSE, glm::value_ptr(viewProj));

    ++m_Stats.drawCalls;
}

void Renderer::SetupLighting(const EntityManager& entities, const ComponentManager& comps, const Camera& cam)
{
    m_LightingFrame = RuntimeLighting::BuildFrame(entities, comps, cam.position, cam.forward, cam.fov, cam.aspect, cam.farPlane,
        m_ActiveRenderProfile.lightLimit, m_ActiveRenderProfile.shadowCascades,
        m_ActiveRenderProfile.shadowResolution, m_Capabilities.maximumTextureSize);
    RenderShadowAtlas(entities, comps, cam);
    std::array<glm::vec4, RuntimeLightingFrame::ShaderLightLimit> positions{};
    std::array<glm::vec4, RuntimeLightingFrame::ShaderLightLimit> directions{};
    std::array<glm::vec4, RuntimeLightingFrame::ShaderLightLimit> colors{};
    std::array<glm::vec4, RuntimeLightingFrame::ShaderLightLimit> spotAngles{};
    for (std::size_t index = 0; index < m_LightingFrame.lights.size(); ++index)
    {
        const RuntimeLight& light = m_LightingFrame.lights[index];
        positions[index] = glm::vec4(light.position, static_cast<float>(static_cast<int>(light.type)));
        directions[index] = glm::vec4(light.direction, light.range);
        colors[index] = glm::vec4(light.color, light.intensity);
        spotAngles[index] = glm::vec4(light.innerCos, light.outerCos, static_cast<float>(light.layerMask != 0u), 0.0f);
    }
    glUniform1i(uniforms.lightCount, static_cast<GLint>(m_LightingFrame.lights.size()));
    if (!m_LightingFrame.lights.empty())
    {
        glUniform4fv(uniforms.lightPositionType, static_cast<GLsizei>(m_LightingFrame.lights.size()), glm::value_ptr(positions[0]));
        glUniform4fv(uniforms.lightDirectionRange, static_cast<GLsizei>(m_LightingFrame.lights.size()), glm::value_ptr(directions[0]));
        glUniform4fv(uniforms.lightColorIntensity, static_cast<GLsizei>(m_LightingFrame.lights.size()), glm::value_ptr(colors[0]));
        glUniform4fv(uniforms.lightSpotAngles, static_cast<GLsizei>(m_LightingFrame.lights.size()), glm::value_ptr(spotAngles[0]));
    }
    glUniform1i(uniforms.shadowCount, static_cast<GLint>(m_ShadowSliceCount));
    if (m_ShadowSliceCount > 0)
    {
        glUniformMatrix4fv(uniforms.shadowMatrices, static_cast<GLsizei>(m_ShadowSliceCount), GL_FALSE, glm::value_ptr(m_ShadowMatrices[0]));
        glUniform4fv(uniforms.shadowRects, static_cast<GLsizei>(m_ShadowSliceCount), glm::value_ptr(m_ShadowRects[0]));
        glUniform4fv(uniforms.shadowMeta, static_cast<GLsizei>(m_ShadowSliceCount), glm::value_ptr(m_ShadowMeta[0]));
        glUniform1iv(uniforms.shadowFilter, static_cast<GLsizei>(m_ShadowSliceCount), m_ShadowFilters.data());
    }
    glActiveTexture(GL_TEXTURE8); glBindTexture(GL_TEXTURE_2D, m_ShadowAtlasTexture); glActiveTexture(GL_TEXTURE0);
    glUniform3fv(uniforms.ambientColor, 1, glm::value_ptr(m_LightingFrame.ambient));
    glUniform3fv(uniforms.cameraPos, 1, glm::value_ptr(cam.position));
    m_Stats.consideredLights = static_cast<uint32_t>(m_LightingFrame.considered);
    m_Stats.selectedLights = static_cast<uint32_t>(m_LightingFrame.lights.size());
    m_Stats.rangeCulledLights = static_cast<uint32_t>(m_LightingFrame.culledByRange);
    m_Stats.frustumCulledLights = static_cast<uint32_t>(m_LightingFrame.culledByFrustum);
    m_Stats.budgetCulledLights = static_cast<uint32_t>(m_LightingFrame.culledByBudget);
    m_Stats.shadowAtlasSlices = static_cast<uint32_t>(m_LightingFrame.shadowAtlas.size());
}

void Renderer::RenderScene(const EntityManager& entities,
    const ComponentManager& comps,
    const Entity selectedEntity,
    const bool drawDebugOverlays)
{
    const bool wireframeMode = viewMode == ViewMode::Wireframe;
    if (wireframeMode)
    {
        glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
    }

    m_FrameSnapshot = RenderFrameExtractor::Extract(entities, comps, m_CurrentCameraPosition, m_CurrentCameraFarPlane);
    RenderSystem::Render(entities, comps, *this, m_CurrentCameraPosition, m_CurrentCameraFarPlane);
    m_Stats.stateChanges = m_FrameSnapshot.estimatedStateChanges;
    m_Stats.uploadBytes = m_FrameSnapshot.uploadBytes;
    DrawParticleEffects(entities, comps, m_CurrentViewProj);
    if (drawDebugOverlays)
    {
        DrawPhysicsDebug(entities, comps, selectedEntity, m_CurrentViewProj);
        DrawNavigationDebug(entities, comps, selectedEntity, m_CurrentViewProj);
        DrawLightDebug(entities, comps, selectedEntity, m_CurrentViewProj);
    }

    if (wireframeMode)
    {
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    }
}

void Renderer::DrawPhysicsDebug(const EntityManager& entities,
    const ComponentManager& comps,
    const Entity selectedEntity,
    const glm::mat4& viewProj)
{
    if (!editorMode || !collisionDebugVisible || !debugShaderAvailable)
    {
        return;
    }

    const Mesh* debugMesh = ResourceManager::GetMesh("builtin://cube");
    if (debugMesh == nullptr || !debugMesh->IsValid())
    {
        return;
    }

    glEnable(GL_DEPTH_TEST);
    glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
    glLineWidth(2.0f);
    debugShader.Use();
    glUniformMatrix4fv(debugUniforms.viewProj, 1, GL_FALSE, glm::value_ptr(viewProj));

    for (uint32_t id = 0; id < entities.GetMaxEntities(); ++id)
    {
        const Entity entity = entities.GetEntity(id);
        if (!entities.IsAlive(entity) ||
            !comps.HasComponent<TransformComponent>(entity) ||
            !comps.HasComponent<ColliderComponent>(entity))
        {
            continue;
        }

        const auto& transform = comps.GetComponent<TransformComponent>(entity);
        const auto& collider = comps.GetComponent<ColliderComponent>(entity);
        const glm::vec3 entityPosition(transform.position.x, transform.position.y, transform.position.z);
        const glm::vec3 colliderScale(
            transform.scale.x * collider.halfExtents.x * 2.0f,
            transform.scale.y * collider.halfExtents.y * 2.0f,
            transform.scale.z * collider.halfExtents.z * 2.0f);

        TransformComponent debugTransform = transform;
        debugTransform.scale.x *= collider.halfExtents.x * 2.0f;
        debugTransform.scale.y *= collider.halfExtents.y * 2.0f;
        debugTransform.scale.z *= collider.halfExtents.z * 2.0f;

        glm::vec3 color(0.25f, 0.9f, 1.0f);
        if (entity.id == selectedEntity.id)
        {
            color = glm::vec3(1.0f, 0.85f, 0.2f);
        }
        else if (comps.HasComponent<PhysicsComponent>(entity) &&
            comps.GetComponent<PhysicsComponent>(entity).grounded)
        {
            color = glm::vec3(0.3f, 1.0f, 0.4f);
        }

        const glm::mat4 model = BuildModelMatrix(debugTransform);
        glUniformMatrix4fv(debugUniforms.model, 1, GL_FALSE, glm::value_ptr(model));
        glUniform3fv(debugUniforms.color, 1, glm::value_ptr(color));
        glBindVertexArray(debugMesh->vao);
        glDrawElements(GL_TRIANGLES, debugMesh->indexCount, GL_UNSIGNED_INT, nullptr);

        if (collisionGroundedVisible &&
            comps.HasComponent<PhysicsComponent>(entity) &&
            comps.GetComponent<PhysicsComponent>(entity).grounded)
        {
            const glm::vec3 groundedScale(
                colliderScale.x * 0.55f,
                std::max(colliderScale.y * 0.05f, 0.03f),
                colliderScale.z * 0.55f);
            const glm::vec3 groundedCenter(
                entityPosition.x,
                entityPosition.y - (colliderScale.y * 0.5f) - groundedScale.y,
                entityPosition.z);
            const glm::mat4 groundedModel = BuildDebugBoxModel(groundedCenter, groundedScale);
            const glm::vec3 groundedColor = entity.id == selectedEntity.id
                ? glm::vec3(1.0f, 0.95f, 0.35f)
                : glm::vec3(0.2f, 1.0f, 0.35f);

            glUniformMatrix4fv(debugUniforms.model, 1, GL_FALSE, glm::value_ptr(groundedModel));
            glUniform3fv(debugUniforms.color, 1, glm::value_ptr(groundedColor));
            glDrawElements(GL_TRIANGLES, debugMesh->indexCount, GL_UNSIGNED_INT, nullptr);
        }

        if (collisionVelocityVisible && comps.HasComponent<PhysicsComponent>(entity))
        {
            const auto& physics = comps.GetComponent<PhysicsComponent>(entity);
            const float speed = glm::length(physics.velocity);
            if (speed > 0.01f)
            {
                const glm::mat4 velocityModel = BuildVelocityIndicatorModel(
                    entityPosition + glm::vec3(0.0f, colliderScale.y * 0.5f, 0.0f),
                    physics.velocity);
                const glm::vec3 velocityColor = entity.id == selectedEntity.id
                    ? glm::vec3(1.0f, 0.55f, 0.2f)
                    : glm::vec3(1.0f, 0.25f, 0.25f);

                glUniformMatrix4fv(debugUniforms.model, 1, GL_FALSE, glm::value_ptr(velocityModel));
                glUniform3fv(debugUniforms.color, 1, glm::value_ptr(velocityColor));
                glDrawElements(GL_TRIANGLES, debugMesh->indexCount, GL_UNSIGNED_INT, nullptr);
            }
        }
    }

    glBindVertexArray(0);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    shader.Use();
}

void Renderer::DrawEditorDebugOverlays(const EntityManager& entities,
    const ComponentManager& comps,
    const Camera& cam,
    const Entity selectedEntity,
    const GLuint framebuffer,
    const int width,
    const int height)
{
    if (!editorMode)
    {
        return;
    }

    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glViewport(0, 0, width, height);
    glEnable(GL_DEPTH_TEST);
    shader.Use();
    SetupCamera(cam, true);
    DrawPhysicsDebug(entities, comps, selectedEntity, m_CurrentViewProj);
    DrawNavigationDebug(entities, comps, selectedEntity, m_CurrentViewProj);
    DrawLightDebug(entities, comps, selectedEntity, m_CurrentViewProj);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Renderer::DrawNavigationDebug(const EntityManager& entities,
    const ComponentManager& comps,
    const Entity selectedEntity,
    const glm::mat4& viewProj)
{
    if (!editorMode || !navigationDebugVisible || !debugShaderAvailable)
    {
        return;
    }

    const Mesh* debugMesh = ResourceManager::GetMesh("builtin://cube");
    if (debugMesh == nullptr || !debugMesh->IsValid())
    {
        return;
    }

    glEnable(GL_DEPTH_TEST);
    glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
    glLineWidth(1.5f);
    debugShader.Use();
    glUniformMatrix4fv(debugUniforms.viewProj, 1, GL_FALSE, glm::value_ptr(viewProj));
    glBindVertexArray(debugMesh->vao);

    for (uint32_t id = 0; id < entities.GetMaxEntities(); ++id)
    {
        const Entity entity = entities.GetEntity(id);
        if (!entities.IsAlive(entity) ||
            !comps.HasComponent<TransformComponent>(entity) ||
            !comps.HasComponent<NavWaypointComponent>(entity))
        {
            continue;
        }

        const auto& transform = comps.GetComponent<TransformComponent>(entity);
        const auto& waypoint = comps.GetComponent<NavWaypointComponent>(entity);
        const glm::vec3 origin = ToGlm(transform.position);
        const glm::vec3 nodeColor = entity == selectedEntity
            ? glm::vec3(1.0f, 0.85f, 0.25f)
            : glm::vec3(0.25f, 0.95f, 0.9f);

        const glm::mat4 nodeModel = BuildDebugBoxModel(origin, glm::vec3(0.25f));
        glUniformMatrix4fv(debugUniforms.model, 1, GL_FALSE, glm::value_ptr(nodeModel));
        glUniform3fv(debugUniforms.color, 1, glm::value_ptr(nodeColor));
        glDrawElements(GL_TRIANGLES, debugMesh->indexCount, GL_UNSIGNED_INT, nullptr);

        for (const Entity link : waypoint.links)
        {
            if (!entities.IsAlive(link) || !comps.HasComponent<TransformComponent>(link))
            {
                continue;
            }

            const auto& targetTransform = comps.GetComponent<TransformComponent>(link);
            const glm::vec3 target = ToGlm(targetTransform.position);
            const glm::mat4 linkModel = BuildVelocityIndicatorModel(origin, target - origin);
            glUniformMatrix4fv(debugUniforms.model, 1, GL_FALSE, glm::value_ptr(linkModel));
            glUniform3fv(debugUniforms.color, 1, glm::value_ptr(glm::vec3(0.2f, 0.75f, 1.0f)));
            glDrawElements(GL_TRIANGLES, debugMesh->indexCount, GL_UNSIGNED_INT, nullptr);
        }
    }

    glBindVertexArray(0);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    shader.Use();
}

void Renderer::DrawLightDebug(const EntityManager& entities,
    const ComponentManager& comps,
    const Entity selectedEntity,
    const glm::mat4& viewProj)
{
    if (!editorMode || !lightGizmoVisible || !debugShaderAvailable)
    {
        return;
    }

    const Mesh* debugMesh = ResourceManager::GetMesh("builtin://cube");
    if (debugMesh == nullptr || !debugMesh->IsValid())
    {
        return;
    }

    glEnable(GL_DEPTH_TEST);
    glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
    glLineWidth(2.0f);
    debugShader.Use();
    glUniformMatrix4fv(debugUniforms.viewProj, 1, GL_FALSE, glm::value_ptr(viewProj));
    glBindVertexArray(debugMesh->vao);

    for (uint32_t id = 0; id < entities.GetMaxEntities(); ++id)
    {
        const Entity entity = entities.GetEntity(id);
        if (!entities.IsAlive(entity) ||
            !comps.HasComponent<LightComponent>(entity) ||
            !comps.HasComponent<TransformComponent>(entity))
        {
            continue;
        }

        const auto& light = comps.GetComponent<LightComponent>(entity);
        const auto& transform = comps.GetComponent<TransformComponent>(entity);
        const glm::vec3 origin = ToGlm(transform.position);
        const glm::vec3 direction = glm::length(light.direction) > 0.0001f
            ? glm::normalize(light.direction)
            : glm::vec3(0.0f, -1.0f, 0.0f);
        const bool selected = entity.id == selectedEntity.id;

        const glm::vec3 originColor = selected
            ? glm::vec3(1.0f, 0.9f, 0.3f)
            : glm::vec3(1.0f, 0.75f, 0.2f);
        const glm::vec3 beamColor = selected
            ? glm::vec3(1.0f, 0.95f, 0.5f)
            : glm::vec3(1.0f, 0.9f, 0.45f);
        const glm::vec3 targetColor = selected
            ? glm::vec3(0.95f, 0.8f, 0.2f)
            : glm::vec3(0.85f, 0.65f, 0.15f);

        const glm::mat4 originModel = BuildDebugBoxModel(origin, glm::vec3(0.25f));
        glUniformMatrix4fv(debugUniforms.model, 1, GL_FALSE, glm::value_ptr(originModel));
        glUniform3fv(debugUniforms.color, 1, glm::value_ptr(originColor));
        glDrawElements(GL_TRIANGLES, debugMesh->indexCount, GL_UNSIGNED_INT, nullptr);

        const glm::vec3 beamVelocity = -direction * (2.5f + std::max(light.intensity, 0.25f));
        const glm::mat4 beamModel = BuildVelocityIndicatorModel(origin, beamVelocity);
        glUniformMatrix4fv(debugUniforms.model, 1, GL_FALSE, glm::value_ptr(beamModel));
        glUniform3fv(debugUniforms.color, 1, glm::value_ptr(beamColor));
        glDrawElements(GL_TRIANGLES, debugMesh->indexCount, GL_UNSIGNED_INT, nullptr);

        const glm::vec3 targetCenter = origin - direction * 4.0f;
        const glm::mat4 targetModel = BuildDebugBoxModel(targetCenter, glm::vec3(0.7f, 0.04f, 0.7f));
        glUniformMatrix4fv(debugUniforms.model, 1, GL_FALSE, glm::value_ptr(targetModel));
        glUniform3fv(debugUniforms.color, 1, glm::value_ptr(targetColor));
        glDrawElements(GL_TRIANGLES, debugMesh->indexCount, GL_UNSIGNED_INT, nullptr);
    }

    glBindVertexArray(0);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    shader.Use();
}

void Renderer::EndFrame()
{
    EndGpuFrameTiming();
    glBindVertexArray(0);
    if (m_CurrentTexture != 0)
    {
        glBindTexture(GL_TEXTURE_2D, 0);
        m_CurrentTexture = 0;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    m_ActiveFramebuffer = 0;
}

void Renderer::BeginGpuFrameTiming()
{
    if (!m_GpuTimingSupported)
    {
        return;
    }

    m_GpuFrameQuery.Ensure();
    if (m_GpuQueryPending)
    {
        GLint available = 0;
        glGetQueryObjectiv(m_GpuFrameQuery.id, GL_QUERY_RESULT_AVAILABLE, &available);
        if (available == GL_TRUE)
        {
            GLuint64 elapsedNanoseconds = 0;
            glGetQueryObjectui64v(m_GpuFrameQuery.id, GL_QUERY_RESULT, &elapsedNanoseconds);
            m_LastGpuFrameTimeMs = static_cast<double>(elapsedNanoseconds) / 1000000.0;
            m_Stats.gpuFrameTimeMs = m_LastGpuFrameTimeMs;
            m_GpuQueryPending = false;
        }
    }

    if (!m_GpuQueryPending)
    {
        glBeginQuery(GL_TIME_ELAPSED, m_GpuFrameQuery.id);
        m_GpuQueryActive = true;
    }
}

void Renderer::EndGpuFrameTiming()
{
    if (!m_GpuTimingSupported || !m_GpuQueryActive)
    {
        return;
    }

    glEndQuery(GL_TIME_ELAPSED);
    m_GpuQueryActive = false;
    m_GpuQueryPending = true;
}

bool Renderer::IsMaterialSwitch(const MaterialComponent& material, const bool usingTexture, const GLuint textureId) const
{
    if (!m_CurrentMaterialSignature.valid)
    {
        return true;
    }

    return m_CurrentMaterialSignature.useTexture != usingTexture ||
        m_CurrentMaterialSignature.textureId != textureId ||
        m_CurrentMaterialSignature.viewMode != viewMode ||
        m_CurrentMaterialSignature.albedo.x != material.albedo.x ||
        m_CurrentMaterialSignature.albedo.y != material.albedo.y ||
        m_CurrentMaterialSignature.albedo.z != material.albedo.z ||
        m_CurrentMaterialSignature.tint.x != material.tint.x ||
        m_CurrentMaterialSignature.tint.y != material.tint.y ||
        m_CurrentMaterialSignature.tint.z != material.tint.z ||
        m_CurrentMaterialSignature.tiling.x != material.tiling.x ||
        m_CurrentMaterialSignature.tiling.y != material.tiling.y ||
        m_CurrentMaterialSignature.offset.x != material.offset.x ||
        m_CurrentMaterialSignature.offset.y != material.offset.y ||
        m_CurrentMaterialSignature.specular != material.specular ||
        m_CurrentMaterialSignature.shininess != material.shininess ||
        m_CurrentMaterialSignature.roughness != material.roughness ||
        m_CurrentMaterialSignature.metallic != material.metallic ||
        m_CurrentMaterialSignature.ambientOcclusion != material.ambientOcclusion ||
        m_CurrentMaterialSignature.emissionStrength != material.emissionStrength ||
        m_CurrentMaterialSignature.opacity != material.opacity ||
        m_CurrentMaterialSignature.blendMode != material.blendMode ||
        m_CurrentMaterialSignature.twoSided != material.twoSided ||
        m_CurrentMaterialSignature.normalTexture != material.normalTexture ||
        m_CurrentMaterialSignature.roughnessTexture != material.roughnessTexture ||
        m_CurrentMaterialSignature.metallicTexture != material.metallicTexture ||
        m_CurrentMaterialSignature.ambientOcclusionTexture != material.ambientOcclusionTexture ||
        m_CurrentMaterialSignature.emissionTexture != material.emissionTexture;
}

void Renderer::StoreMaterialSignature(const MaterialComponent& material, const bool usingTexture, const GLuint textureId)
{
    m_CurrentMaterialSignature.valid = true;
    m_CurrentMaterialSignature.useTexture = usingTexture;
    m_CurrentMaterialSignature.textureId = textureId;
    m_CurrentMaterialSignature.albedo = material.albedo;
    m_CurrentMaterialSignature.tint = material.tint;
    m_CurrentMaterialSignature.tiling = material.tiling;
    m_CurrentMaterialSignature.offset = material.offset;
    m_CurrentMaterialSignature.specular = material.specular;
    m_CurrentMaterialSignature.shininess = material.shininess;
    m_CurrentMaterialSignature.roughness = material.roughness;
    m_CurrentMaterialSignature.metallic = material.metallic;
    m_CurrentMaterialSignature.ambientOcclusion = material.ambientOcclusion;
    m_CurrentMaterialSignature.emissionStrength = material.emissionStrength;
    m_CurrentMaterialSignature.opacity = material.opacity;
    m_CurrentMaterialSignature.blendMode = material.blendMode;
    m_CurrentMaterialSignature.twoSided = material.twoSided;
    m_CurrentMaterialSignature.normalTexture = material.normalTexture;
    m_CurrentMaterialSignature.roughnessTexture = material.roughnessTexture;
    m_CurrentMaterialSignature.metallicTexture = material.metallicTexture;
    m_CurrentMaterialSignature.ambientOcclusionTexture = material.ambientOcclusionTexture;
    m_CurrentMaterialSignature.emissionTexture = material.emissionTexture;
    m_CurrentMaterialSignature.viewMode = viewMode;
}

bool Renderer::ApplyRenderProfile(const RenderProfileAsset& profile, std::string* errorOut)
{
    const auto validation = profile.Validate();
    if (!validation.IsValid()) { if (errorOut) *errorOut = validation.errors.front(); return false; }
    m_ActiveRenderProfile = profile;
    renderProfile = profile.pipeline == RenderPipelineFamily::RetroForward ? RenderProfile::RetroPSX : RenderProfile::Modern;
    retroSettings.enabled = profile.pipeline == RenderPipelineFamily::RetroForward;
    retroSettings.internalWidth = profile.retroWidth; retroSettings.internalHeight = profile.retroHeight;
    retroSettings.nearestTextureFiltering = !profile.linearFiltering; retroSettings.disableMipmaps = !profile.mipmaps;
    retroSettings.vertexSnapping = profile.vertexSnapping; retroSettings.vertexSnapStrength = profile.vertexSnapStrength;
    retroSettings.affineTextureWarping = profile.affineWarpExperimental; retroSettings.colorBanding = profile.colorQuantization;
    retroSettings.colorLevels = profile.colorLevels; retroSettings.orderedDithering = profile.orderedDithering;
    retroSettings.ditherMatrix = static_cast<int>(profile.ditherMatrix); retroSettings.distanceFog = profile.distanceFog;
    retroSettings.flatShading = profile.flatShading;
    retroSettings.shadingModel = profile.shading == RenderShadingModel::Unlit ? 2 : profile.shading == RenderShadingModel::VertexLit ? 1 : 0;
    retroSettings.upscaleMode = static_cast<int>(profile.upscale); retroSettings.textureResolutionLimit = profile.textureResolutionLimit;
    postProcessingEnabled = profile.postProcessing;
    gamma = profile.colorOutput == "Linear" ? 1.0f : 2.2f;
    if (errorOut) errorOut->clear();
    return true;
}

bool Renderer::IsRetroActive() const
{
    return renderProfile == RenderProfile::RetroPSX && retroSettings.enabled;
}

void Renderer::PresentToScreen(const int width, const int height)
{
    const bool retroActive = IsRetroActive();
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, width, height);
    glDisable(GL_DEPTH_TEST);
    glClear(GL_COLOR_BUFFER_BIT);

    if (!m_ResolvedPost.enabled && !retroActive)
    {
        glBindFramebuffer(GL_READ_FRAMEBUFFER, m_FBO);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
        glBlitFramebuffer(0, 0, m_FramebufferWidth, m_FramebufferHeight, 0, 0, width, height, GL_COLOR_BUFFER_BIT, GL_LINEAR);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        return;
    }

    postShader.Use();
    glUniform1f(postUniforms.gamma, m_ResolvedPost.gamma);
    glUniform1f(postUniforms.exposure, m_ResolvedPost.exposure);
    glUniform1f(postUniforms.contrast, m_ResolvedPost.contrast);
    glUniform1f(postUniforms.saturation, m_ResolvedPost.saturation);
    glUniform1i(postUniforms.vignette, m_ResolvedPost.vignette ? 1 : 0);
    glUniform1f(postUniforms.vignetteStrength, m_ResolvedPost.vignetteStrength);
    glUniform1f(postUniforms.chromaticAberration, m_ResolvedPost.chromaticAberration);
    glUniform1i(postUniforms.retroEnabled, retroActive ? 1 : 0);
    glUniform1i(postUniforms.colorBanding, retroSettings.colorBanding ? 1 : 0);
    glUniform1i(postUniforms.orderedDithering, retroSettings.orderedDithering ? 1 : 0);
    glUniform1i(postUniforms.colorLevels, std::max(retroSettings.colorLevels, 2));
    glUniform1i(postUniforms.toneMapping, static_cast<int>(m_ResolvedPost.toneMapping));
    const bool allowBloom = m_ResolvedPost.bloom && m_ActiveRenderProfile.quality != RenderQualityTier::Low;
    glUniform1i(postUniforms.bloomEnabled, allowBloom ? 1 : 0);
    glUniform1f(postUniforms.bloomIntensity, m_ResolvedPost.bloomIntensity);
    glUniform1f(postUniforms.bloomThreshold, m_ResolvedPost.bloomThreshold);
    glUniform1f(postUniforms.bloomSoftKnee, m_ResolvedPost.bloomSoftKnee);
    const int bloomLevels = allowBloom ? (m_ActiveRenderProfile.quality == RenderQualityTier::Ultra ? 5 : m_ActiveRenderProfile.quality == RenderQualityTier::High ? 4 : 3) : 0;
    glUniform1i(postUniforms.bloomLevels, bloomLevels);
    glUniform1i(postUniforms.fxaa, m_ResolvedPost.fxaa ? 1 : 0);
    glUniform2f(postUniforms.inverseResolution, 1.0f / std::max(m_FramebufferWidth, 1), 1.0f / std::max(m_FramebufferHeight, 1));
    int lutSize = 0;
    const GLuint lutTexture = m_ResolvedPost.colorGrading && !m_ResolvedPost.lutPath.empty()
        ? ResourceManager::GetCubeLut(m_ResolvedPost.lutPath, &lutSize) : 0;
    glUniform1i(postUniforms.useLut, lutTexture != 0 ? 1 : 0);
    glUniform1f(postUniforms.lutIntensity, std::clamp(m_ResolvedPost.lutIntensity, 0.0f, 1.0f));
    glUniform1f(postUniforms.lutSize, static_cast<float>(std::max(lutSize, 2)));
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, lutTexture);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, m_SceneTexture);
    if (allowBloom) glGenerateMipmap(GL_TEXTURE_2D);
    glBindVertexArray(m_PostQuadVao);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D, 0);
    shader.Use();
}

glm::mat4 Renderer::BuildModelMatrix(const TransformComponent& transform)
{
    glm::mat4 model(1.0f);
    model = glm::translate(model, glm::vec3(transform.position.x, transform.position.y, transform.position.z));
    model = glm::rotate(model, glm::radians(transform.rotation.x), glm::vec3(1.0f, 0.0f, 0.0f));
    model = glm::rotate(model, glm::radians(transform.rotation.y), glm::vec3(0.0f, 1.0f, 0.0f));
    model = glm::rotate(model, glm::radians(transform.rotation.z), glm::vec3(0.0f, 0.0f, 1.0f));
    model = glm::scale(model, glm::vec3(transform.scale.x, transform.scale.y, transform.scale.z));
    return model;
}

MaterialComponent Renderer::DefaultMaterial()
{
    return MaterialComponent{};
}
