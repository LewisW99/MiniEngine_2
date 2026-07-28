#include "../../Assets/CookedAssetManifest.h"
#include "../../Core/PathEncoding.h"
#include "../../Assets/CookedAssetFormat.h"
#include "../../Scripting/VisualScriptRuntime.h"
#include "../../Rendering/PostProcessPipeline.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <unordered_map>
extern "C" {
#include <lua.h>
#include <lauxlib.h>
}

namespace
{
    std::string HashBytes(std::istream& input)
    {
        std::uint64_t hash = 14695981039346656037ull;
        char buffer[8192]{};
        while (input.good())
        {
            input.read(buffer, sizeof(buffer));
            for (std::streamsize i = 0; i < input.gcount(); ++i)
            {
                hash ^= static_cast<unsigned char>(buffer[i]);
                hash *= 1099511628211ull;
            }
        }
        std::ostringstream result;
        result << std::hex << std::setw(16) << std::setfill('0') << hash;
        return result.str();
    }

    std::string HashFile(const std::filesystem::path& path)
    {
        std::ifstream file(path, std::ios::binary);
        return file.is_open() ? HashBytes(file) : std::string{};
    }

    std::string HashText(const std::string& text)
    {
        std::istringstream input(text);
        return HashBytes(input);
    }

    int WriteLuaBytecode(lua_State*, const void* data, const size_t size, void* userData)
    {
        auto* bytecode = static_cast<std::vector<char>*>(userData);
        const auto* bytes = static_cast<const char*>(data);
        bytecode->insert(bytecode->end(), bytes, bytes + size);
        return 0;
    }

    bool CompileLuaAsset(const std::filesystem::path& source, const std::string& logicalPath, const bool stripSymbols,
        std::vector<char>& bytecode, std::string& errorOut)
    {
        std::ifstream file(source, std::ios::binary);
        if (!file.is_open()) { errorOut = "Could not open Lua source"; return false; }
        const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        lua_State* state = luaL_newstate();
        if (state == nullptr) { errorOut = "Could not create Lua compiler state"; return false; }
        const std::string chunkName = "@" + logicalPath;
        if (luaL_loadbufferx(state, text.data(), text.size(), chunkName.c_str(), "t") != LUA_OK)
        {
            const char* error = lua_tostring(state, -1);
            errorOut = error != nullptr ? error : "Lua compile failed";
            lua_close(state); return false;
        }
        const int result = lua_dump(state, WriteLuaBytecode, &bytecode, stripSymbols ? 1 : 0);
        lua_close(state);
        if (result != 0 || bytecode.empty()) { errorOut = "Lua bytecode generation failed"; return false; }
        return true;
    }

    void WriteJson(const std::filesystem::path& path, const nlohmann::json& value)
    {
        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(), ec);
        std::filesystem::path temporary = path;
        temporary += ".tmp";
        std::ofstream file(temporary, std::ios::trunc);
        file << value.dump(2);
        file.flush();
        file.close();
        std::filesystem::rename(temporary, path, ec);
        if (ec) { std::filesystem::remove(path, ec); ec.clear(); std::filesystem::rename(temporary, path, ec); }
    }

    void Quarantine(const std::filesystem::path& sourceRoot, const std::filesystem::path& outputRoot,
        const std::filesystem::path& source, const std::string& reason, nlohmann::json& errors)
    {
        std::error_code ec;
        const std::filesystem::path relative = std::filesystem::relative(source, sourceRoot, ec);
        const std::filesystem::path quarantine = outputRoot / "Quarantine" / (ec ? source.filename() : relative);
        ec.clear();
        std::filesystem::create_directories(quarantine.parent_path(), ec);
        ec.clear();
        std::filesystem::copy_file(source, quarantine, std::filesystem::copy_options::overwrite_existing, ec);
        errors.push_back({ {"source", MiniEngine::PathEncoding::ToUtf8(source)}, {"reason", reason}, {"quarantine", MiniEngine::PathEncoding::ToUtf8(quarantine)} });
    }
}

int wmain(int argc, wchar_t** argv)
{
    if (argc != 3 || std::wstring(argv[1]) != L"--request")
    {
        std::cerr << "Usage: MiniAssetWorker --request <request.json>\n";
        return 2;
    }

    const std::filesystem::path requestPath = argv[2];
    std::ifstream requestFile(requestPath);
    const nlohmann::json request = nlohmann::json::parse(requestFile, nullptr, false);
    if (request.is_discarded() || !request.is_object()) { std::cerr << "Malformed worker request\n"; return 3; }
    const std::filesystem::path sourceRoot = MiniEngine::PathEncoding::FromUtf8(request.value("sourceRoot", ""));
    const std::filesystem::path outputRoot = MiniEngine::PathEncoding::FromUtf8(request.value("outputRoot", ""));
    const std::filesystem::path responsePath = MiniEngine::PathEncoding::FromUtf8(request.value("responsePath", MiniEngine::PathEncoding::ToUtf8(outputRoot / "worker_response.json")));
    const std::filesystem::path progressPath = MiniEngine::PathEncoding::FromUtf8(request.value("progressPath", MiniEngine::PathEncoding::ToUtf8(outputRoot / "worker_progress.json")));
    const std::filesystem::path cancelPath = MiniEngine::PathEncoding::FromUtf8(request.value("cancelPath", ""));
    const std::uint64_t timeoutMs = request.value("timeoutMs", 120000ull);
    const auto started = std::chrono::steady_clock::now();

    try
    {
        if (sourceRoot.empty() || outputRoot.empty() || !std::filesystem::is_directory(sourceRoot))
        {
            WriteJson(responsePath, { {"success",false}, {"message","sourceRoot/outputRoot is invalid"} });
            return 3;
        }

        std::vector<std::filesystem::path> sourceFiles;
        for (const auto& entry : std::filesystem::recursive_directory_iterator(sourceRoot))
        {
            const std::string name = MiniEngine::PathEncoding::ToUtf8(entry.path().filename());
            if (entry.is_regular_file() && entry.path().extension() != ".meta" &&
                name != ".gitkeep" && name != ".DS_Store" && name != "Thumbs.db")
                sourceFiles.push_back(entry.path());
        }
        std::sort(sourceFiles.begin(), sourceFiles.end());

        std::unordered_map<std::string, CookedAssetRecord> previousByGuid;
        const auto previous = CookedAssetManifest::Load(outputRoot / "cooked_assets.json");
        if (previous)
            for (const auto& record : previous.Value().assets) previousByGuid.emplace(record.guid, record);

        CookedAssetManifest manifest;
        nlohmann::json errors = nlohmann::json::array();
        std::size_t completed = 0;
        std::size_t cacheHits = 0;
        for (const auto& source : sourceFiles)
        {
            const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count();
            const bool cancelled = !cancelPath.empty() && std::filesystem::exists(cancelPath);
            const bool timedOut = elapsed >= 0 && static_cast<std::uint64_t>(elapsed) > timeoutMs;
            if (cancelled || timedOut)
            {
                WriteJson(responsePath, { {"success",false}, {"cancelled",cancelled}, {"timedOut",timedOut},
                    {"message", cancelled ? "Cooking cancelled" : "Cooking timed out"}, {"errors",errors} });
                return 4;
            }

            std::filesystem::path metadataPath = source;
            metadataPath += ".meta";
            std::ifstream metadataFile(metadataPath);
            const nlohmann::json metadata = nlohmann::json::parse(metadataFile, nullptr, false);
            const bool dependencyShapeValid = [&]() {
                if (!metadata.is_object()) return false;
                const auto dependencies = metadata.find("dependencies");
                return dependencies == metadata.end() || (dependencies->is_array() &&
                    std::all_of(dependencies->begin(), dependencies->end(), [](const auto& value) { return value.is_string(); }));
                }();
            const bool metadataShapeValid = !metadata.is_discarded() && metadata.is_object() &&
                metadata.contains("guid") && metadata["guid"].is_string() && !metadata["guid"].get<std::string>().empty() &&
                (!metadata.contains("type") || metadata["type"].is_string()) &&
                (!metadata.contains("settingsHash") || metadata["settingsHash"].is_string()) &&
                (!metadata.contains("importerVersion") || metadata["importerVersion"].is_number_integer()) && dependencyShapeValid;
            if (!metadataShapeValid)
            {
                Quarantine(sourceRoot, outputRoot, source, "Missing or malformed metadata/GUID", errors);
                ++completed;
                WriteJson(progressPath, { {"format","MiniAssetWorkerProgress"}, {"version",1}, {"state","quarantined"},
                    {"completed",completed}, {"total",sourceFiles.size()}, {"source",MiniEngine::PathEncoding::ToUtf8(source)} });
                continue;
            }

            CookedAssetRecord record;
            record.guid = metadata.value("guid", "");
            record.type = metadata.value("type", "Unknown");
            record.sourcePath = MiniEngine::PathEncoding::ToUtf8(std::filesystem::relative(source, sourceRoot));
            record.sourceHash = HashFile(source);
            record.settingsHash = metadata.value("settingsHash", HashText(metadata.value("importSettings", nlohmann::json::object()).dump()));
            if (source.extension() == ".lua")
            {
                record.settingsHash = HashText(
                    record.settingsHash + ";stripDebugSymbols=" +
                    (metadata.value("stripDebugSymbols", false) ? "true" : "false"));
            }
            if (record.type == "VisualGraph" || source.extension() == ".visualgraph")
            {
                record.settingsHash = HashText(record.settingsHash + ";visualGraphCompiler=1;stripDebugSourceMap=" +
                    (metadata.value("stripDebugSourceMap", false) ? "true" : "false"));
            }
            record.importerVersion = metadata.value("importerVersion", 1);
            record.dependencies = metadata.value("dependencies", std::vector<std::string>{});
            std::sort(record.dependencies.begin(), record.dependencies.end());
            const std::filesystem::path output = outputRoot / "Data" / (record.guid + ".cooked");
            record.outputPath = MiniEngine::PathEncoding::ToUtf8(std::filesystem::relative(output, outputRoot));

            const auto cached = previousByGuid.find(record.guid);
            if (cached != previousByGuid.end() && cached->second.sourceHash == record.sourceHash &&
                cached->second.settingsHash == record.settingsHash && cached->second.importerVersion == record.importerVersion &&
                cached->second.dependencies == record.dependencies && cached->second.outputPath == record.outputPath &&
                CookedAssetFormat::Validate(output) && HashFile(output) == cached->second.outputHash)
            {
                record.outputHash = cached->second.outputHash;
                manifest.assets.push_back(std::move(record));
                ++cacheHits;
                ++completed;
                WriteJson(progressPath, { {"format","MiniAssetWorkerProgress"}, {"version",1}, {"state","cached"},
                    {"completed",completed}, {"total",sourceFiles.size()}, {"source",MiniEngine::PathEncoding::ToUtf8(source)} });
                continue;
            }

            Result<void> cooked = Result<void>::Success();
            if (record.type == "VisualGraph" || source.extension() == ".visualgraph")
            {
                std::string compileError;
                if (!VisualScriptRuntime::CompileToCooked(MiniEngine::PathEncoding::ToUtf8(source), output,
                    metadata.value("stripDebugSourceMap", false), compileError))
                    cooked = Result<void>::Failure({ EngineErrorCode::Asset, compileError, record.guid, MiniEngine::PathEncoding::ToUtf8(source) });
            }
            else if (source.extension() == ".cube" || record.type == "LUT")
            {
                auto lut = PostProcessPipeline::LoadCubeLut(source);
                if (!lut)
                    cooked = Result<void>::Failure(lut.Error());
                else
                {
                    const CubeLut& value = lut.Value();
                    std::vector<char> payload(sizeof(std::uint32_t) + sizeof(glm::vec3) * 2 + value.values.size() * sizeof(glm::vec3));
                    const std::uint32_t size = static_cast<std::uint32_t>(value.size);
                    std::size_t offset = 0;
                    auto append = [&](const void* data, const std::size_t byteCount) { std::memcpy(payload.data() + offset, data, byteCount); offset += byteCount; };
                    append(&size, sizeof(size)); append(&value.domainMin, sizeof(value.domainMin)); append(&value.domainMax, sizeof(value.domainMax));
                    append(value.values.data(), value.values.size() * sizeof(glm::vec3));
                    cooked = CookedAssetFormat::WritePayload(payload, output, CookedAssetKind::ColorLut);
                }
            }
            else if (source.extension() == ".lua")
            {
                std::vector<char> bytecode;
                std::string compileError;
                const bool stripSymbols = metadata.value("stripDebugSymbols", false);
                if (!CompileLuaAsset(source, record.sourcePath, stripSymbols, bytecode, compileError))
                    cooked = Result<void>::Failure({ EngineErrorCode::Asset, compileError, record.guid, MiniEngine::PathEncoding::ToUtf8(source) });
                else
                    cooked = CookedAssetFormat::WritePayload(bytecode, output, CookedAssetKind::LuaBytecode);
            }
            else
            {
                cooked = CookedAssetFormat::Write(source, output, CookedAssetFormat::KindFromType(record.type, source));
            }
            if (!cooked)
            {
                Quarantine(sourceRoot, outputRoot, source, cooked.Error().message, errors);
                ++completed;
                continue;
            }
            record.outputHash = HashFile(output);
            manifest.assets.push_back(std::move(record));
            ++completed;
            WriteJson(progressPath, { {"format","MiniAssetWorkerProgress"}, {"version",1}, {"state","cooked"},
                {"completed",completed}, {"total",sourceFiles.size()}, {"source",MiniEngine::PathEncoding::ToUtf8(source)} });
        }

        const auto saved = manifest.SaveAtomic(outputRoot / "cooked_assets.json");
        if (!saved)
        {
            WriteJson(responsePath, { {"success",false}, {"message",saved.Error().message},
                {"context",saved.Error().context}, {"errors",errors} });
            return 5;
        }
        WriteJson(responsePath, { {"success",true}, {"manifest","cooked_assets.json"},
            {"assetCount",manifest.assets.size()}, {"cacheHits",cacheHits}, {"errors",errors} });
        return errors.empty() ? 0 : 7;
    }
    catch (const std::exception& error)
    {
        WriteJson(responsePath, { {"success",false}, {"message",error.what()} });
        return 6;
    }
}
