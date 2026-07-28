#pragma once

#include "../Core/EngineResult.h"
#include "../Core/PathEncoding.h"
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

enum class CookedAssetKind : std::uint32_t
{
    Unknown = 0,
    Mesh,
    Texture,
    Material,
    Audio,
    ShaderVariant,
    Scene,
    Prefab,
    LuaBytecode,
    VisualGraph,
    Navigation,
    Lightmap,
    Probe,
    ColorLut
};

namespace CookedAssetFormat
{
    inline constexpr std::array<char, 8> Magic{ 'M', 'E', 'C', 'O', 'O', 'K', 'E', 'D' };
    inline constexpr std::uint32_t CurrentVersion = 1;

    inline CookedAssetKind KindFromType(const std::string_view type, const std::filesystem::path& source)
    {
        if (type == "Model") return CookedAssetKind::Mesh;
        if (type == "Texture") return CookedAssetKind::Texture;
        if (type == "Material") return CookedAssetKind::Material;
        if (type == "Audio") return CookedAssetKind::Audio;
        if (type == "Scene") return source.extension() == ".prefab" ? CookedAssetKind::Prefab : CookedAssetKind::Scene;
        if (type == "Prefab") return CookedAssetKind::Prefab;
        if (source.extension() == ".lua") return CookedAssetKind::LuaBytecode;
        if (source.extension() == ".visualgraph") return CookedAssetKind::VisualGraph;
        if (source.extension() == ".nav") return CookedAssetKind::Navigation;
        if (source.extension() == ".lightmap") return CookedAssetKind::Lightmap;
        if (source.extension() == ".probe") return CookedAssetKind::Probe;
        if (type == "LUT" || source.extension() == ".cube") return CookedAssetKind::ColorLut;
        if (source.extension() == ".glsl" || source.extension() == ".shader") return CookedAssetKind::ShaderVariant;
        return CookedAssetKind::Unknown;
    }

    inline Result<void> Write(const std::filesystem::path& source, const std::filesystem::path& output, const CookedAssetKind kind)
    {
        std::ifstream input(source, std::ios::binary);
        if (!input.is_open()) return Result<void>::Failure({ EngineErrorCode::Io, "Failed to open source asset", {}, MiniEngine::PathEncoding::ToUtf8(source) });
        input.seekg(0, std::ios::end);
        const std::streamoff end = input.tellg();
        if (end < 0) return Result<void>::Failure({ EngineErrorCode::Io, "Failed to size source asset", {}, MiniEngine::PathEncoding::ToUtf8(source) });
        const std::uint64_t payloadSize = static_cast<std::uint64_t>(end);
        input.seekg(0, std::ios::beg);

        std::error_code ec;
        std::filesystem::create_directories(output.parent_path(), ec);
        if (ec) return Result<void>::Failure({ EngineErrorCode::Io, "Failed to create cooked directory", ec.message(), MiniEngine::PathEncoding::ToUtf8(output) });
        std::filesystem::path temporary = output;
        temporary += ".tmp";
        std::ofstream cooked(temporary, std::ios::binary | std::ios::trunc);
        if (!cooked.is_open()) return Result<void>::Failure({ EngineErrorCode::Io, "Failed to open cooked output", {}, MiniEngine::PathEncoding::ToUtf8(temporary) });
        const std::uint32_t kindValue = static_cast<std::uint32_t>(kind);
        cooked.write(Magic.data(), static_cast<std::streamsize>(Magic.size()));
        cooked.write(reinterpret_cast<const char*>(&CurrentVersion), sizeof(CurrentVersion));
        cooked.write(reinterpret_cast<const char*>(&kindValue), sizeof(kindValue));
        cooked.write(reinterpret_cast<const char*>(&payloadSize), sizeof(payloadSize));
        cooked << input.rdbuf();
        cooked.flush();
        if (!cooked.good()) return Result<void>::Failure({ EngineErrorCode::Io, "Failed to write cooked output", {}, MiniEngine::PathEncoding::ToUtf8(temporary) });
        cooked.close();
        std::filesystem::rename(temporary, output, ec);
        if (ec) { std::filesystem::remove(output, ec); ec.clear(); std::filesystem::rename(temporary, output, ec); }
        return ec ? Result<void>::Failure({ EngineErrorCode::Io, "Failed to publish cooked output", ec.message(), MiniEngine::PathEncoding::ToUtf8(output) }) : Result<void>::Success();
    }

    inline Result<void> WritePayload(
        const std::vector<char>& payload,
        const std::filesystem::path& output,
        const CookedAssetKind kind)
    {
        std::error_code ec;
        std::filesystem::create_directories(output.parent_path(), ec);
        if (ec) return Result<void>::Failure({ EngineErrorCode::Io, "Failed to create cooked directory", ec.message(), MiniEngine::PathEncoding::ToUtf8(output) });
        std::filesystem::path temporary = output;
        temporary += ".tmp";
        std::ofstream cooked(temporary, std::ios::binary | std::ios::trunc);
        if (!cooked.is_open()) return Result<void>::Failure({ EngineErrorCode::Io, "Failed to open cooked output", {}, MiniEngine::PathEncoding::ToUtf8(temporary) });
        const std::uint32_t kindValue = static_cast<std::uint32_t>(kind);
        const std::uint64_t payloadSize = payload.size();
        cooked.write(Magic.data(), static_cast<std::streamsize>(Magic.size()));
        cooked.write(reinterpret_cast<const char*>(&CurrentVersion), sizeof(CurrentVersion));
        cooked.write(reinterpret_cast<const char*>(&kindValue), sizeof(kindValue));
        cooked.write(reinterpret_cast<const char*>(&payloadSize), sizeof(payloadSize));
        if (!payload.empty()) cooked.write(payload.data(), static_cast<std::streamsize>(payload.size()));
        cooked.flush();
        if (!cooked.good()) return Result<void>::Failure({ EngineErrorCode::Io, "Failed to write cooked payload", {}, MiniEngine::PathEncoding::ToUtf8(temporary) });
        cooked.close();
        std::filesystem::rename(temporary, output, ec);
        if (ec) { std::filesystem::remove(output, ec); ec.clear(); std::filesystem::rename(temporary, output, ec); }
        return ec ? Result<void>::Failure({ EngineErrorCode::Io, "Failed to publish cooked output", ec.message(), MiniEngine::PathEncoding::ToUtf8(output) }) : Result<void>::Success();
    }

    inline Result<CookedAssetKind> Validate(const std::filesystem::path& path)
    {
        std::ifstream cooked(path, std::ios::binary);
        if (!cooked.is_open()) return Result<CookedAssetKind>::Failure({ EngineErrorCode::NotFound, "Cooked asset not found", {}, MiniEngine::PathEncoding::ToUtf8(path) });
        std::array<char, 8> magic{};
        std::uint32_t version = 0;
        std::uint32_t kind = 0;
        std::uint64_t payloadSize = 0;
        cooked.read(magic.data(), static_cast<std::streamsize>(magic.size()));
        cooked.read(reinterpret_cast<char*>(&version), sizeof(version));
        cooked.read(reinterpret_cast<char*>(&kind), sizeof(kind));
        cooked.read(reinterpret_cast<char*>(&payloadSize), sizeof(payloadSize));
        if (!cooked.good() || magic != Magic) return Result<CookedAssetKind>::Failure({ EngineErrorCode::Parse, "Invalid cooked asset header", {}, MiniEngine::PathEncoding::ToUtf8(path) });
        if (version > CurrentVersion) return Result<CookedAssetKind>::Failure({ EngineErrorCode::Serialization, "Cooked asset is newer than this runtime", std::to_string(version), MiniEngine::PathEncoding::ToUtf8(path) });
        cooked.seekg(0, std::ios::end);
        constexpr std::uint64_t headerSize = 8 + sizeof(std::uint32_t) * 2 + sizeof(std::uint64_t);
        const std::streamoff fileSize = cooked.tellg();
        if (fileSize < 0 || static_cast<std::uint64_t>(fileSize) != headerSize + payloadSize)
            return Result<CookedAssetKind>::Failure({ EngineErrorCode::Parse, "Cooked asset payload length mismatch", {}, MiniEngine::PathEncoding::ToUtf8(path) });
        return Result<CookedAssetKind>::Success(static_cast<CookedAssetKind>(kind));
    }
}
