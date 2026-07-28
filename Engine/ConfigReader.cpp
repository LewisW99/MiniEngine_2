#include "pch.h"
#include "ConfigReader.h"
#include "Core/PathEncoding.h"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>
#include <iostream>

namespace
{
    std::string Trim(std::string value)
    {
        const auto isSpace = [](const unsigned char ch)
            {
                return std::isspace(ch) != 0;
            };

        value.erase(value.begin(), std::find_if(value.begin(), value.end(),
            [&](const char ch) { return !isSpace(static_cast<unsigned char>(ch)); }));
        value.erase(std::find_if(value.rbegin(), value.rend(),
            [&](const char ch) { return !isSpace(static_cast<unsigned char>(ch)); }).base(), value.end());
        return value;
    }
}

std::unordered_map<std::string, std::string> loadConfig(const std::filesystem::path& filename) {
    std::unordered_map<std::string, std::string> config;
    std::ifstream file(filename);

    if (!file.is_open()) {
        std::cerr << "[ConfigReader] No config file found: " << MiniEngine::PathEncoding::ToUtf8(filename) << "\n";
        return config; // return empty map
    }

    std::string line;
    while (std::getline(file, line)) {
        line = Trim(line);
        if (line.empty() || line[0] == '#') {
            continue;
        }

        const size_t equals = line.find('=');
        if (equals == std::string::npos) {
            continue;
        }

        const std::string key = Trim(line.substr(0, equals));
        const std::string value = Trim(line.substr(equals + 1));
        if (!key.empty()) {
            config[key] = value;
        }
    }

    return config;
}

std::unordered_map<std::string, std::string> loadConfig(const std::string& filename) {
    return loadConfig(MiniEngine::PathEncoding::FromUtf8(filename));
}
