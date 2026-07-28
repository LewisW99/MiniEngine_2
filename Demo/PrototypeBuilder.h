#pragma once

#include <filesystem>
#include <cstdint>
#include <string>
#include "Editor/Managers/ProjectManager.h"

namespace PrototypeBuilder
{
    struct BuildResult
    {
        bool succeeded = false;
        std::string report;
        std::filesystem::path outputRoot;
        std::uintmax_t packageBytes = 0;
        std::uintmax_t dynamicLibraryBytes = 0;
        int copiedDllCount = 0;
        int skippedDebugDllCount = 0;
        std::string buildId;
    };

    bool Build(const std::filesystem::path& projectFile, std::string* errorOut = nullptr);
    bool Build(const Project& projectSnapshot, std::string* errorOut = nullptr);
    BuildResult BuildWithResult(const std::filesystem::path& projectFile);
    BuildResult BuildWithResult(const Project& projectSnapshot);
}
