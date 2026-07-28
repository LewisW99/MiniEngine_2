#pragma once

#include <nlohmann/json.hpp>

#include <cstddef>
#include <filesystem>
#include <string>
#include <unordered_set>
#include <vector>

enum class VisualGraphSymbolKind
{
    Event,
    Variable,
    Function,
    ComponentField,
    AssetReference,
    CrossGraphCall
};

struct VisualGraphSymbol
{
    VisualGraphSymbolKind kind = VisualGraphSymbolKind::Variable;
    std::string name;
    std::string nodeGuid;
    std::string propertyPath;
    bool declaration = false;
};

struct VisualGraphRenamePreview
{
    std::string oldName;
    std::string newName;
    std::vector<VisualGraphSymbol> references;
};

class VisualGraphSymbolIndex
{
public:
    static VisualGraphSymbolIndex Build(const nlohmann::json& graph);
    [[nodiscard]] const std::vector<VisualGraphSymbol>& Symbols() const noexcept;
    [[nodiscard]] std::vector<VisualGraphSymbol> FindReferences(
        VisualGraphSymbolKind kind, const std::string& name) const;
    [[nodiscard]] VisualGraphRenamePreview PreviewRename(
        VisualGraphSymbolKind kind, const std::string& oldName, const std::string& newName) const;

private:
    std::vector<VisualGraphSymbol> symbols;
};

class VisualGraphRefactor
{
public:
    static bool ApplyRename(nlohmann::json& graph, VisualGraphSymbolKind kind,
        const VisualGraphRenamePreview& preview, std::string& error);
    static bool ExtractSelection(nlohmann::json& graph,
        const std::unordered_set<std::string>& nodeGuids, const std::string& functionName,
        std::string& createdCallGuid, std::string& error);
    static bool InlineCall(nlohmann::json& graph, const std::string& callGuid, std::string& error);
};

struct VisualLuaSourceMapEntry
{
    std::size_t line = 0;
    std::string nodeGuid;
    std::string pinGuid;
};

struct VisualLuaTranslation
{
    bool success = false;
    std::string source;
    std::vector<VisualLuaSourceMapEntry> sourceMap;
    std::vector<std::string> warnings;
    std::vector<std::string> emittedNodeGuids;

    [[nodiscard]] std::string NodeForLine(std::size_t line) const;
};

class VisualGraphLuaTranslator
{
public:
    static constexpr unsigned ConformanceCorpusVersion = 1;

    static VisualLuaTranslation Translate(const nlohmann::json& graph);
    static bool WriteNewProjectAsset(const std::filesystem::path& projectRoot,
        const std::filesystem::path& projectRelativePath, const VisualLuaTranslation& translation,
        std::string& error);
};
