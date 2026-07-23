#include "pch.h"
#include "Renderer.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <vector>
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
}

Renderer::~Renderer()
{
    Shutdown();
}

void Renderer::Init()
{
    const char* vs = R"(
        #version 330 core
        layout (location = 0) in vec3 aPos;
        layout (location = 1) in vec3 aNormal;
        layout (location = 2) in vec2 aUV;

        uniform mat4 u_Model;
        uniform mat4 u_ViewProj;
        uniform bool u_RetroEnabled;
        uniform bool u_VertexSnapping;
        uniform float u_VertexSnapStrength;
        uniform vec2 u_InternalResolution;

        out vec3 vNormal;
        out vec3 vWorldPos;
        out vec2 vUV;

        void main()
        {
            mat3 normalMatrix = transpose(inverse(mat3(u_Model)));
            vNormal = normalMatrix * aNormal;

            vec4 worldPos = u_Model * vec4(aPos, 1.0);
            vWorldPos = worldPos.xyz;
            vUV = aUV;

            vec4 clipPos = u_ViewProj * worldPos;
            if (u_RetroEnabled && u_VertexSnapping && clipPos.w != 0.0)
            {
                vec2 ndc = clipPos.xy / clipPos.w;
                vec2 snapScale = max(u_InternalResolution / max(u_VertexSnapStrength, 0.001), vec2(1.0));
                ndc = floor(ndc * snapScale) / snapScale;
                clipPos.xy = ndc * clipPos.w;
            }

            gl_Position = clipPos;
        }
    )";

    const char* fs = R"(
        #version 330 core

        in vec3 vNormal;
        in vec3 vWorldPos;
        in vec2 vUV;

        uniform vec3 u_Albedo;
        uniform vec3 u_Tint;
        uniform float u_Specular;
        uniform float u_Shininess;
        uniform vec3 u_LightDir;
        uniform vec3 u_LightColor;
        uniform vec3 u_CameraPos;
        uniform bool u_UseTexture;
        uniform sampler2D u_AlbedoTex;
        uniform vec2 u_MaterialTiling;
        uniform vec2 u_MaterialOffset;
        uniform float u_Opacity;
        uniform int u_RenderMode;
        uniform bool u_RetroEnabled;
        uniform bool u_ColorBanding;
        uniform bool u_OrderedDithering;
        uniform int u_ColorLevels;
        uniform bool u_DistanceFog;
        uniform float u_FogStart;
        uniform float u_FogEnd;
        uniform vec3 u_FogColor;

        out vec4 FragColor;

        float Bayer4(vec2 fragCoord)
        {
            int x = int(mod(fragCoord.x, 4.0));
            int y = int(mod(fragCoord.y, 4.0));
            int index = y * 4 + x;
            float values[16] = float[16](
                 0.0,  8.0,  2.0, 10.0,
                12.0,  4.0, 14.0,  6.0,
                 3.0, 11.0,  1.0,  9.0,
                15.0,  7.0, 13.0,  5.0
            );
            return (values[index] / 16.0) - 0.5;
        }

        void main()
        {
            vec2 materialUv = vUV * u_MaterialTiling + u_MaterialOffset;
            vec3 baseColor = u_UseTexture
                ? texture(u_AlbedoTex, materialUv).rgb
                : u_Albedo;
            baseColor *= u_Tint;

            vec3 N = normalize(vNormal);
            vec3 L = normalize(-u_LightDir);
            vec3 V = normalize(u_CameraPos - vWorldPos);
            vec3 H = normalize(L + V);

            if (u_RenderMode == 1)
            {
                FragColor = vec4(baseColor, 1.0);
                return;
            }

            if (u_RenderMode == 2)
            {
                vec3 reflected = reflect(-V, N);
                FragColor = vec4(abs(reflected), 1.0);
                return;
            }

            if (u_RenderMode == 4)
            {
                FragColor = vec4(normalize(N) * 0.5 + 0.5, 1.0);
                return;
            }

            float diffuse = max(dot(N, L), 0.0);
            float spec = pow(max(dot(N, H), 0.0), u_Shininess);
            vec3 specular = u_Specular * spec * u_LightColor;
            float ambient = 0.25;

            vec3 color = baseColor * (ambient + diffuse) + specular;
            if (u_RetroEnabled && u_DistanceFog)
            {
                float fogRange = max(u_FogEnd - u_FogStart, 0.001);
                float fogAmount = clamp((distance(u_CameraPos, vWorldPos) - u_FogStart) / fogRange, 0.0, 1.0);
                color = mix(color, u_FogColor, fogAmount);
            }

            if (u_RetroEnabled && u_ColorBanding)
            {
                float levels = float(max(u_ColorLevels, 2));
                if (u_OrderedDithering)
                {
                    color += Bayer4(gl_FragCoord.xy) / levels;
                }
                color = floor(clamp(color, 0.0, 1.0) * levels) / levels;
            }
            color = pow(color, vec3(1.0 / 2.2));

            FragColor = vec4(color, clamp(u_Opacity, 0.0, 1.0));
        }
    )";

    shader.Compile(vs, fs);

    const char* debugVs = R"(
        #version 330 core
        layout (location = 0) in vec3 aPos;

        uniform mat4 u_Model;
        uniform mat4 u_ViewProj;

        void main()
        {
            gl_Position = u_ViewProj * u_Model * vec4(aPos, 1.0);
        }
    )";

    const char* debugFs = R"(
        #version 330 core

        uniform vec3 u_Color;

        out vec4 FragColor;

        void main()
        {
            FragColor = vec4(u_Color, 1.0);
        }
    )";

    debugShader.Compile(debugVs, debugFs);

    const char* particleVs = R"(
        #version 330 core
        layout (location = 0) in vec3 aPos;
        layout (location = 1) in vec4 aColor;
        layout (location = 2) in float aSize;

        uniform mat4 u_ViewProj;

        out vec4 vColor;

        void main()
        {
            vColor = aColor;
            gl_Position = u_ViewProj * vec4(aPos, 1.0);
            gl_PointSize = max(aSize, 1.0);
        }
    )";

    const char* particleFs = R"(
        #version 330 core
        in vec4 vColor;
        out vec4 FragColor;

        void main()
        {
            vec2 uv = gl_PointCoord * 2.0 - 1.0;
            float dist = dot(uv, uv);
            if (dist > 1.0)
            {
                discard;
            }

            float softness = smoothstep(1.0, 0.12, dist);
            FragColor = vec4(vColor.rgb, vColor.a * softness);
        }
    )";

    particleShader.Compile(particleVs, particleFs);

    const char* postVs = R"(
        #version 330 core
        layout (location = 0) in vec2 aPos;
        layout (location = 1) in vec2 aUV;
        out vec2 vUV;
        void main()
        {
            vUV = aUV;
            gl_Position = vec4(aPos, 0.0, 1.0);
        }
    )";

    const char* postFs = R"(
        #version 330 core
        in vec2 vUV;
        uniform sampler2D u_SceneTexture;
        uniform float u_Gamma;
        uniform float u_Exposure;
        uniform float u_Contrast;
        uniform float u_Saturation;
        uniform bool u_Vignette;
        uniform float u_VignetteStrength;
        uniform float u_ChromaticAberration;
        uniform bool u_RetroEnabled;
        uniform bool u_ColorBanding;
        uniform bool u_OrderedDithering;
        uniform int u_ColorLevels;
        out vec4 FragColor;

        float Bayer4(vec2 fragCoord)
        {
            int x = int(mod(fragCoord.x, 4.0));
            int y = int(mod(fragCoord.y, 4.0));
            int index = y * 4 + x;
            float values[16] = float[16](
                 0.0,  8.0,  2.0, 10.0,
                12.0,  4.0, 14.0,  6.0,
                 3.0, 11.0,  1.0,  9.0,
                15.0,  7.0, 13.0,  5.0
            );
            return (values[index] / 16.0) - 0.5;
        }

        void main()
        {
            float chroma = clamp(u_ChromaticAberration, 0.0, 0.03);
            vec2 chromaOffset = (vUV - 0.5) * chroma;
            vec3 color;
            color.r = texture(u_SceneTexture, vUV + chromaOffset).r;
            color.g = texture(u_SceneTexture, vUV).g;
            color.b = texture(u_SceneTexture, vUV - chromaOffset).b;
            color = vec3(1.0) - exp(-color * max(u_Exposure, 0.0001));
            color = (color - vec3(0.5)) * max(u_Contrast, 0.0) + vec3(0.5);
            float luminance = dot(color, vec3(0.2126, 0.7152, 0.0722));
            color = mix(vec3(luminance), color, max(u_Saturation, 0.0));

            if (u_Vignette)
            {
                vec2 centered = vUV * 2.0 - 1.0;
                float vignette = 1.0 - dot(centered, centered) * clamp(u_VignetteStrength, 0.0, 1.5);
                color *= clamp(vignette, 0.35, 1.0);
            }

            if (u_RetroEnabled && u_ColorBanding)
            {
                float levels = float(max(u_ColorLevels, 2));
                if (u_OrderedDithering)
                {
                    color += Bayer4(gl_FragCoord.xy) / levels;
                }
                color = floor(clamp(color, 0.0, 1.0) * levels) / levels;
            }

            color = pow(max(color, vec3(0.0)), vec3(1.0 / max(u_Gamma, 0.0001)));
            FragColor = vec4(color, 1.0);
        }
    )";

    postShader.Compile(postVs, postFs);

    uniforms.model = glGetUniformLocation(shader.id, "u_Model");
    uniforms.viewProj = glGetUniformLocation(shader.id, "u_ViewProj");
    uniforms.albedo = glGetUniformLocation(shader.id, "u_Albedo");
    uniforms.tint = glGetUniformLocation(shader.id, "u_Tint");
    uniforms.specular = glGetUniformLocation(shader.id, "u_Specular");
    uniforms.shininess = glGetUniformLocation(shader.id, "u_Shininess");
    uniforms.lightDir = glGetUniformLocation(shader.id, "u_LightDir");
    uniforms.lightColor = glGetUniformLocation(shader.id, "u_LightColor");
    uniforms.cameraPos = glGetUniformLocation(shader.id, "u_CameraPos");
    uniforms.useTexture = glGetUniformLocation(shader.id, "u_UseTexture");
    uniforms.albedoTexture = glGetUniformLocation(shader.id, "u_AlbedoTex");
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
    debugUniforms.model = glGetUniformLocation(debugShader.id, "u_Model");
    debugUniforms.viewProj = glGetUniformLocation(debugShader.id, "u_ViewProj");
    debugUniforms.color = glGetUniformLocation(debugShader.id, "u_Color");
    particleUniforms.viewProj = glGetUniformLocation(particleShader.id, "u_ViewProj");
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

    shader.Use();
    glUniform1i(uniforms.albedoTexture, 0);
    postShader.Use();
    glUniform1i(postUniforms.sceneTexture, 0);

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
    m_IsInitialized = true;
    std::cout << "[Renderer] Ready for offscreen rendering.\n";
}

void Renderer::Shutdown()
{
    if (!m_IsInitialized)
    {
        return;
    }

    ResourceManager::Clear();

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
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, width, height, 0, GL_RGB, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_SceneTexture, 0);

    m_RBO.Ensure();

    glBindRenderbuffer(GL_RENDERBUFFER, m_RBO);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, width, height);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, m_RBO);
    m_FramebufferWidth = width;
    m_FramebufferHeight = height;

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

    EnsureFramebufferSize(width, height);
    ResolvePostProcessVolumes(entities, comps, cam);
    if (IsRetroActive())
    {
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

    BeginFrame(m_FBO, width, height);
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
        glBlitFramebuffer(
            0, 0, internalWidth, internalHeight,
            0, 0, width, height,
            GL_COLOR_BUFFER_BIT,
            GL_NEAREST);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        return;
    }

    EnsureFramebufferSize(width, height);
    ResolvePostProcessVolumes(entities, comps, cam);
    BeginFrame(m_FBO, width, height);
    SetupCamera(cam, true);
    SetupLighting(entities, comps, cam);
    RenderScene(entities, comps);
    EndFrame();
    PresentToScreen(width, height);
}

void Renderer::DrawRenderable(const TransformComponent& transform,
    const MeshComponent& meshComponent,
    const MaterialComponent* material)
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
    glUniform3fv(uniforms.albedo, 1, glm::value_ptr(activeMaterial.albedo));
    glUniform3fv(uniforms.tint, 1, glm::value_ptr(activeMaterial.tint));
    glUniform1f(uniforms.specular, activeMaterial.specular);
    glUniform1f(uniforms.shininess, activeMaterial.shininess);
    glUniform2fv(uniforms.materialTiling, 1, glm::value_ptr(activeMaterial.tiling));
    glUniform2fv(uniforms.materialOffset, 1, glm::value_ptr(activeMaterial.offset));
    glUniform1f(uniforms.opacity, activeMaterial.opacity);

    GLuint textureId = 0;
    const bool shouldUseTexture = activeMaterial.useTexture && !activeMaterial.albedoTexture.empty();
    if (shouldUseTexture)
    {
        textureId = ResourceManager::GetTexture(activeMaterial.albedoTexture);
    }

    const bool usingTexture = textureId != 0;
    ++m_Stats.submittedMeshCount;
    if (IsMaterialSwitch(activeMaterial, usingTexture, textureId))
    {
        ++m_Stats.materialSwitches;
        StoreMaterialSignature(activeMaterial, usingTexture, textureId);
    }

    glUniform1i(uniforms.useTexture, usingTexture ? 1 : 0);
    glUniform1i(uniforms.renderMode, static_cast<int>(viewMode));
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
    glUniform1i(uniforms.distanceFog, retroSettings.distanceFog ? 1 : 0);
    glUniform1f(uniforms.fogStart, retroSettings.fogStart);
    glUniform1f(uniforms.fogEnd, std::max(retroSettings.fogEnd, retroSettings.fogStart + 0.001f));
    glUniform3fv(uniforms.fogColor, 1, glm::value_ptr(retroSettings.fogColor));

    if (usingTexture)
    {
        glActiveTexture(GL_TEXTURE0);
        if (m_CurrentTexture != textureId)
        {
            glBindTexture(GL_TEXTURE_2D, textureId);
            m_CurrentTexture = textureId;
            ++m_Stats.textureBinds;

            if (retroActive)
            {
                const GLint minFilter = retroSettings.disableMipmaps
                    ? (retroSettings.nearestTextureFiltering ? GL_NEAREST : GL_LINEAR)
                    : (retroSettings.nearestTextureFiltering ? GL_NEAREST_MIPMAP_NEAREST : GL_LINEAR_MIPMAP_LINEAR);
                const GLint magFilter = retroSettings.nearestTextureFiltering ? GL_NEAREST : GL_LINEAR;
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, minFilter);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, magFilter);
            }
            else
            {
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            }
        }
    }
    else if (m_CurrentTexture != 0)
    {
        glBindTexture(GL_TEXTURE_2D, 0);
        m_CurrentTexture = 0;
        ++m_Stats.textureBinds;
    }

    const bool transparent = activeMaterial.opacity < 0.999f ||
        activeMaterial.blendMode == MaterialBlendMode::Transparent ||
        activeMaterial.blendMode == MaterialBlendMode::Additive;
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

    glBindVertexArray(mesh->vao);
    glDrawElements(GL_TRIANGLES, mesh->indexCount, GL_UNSIGNED_INT, nullptr);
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
    glClearColor(0.1f, 0.12f, 0.25f, 1.0f);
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

    glUniformMatrix4fv(uniforms.viewProj, 1, GL_FALSE, glm::value_ptr(viewProj));
    glUniform3fv(uniforms.cameraPos, 1, glm::value_ptr(cam.position));

    if (drawEditorGrid && editorMode && snapGridVisible)
    {
        DrawEditorGrid(cam);
    }
}

void Renderer::ResolvePostProcessVolumes(
    const EntityManager& entities,
    const ComponentManager& comps,
    const Camera& cam)
{
    m_ResolvedPost.enabled = postProcessingEnabled;
    m_ResolvedPost.gamma = gamma;
    m_ResolvedPost.exposure = exposure;
    m_ResolvedPost.contrast = contrast;
    m_ResolvedPost.saturation = saturation;
    m_ResolvedPost.vignette = vignette;
    m_ResolvedPost.vignetteStrength = vignetteStrength;
    m_ResolvedPost.chromaticAberration = chromaticAberration;

    struct VolumeCandidate
    {
        PostProcessVolumeComponent post;
        float weight = 0.0f;
    };

    std::vector<VolumeCandidate> candidates;
    for (EntityID id = 0; id < entities.GetMaxEntities(); ++id)
    {
        const Entity entity = entities.GetEntity(id);
        if (!entities.IsAlive(entity) || !comps.HasComponent<PostProcessVolumeComponent>(entity))
        {
            continue;
        }

        const auto& post = comps.GetComponent<PostProcessVolumeComponent>(entity);
        if (!post.enabled)
        {
            continue;
        }

        float weight = std::clamp(post.blendWeight, 0.0f, 1.0f);
        if (!post.isGlobal)
        {
            if (!comps.HasComponent<TransformComponent>(entity))
            {
                continue;
            }

            const auto& transform = comps.GetComponent<TransformComponent>(entity);
            const glm::vec3 center(transform.position.x, transform.position.y, transform.position.z);
            const glm::vec3 scale(
                std::abs(transform.scale.x),
                std::abs(transform.scale.y),
                std::abs(transform.scale.z));
            const float radius = std::max({ scale.x, scale.y, scale.z, 0.001f });
            const float distance = glm::length(cam.position - center);
            const float outsideDistance = std::max(distance - radius, 0.0f);
            const float blendDistance = std::max(post.blendDistance, 0.001f);
            weight *= std::clamp(1.0f - outsideDistance / blendDistance, 0.0f, 1.0f);
        }

        if (weight > 0.001f)
        {
            candidates.push_back({ post, weight });
        }
    }

    std::sort(candidates.begin(), candidates.end(), [](const VolumeCandidate& lhs, const VolumeCandidate& rhs) {
        return lhs.post.priority < rhs.post.priority;
        });

    for (const VolumeCandidate& candidate : candidates)
    {
        const float weight = std::clamp(candidate.weight, 0.0f, 1.0f);
        const auto& post = candidate.post;
        m_ResolvedPost.exposure = glm::mix(m_ResolvedPost.exposure, post.exposure, weight);
        m_ResolvedPost.contrast = glm::mix(m_ResolvedPost.contrast, post.contrast, weight);
        m_ResolvedPost.saturation = glm::mix(m_ResolvedPost.saturation, post.saturation, weight);
        m_ResolvedPost.vignette = weight >= 0.5f ? post.vignette : m_ResolvedPost.vignette;
        m_ResolvedPost.vignetteStrength = glm::mix(m_ResolvedPost.vignetteStrength, post.vignetteStrength, weight);
        m_ResolvedPost.chromaticAberration = glm::mix(m_ResolvedPost.chromaticAberration, post.chromaticAberration, weight);
    }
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

    for (EntityID id = 0; id < entities.GetMaxEntities(); ++id)
    {
        const Entity entity = entities.GetEntity(id);
        if (!entities.IsAlive(entity) ||
            !comps.HasComponent<TransformComponent>(entity) ||
            !comps.HasComponent<ParticleEffectComponent>(entity))
        {
            continue;
        }

        const auto& particle = comps.GetComponent<ParticleEffectComponent>(entity);
        if (!particle.enabled || (!particle.previewPlaying && !particle.playOnStart))
        {
            continue;
        }

        const auto& transform = comps.GetComponent<TransformComponent>(entity);
        const glm::vec3 origin(transform.position.x, transform.position.y, transform.position.z);
        const float duration = std::max(particle.duration, 0.05f);
        const int particleCount = std::clamp(
            static_cast<int>(std::ceil(std::max(particle.emissionRate, 1.0f) * duration)),
            1,
            512);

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
    const LightState light = ResolveLight(entities, comps);
    glUniform3fv(uniforms.lightDir, 1, glm::value_ptr(light.direction));
    glUniform3fv(uniforms.lightColor, 1, glm::value_ptr(light.color));
    glUniform3fv(uniforms.cameraPos, 1, glm::value_ptr(cam.position));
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

    RenderSystem::Render(entities, comps, *this);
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
    if (!editorMode || !collisionDebugVisible)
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
    if (!editorMode || !navigationDebugVisible)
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
    if (!editorMode || !lightGizmoVisible)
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
        m_CurrentMaterialSignature.opacity != material.opacity;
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
    m_CurrentMaterialSignature.opacity = material.opacity;
    m_CurrentMaterialSignature.viewMode = viewMode;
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
        glBlitFramebuffer(0, 0, width, height, 0, 0, width, height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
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
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, m_SceneTexture);
    glBindVertexArray(m_PostQuadVao);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D, 0);
    shader.Use();
}

Renderer::LightState Renderer::ResolveLight(const EntityManager& entities, const ComponentManager& comps) const
{
    for (uint32_t id = 0; id < entities.GetMaxEntities(); ++id)
    {
        const Entity entity = entities.GetEntity(id);
        if (!entities.IsAlive(entity) || !comps.HasComponent<LightComponent>(entity))
        {
            continue;
        }

        const auto& light = comps.GetComponent<LightComponent>(entity);
        if (!light.enabled)
        {
            continue;
        }

        const glm::vec3 direction = glm::length(light.direction) > 0.0f
            ? glm::normalize(light.direction)
            : glm::vec3(0.0f, -1.0f, 0.0f);

        return LightState{
            direction,
            light.color * light.intensity
        };
    }

    return {};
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
