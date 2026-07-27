#include "pch.h"
#include "RenderFoundation.h"
#include "../Components/MaterialComponent.h"
#include "../Components/MeshComponent.h"
#include "../ECS/ComponentManager.h"
#include "../ECS/EntityManager.h"
#include "../TransformSystem.h"
#include <algorithm>
#include <glm/gtc/matrix_transform.hpp>
#include <queue>
#include <set>
#include <sstream>
#include <tuple>

RenderDeviceCapabilities RenderDeviceCapabilities::Resolve(RenderDeviceCapabilities reported)
{
    reported.multipleRenderTargets = reported.multipleRenderTargets && reported.maximumColorAttachments >= 2;
    const bool enhancedVersion = reported.majorVersion > 4 || (reported.majorVersion == 4 && reported.minorVersion >= 3);
    reported.tier = enhancedVersion && reported.computeShaders
        ? RenderCapabilityTier::EnhancedGL43Plus : RenderCapabilityTier::BaselineGL33;
    if (!reported.floatRenderTargets) reported.fallbacks.push_back("HDR disabled: float render targets unavailable");
    if (!reported.timerQueries) reported.fallbacks.push_back("GPU timings disabled: timer queries unavailable");
    if (!reported.multipleRenderTargets) reported.fallbacks.push_back("Single-target lighting path selected");
    if (reported.tier == RenderCapabilityTier::BaselineGL33) reported.fallbacks.push_back("Baseline GL 3.3 renderer selected");
    return reported;
}

std::string RenderDeviceCapabilities::Report() const
{
    std::ostringstream out;
    out << "OpenGL " << majorVersion << '.' << minorVersion
        << ", tier=" << (tier == RenderCapabilityTier::EnhancedGL43Plus ? "EnhancedGL43Plus" : "BaselineGL33")
        << ", maxTexture=" << maximumTextureSize << ", MRT=" << (multipleRenderTargets ? "yes" : "no")
        << ", floatRT=" << (floatRenderTargets ? "yes" : "no")
        << ", timerQueries=" << (timerQueries ? "yes" : "no")
        << ", compute=" << (computeShaders ? "yes" : "no");
    return out.str();
}

RenderResourceHandle RenderDevice::Create(const RenderResourceDesc& desc)
{
    for (std::uint32_t i = 0; i < slots.size(); ++i)
    {
        if (!slots[i].alive) { slots[i].alive = true; slots[i].desc = desc; return { i, slots[i].generation, desc.type }; }
    }
    Slot slot; slot.alive = true; slot.desc = desc; slots.push_back(slot);
    return { static_cast<std::uint32_t>(slots.size() - 1), slot.generation, desc.type };
}

bool RenderDevice::Destroy(const RenderResourceHandle handle)
{
    if (!IsAlive(handle)) return false;
    Slot& slot = slots[handle.index]; slot.alive = false; slot.desc = {}; ++slot.generation;
    if (slot.generation == 0) slot.generation = 1;
    return true;
}

bool RenderDevice::IsAlive(const RenderResourceHandle handle) const
{
    return handle.index < slots.size() && slots[handle.index].alive &&
        slots[handle.index].generation == handle.generation && slots[handle.index].desc.type == handle.type;
}
const RenderResourceDesc* RenderDevice::Describe(const RenderResourceHandle handle) const { return IsAlive(handle) ? &slots[handle.index].desc : nullptr; }
std::size_t RenderDevice::LiveCount(const RenderResourceType type) const { return static_cast<std::size_t>(std::count_if(slots.begin(), slots.end(), [type](const Slot& s) { return s.alive && s.desc.type == type; })); }
std::size_t RenderDevice::TotalLiveCount() const { return static_cast<std::size_t>(std::count_if(slots.begin(), slots.end(), [](const Slot& s) { return s.alive; })); }
void RenderDevice::Clear() { for (std::uint32_t i = 0; i < slots.size(); ++i) if (slots[i].alive) Destroy({ i, slots[i].generation, slots[i].desc.type }); }

void RenderGraph::DeclareResource(std::string name, const RenderFormat format, const bool transient) { resources.insert_or_assign(std::move(name), Resource{ format, transient }); }
void RenderGraph::AddPass(RenderPassDesc pass) { passes.push_back(std::move(pass)); }

bool RenderGraph::Compile(const RenderDeviceCapabilities& capabilities)
{
    ordered.clear(); diagnostics.clear();
    std::unordered_map<std::string, std::size_t> writer;
    std::vector<std::size_t> enabled;
    for (std::size_t i = 0; i < passes.size(); ++i)
    {
        const auto& pass = passes[i];
        if (!pass.enabled || (pass.minimumTier == RenderCapabilityTier::EnhancedGL43Plus && capabilities.tier != RenderCapabilityTier::EnhancedGL43Plus)) continue;
        bool valid = true;
        for (const std::string& output : pass.writes)
        {
            if (!resources.contains(output)) { diagnostics.push_back({ pass.name, "Unknown output resource: " + output }); valid = false; }
            else if (writer.contains(output)) { diagnostics.push_back({ pass.name, "Resource has multiple writers: " + output }); valid = false; }
            else writer[output] = i;
        }
        for (const std::string& input : pass.reads) if (!resources.contains(input)) { diagnostics.push_back({ pass.name, "Unknown input resource: " + input }); valid = false; }
        if (valid) enabled.push_back(i);
    }
    std::unordered_map<std::size_t, std::set<std::size_t>> edges;
    std::unordered_map<std::size_t, int> indegree;
    for (const std::size_t i : enabled) indegree[i] = 0;
    for (const std::size_t i : enabled) for (const std::string& input : passes[i].reads)
    {
        const auto found = writer.find(input);
        if (found != writer.end() && found->second != i && indegree.contains(found->second) && edges[found->second].insert(i).second) ++indegree[i];
    }
    std::priority_queue<std::size_t, std::vector<std::size_t>, std::greater<>> ready;
    for (const auto& [i, degree] : indegree) if (degree == 0) ready.push(i);
    while (!ready.empty()) { const auto i = ready.top(); ready.pop(); ordered.push_back(passes[i]); for (const auto next : edges[i]) if (--indegree[next] == 0) ready.push(next); }
    if (ordered.size() != enabled.size()) diagnostics.push_back({ {}, "Render pass dependency cycle detected" });
    return diagnostics.empty();
}
void RenderGraph::Resize(const std::uint32_t w, const std::uint32_t h) { width = std::max(1u, w); height = std::max(1u, h); }
std::vector<std::string> RenderGraph::ActivePassNames() const { std::vector<std::string> names; for (const auto& pass : ordered) names.push_back(pass.name); return names; }

RenderFrameSnapshot RenderFrameExtractor::Extract(const EntityManager& entities, const ComponentManager& components,
    const glm::vec3& cameraPosition, const float farPlane)
{
    RenderFrameSnapshot frame;
    if (!components.IsComponentRegistered<MeshComponent>()) return frame;
    components.ForEach<MeshComponent>([&](const Entity entity, const MeshComponent& mesh)
    {
        if (!entities.IsAlive(entity) || !components.HasComponent<TransformComponent>(entity)) return;
        ++frame.extractedObjects;
        const auto& transform = components.GetComponent<TransformComponent>(entity);
        const glm::vec3 position(transform.position.x, transform.position.y, transform.position.z);
        const float distance = glm::length(position - cameraPosition);
        const float radius = std::max({ std::abs(transform.scale.x), std::abs(transform.scale.y), std::abs(transform.scale.z), 1.0f });
        if (distance - radius > std::max(farPlane, 0.0f)) return;
        RenderItem item; item.entity = entity;
        item.model = glm::mat4(1.0f);
        item.model = glm::translate(item.model, position);
        item.model = glm::rotate(item.model, glm::radians(transform.rotation.x), glm::vec3(1,0,0));
        item.model = glm::rotate(item.model, glm::radians(transform.rotation.y), glm::vec3(0,1,0));
        item.model = glm::rotate(item.model, glm::radians(transform.rotation.z), glm::vec3(0,0,1));
        item.model = glm::scale(item.model, glm::vec3(transform.scale.x, transform.scale.y, transform.scale.z));
        item.mesh = mesh.meshPath; item.cameraDistance = distance;
        if (components.HasComponent<MaterialComponent>(entity))
        {
            const auto& material = components.GetComponent<MaterialComponent>(entity);
            item.material = material.albedoTexture;
            item.renderQueue = material.blendMode == MaterialBlendMode::Overlay ? 3 :
                (material.blendMode == MaterialBlendMode::Transparent || material.blendMode == MaterialBlendMode::Additive || material.opacity < 0.999f ? 2 :
                (material.blendMode == MaterialBlendMode::Cutout ? 1 : 0));
            item.transparent = item.renderQueue >= 2;
        }
        item.pipelineKey = std::hash<std::string>{}(item.mesh + "|" + item.material + (item.transparent ? "|T" : "|O"));
        (item.transparent ? frame.transparent : frame.opaque).push_back(std::move(item)); ++frame.visibleObjects;
    });
    std::sort(frame.opaque.begin(), frame.opaque.end(), [](const RenderItem& a, const RenderItem& b) { return std::tie(a.renderQueue, a.pipelineKey, a.material, a.mesh, a.entity.id) < std::tie(b.renderQueue, b.pipelineKey, b.material, b.mesh, b.entity.id); });
    std::sort(frame.transparent.begin(), frame.transparent.end(), [](const RenderItem& a, const RenderItem& b) { return a.renderQueue != b.renderQueue ? a.renderQueue < b.renderQueue : (a.cameraDistance != b.cameraDistance ? a.cameraDistance > b.cameraDistance : a.entity.id < b.entity.id); });
    std::uint64_t lastKey = UINT64_MAX; for (const auto& item : frame.opaque) { ++frame.estimatedDrawCalls; if (item.pipelineKey != lastKey) { ++frame.estimatedStateChanges; lastKey = item.pipelineKey; } }
    frame.estimatedDrawCalls += static_cast<std::uint32_t>(frame.transparent.size()); frame.estimatedStateChanges += static_cast<std::uint32_t>(frame.transparent.size());
    frame.uploadBytes = frame.visibleObjects * sizeof(glm::mat4);
    return frame;
}

std::uint64_t ShaderVariantKey::Hash() const
{
    std::vector<std::string> sorted = defines; std::sort(sorted.begin(), sorted.end());
    std::uint64_t hash = 14695981039346656037ull;
    auto add = [&hash](const std::string& value) { for (unsigned char c : value) { hash ^= c; hash *= 1099511628211ull; } };
    add(shader); for (const auto& define : sorted) add(define); return hash;
}

ShaderSourceResult ShaderPreprocessor::Process(const std::string& logicalPath, const std::string& source,
    const std::vector<std::string>& defines, const Loader& loader)
{
    ShaderSourceResult result; result.dependencies.push_back(logicalPath);
    std::ostringstream output; output << "#line 1 \"" << logicalPath << "\"\n";
    for (const auto& define : defines) output << "#define " << define << "\n";
    std::istringstream input(source); std::string line; int lineNumber = 0;
    while (std::getline(input, line))
    {
        ++lineNumber; const std::string marker = "#include \""; const auto start = line.find(marker);
        if (start == std::string::npos) { output << line << '\n'; continue; }
        const auto end = line.find('"', start + marker.size());
        if (end == std::string::npos) { result.message = logicalPath + ':' + std::to_string(lineNumber) + ": malformed include"; return result; }
        const std::string include = line.substr(start + marker.size(), end - (start + marker.size()));
        const auto loaded = loader(include); if (!loaded) { result.message = logicalPath + ':' + std::to_string(lineNumber) + ": include not found: " + include; return result; }
        const auto nested = Process(include, *loaded, {}, loader); if (!nested.success) return nested;
        result.dependencies.insert(result.dependencies.end(), nested.dependencies.begin(), nested.dependencies.end());
        output << nested.source << "\n#line " << (lineNumber + 1) << " \"" << logicalPath << "\"\n";
    }
    result.success = true; result.source = output.str(); return result;
}


const ShaderVariantRecord& ShaderVariantCache::Update(const ShaderVariantKey& variant,
    const ShaderSourceResult& source, const Validator& validator)
{
    const std::uint64_t key = variant.Hash();
    auto& record = records[key];
    const ShaderVariantRecord previous = record;
    record.key = key; ++record.revision;
    if (!source.success)
    {
        record.diagnostic = source.message;
        if (previous.valid) { const auto revision = record.revision; record = previous; record.revision = revision; record.diagnostic = source.message + " (using last valid variant)"; }
        return record;
    }
    std::string diagnostic;
    if (!validator(source.source, diagnostic))
    {
        record.diagnostic = diagnostic;
        if (previous.valid) { const auto revision = record.revision; record = previous; record.revision = revision; record.diagnostic = diagnostic + " (using last valid variant)"; }
        return record;
    }
    record.processedSource = source.source; record.dependencies = source.dependencies;
    record.uniforms.clear();
    std::istringstream lines(source.source); std::string line;
    while (std::getline(lines, line))
    {
        const auto uniform = line.find("uniform "); if (uniform == std::string::npos) continue;
        const auto nameStart = line.find_first_not_of(" \t", line.find(' ', uniform + 8) + 1);
        if (nameStart == std::string::npos) continue;
        const auto nameEnd = line.find_first_of(" ;[", nameStart);
        record.uniforms.push_back(line.substr(nameStart, nameEnd - nameStart));
    }
    std::sort(record.uniforms.begin(), record.uniforms.end()); record.uniforms.erase(std::unique(record.uniforms.begin(), record.uniforms.end()), record.uniforms.end());
    record.valid = true; record.diagnostic.clear(); return record;
}
const ShaderVariantRecord* ShaderVariantCache::Find(const std::uint64_t key) const { const auto found=records.find(key);return found==records.end()?nullptr:&found->second; }
bool ShaderVariantCache::ValidateUniforms(const std::uint64_t key,const std::vector<std::string>& required,std::string& error) const
{
    const auto* record=Find(key);if(record==nullptr||!record->valid){error="Shader variant is unavailable";return false;}
    for(const auto& uniform:required)if(std::find(record->uniforms.begin(),record->uniforms.end(),uniform)==record->uniforms.end()){error="Required uniform is missing: "+uniform;return false;}return true;
}
