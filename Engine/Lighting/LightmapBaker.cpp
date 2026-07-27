#include "pch.h"
#include "LightmapBaker.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <limits>
#include <sstream>
#include <nlohmann/json.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include "../AssetDatabase/AssetImporter.h"
#include "../Components/EnvironmentComponent.h"
#include "../Components/LightComponent.h"
#include "../Components/MeshComponent.h"
#include "../Components/StaticSceneComponent.h"
#include "../ECS/ComponentManager.h"
#include "../ECS/EntityManager.h"
#include "../ECS/EntityMeta.h"
#include "../TransformSystem.h"

using json = nlohmann::json;

namespace
{
    struct BakeLight { Entity entity{}; LightComponent light; glm::vec3 position{ 0.0f }; glm::vec3 direction{ 0.0f, -1.0f, 0.0f }; };
    struct BakeObject
    {
        Entity entity{};
        std::string name;
        std::string meshPath;
        glm::vec3 position{ 0.0f };
        glm::vec3 boundsMin{ -0.5f };
        glm::vec3 boundsMax{ 0.5f };
        int requestedSize = 64;
        bool generatedUvChart = true;
        bool receivesLightmap = true;
    };

    glm::vec3 ToGlm(const Vec3& value) { return { value.x, value.y, value.z }; }
    glm::vec3 ClampColor(const glm::vec3& value) { return glm::clamp(value, glm::vec3(0.0f), glm::vec3(1.0f)); }
    std::uint8_t ToByte(const float value) { return static_cast<std::uint8_t>(std::clamp(value, 0.0f, 1.0f) * 255.0f + 0.5f); }

    std::string SanitizeFileStem(std::string value)
    {
        if (value.empty()) value = "Scene";
        for (char& ch : value)
        {
            if (!std::isalnum(static_cast<unsigned char>(ch)) && ch != '-' && ch != '_') ch = '_';
        }
        return value;
    }

    int NextPowerOfTwo(const int value)
    {
        int result = 1;
        while (result < value && result < (1 << 30)) result *= 2;
        return result;
    }

    void HashBytes(std::uint64_t& hash, const void* data, const std::size_t size)
    {
        const auto* bytes = static_cast<const unsigned char*>(data);
        for (std::size_t index = 0; index < size; ++index) { hash ^= bytes[index]; hash *= 1099511628211ull; }
    }

    template<typename T> void HashValue(std::uint64_t& hash, const T& value) { HashBytes(hash, &value, sizeof(value)); }
    void HashString(std::uint64_t& hash, const std::string& value) { HashBytes(hash, value.data(), value.size()); }

    std::string FinishHash(const std::uint64_t hash)
    {
        std::ostringstream stream; stream << std::hex << std::setfill('0') << std::setw(16) << hash; return stream.str();
    }

    glm::vec3 RotatedDirection(const LightComponent& light, const glm::vec3& rotation)
    {
        glm::vec3 direction = glm::length(light.direction) > 0.0001f ? glm::normalize(light.direction) : glm::vec3(0.0f, -1.0f, 0.0f);
        glm::mat4 matrix(1.0f);
        matrix = glm::rotate(matrix, glm::radians(rotation.x), glm::vec3(1.0f, 0.0f, 0.0f));
        matrix = glm::rotate(matrix, glm::radians(rotation.y), glm::vec3(0.0f, 1.0f, 0.0f));
        matrix = glm::rotate(matrix, glm::radians(rotation.z), glm::vec3(0.0f, 0.0f, 1.0f));
        return glm::normalize(glm::vec3(matrix * glm::vec4(direction, 0.0f)));
    }

    std::vector<BakeLight> CollectLights(const EntityManager& entities, const ComponentManager& components)
    {
        std::vector<BakeLight> lights;
        for (EntityID id = 0; id < entities.GetMaxEntities(); ++id)
        {
            const Entity entity = entities.GetEntity(id);
            if (!entities.IsAlive(entity) || !components.HasComponent<LightComponent>(entity)) continue;
            const auto& light = components.GetComponent<LightComponent>(entity);
            if (!light.enabled || (!light.includeInBake && light.mode == LightMode::Realtime)) continue;
            glm::vec3 position{ 0.0f }, rotation{ 0.0f };
            if (components.HasComponent<TransformComponent>(entity))
            {
                const auto& transform = components.GetComponent<TransformComponent>(entity);
                position = ToGlm(transform.position); rotation = ToGlm(transform.rotation);
            }
            lights.push_back({ entity, light, position, RotatedDirection(light, rotation) });
        }
        return lights;
    }

    void ResolveLocalBounds(const std::string& meshPath, glm::vec3& minimum, glm::vec3& maximum, std::vector<std::string>& diagnostics)
    {
        minimum = glm::vec3(-0.5f); maximum = glm::vec3(0.5f);
        if (meshPath.empty() || meshPath.rfind("builtin://", 0) == 0) return;
        const MeshData mesh = AssetImporter::ImportModel(meshPath);
        if (!mesh.IsValid())
        {
            diagnostics.push_back("Mesh '" + meshPath + "' could not be read for bake geometry; unit bounds were used.");
            return;
        }
        minimum = glm::vec3(std::numeric_limits<float>::max());
        maximum = glm::vec3(std::numeric_limits<float>::lowest());
        for (const Vertex& vertex : mesh.vertices) { minimum = glm::min(minimum, vertex.position); maximum = glm::max(maximum, vertex.position); }
        bool hasUvArea = false;
        for (std::size_t index = 0; index + 2 < mesh.indices.size(); index += 3)
        {
            const glm::vec2 a = mesh.vertices[mesh.indices[index]].uv;
            const glm::vec2 b = mesh.vertices[mesh.indices[index + 1]].uv;
            const glm::vec2 c = mesh.vertices[mesh.indices[index + 2]].uv;
            if (std::abs((b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x)) > 0.000001f) { hasUvArea = true; break; }
        }
        if (!hasUvArea) diagnostics.push_back("Mesh '" + meshPath + "' has missing/degenerate UVs; a deterministic planar lightmap chart was generated.");
    }

    std::vector<BakeObject> CollectObjects(const EntityManager& entities, const ComponentManager& components,
        EntityMeta& meta, const LightmapBakeSettings& settings, std::vector<std::string>& diagnostics)
    {
        std::vector<BakeObject> objects;
        for (EntityID id = 0; id < entities.GetMaxEntities(); ++id)
        {
            const Entity entity = entities.GetEntity(id);
            if (!entities.IsAlive(entity) || !components.HasComponent<StaticSceneComponent>(entity) || !components.HasComponent<TransformComponent>(entity)) continue;
            const auto& scene = components.GetComponent<StaticSceneComponent>(entity);
            if (!scene.isStatic || !scene.includeInLightBake || (!scene.receiveLightmap && !scene.castBakedShadows)) continue;
            const auto& transform = components.GetComponent<TransformComponent>(entity);
            BakeObject object;
            object.entity = entity;
            object.name = meta.GetName(entity).empty() ? "Entity_" + std::to_string(entity.id) : meta.GetName(entity);
            object.meshPath = components.HasComponent<MeshComponent>(entity) ? components.GetComponent<MeshComponent>(entity).meshPath : "builtin://cube";
            object.position = ToGlm(transform.position);
            glm::vec3 localMin, localMax;
            ResolveLocalBounds(object.meshPath, localMin, localMax, diagnostics);
            const glm::vec3 scale = glm::abs(ToGlm(transform.scale));
            object.boundsMin = object.position + localMin * scale;
            object.boundsMax = object.position + localMax * scale;
            object.requestedSize = std::clamp(scene.lightmapSize, settings.minTileSize, settings.maxTileSize);
            object.receivesLightmap = scene.receiveLightmap;
            objects.push_back(std::move(object));
        }
        return objects;
    }

    bool RayIntersectsBounds(const glm::vec3& origin, const glm::vec3& direction, const float maximumDistance,
        const BakeObject& object)
    {
        float nearDistance = 0.001f, farDistance = maximumDistance;
        for (int axis = 0; axis < 3; ++axis)
        {
            if (std::abs(direction[axis]) < 0.000001f)
            {
                if (origin[axis] < object.boundsMin[axis] || origin[axis] > object.boundsMax[axis]) return false;
                continue;
            }
            const float inverse = 1.0f / direction[axis];
            float first = (object.boundsMin[axis] - origin[axis]) * inverse;
            float second = (object.boundsMax[axis] - origin[axis]) * inverse;
            if (first > second) std::swap(first, second);
            nearDistance = std::max(nearDistance, first); farDistance = std::min(farDistance, second);
            if (nearDistance > farDistance) return false;
        }
        return nearDistance < maximumDistance;
    }

    bool Occluded(const BakeObject& receiver, const glm::vec3& origin, const glm::vec3& direction,
        const float distance, const std::vector<BakeObject>& objects)
    {
        for (const BakeObject& candidate : objects)
        {
            if (candidate.entity == receiver.entity) continue;
            if (RayIntersectsBounds(origin, direction, distance, candidate)) return true;
        }
        return false;
    }

    glm::vec3 ResolveAmbient(const EntityManager& entities, const ComponentManager& components)
    {
        for (EntityID id = 0; id < entities.GetMaxEntities(); ++id)
        {
            const Entity entity = entities.GetEntity(id);
            if (entities.IsAlive(entity) && components.HasComponent<EnvironmentComponent>(entity))
            {
                const auto& environment = components.GetComponent<EnvironmentComponent>(entity);
                return glm::max(environment.ambientColor * std::max(environment.exposure, 0.0f), glm::vec3(0.0f));
            }
        }
        return { 0.08f, 0.09f, 0.11f };
    }

    glm::vec3 EvaluateTexel(const BakeObject& object, const glm::vec3& position, const glm::vec3& normal,
        const std::vector<BakeObject>& objects, const std::vector<BakeLight>& lights, const glm::vec3& ambient, const int aoRayCount)
    {
        glm::vec3 result = ambient;
        for (const BakeLight& bake : lights)
        {
            const LightComponent& light = bake.light;
            if (light.type == LightType::Ambient) { result += light.color * std::max(light.intensity, 0.0f); continue; }
            glm::vec3 toLight;
            float maximumDistance = 100000.0f;
            float attenuation = 1.0f;
            if (light.type == LightType::Directional) toLight = -bake.direction;
            else
            {
                const glm::vec3 delta = bake.position - position;
                maximumDistance = glm::length(delta);
                if (maximumDistance <= 0.0001f || maximumDistance >= std::max(light.range, 0.001f)) continue;
                toLight = delta / maximumDistance;
                const float normalized = maximumDistance / std::max(light.range, 0.001f);
                const float smooth = std::max(1.0f - normalized * normalized, 0.0f);
                attenuation = (smooth * smooth) / std::max(1.0f + maximumDistance * maximumDistance, 1.0f);
                if (light.type == LightType::Spot)
                {
                    const float inner = std::cos(glm::radians(std::clamp(light.spotInnerAngle, 0.1f, 179.0f) * 0.5f));
                    const float outer = std::cos(glm::radians(std::clamp(std::max(light.spotAngle, light.spotInnerAngle + 0.1f), 0.2f, 179.5f) * 0.5f));
                    attenuation *= glm::smoothstep(outer, inner, glm::dot(-toLight, bake.direction));
                }
            }
            const float lambert = std::max(glm::dot(normal, toLight), 0.0f);
            if (lambert <= 0.0f || Occluded(object, position + normal * 0.002f, toLight, maximumDistance, objects)) continue;
            result += light.color * std::max(light.intensity, 0.0f) * lambert * attenuation;
        }

        static constexpr std::array<glm::vec3, 8> rays{{
            {0.0f,1.0f,0.0f},{0.5f,0.8f,0.1f},{-0.5f,0.8f,0.1f},{0.1f,0.8f,0.5f},
            {0.1f,0.8f,-0.5f},{0.55f,0.65f,0.55f},{-0.55f,0.65f,0.55f},{0.55f,0.65f,-0.55f}}};
        int occluded = 0;
        const int count = std::clamp(aoRayCount, 1, static_cast<int>(rays.size()));
        for (int index = 0; index < count; ++index)
        {
            const glm::vec3 direction = glm::normalize(rays[static_cast<std::size_t>(index)] + normal);
            if (Occluded(object, position + normal * 0.002f, direction, 4.0f, objects)) ++occluded;
        }
        const float ao = 1.0f - static_cast<float>(occluded) / static_cast<float>(count) * 0.55f;
        return ClampColor(result * ao);
    }

    bool AtomicWritePpm(const std::filesystem::path& path, const int width, const int height,
        const std::vector<std::uint8_t>& pixels, std::string& error)
    {
        const std::filesystem::path temporary = path.string() + ".tmp";
        std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
        if (!file.is_open()) { error = "Cannot create temporary atlas."; return false; }
        file << "P6\n" << width << " " << height << "\n255\n";
        file.write(reinterpret_cast<const char*>(pixels.data()), static_cast<std::streamsize>(pixels.size())); file.close();
        if (!file.good()) { error = "Failed while writing temporary atlas."; return false; }
        std::error_code ec; std::filesystem::rename(temporary, path, ec);
        if (ec) { std::filesystem::remove(path, ec); ec.clear(); std::filesystem::rename(temporary, path, ec); }
        if (ec) { error = "Cannot publish atlas: " + ec.message(); std::filesystem::remove(temporary, ec); return false; }
        return true;
    }
}

LightmapBakeResult LightmapBaker::BakeScene(const EntityManager& entities, ComponentManager& components,
    EntityMeta& meta, const LightmapBakeSettings& settings)
{
    LightmapBakeResult result;
    auto progress = [&](const float value, const std::string& step) { if (settings.progress) settings.progress(std::clamp(value, 0.0f, 1.0f), step); };
    auto cancelled = [&]() { return settings.cancellationRequested && settings.cancellationRequested(); };
    progress(0.0f, "Collecting static geometry");
    const std::vector<BakeObject> geometry = CollectObjects(entities, components, meta, settings, result.diagnostics);
    std::vector<BakeObject> objects;
    std::copy_if(geometry.begin(), geometry.end(), std::back_inserter(objects), [](const BakeObject& object){ return object.receivesLightmap; });
    const std::vector<BakeLight> lights = CollectLights(entities, components);
    result.staticObjectCount = static_cast<int>(objects.size()); result.lightCount = static_cast<int>(lights.size());
    if (objects.empty()) { result.message = "No static lightmap receivers were found."; return result; }
    if (lights.empty()) { result.message = "No baked or mixed lights were found."; return result; }
    if (settings.minTileSize < 4 || settings.maxTileSize < settings.minTileSize || settings.maxAtlasSize < settings.minTileSize)
    { result.message = "Invalid lightmap atlas or tile settings."; return result; }
    if (cancelled()) { result.cancelled = true; result.message = "Lightmap bake cancelled before tracing."; return result; }

    std::uint64_t hash = 1469598103934665603ull;
    HashString(hash, settings.sceneName); HashValue(hash, settings.maxAtlasSize); HashValue(hash, settings.padding); HashValue(hash, settings.ambientOcclusionRays);
    for (const auto& object : geometry) { HashString(hash, object.name); HashString(hash, object.meshPath); HashValue(hash, object.boundsMin); HashValue(hash, object.boundsMax); HashValue(hash, object.requestedSize); HashValue(hash, object.receivesLightmap); }
    for (const auto& light : lights) { HashValue(hash, light.entity.id); HashValue(hash, light.light.type); HashValue(hash, light.light.mode); HashValue(hash, light.light.color); HashValue(hash, light.light.intensity); HashValue(hash, light.light.range); HashValue(hash, light.light.spotInnerAngle); HashValue(hash, light.light.spotAngle); HashValue(hash, light.position); HashValue(hash, light.direction); }
    const glm::vec3 ambient = ResolveAmbient(entities, components); HashValue(hash, ambient);
    result.inputHash = FinishHash(hash);

    std::error_code ec; std::filesystem::create_directories(settings.outputDirectory, ec);
    if (ec) { result.message = "Failed to create lightmap output directory: " + ec.message(); return result; }
    const std::string stem = SanitizeFileStem(settings.sceneName) + "_lightmap";
    result.atlasPath = settings.outputDirectory / (stem + ".ppm"); result.manifestPath = settings.outputDirectory / (stem + ".json");
    if (!settings.forceRebuild && std::filesystem::exists(result.atlasPath) && std::filesystem::exists(result.manifestPath))
    {
        try
        {
            std::ifstream cachedFile(result.manifestPath); json cached; cachedFile >> cached;
            if (cached.value("inputHash", std::string{}) == result.inputHash)
            {
                result.cacheHit = true; result.success = true; result.atlasWidth = cached.value("atlasWidth", 0); result.atlasHeight = cached.value("atlasHeight", 0);
                const auto cachedObjects = cached.value("objects", json::array());
                for (const BakeObject& object : objects)
                {
                    if (!components.HasComponent<StaticSceneComponent>(object.entity)) continue;
                    auto& scene = components.GetComponent<StaticSceneComponent>(object.entity); scene.lightmapPath = result.atlasPath.generic_string();
                    const auto match = std::find_if(cachedObjects.begin(), cachedObjects.end(), [&](const json& value){ return value.value("entityId", INVALID_ENTITY) == object.entity.id && value.value("entityGeneration", INVALID_ENTITY_GENERATION) == object.entity.generation; });
                    if (match != cachedObjects.end())
                    {
                        const auto scale = match->value("uvScale", std::vector<float>{1.0f,1.0f}); const auto offset = match->value("uvOffset", std::vector<float>{0.0f,0.0f}); const auto color = match->value("bakedColor", std::vector<float>{1.0f,1.0f,1.0f});
                        if (scale.size() >= 2) scene.lightmapUvScale = {scale[0],scale[1]}; if (offset.size() >= 2) scene.lightmapUvOffset = {offset[0],offset[1]}; if (color.size() >= 3) scene.bakedLighting = {color[0],color[1],color[2]};
                    }
                }
                for (const BakeLight& bakeLight : lights) if (components.HasComponent<LightComponent>(bakeLight.entity)) { auto& light=components.GetComponent<LightComponent>(bakeLight.entity); light.baked=true; light.lightmapPath=result.atlasPath.generic_string(); }
                result.message = "Lightmap bake cache hit (" + result.inputHash + ")."; progress(1.0f, "Using cached lightmap"); return result;
            }
        }
        catch (...) { result.diagnostics.push_back("Interrupted or invalid bake cache was ignored and will be replaced atomically."); }
    }

    int tileSize = settings.minTileSize;
    for (const BakeObject& object : objects) tileSize = std::max(tileSize, object.requestedSize);
    tileSize = std::clamp(tileSize, settings.minTileSize, settings.maxTileSize);
    const int columns = std::max(1, static_cast<int>(std::ceil(std::sqrt(static_cast<float>(objects.size())))));
    const int rows = std::max(1, static_cast<int>(std::ceil(static_cast<float>(objects.size()) / columns)));
    result.atlasWidth = std::min(NextPowerOfTwo(columns * tileSize), std::max(settings.maxAtlasSize, tileSize));
    result.atlasHeight = std::min(NextPowerOfTwo(rows * tileSize), std::max(settings.maxAtlasSize, tileSize));
    if (columns * tileSize > result.atlasWidth || rows * tileSize > result.atlasHeight) { result.message = "Static geometry does not fit in the configured lightmap atlas."; return result; }
    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(result.atlasWidth * result.atlasHeight * 3), 0);
    result.objects.reserve(objects.size());
    progress(0.1f, "Tracing direct light and ambient occlusion");

    for (std::size_t objectIndex = 0; objectIndex < objects.size(); ++objectIndex)
    {
        const BakeObject& object = objects[objectIndex];
        const int x = static_cast<int>(objectIndex % static_cast<std::size_t>(columns)) * tileSize;
        const int y = static_cast<int>(objectIndex / static_cast<std::size_t>(columns)) * tileSize;
        const int padding = std::clamp(settings.padding, 1, std::max(tileSize / 4, 1));
        glm::vec3 average{ 0.0f }; int samples = 0;
        for (int py = padding; py < tileSize - padding; ++py)
        {
            if ((py & 3) == 0 && cancelled()) { result.cancelled = true; result.message = "Lightmap bake cancelled; no partial cache was published."; return result; }
            for (int px = padding; px < tileSize - padding; ++px)
            {
                const float u = static_cast<float>(px - padding) / std::max(tileSize - padding * 2 - 1, 1);
                const float v = static_cast<float>(py - padding) / std::max(tileSize - padding * 2 - 1, 1);
                const glm::vec3 position{ glm::mix(object.boundsMin.x, object.boundsMax.x, u), object.boundsMax.y + 0.001f, glm::mix(object.boundsMin.z, object.boundsMax.z, v) };
                const glm::vec3 color = EvaluateTexel(object, position, glm::vec3(0.0f, 1.0f, 0.0f), geometry, lights, ambient, settings.ambientOcclusionRays);
                const std::size_t pixel = static_cast<std::size_t>(((y + py) * result.atlasWidth + x + px) * 3);
                pixels[pixel] = ToByte(color.r); pixels[pixel + 1] = ToByte(color.g); pixels[pixel + 2] = ToByte(color.b); average += color; ++samples;
            }
        }
        // Dilation copies the nearest valid texel into chart padding to avoid filtering seams.
        for (int py = 0; py < tileSize; ++py) for (int px = 0; px < tileSize; ++px)
        {
            if (px >= padding && px < tileSize - padding && py >= padding && py < tileSize - padding) continue;
            const int sourceX = std::clamp(px, padding, tileSize - padding - 1), sourceY = std::clamp(py, padding, tileSize - padding - 1);
            const std::size_t source = static_cast<std::size_t>(((y + sourceY) * result.atlasWidth + x + sourceX) * 3);
            const std::size_t target = static_cast<std::size_t>(((y + py) * result.atlasWidth + x + px) * 3);
            pixels[target] = pixels[source]; pixels[target + 1] = pixels[source + 1]; pixels[target + 2] = pixels[source + 2];
        }
        LightmapBakeObjectResult entry; entry.entity = object.entity; entry.name = object.name; entry.x = x; entry.y = y; entry.width = tileSize; entry.height = tileSize;
        entry.uvScale = { static_cast<float>(tileSize) / result.atlasWidth, static_cast<float>(tileSize) / result.atlasHeight };
        entry.uvOffset = { static_cast<float>(x) / result.atlasWidth, static_cast<float>(y) / result.atlasHeight };
        entry.bakedColor = samples > 0 ? average / static_cast<float>(samples) : ambient; entry.generatedUvChart = object.generatedUvChart; result.objects.push_back(entry);
        progress(0.1f + 0.75f * static_cast<float>(objectIndex + 1) / static_cast<float>(objects.size()), "Tracing " + object.name);
    }

    std::string writeError;
    if (!AtomicWritePpm(result.atlasPath, result.atlasWidth, result.atlasHeight, pixels, writeError)) { result.message = writeError; return result; }
    json objectEntries = json::array();
    for (const auto& object : result.objects)
    {
        objectEntries.push_back({ {"entityId",object.entity.id},{"entityGeneration",object.entity.generation},{"name",object.name},{"x",object.x},{"y",object.y},{"width",object.width},{"height",object.height},{"uvScale",{object.uvScale.x,object.uvScale.y}},{"uvOffset",{object.uvOffset.x,object.uvOffset.y}},{"bakedColor",{object.bakedColor.r,object.bakedColor.g,object.bakedColor.b}},{"generatedUvChart",object.generatedUvChart} });
        auto& scene = components.GetComponent<StaticSceneComponent>(object.entity); scene.lightmapPath = result.atlasPath.generic_string(); scene.lightmapUvScale = object.uvScale; scene.lightmapUvOffset = object.uvOffset; scene.bakedLighting = object.bakedColor;
    }
    for (EntityID id = 0; id < entities.GetMaxEntities(); ++id)
    {
        const Entity entity = entities.GetEntity(id); if (!entities.IsAlive(entity) || !components.HasComponent<LightComponent>(entity)) continue;
        auto& light = components.GetComponent<LightComponent>(entity); if (light.includeInBake || light.mode != LightMode::Realtime) { light.baked = true; light.lightmapPath = result.atlasPath.generic_string(); }
    }
    const json manifest{{"format","MiniEngineLightmapBake"},{"version",2},{"inputHash",result.inputHash},{"colourSpace","linear"},{"atlasPath",result.atlasPath.generic_string()},{"atlasWidth",result.atlasWidth},{"atlasHeight",result.atlasHeight},{"staticObjectCount",result.staticObjectCount},{"lightCount",result.lightCount},{"geometryAware",true},{"directLighting",true},{"ambientOcclusionRays",std::clamp(settings.ambientOcclusionRays,1,8)},{"padding",settings.padding},{"objects",objectEntries},{"diagnostics",result.diagnostics}};
    const std::filesystem::path temporary = result.manifestPath.string() + ".tmp"; std::ofstream manifestFile(temporary, std::ios::trunc);
    if (!manifestFile.is_open()) { result.message = "Lightmap atlas was written, but the manifest temporary file could not be created."; return result; }
    manifestFile << manifest.dump(4); manifestFile.close(); std::filesystem::rename(temporary, result.manifestPath, ec);
    if (ec) { std::filesystem::remove(result.manifestPath, ec); ec.clear(); std::filesystem::rename(temporary, result.manifestPath, ec); }
    if (ec) { result.message = "Lightmap atlas was written, but manifest publication failed: " + ec.message(); return result; }
    result.success = true; result.message = "Geometry-aware direct-light/AO bake completed (" + result.inputHash + ")."; progress(1.0f, "Lightmap bake complete"); return result;
}
