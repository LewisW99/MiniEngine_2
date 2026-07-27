#include "pch.h"
#include "AssetDatabase.h"
#include <algorithm>
#include "AssetImporter.h"
#include "stb_image.h"
#include <chrono>
#include <cctype>
#include <cstdint>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <limits>
#include <miniaudio.h>
#include <nlohmann/json.hpp>
#include <random>
#include <sstream>
#include <unordered_map>
#include <unordered_set>
#include <glm/glm.hpp>
#include "../Rendering/PostProcessPipeline.h"

using json = nlohmann::json;

namespace
{
    constexpr int kAssetMetadataVersion = 2;
    constexpr int kImporterVersion = 1;
    constexpr int kImportCacheVersion = 1;

    const char* AssetTypeToStringValue(const AssetType type)
    {
        switch (type)
        {
        case AssetType::Model:   return "Model";
        case AssetType::Texture: return "Texture";
        case AssetType::Audio:   return "Audio";
        case AssetType::Script:  return "Script";
        case AssetType::Prefab:  return "Prefab";
        case AssetType::Scene:   return "Scene";
        case AssetType::Material: return "Material";
        case AssetType::Lut: return "LUT";
        default:                 return "Unknown";
        }
    }

    std::string GenerateGuid()
    {
        std::random_device rd;
        std::mt19937_64 rng(rd());
        std::uniform_int_distribution<std::uint64_t> dist;

        const std::uint64_t a = dist(rng);
        const std::uint64_t b = dist(rng);

        std::ostringstream out;
        out << std::hex << std::setfill('0')
            << std::setw(8) << static_cast<std::uint32_t>(a >> 32) << "-"
            << std::setw(4) << static_cast<std::uint16_t>(a >> 16) << "-"
            << std::setw(4) << static_cast<std::uint16_t>(a) << "-"
            << std::setw(4) << static_cast<std::uint16_t>(b >> 48) << "-"
            << std::setw(12) << (b & 0x0000FFFFFFFFFFFFULL);
        return out.str();
    }

    std::string ToProjectRelative(const std::filesystem::path& path, const std::filesystem::path& root)
    {
        std::error_code ec;
        const auto relativePath = std::filesystem::relative(path, root, ec);
        return ec ? path.generic_string() : relativePath.generic_string();
    }

    std::int64_t LastWriteTimeCount(const std::filesystem::path& path)
    {
        std::error_code ec;
        const auto writeTime = std::filesystem::last_write_time(path, ec);
        return ec ? 0 : writeTime.time_since_epoch().count();
    }

    std::string ComputeSourceHash(const std::filesystem::path& path)
    {
        std::ifstream file(path, std::ios::binary);
        if (!file.is_open())
        {
            return {};
        }

        std::uint64_t hash = 14695981039346656037ull;
        char buffer[4096] = {};
        while (file.good())
        {
            file.read(buffer, sizeof(buffer));
            const std::streamsize count = file.gcount();
            for (std::streamsize index = 0; index < count; ++index)
            {
                hash ^= static_cast<unsigned char>(buffer[index]);
                hash *= 1099511628211ull;
            }
        }

        std::ostringstream out;
        out << std::hex << std::setfill('0') << std::setw(16) << hash;
        return out.str();
    }

    std::string HashText(const std::string& text)
    {
        std::uint64_t hash = 14695981039346656037ull;
        for (const char character : text)
        {
            const auto byte = static_cast<unsigned char>(character);
            hash ^= byte;
            hash *= 1099511628211ull;
        }
        std::ostringstream out;
        out << std::hex << std::setfill('0') << std::setw(16) << hash;
        return out.str();
    }

    bool IsEditorGeneratedPath(const std::filesystem::path& relativePath)
    {
        auto it = relativePath.begin();
        if (it == relativePath.end())
        {
            return false;
        }

        std::string first = it->generic_string();
        std::transform(first.begin(), first.end(), first.begin(), [](unsigned char ch) {
            return static_cast<char>(std::tolower(ch));
            });
        return first == "config" ||
            first == ".mini" ||
            first == "build" ||
            first == "saves" ||
            first == "packagedbuild" ||
            first == "logs" ||
            first == "runtimedata";
    }

    void PopulateAudioInfo(AssetInfo& info, const std::filesystem::path& path)
    {
        ma_decoder decoder{};
        ma_decoder_config config = ma_decoder_config_init(ma_format_unknown, 0, 0);
        if (ma_decoder_init_file(path.string().c_str(), &config, &decoder) != MA_SUCCESS)
        {
            return;
        }

        ma_uint64 frameCount = 0;
        if (ma_decoder_get_length_in_pcm_frames(&decoder, &frameCount) == MA_SUCCESS &&
            decoder.outputSampleRate > 0)
        {
            info.durationSeconds = static_cast<double>(frameCount) / static_cast<double>(decoder.outputSampleRate);
        }

        info.audioChannels = static_cast<int>(decoder.outputChannels);
        info.sampleRate = static_cast<int>(decoder.outputSampleRate);
        ma_decoder_uninit(&decoder);
    }

    bool WriteImportCacheArtifact(const std::filesystem::path& projectRoot,
        const std::filesystem::path& absolutePath,
        const AssetInfo& asset,
        const std::string& sourceHash,
        std::vector<std::string>& importWarnings)
    {
        if (projectRoot.empty() || asset.guid.empty())
        {
            importWarnings.push_back("Import cache skipped because project root or GUID is missing.");
            return false;
        }

        std::error_code ec;
        const std::filesystem::path cacheDirectory = projectRoot / ".mini" / "cache" / "imports" / asset.guid;
        std::filesystem::create_directories(cacheDirectory, ec);
        if (ec)
        {
            importWarnings.push_back("Failed to create import cache folder: " + ec.message());
            return false;
        }

        const std::filesystem::path cachedAssetPath = cacheDirectory / absolutePath.filename();
        std::filesystem::copy_file(
            absolutePath,
            cachedAssetPath,
            std::filesystem::copy_options::overwrite_existing,
            ec);
        if (ec)
        {
            importWarnings.push_back("Failed to update import cache artifact: " + ec.message());
            ec.clear();
        }

        const json cacheManifest = {
            { "format", "MiniEngineImportCache" },
            { "version", kImportCacheVersion },
            { "guid", asset.guid },
            { "type", AssetTypeToStringValue(asset.type) },
            { "sourcePath", asset.path },
            { "sourceHash", sourceHash },
            { "artifactPath", ToProjectRelative(cachedAssetPath, projectRoot) },
            { "importerVersion", kImporterVersion },
            { "warnings", importWarnings }
        };

        std::ofstream manifest(cacheDirectory / "import_manifest.json");
        if (!manifest.is_open())
        {
            importWarnings.push_back("Failed to write import cache manifest.");
            return false;
        }

        manifest << cacheManifest.dump(4);
        return true;
    }

    bool WritePpmImage(
        const std::filesystem::path& path,
        const int width,
        const int height,
        const std::vector<std::uint8_t>& pixels)
    {
        if (width <= 0 || height <= 0 || pixels.size() != static_cast<std::size_t>(width * height * 3))
        {
            return false;
        }

        std::ofstream file(path, std::ios::binary);
        if (!file.is_open())
        {
            return false;
        }

        file << "P6\n" << width << " " << height << "\n255\n";
        file.write(reinterpret_cast<const char*>(pixels.data()), static_cast<std::streamsize>(pixels.size()));
        return file.good();
    }

    std::uint8_t ColorByte(const float value)
    {
        return static_cast<std::uint8_t>(std::clamp(value, 0.0f, 1.0f) * 255.0f + 0.5f);
    }

    void SetPixel(
        std::vector<std::uint8_t>& pixels,
        const int width,
        const int height,
        const int x,
        const int y,
        const glm::vec3& color)
    {
        if (x < 0 || y < 0 || x >= width || y >= height)
        {
            return;
        }

        const std::size_t index = static_cast<std::size_t>((y * width + x) * 3);
        pixels[index + 0] = ColorByte(color.r);
        pixels[index + 1] = ColorByte(color.g);
        pixels[index + 2] = ColorByte(color.b);
    }

    void DrawLine(
        std::vector<std::uint8_t>& pixels,
        const int width,
        const int height,
        int x0,
        int y0,
        int x1,
        int y1,
        const glm::vec3& color)
    {
        const int dx = std::abs(x1 - x0);
        const int sx = x0 < x1 ? 1 : -1;
        const int dy = -std::abs(y1 - y0);
        const int sy = y0 < y1 ? 1 : -1;
        int err = dx + dy;

        while (true)
        {
            SetPixel(pixels, width, height, x0, y0, color);
            if (x0 == x1 && y0 == y1)
            {
                break;
            }
            const int e2 = err * 2;
            if (e2 >= dy)
            {
                err += dy;
                x0 += sx;
            }
            if (e2 <= dx)
            {
                err += dx;
                y0 += sy;
            }
        }
    }

    bool GenerateTextureThumbnail(
        const std::filesystem::path& sourcePath,
        const std::filesystem::path& imagePath)
    {
        const ImportedTexture texture = AssetImporter::LoadTextureData(sourcePath.generic_string(), false);
        if (!texture.IsValid())
        {
            return false;
        }

        constexpr int size = 128;
        std::vector<std::uint8_t> pixels(size * size * 3, 0);
        for (int y = 0; y < size; ++y)
        {
            for (int x = 0; x < size; ++x)
            {
                const int sx = std::clamp(x * texture.width / size, 0, texture.width - 1);
                const int sy = std::clamp(y * texture.height / size, 0, texture.height - 1);
                const std::size_t source = static_cast<std::size_t>((sy * texture.width + sx) * texture.channels);
                const std::size_t dest = static_cast<std::size_t>((y * size + x) * 3);
                pixels[dest + 0] = texture.pixels[source + 0];
                pixels[dest + 1] = texture.channels > 1 ? texture.pixels[source + 1] : texture.pixels[source + 0];
                pixels[dest + 2] = texture.channels > 2 ? texture.pixels[source + 2] : texture.pixels[source + 0];
            }
        }

        return WritePpmImage(imagePath, size, size, pixels);
    }

    bool GenerateAudioThumbnail(
        const std::filesystem::path& sourcePath,
        const std::filesystem::path& imagePath)
    {
        ma_decoder decoder{};
        ma_decoder_config config = ma_decoder_config_init(ma_format_f32, 0, 0);
        if (ma_decoder_init_file(sourcePath.string().c_str(), &config, &decoder) != MA_SUCCESS)
        {
            return false;
        }

        ma_uint64 totalFrames = 0;
        ma_decoder_get_length_in_pcm_frames(&decoder, &totalFrames);
        const int channels = std::max(1, static_cast<int>(decoder.outputChannels));
        constexpr int width = 160;
        constexpr int height = 64;
        std::vector<std::uint8_t> pixels(width * height * 3, 18);
        for (int y = 0; y < height; ++y)
        {
            for (int x = 0; x < width; ++x)
            {
                const std::size_t index = static_cast<std::size_t>((y * width + x) * 3);
                pixels[index + 0] = 16;
                pixels[index + 1] = 20;
                pixels[index + 2] = 28;
            }
        }

        const ma_uint64 framesPerColumn = std::max<ma_uint64>(1, totalFrames / width);
        std::vector<float> samples(static_cast<std::size_t>(framesPerColumn * channels), 0.0f);
        const glm::vec3 waveformColor{ 0.38f, 0.82f, 1.0f };
        for (int x = 0; x < width; ++x)
        {
            ma_uint64 framesRead = 0;
            ma_decoder_read_pcm_frames(&decoder, samples.data(), framesPerColumn, &framesRead);
            float peak = 0.0f;
            for (std::size_t i = 0; i < static_cast<std::size_t>(framesRead * channels); ++i)
            {
                peak = std::max(peak, std::abs(samples[i]));
            }

            const int half = static_cast<int>(std::clamp(peak, 0.0f, 1.0f) * static_cast<float>(height / 2 - 3));
            for (int y = height / 2 - half; y <= height / 2 + half; ++y)
            {
                SetPixel(pixels, width, height, x, y, waveformColor);
            }
        }

        ma_decoder_uninit(&decoder);
        return WritePpmImage(imagePath, width, height, pixels);
    }

    bool GenerateMaterialThumbnail(
        const std::filesystem::path& sourcePath,
        const std::filesystem::path& imagePath)
    {
        glm::vec3 albedo{ 0.4f, 0.8f, 0.6f };
        glm::vec3 tint{ 1.0f, 1.0f, 1.0f };
        float emission = 0.0f;

        std::ifstream file(sourcePath);
        if (file.is_open())
        {
            json material = json::parse(file, nullptr, false);
            if (material.is_object())
            {
                auto readVec3 = [](const json& value, const glm::vec3& fallback) {
                    if (!value.is_array() || value.size() < 3)
                    {
                        return fallback;
                    }
                    return glm::vec3(
                        value[0].is_number() ? value[0].get<float>() : fallback.x,
                        value[1].is_number() ? value[1].get<float>() : fallback.y,
                        value[2].is_number() ? value[2].get<float>() : fallback.z);
                    };
                const auto albedoIt = material.find("albedo");
                const auto tintIt = material.find("tint");
                albedo = readVec3(albedoIt != material.end() ? *albedoIt : json::array(), albedo);
                tint = readVec3(tintIt != material.end() ? *tintIt : json::array(), tint);
                emission = material.value("emissionStrength", emission);
            }
        }

        constexpr int size = 128;
        std::vector<std::uint8_t> pixels(size * size * 3, 0);
        const glm::vec3 base = glm::clamp(albedo * tint + glm::vec3(emission * 0.08f), glm::vec3(0.0f), glm::vec3(1.0f));
        for (int y = 0; y < size; ++y)
        {
            for (int x = 0; x < size; ++x)
            {
                const float nx = (static_cast<float>(x) / static_cast<float>(size - 1)) * 2.0f - 1.0f;
                const float ny = (static_cast<float>(y) / static_cast<float>(size - 1)) * 2.0f - 1.0f;
                const float r2 = nx * nx + ny * ny;
                glm::vec3 color{ 0.08f, 0.09f, 0.12f };
                if (r2 <= 1.0f)
                {
                    const float nz = std::sqrt(std::max(1.0f - r2, 0.0f));
                    const float light = std::clamp(glm::dot(glm::normalize(glm::vec3(-0.45f, -0.55f, 0.85f)), glm::vec3(nx, -ny, nz)), 0.15f, 1.0f);
                    color = glm::clamp(base * light + glm::vec3(std::pow(std::max(nz, 0.0f), 32.0f) * 0.35f), glm::vec3(0.0f), glm::vec3(1.0f));
                }
                SetPixel(pixels, size, size, x, y, color);
            }
        }

        return WritePpmImage(imagePath, size, size, pixels);
    }

    bool GenerateModelThumbnail(
        const std::filesystem::path& sourcePath,
        const std::filesystem::path& imagePath)
    {
        MeshData mesh = AssetImporter::ImportModel(sourcePath.generic_string());
        if (!mesh.IsValid())
        {
            return false;
        }

        constexpr int size = 160;
        std::vector<std::uint8_t> pixels(size * size * 3, 14);
        for (int y = 0; y < size; ++y)
        {
            for (int x = 0; x < size; ++x)
            {
                const std::size_t index = static_cast<std::size_t>((y * size + x) * 3);
                pixels[index + 0] = 14;
                pixels[index + 1] = 17;
                pixels[index + 2] = 23;
            }
        }

        glm::vec3 minBounds(std::numeric_limits<float>::max());
        glm::vec3 maxBounds(-std::numeric_limits<float>::max());
        for (const Vertex& vertex : mesh.vertices)
        {
            minBounds = glm::min(minBounds, vertex.position);
            maxBounds = glm::max(maxBounds, vertex.position);
        }

        const glm::vec3 center = (minBounds + maxBounds) * 0.5f;
        const glm::vec3 extent = glm::max(maxBounds - minBounds, glm::vec3(0.001f));
        const float scale = 118.0f / std::max({ extent.x + extent.z * 0.5f, extent.y + extent.z * 0.35f, 0.001f });
        auto project = [&](const glm::vec3& position) {
            const glm::vec3 p = position - center;
            const float sx = (p.x - p.z * 0.5f) * scale + size * 0.5f;
            const float sy = (-p.y + p.z * 0.35f) * scale + size * 0.52f;
            return glm::ivec2(static_cast<int>(sx), static_cast<int>(sy));
            };

        const glm::vec3 lineColor{ 0.72f, 0.9f, 1.0f };
        const std::size_t maxIndices = std::min<std::size_t>(mesh.indices.size(), 12000);
        for (std::size_t i = 0; i + 2 < maxIndices; i += 3)
        {
            const glm::ivec2 a = project(mesh.vertices[mesh.indices[i + 0]].position);
            const glm::ivec2 b = project(mesh.vertices[mesh.indices[i + 1]].position);
            const glm::ivec2 c = project(mesh.vertices[mesh.indices[i + 2]].position);
            DrawLine(pixels, size, size, a.x, a.y, b.x, b.y, lineColor);
            DrawLine(pixels, size, size, b.x, b.y, c.x, c.y, lineColor * 0.85f);
            DrawLine(pixels, size, size, c.x, c.y, a.x, a.y, lineColor * 0.7f);
        }

        return WritePpmImage(imagePath, size, size, pixels);
    }

    bool GenerateLutThumbnail(const std::filesystem::path& sourcePath, const std::filesystem::path& imagePath)
    {
        auto loaded = PostProcessPipeline::LoadCubeLut(sourcePath);
        if (!loaded) return false;
        constexpr int size = 96;
        std::vector<std::uint8_t> pixels(static_cast<std::size_t>(size * size * 3));
        for (int y = 0; y < size; ++y) for (int x = 0; x < size; ++x)
        {
            const glm::vec3 input(static_cast<float>(x) / (size - 1), 1.0f - static_cast<float>(y) / (size - 1), 0.5f);
            const glm::vec3 color = glm::clamp(loaded.Value().Sample(input), glm::vec3(0.0f), glm::vec3(1.0f));
            const std::size_t index = static_cast<std::size_t>((y * size + x) * 3);
            pixels[index] = static_cast<std::uint8_t>(color.r * 255.0f + 0.5f);
            pixels[index + 1] = static_cast<std::uint8_t>(color.g * 255.0f + 0.5f);
            pixels[index + 2] = static_cast<std::uint8_t>(color.b * 255.0f + 0.5f);
        }
        return WritePpmImage(imagePath, size, size, pixels);
    }

    bool WriteThumbnailCacheArtifact(
        const std::filesystem::path& projectRoot,
        const std::filesystem::path& absolutePath,
        const AssetInfo& asset,
        const std::string& sourceHash,
        std::string& thumbnailPathOut,
        std::string& thumbnailStatusOut,
        std::vector<std::string>& importWarnings)
    {
        if (projectRoot.empty() || asset.guid.empty())
        {
            thumbnailStatusOut = "Thumbnail cache skipped: missing project root or GUID.";
            importWarnings.push_back(thumbnailStatusOut);
            return false;
        }

        std::error_code ec;
        const std::filesystem::path cacheDirectory = projectRoot / ".mini" / "cache" / "thumbnails";
        std::filesystem::create_directories(cacheDirectory, ec);
        if (ec)
        {
            thumbnailStatusOut = "Failed to create thumbnail cache folder: " + ec.message();
            importWarnings.push_back(thumbnailStatusOut);
            return false;
        }

        const std::filesystem::path thumbnailManifestPath = cacheDirectory / (asset.guid + ".json");
        const std::filesystem::path thumbnailImagePath = cacheDirectory / (asset.guid + ".ppm");
        const char* strategy = "metadata-card";
        bool imageWritten = false;
        if (asset.type == AssetType::Texture)
        {
            strategy = "texture-thumbnail";
            imageWritten = GenerateTextureThumbnail(absolutePath, thumbnailImagePath);
        }
        else if (asset.type == AssetType::Audio)
        {
            strategy = "waveform-thumbnail";
            imageWritten = GenerateAudioThumbnail(absolutePath, thumbnailImagePath);
        }
        else if (asset.type == AssetType::Material)
        {
            strategy = "material-swatch-thumbnail";
            imageWritten = GenerateMaterialThumbnail(absolutePath, thumbnailImagePath);
        }
        else if (asset.type == AssetType::Model)
        {
            strategy = "model-wire-thumbnail";
            imageWritten = GenerateModelThumbnail(absolutePath, thumbnailImagePath);
        }
        else if (asset.type == AssetType::Lut)
        {
            strategy = "lut-gradient-thumbnail";
            imageWritten = GenerateLutThumbnail(absolutePath, thumbnailImagePath);
        }
        else
        {
            constexpr int size = 96;
            std::vector<std::uint8_t> pixels(size * size * 3, 0);
            for (int y = 0; y < size; ++y)
            {
                for (int x = 0; x < size; ++x)
                {
                    const bool stripe = ((x / 8) + (y / 8)) % 2 == 0;
                    const std::size_t index = static_cast<std::size_t>((y * size + x) * 3);
                    pixels[index + 0] = stripe ? 44 : 30;
                    pixels[index + 1] = stripe ? 50 : 36;
                    pixels[index + 2] = stripe ? 62 : 48;
                }
            }
            imageWritten = WritePpmImage(thumbnailImagePath, size, size, pixels);
        }

        const json thumbnailManifest = {
            { "format", "MiniEngineThumbnailCache" },
            { "version", 1 },
            { "guid", asset.guid },
            { "type", AssetTypeToStringValue(asset.type) },
            { "sourcePath", asset.path },
            { "sourceHash", sourceHash },
            { "strategy", strategy },
            { "imagePath", imageWritten ? ToProjectRelative(thumbnailImagePath, projectRoot) : "" },
            { "imageFormat", imageWritten ? "PPM" : "none" }
        };

        std::ofstream manifest(thumbnailManifestPath);
        if (!manifest.is_open())
        {
            thumbnailStatusOut = "Failed to write thumbnail cache manifest.";
            importWarnings.push_back(thumbnailStatusOut);
            return false;
        }

        manifest << thumbnailManifest.dump(4);
        thumbnailPathOut = ToProjectRelative(thumbnailManifestPath, projectRoot);
        thumbnailStatusOut = imageWritten ? std::string(strategy) + " ready" : std::string(strategy) + " failed";
        if (!imageWritten)
        {
            importWarnings.push_back("Thumbnail image generation failed for " + asset.path + ".");
        }
        return true;
    }

    template<typename T>
    T ReadMetadataValue(
        const json& metadata,
        const char* key,
        const T& fallback,
        const std::string& assetPath,
        std::vector<std::string>& warnings,
        bool& needsWrite)
    {
        const auto it = metadata.find(key);
        if (it == metadata.end())
        {
            return fallback;
        }

        try
        {
            return it->get<T>();
        }
        catch (const json::exception& exception)
        {
            warnings.push_back(
                "[AssetDB] Invalid metadata field '" + std::string(key) +
                "' for " + assetPath + ": " + exception.what());
            needsWrite = true;
            return fallback;
        }
    }
    std::vector<std::string> ReadStringArray(const json& metadata, const char* key,
        const std::string& assetPath, std::vector<std::string>& warnings, bool& needsWrite)
    {
        std::vector<std::string> values;
        const auto it = metadata.find(key);
        if (it == metadata.end() || !it->is_array())
        {
            needsWrite = true;
            return values;
        }
        for (const auto& value : *it)
        {
            if (!value.is_string())
            {
                warnings.push_back("[AssetDB] Non-string entry in metadata field '" + std::string(key) + "' for " + assetPath);
                needsWrite = true;
                continue;
            }
            values.push_back(value.get<std::string>());
        }
        std::sort(values.begin(), values.end());
        values.erase(std::unique(values.begin(), values.end()), values.end());
        return values;
    }
}

void AssetDatabase::Scan(const std::string& directory)
{
    assets.clear();
    warnings.clear();

    const std::filesystem::path scanRoot = directory;
    if (projectRoot.empty())
    {
        projectRoot = scanRoot;
    }

    std::error_code ec;
    if (!std::filesystem::exists(scanRoot, ec))
    {
        std::filesystem::create_directories(scanRoot, ec);
        if (ec)
        {
            std::cerr << "[AssetDB] Failed to create or access directory: " << directory << "\n";
            return;
        }
    }

    for (auto& entry : std::filesystem::recursive_directory_iterator(scanRoot, ec))
    {
        if (ec) {
            std::cerr << "[AssetDB] Error reading directory: " << ec.message() << "\n";
            return;
        }

        if (!entry.is_regular_file()) continue;
        if (entry.path().extension() == ".meta") continue;

        AssetInfo info;
        std::error_code relativeEc;
        const auto relativePath = std::filesystem::relative(entry.path(), projectRoot, relativeEc);
        if (!relativeEc && IsEditorGeneratedPath(relativePath))
        {
            continue;
        }

        info.path = relativeEc ? entry.path().string() : relativePath.generic_string();
        info.name = entry.path().filename().string();
        info.type = DetectType(entry.path().extension());

        if (info.type == AssetType::Unknown)
        {
            continue;
        }

        EnsureMetadata(info, entry.path());

        if (info.type == AssetType::Texture)
        {
            int w, h, c;
            unsigned char* data = stbi_load(entry.path().string().c_str(), &w, &h, &c, 0);
            if (data)
            {
                info.width = w;
                info.height = h;
                info.channels = c;
                stbi_image_free(data);
            }
        }
        else if (info.type == AssetType::Audio)
        {
            PopulateAudioInfo(info, entry.path());
        }

        assets.push_back(info);
    }

    std::unordered_map<std::string, std::string> firstPathByGuid;
    for (const AssetInfo& asset : assets)
    {
        if (asset.guid.empty())
        {
            warnings.push_back("[AssetDB] Missing GUID for " + asset.path);
            continue;
        }

        const auto [it, inserted] = firstPathByGuid.emplace(asset.guid, asset.path);
        if (!inserted)
        {
            warnings.push_back("[AssetDB] Duplicate GUID " + asset.guid + " on " + it->second + " and " + asset.path);
        }
    }

    std::sort(assets.begin(), assets.end(), [](const AssetInfo& lhs, const AssetInfo& rhs)
        {
            if (lhs.type != rhs.type)
            {
                return lhs.type < rhs.type;
            }

            return lhs.name < rhs.name;
        });

    ValidateDependencyGraph();
}

const AssetInfo* AssetDatabase::FindByGuid(const std::string& guid) const
{
    const auto it = std::find_if(assets.begin(), assets.end(), [&](const AssetInfo& asset) {
        return asset.guid == guid;
        });
    return it == assets.end() ? nullptr : &*it;
}

std::vector<const AssetInfo*> AssetDatabase::GetDependants(const std::string& guid) const
{
    std::vector<const AssetInfo*> dependants;
    for (const AssetInfo& asset : assets)
    {
        if (std::find(asset.dependencies.begin(), asset.dependencies.end(), guid) != asset.dependencies.end())
        {
            dependants.push_back(&asset);
        }
    }
    std::sort(dependants.begin(), dependants.end(), [](const AssetInfo* lhs, const AssetInfo* rhs) {
        return lhs->guid < rhs->guid;
        });
    return dependants;
}

void AssetDatabase::ValidateDependencyGraph()
{
    std::unordered_map<std::string, const AssetInfo*> byGuid;
    for (const AssetInfo& asset : assets)
    {
        if (!asset.guid.empty())
        {
            byGuid.emplace(asset.guid, &asset);
        }
    }

    for (const AssetInfo& asset : assets)
    {
        for (const std::string& dependency : asset.dependencies)
        {
            if (!byGuid.contains(dependency))
            {
                warnings.push_back("[AssetDB] Missing dependency " + dependency + " required by " + asset.path);
            }
        }
    }

    std::unordered_map<std::string, unsigned char> state;
    std::unordered_set<std::string> reportedCycles;
    std::function<void(const AssetInfo&)> visit = [&](const AssetInfo& asset) {
        unsigned char& current = state[asset.guid];
        if (current == 2)
        {
            return;
        }
        if (current == 1)
        {
            if (reportedCycles.insert(asset.guid).second)
            {
                warnings.push_back("[AssetDB] Cyclic dependency includes " + asset.guid + " (" + asset.path + ")");
            }
            return;
        }

        current = 1;
        for (const std::string& dependency : asset.dependencies)
        {
            const auto it = byGuid.find(dependency);
            if (it != byGuid.end())
            {
                visit(*it->second);
            }
        }
        current = 2;
    };

    for (const AssetInfo& asset : assets)
    {
        if (!asset.guid.empty())
        {
            visit(asset);
        }
    }
}

void AssetDatabase::ClearPreviews()
{
    for (auto& a : assets)
    {
        a.previewID = 0;
        a.previewLoaded = false;
    }
}


AssetType AssetDatabase::DetectType(const std::filesystem::path& ext)
{
    std::string e = ext.string();
    std::transform(e.begin(), e.end(), e.begin(), ::tolower);

    if (e == ".fbx" || e == ".obj" || e == ".gltf" || e == ".glb" || e == ".dae" || e == ".3ds" || e == ".blend" || e == ".ply" || e == ".stl") return AssetType::Model;
    if (e == ".png" || e == ".jpg" || e == ".jpeg" || e == ".tga" || e == ".bmp" || e == ".hdr" || e == ".psd") return AssetType::Texture;
    if (e == ".wav" || e == ".mp3" || e == ".ogg" || e == ".flac") return AssetType::Audio;
    if (e == ".lua" || e == ".cs" || e == ".cpp" || e == ".h") return AssetType::Script;
    if (e == ".prefab") return AssetType::Prefab;
    if (e == ".scene" || e == ".json") return AssetType::Scene;
    if (e == ".material" || e == ".mat") return AssetType::Material;
    if (e == ".cube") return AssetType::Lut;

    return AssetType::Unknown;
}

bool AssetDatabase::EnsureMetadata(AssetInfo& asset, const std::filesystem::path& absolutePath)
{
    const std::filesystem::path metadataPath = absolutePath.string() + ".meta";
    asset.metadataPath = ToProjectRelative(metadataPath, projectRoot);

    json metadata;
    bool needsWrite = false;
    std::error_code ec;

    if (std::filesystem::exists(metadataPath, ec))
    {
        std::ifstream file(metadataPath);
        if (file.is_open())
        {
            metadata = json::parse(file, nullptr, false);
            if (metadata.is_discarded())
            {
                warnings.push_back("[AssetDB] Invalid metadata for " + asset.path);
                metadata = json::object();
                needsWrite = true;
            }
            else if (!metadata.is_object())
            {
                warnings.push_back("[AssetDB] Metadata is not an object for " + asset.path);
                metadata = json::object();
                needsWrite = true;
            }
        }
        else
        {
            warnings.push_back("[AssetDB] Failed to open metadata for " + asset.path);
            metadata = json::object();
            needsWrite = true;
        }
    }
    else
    {
        needsWrite = true;
    }

    if (!metadata.is_object())
    {
        warnings.push_back("[AssetDB] Metadata root is invalid for " + asset.path);
        metadata = json::object();
        needsWrite = true;
    }

    std::string guid = ReadMetadataValue<std::string>(
        metadata, "guid", {}, asset.path, warnings, needsWrite);
    if (guid.empty())
    {
        guid = GenerateGuid();
        needsWrite = true;
    }

    const std::string type = AssetTypeToStringValue(asset.type);
    const std::int64_t lastWriteTime = LastWriteTimeCount(absolutePath);
    const std::string sourceHash = ComputeSourceHash(absolutePath);
    std::vector<std::string> importWarnings;
    if (sourceHash.empty())
    {
        importWarnings.push_back("Could not read source file for hashing.");
    }

    asset.guid = guid;
    asset.sourceHash = sourceHash;
    if (!metadata.contains("importSettings") || !metadata["importSettings"].is_object())
    {
        metadata["importSettings"] = json::object();
        needsWrite = true;
    }
    if (!metadata.contains("dependencies") || !metadata["dependencies"].is_array())
    {
        metadata["dependencies"] = json::array();
        needsWrite = true;
    }
    if (!metadata.contains("outputs") || !metadata["outputs"].is_array())
    {
        metadata["outputs"] = json::array();
        needsWrite = true;
    }
    asset.settingsHash = HashText(metadata["importSettings"].dump());
    asset.dependencies = ReadStringArray(metadata, "dependencies", asset.path, warnings, needsWrite);
    asset.outputs = ReadStringArray(metadata, "outputs", asset.path, warnings, needsWrite);
    asset.importCachePath = ".mini/cache/imports/" + guid + "/" + absolutePath.filename().generic_string();
    asset.thumbnailCachePath = metadata.value("thumbnailCachePath", std::string{});
    asset.thumbnailStatus = metadata.value("thumbnailStatus", std::string{});
    const bool requiresImport =
        metadata.value("sourceHash", std::string{}) != sourceHash ||
        metadata.value("settingsHash", std::string{}) != asset.settingsHash ||
        metadata.value("importerVersion", 0) != kImporterVersion ||
        !std::filesystem::exists(projectRoot / asset.importCachePath, ec);
    if (requiresImport)
    {
        WriteImportCacheArtifact(projectRoot, absolutePath, asset, sourceHash, importWarnings);
        WriteThumbnailCacheArtifact(projectRoot, absolutePath, asset, sourceHash, asset.thumbnailCachePath, asset.thumbnailStatus, importWarnings);
    }
    if (asset.outputs.empty())
    {
        asset.outputs.push_back(asset.importCachePath);
        if (!asset.thumbnailCachePath.empty()) asset.outputs.push_back(asset.thumbnailCachePath);
        needsWrite = true;
    }
    asset.importWarnings = importWarnings;

    if (ReadMetadataValue<int>(metadata, "version", 0, asset.path, warnings, needsWrite) != kAssetMetadataVersion ||
        ReadMetadataValue<std::string>(metadata, "guid", {}, asset.path, warnings, needsWrite) != guid ||
        ReadMetadataValue<std::string>(metadata, "type", {}, asset.path, warnings, needsWrite) != type ||
        ReadMetadataValue<std::string>(metadata, "sourcePath", {}, asset.path, warnings, needsWrite) != asset.path ||
        ReadMetadataValue<std::string>(metadata, "importedPath", {}, asset.path, warnings, needsWrite) != asset.path ||
        ReadMetadataValue<std::string>(metadata, "sourceHash", {}, asset.path, warnings, needsWrite) != sourceHash ||
        ReadMetadataValue<std::string>(metadata, "settingsHash", {}, asset.path, warnings, needsWrite) != asset.settingsHash ||
        ReadMetadataValue<std::string>(metadata, "importCachePath", {}, asset.path, warnings, needsWrite) != asset.importCachePath ||
        ReadMetadataValue<std::string>(metadata, "thumbnailCachePath", {}, asset.path, warnings, needsWrite) != asset.thumbnailCachePath ||
        ReadMetadataValue<std::string>(metadata, "thumbnailStatus", {}, asset.path, warnings, needsWrite) != asset.thumbnailStatus ||
        ReadMetadataValue<int>(metadata, "cacheVersion", 0, asset.path, warnings, needsWrite) != kImportCacheVersion ||
        ReadMetadataValue<std::int64_t>(metadata, "lastWriteTime", {}, asset.path, warnings, needsWrite) != lastWriteTime ||
        ReadMetadataValue<int>(metadata, "importerVersion", 0, asset.path, warnings, needsWrite) != kImporterVersion)
    {
        needsWrite = true;
    }

    if (needsWrite)
    {
        metadata["version"] = kAssetMetadataVersion;
        metadata["guid"] = guid;
        metadata["type"] = type;
        metadata["sourcePath"] = asset.path;
        metadata["importedPath"] = asset.path;
        metadata["sourceHash"] = sourceHash;
        metadata["importCachePath"] = asset.importCachePath;
        metadata["thumbnailCachePath"] = asset.thumbnailCachePath;
        metadata["thumbnailStatus"] = asset.thumbnailStatus;
        metadata["cacheVersion"] = kImportCacheVersion;
        metadata["lastWriteTime"] = lastWriteTime;
        metadata["importerVersion"] = kImporterVersion;
        metadata["settingsHash"] = asset.settingsHash;
        metadata["outputs"] = asset.outputs;
        metadata["lastImportWarnings"] = importWarnings;
        if (!metadata.contains("importSettings") || !metadata["importSettings"].is_object())
        {
            metadata["importSettings"] = json::object();
        }
        if (!metadata.contains("dependencies") || !metadata["dependencies"].is_array())
        {
            metadata["dependencies"] = json::array();
        }

        std::filesystem::create_directories(metadataPath.parent_path(), ec);
        std::ofstream file(metadataPath);
        if (!file.is_open())
        {
            warnings.push_back("[AssetDB] Failed to write metadata for " + asset.path);
            asset.guid = guid;
            asset.metadataValid = false;
            return false;
        }

        file << metadata.dump(4);
    }

    asset.guid = guid;
    asset.sourceHash = sourceHash;
    asset.importCachePath = ".mini/cache/imports/" + guid + "/" + absolutePath.filename().generic_string();
    asset.thumbnailCachePath = metadata.value("thumbnailCachePath", asset.thumbnailCachePath);
    asset.thumbnailStatus = metadata.value("thumbnailStatus", asset.thumbnailStatus);
    asset.importWarnings = importWarnings;
    asset.metadataValid = true;
    return true;
}

bool AssetDatabase::ReimportAsset(const std::string& projectRelativePath, std::string* messageOut)
{
    if (projectRoot.empty())
    {
        if (messageOut != nullptr)
        {
            *messageOut = "No active project root for asset reimport.";
        }
        return false;
    }

    const std::filesystem::path absolutePath = std::filesystem::path(projectRelativePath).is_absolute()
        ? std::filesystem::path(projectRelativePath)
        : projectRoot / projectRelativePath;
    std::error_code ec;
    if (!std::filesystem::exists(absolutePath, ec) || ec)
    {
        if (messageOut != nullptr)
        {
            *messageOut = "Asset is missing: " + projectRelativePath;
        }
        return false;
    }

    AssetInfo asset;
    asset.path = ToProjectRelative(absolutePath, projectRoot);
    asset.name = absolutePath.filename().string();
    asset.type = DetectType(absolutePath.extension());
    if (asset.type == AssetType::Unknown)
    {
        if (messageOut != nullptr)
        {
            *messageOut = "Unsupported asset type: " + projectRelativePath;
        }
        return false;
    }

    const bool ok = EnsureMetadata(asset, absolutePath);
    if (messageOut != nullptr)
    {
        *messageOut = ok
            ? "Reimported cache metadata for " + asset.path
            : "Reimport completed with metadata warnings for " + asset.path;
    }
    return ok;
}
