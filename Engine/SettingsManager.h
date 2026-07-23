#pragma once

#include <filesystem>
#include <fstream>
#include <string>
#include <nlohmann/json.hpp>

struct RuntimeSettings
{
    float gamma = 2.2f;
    float exposure = 1.0f;
    bool vignette = true;
    float masterVolume = 1.0f;
};

struct BuildSettings
{
    std::string runtimeIdentifier{ "MiniEngineGame" };
    std::filesystem::path outputFolder{ "PackagedBuild" };
    std::filesystem::path startupScene{ "Scenes/Main.scene" };
};

struct InputSettings
{
    std::filesystem::path bindingsFile{ "Config/input_bindings.json" };
};

struct EngineSettings
{
    RuntimeSettings runtime;
    BuildSettings build;
    InputSettings input;
};

class SettingsManager
{
public:
    static bool Load(const std::filesystem::path& path, EngineSettings& settings)
    {
        std::ifstream file(path);
        if (!file.is_open())
        {
            return false;
        }

        const nlohmann::json root = nlohmann::json::parse(file, nullptr, false);
        if (root.is_discarded() || !root.is_object())
        {
            return false;
        }

        const auto findObject = [&root](const char* name) -> const nlohmann::json*
        {
            const auto it = root.find(name);
            return it != root.end() && it->is_object() ? &(*it) : nullptr;
        };

        const auto readFloat = [](const nlohmann::json* section, const char* key, const float fallback)
        {
            if (section == nullptr)
            {
                return fallback;
            }

            const auto it = section->find(key);
            return it != section->end() && it->is_number() ? it->get<float>() : fallback;
        };

        const auto readBool = [](const nlohmann::json* section, const char* key, const bool fallback)
        {
            if (section == nullptr)
            {
                return fallback;
            }

            const auto it = section->find(key);
            return it != section->end() && it->is_boolean() ? it->get<bool>() : fallback;
        };

        const auto readString = [](const nlohmann::json* section, const char* key, const std::string& fallback)
        {
            if (section == nullptr)
            {
                return fallback;
            }

            const auto it = section->find(key);
            return it != section->end() && it->is_string() ? it->get<std::string>() : fallback;
        };

        const nlohmann::json* runtime = findObject("runtime");
        const nlohmann::json* build = findObject("build");
        const nlohmann::json* input = findObject("input");

        settings.runtime.gamma = readFloat(runtime, "gamma", settings.runtime.gamma);
        settings.runtime.exposure = readFloat(runtime, "exposure", settings.runtime.exposure);
        settings.runtime.vignette = readBool(runtime, "vignette", settings.runtime.vignette);
        settings.runtime.masterVolume = readFloat(runtime, "masterVolume", settings.runtime.masterVolume);
        settings.build.runtimeIdentifier = readString(build, "runtimeIdentifier", settings.build.runtimeIdentifier);
        settings.build.outputFolder = readString(build, "outputFolder", settings.build.outputFolder.generic_string());
        settings.build.startupScene = readString(build, "startupScene", settings.build.startupScene.generic_string());
        settings.input.bindingsFile = readString(input, "bindingsFile", settings.input.bindingsFile.generic_string());
        return true;
    }

    static bool Save(const std::filesystem::path& path, const EngineSettings& settings)
    {
        nlohmann::json root = {
            { "runtime", {
                { "gamma", settings.runtime.gamma },
                { "exposure", settings.runtime.exposure },
                { "vignette", settings.runtime.vignette },
                { "masterVolume", settings.runtime.masterVolume }
            } },
            { "build", {
                { "runtimeIdentifier", settings.build.runtimeIdentifier },
                { "outputFolder", settings.build.outputFolder.generic_string() },
                { "startupScene", settings.build.startupScene.generic_string() }
            } },
            { "input", {
                { "bindingsFile", settings.input.bindingsFile.generic_string() }
            } }
        };

        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(), ec);

        std::ofstream file(path);
        if (!file.is_open())
        {
            return false;
        }

        file << root.dump(4);
        return true;
    }
};
