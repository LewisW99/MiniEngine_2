#pragma once

#include "../ECS/ComponentMetadata.h"
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

struct ScriptApiFunctionMetadata
{
    std::string module;
    std::string name;
    std::string signature;
    std::string description;
    std::uint32_t versionIntroduced = 1;
    std::uint32_t versionDeprecated = 0;
    bool graphCallable = false;
    bool runtimeAvailable = true;
    [[nodiscard]] std::string QualifiedName() const { return module.empty() ? name : module + "." + name; }
};

class ScriptApiRegistry
{
public:
    static constexpr std::uint32_t CurrentVersion = 2;
    static const std::vector<ScriptApiFunctionMetadata>& Functions();
    static const ScriptApiFunctionMetadata* Find(const std::string& qualifiedName);
    static std::vector<const ScriptApiFunctionMetadata*> GraphCallableFunctions();
    static bool GenerateDocumentation(const std::filesystem::path& path, const std::vector<ComponentMetadata>& components);
    static bool GenerateLanguageServerStub(const std::filesystem::path& path, const std::vector<ComponentMetadata>& components);
};
