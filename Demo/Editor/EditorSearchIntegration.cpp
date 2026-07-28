#include "../Editor.h"

#include "../Editor/Managers/ProjectManager.h"
#include "../../Engine/Scripting/ScriptApiRegistry.h"
#include "../../Engine/Scripting/VisualGraphLanguage.h"

#ifdef _WIN32
#define NOMINMAX
#include <Windows.h>
#include <shellapi.h>
#endif

#include <algorithm>
#include <string>
#include <vector>

namespace
{
    std::string EntitySearchId(const Entity entity)
    {
        return "entity:" + std::to_string(entity.id) + ":" + std::to_string(entity.generation);
    }
}

void Editor::RefreshUniversalSearchIndex()
{
    std::vector<MiniEngine::EditorSearchItem> items;
    items.reserve(assetDB.GetAssets().size() + entityMgr->GetLivingCount() +
        compMgr->GetAllMetadata().size() + ScriptApiRegistry::Functions().size() +
        VisualNodeRegistry::Definitions().size() + 16);

    for (const AssetInfo& asset : assetDB.GetAssets())
    {
        items.push_back({
            "asset:" + asset.path, "project.universal", asset.name, "Assets",
            { asset.path, asset.guid, assetDB.AssetTypeToString(asset.type) },
            { "asset-browser", assetDB.AssetTypeToString(asset.type) }, 0, 0, false });
    }
    for (EntityID id = 0; id < entityMgr->GetMaxEntities(); ++id)
    {
        const Entity entity = entityMgr->GetEntity(id);
        if (!entityMgr->IsAlive(entity))
        {
            continue;
        }
        items.push_back({
            EntitySearchId(entity), "project.universal", meta.GetName(entity), "Entities",
            { "scene", "hierarchy", std::to_string(entity.id) },
            { "entity", selectedEntity == entity ? "selected-entity" : "scene" },
            selectedEntity == entity ? 100 : 0, 0, false });
    }
    for (const ComponentMetadata& component : compMgr->GetAllMetadata())
    {
        std::vector<std::string> keywords{ component.stableGuid, component.category };
        for (const ComponentFieldMetadata& field : component.fields)
        {
            keywords.push_back(field.name);
        }
        items.push_back({
            "component:" + component.stableGuid, "project.universal", component.displayName,
            "Components", std::move(keywords), { "component", component.category }, 0, 0, false });
    }
    for (const auto& api : ScriptApiRegistry::Functions())
    {
        items.push_back({
            "api:" + api.QualifiedName(), "project.universal", api.QualifiedName(), "Script API",
            { api.signature, api.description, api.module }, { "script-api", api.graphCallable ? "visual-node" : "lua" },
            api.graphCallable ? 25 : 0, 0, false });
    }
    for (const auto& node : VisualNodeRegistry::Definitions())
    {
        items.push_back({
            "visual:" + node.stableTypeId, "project.universal", node.stableTypeId, "Visual Nodes",
            { node.category, node.event ? "event" : "node", node.pure ? "value" : "execution" },
            { "visual-node", node.category }, node.event ? 40 : 0, 0, false });
    }
    for (const auto& setting : std::vector<std::pair<std::string, std::string>>{
        { "appearance", "Editor Appearance" }, { "accessibility", "Accessibility" },
        { "build", "Build Settings" }, { "input", "Input Bindings" } })
    {
        items.push_back({
            "setting:" + setting.first, "project.universal", setting.second, "Settings",
            { "preferences", "configuration", setting.first }, { "settings" }, 0, 0, false });
    }
    for (const auto& document : std::vector<std::pair<std::string, std::string>>{
        { "getting-started", "Getting Started" }, { "first-game", "First Game Tutorial" },
        { "troubleshooting", "Troubleshooting" }, { "scripting", "Lua API Documentation" } })
    {
        items.push_back({
            "docs:" + document.first, "project.universal", document.second, "Documentation",
            { "help", "manual", "guide", document.first }, { "documentation" }, 0, 0, false });
    }

    universalSearchBuildQueue.Cancel();
    ++universalSearchGeneration;
    universalSearchBuildQueue.Queue("project.universal", std::move(items), universalSearchGeneration);
}

bool Editor::ExecuteUniversalSearchResult(const std::string& id)
{
    if (commandRegistry.Find(id) != nullptr)
    {
        return commandRegistry.Execute(id);
    }
    if (id.starts_with("asset:"))
    {
        selectedAsset = FindAssetByPath(id.substr(6));
        panelRegistry.SetOpen("assets", true);
        statusText = selectedAsset != nullptr ? "Selected asset: " + selectedAsset->path : "Asset is no longer indexed";
        statusTimer = 3.0f;
        return selectedAsset != nullptr;
    }
    if (id.starts_with("entity:"))
    {
        const std::size_t separator = id.find(':', 7);
        if (separator == std::string::npos)
        {
            return false;
        }
        const Entity entity{
            static_cast<EntityID>(std::stoul(id.substr(7, separator - 7))),
            static_cast<EntityGeneration>(std::stoul(id.substr(separator + 1))) };
        if (!entityMgr->IsAlive(entity))
        {
            statusText = "Entity search result is stale";
            statusTimer = 3.0f;
            return false;
        }
        selectedEntity = entity;
        workspace.Select(entity, false);
        panelRegistry.SetOpen("hierarchy", true);
        panelRegistry.SetOpen("inspector", true);
        return true;
    }
    if (id.starts_with("visual:"))
    {
        showVisualScriptingWindow = true;
        panelRegistry.SetOpen("visual-scripting", true);
        ApplyLayoutPreset(EditorLayoutPreset::VisualGraph);
        statusText = "Visual node: " + id.substr(7) + " (right-click or drag a pin to place it)";
        statusTimer = 4.0f;
        return true;
    }
    if (id.starts_with("component:"))
    {
        panelRegistry.SetOpen("inspector", true);
        statusText = "Component metadata: " + id.substr(10);
        statusTimer = 4.0f;
        return true;
    }
    if (id.starts_with("api:"))
    {
        panelRegistry.SetOpen("script-editor", true);
        statusText = "Script API: " + id.substr(4);
        statusTimer = 4.0f;
        return true;
    }
    if (id.starts_with("setting:"))
    {
        const std::string setting = id.substr(8);
        if (setting == "build") showBuildSettingsPanel = true;
        else if (setting == "input") showInputBindingsPanel = true;
        else showEditorPreferences = true;
        return true;
    }
    if (id.starts_with("docs:"))
    {
        std::filesystem::path path;
        const std::string document = id.substr(5);
        if (document == "getting-started") path = "docs/GETTING_STARTED.md";
        else if (document == "first-game") path = "docs/FIRST_GAME_TUTORIAL.md";
        else if (document == "troubleshooting") path = "docs/TROUBLESHOOTING.md";
        else path = "Generated/Lua/MiniEngine-Lua-API.md";
#ifdef _WIN32
        const auto absolute = std::filesystem::absolute(path).wstring();
        return reinterpret_cast<std::intptr_t>(
            ShellExecuteW(nullptr, L"open", absolute.c_str(), nullptr, nullptr, SW_SHOWNORMAL)) > 32;
#else
        return false;
#endif
    }
    return false;
}
