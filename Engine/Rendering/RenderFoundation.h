#pragma once

#include "../ECS/Entity.h"
#include <glm/glm.hpp>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

class ComponentManager;
class EntityManager;

enum class RenderResourceType { Buffer, Texture, Sampler, Program, Pipeline, Framebuffer, Query };
enum class RenderFormat { Unknown, Rgba8Srgb, Rgba16Float, Depth24Stencil8 };
enum class RenderCapabilityTier { BaselineGL33, EnhancedGL43Plus };

struct RenderResourceHandle
{
    std::uint32_t index = UINT32_MAX;
    std::uint32_t generation = 0;
    RenderResourceType type = RenderResourceType::Buffer;
    explicit operator bool() const { return index != UINT32_MAX; }
    friend bool operator==(const RenderResourceHandle&, const RenderResourceHandle&) = default;
};

struct RenderResourceDesc
{
    RenderResourceType type = RenderResourceType::Buffer;
    RenderFormat format = RenderFormat::Unknown;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::size_t bytes = 0;
    std::string label;
    bool transient = false;
};

struct RenderDeviceCapabilities
{
    int majorVersion = 3;
    int minorVersion = 3;
    int maximumTextureSize = 0;
    int maximumUniformBufferBytes = 0;
    int maximumColorAttachments = 1;
    bool multipleRenderTargets = false;
    bool floatRenderTargets = false;
    bool timerQueries = false;
    bool computeShaders = false;
    std::uint64_t estimatedVramBytes = 0;
    RenderCapabilityTier tier = RenderCapabilityTier::BaselineGL33;
    std::vector<std::string> fallbacks;

    static RenderDeviceCapabilities Resolve(RenderDeviceCapabilities reported);
    std::string Report() const;
};

class RenderDevice
{
public:
    RenderResourceHandle Create(const RenderResourceDesc& desc);
    bool Destroy(RenderResourceHandle handle);
    bool IsAlive(RenderResourceHandle handle) const;
    const RenderResourceDesc* Describe(RenderResourceHandle handle) const;
    std::size_t LiveCount(RenderResourceType type) const;
    std::size_t TotalLiveCount() const;
    void Clear();

private:
    struct Slot { RenderResourceDesc desc; std::uint32_t generation = 1; bool alive = false; };
    std::vector<Slot> slots;
};

struct RenderPassDesc
{
    std::string name;
    std::vector<std::string> reads;
    std::vector<std::string> writes;
    bool enabled = true;
    RenderCapabilityTier minimumTier = RenderCapabilityTier::BaselineGL33;
};

struct RenderGraphDiagnostic { std::string pass; std::string message; };

class RenderGraph
{
public:
    void DeclareResource(std::string name, RenderFormat format, bool transient = true);
    void AddPass(RenderPassDesc pass);
    bool Compile(const RenderDeviceCapabilities& capabilities);
    void Resize(std::uint32_t width, std::uint32_t height);
    const std::vector<RenderPassDesc>& OrderedPasses() const { return ordered; }
    const std::vector<RenderGraphDiagnostic>& Diagnostics() const { return diagnostics; }
    std::vector<std::string> ActivePassNames() const;
    std::pair<std::uint32_t, std::uint32_t> Extent() const { return { width, height }; }

private:
    struct Resource { RenderFormat format; bool transient; };
    std::unordered_map<std::string, Resource> resources;
    std::vector<RenderPassDesc> passes;
    std::vector<RenderPassDesc> ordered;
    std::vector<RenderGraphDiagnostic> diagnostics;
    std::uint32_t width = 1;
    std::uint32_t height = 1;
};

struct RenderItem
{
    Entity entity{};
    glm::mat4 model{ 1.0f };
    std::string mesh;
    std::string material;
    std::uint64_t pipelineKey = 0;
    float cameraDistance = 0.0f;
    std::uint32_t triangles = 0;
    int renderQueue = 0;
    bool transparent = false;
};

struct RenderFrameSnapshot
{
    std::vector<RenderItem> opaque;
    std::vector<RenderItem> transparent;
    std::uint32_t extractedObjects = 0;
    std::uint32_t visibleObjects = 0;
    std::uint32_t estimatedDrawCalls = 0;
    std::uint32_t estimatedStateChanges = 0;
    std::uint64_t uploadBytes = 0;
};

class RenderFrameExtractor
{
public:
    static RenderFrameSnapshot Extract(const EntityManager& entities, const ComponentManager& components,
        const glm::vec3& cameraPosition, float farPlane);
};

struct ShaderVariantKey
{
    std::string shader;
    std::vector<std::string> defines;
    std::uint64_t Hash() const;
};

struct ShaderSourceResult
{
    bool success = false;
    std::string source;
    std::string message;
    std::vector<std::string> dependencies;
};

class ShaderPreprocessor
{
public:
    using Loader = std::function<std::optional<std::string>(const std::string&)>;
    static ShaderSourceResult Process(const std::string& logicalPath, const std::string& source,
        const std::vector<std::string>& defines, const Loader& loader);
};

struct ShaderVariantRecord
{
    std::uint64_t key = 0;
    std::string processedSource;
    std::vector<std::string> uniforms;
    std::vector<std::string> dependencies;
    std::string diagnostic;
    std::uint64_t revision = 0;
    bool valid = false;
};

class ShaderVariantCache
{
public:
    using Validator = std::function<bool(const std::string&, std::string&)>;
    const ShaderVariantRecord& Update(const ShaderVariantKey& key, const ShaderSourceResult& source,
        const Validator& validator);
    const ShaderVariantRecord* Find(std::uint64_t key) const;
    bool ValidateUniforms(std::uint64_t key, const std::vector<std::string>& required,
        std::string& errorOut) const;
    std::size_t Size() const { return records.size(); }
private:
    std::unordered_map<std::uint64_t, ShaderVariantRecord> records;
};
