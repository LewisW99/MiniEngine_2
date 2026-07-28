#include "../Editor.h"

using MiniEngine::EditorCommand;

void Editor::InitializeEditorCommands()
{
    commandRegistry.Clear();
    commandRegistry.Register(EditorCommand{
        "scene.save", "Scene: Save", "Scene", { "write", "persist" }, "Ctrl+S", {},
        [this] { SaveActiveScene(); }, 100 });
    commandRegistry.Register(EditorCommand{
        "scene.add-entity", "Scene: Add Entity", "Scene", { "create", "object", "actor" }, "Ctrl+Shift+A", {},
        [this] { RequestAddEntityModal(); }, 90 });
    commandRegistry.Register(EditorCommand{
        "scene.bake-lighting", "Scene: Bake Lighting", "Scene", { "lightmap", "illumination" }, "", {},
        [this] { StartLightingBake(); }, 30 });
    commandRegistry.Register(EditorCommand{
        "play.toggle", "Play: Toggle", "Play", { "run", "stop", "simulate" }, "F5", {},
        [this] { TogglePlayMode(); }, 80 });
    commandRegistry.Register(EditorCommand{
        "project.build-settings", "Project: Build Settings", "Project", { "package", "shipping" }, "Ctrl+B", {},
        [this] { showBuildSettingsPanel = true; }, 40 });
    commandRegistry.Register(EditorCommand{
        "project.health", "Project: Health", "Project", { "diagnostics", "validate" }, "", {},
        [this] { showProjectHealthPanel = true; }, 35 });
    commandRegistry.Register(EditorCommand{
        "script.new-lua", "Script: New Lua Script", "Script", { "create", "code" }, "", {},
        [this] { requestCreateScriptPopup = true; }, 30 });
    commandRegistry.Register(EditorCommand{
        "editor.preferences", "Editor: Preferences", "Editor", { "settings", "appearance", "accessibility" }, "", {},
        [this] { showEditorPreferences = true; }, 20 });
    commandRegistry.Register(EditorCommand{
        "layout.reset-general", "Layout: Reset General", "Layout", { "workspace", "dock", "default" }, "", {},
        [this] { ApplyLayoutPreset(EditorLayoutPreset::General); }, 10 });

    commandSearchIndex.ReplaceOwner("editor.commands", commandRegistry.SearchItems());
}
