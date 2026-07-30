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
        "project.asset-workflow", "Project: Asset Workflow", "Project", { "dependencies", "cook", "reimport" }, "", {},
        [this] { panelRegistry.SetOpen("assets", true); }, 34 });
    commandRegistry.Register(EditorCommand{
        "project.render-profiles", "Project: Render Profiles", "Project", { "graphics", "retro", "quality" }, "", {},
        [this] { showRenderProfilesPanel = true; }, 34 });
    commandRegistry.Register(EditorCommand{
        "project.media-ui", "Project: Audio, Dialogue & Runtime UI", "Project", { "dialogue", "hud", "audio" }, "", {},
        [this] { panelRegistry.SetOpen("media-ui", true); }, 34 });
    commandRegistry.Register(EditorCommand{
        "project.release-manager", "Project: Release Manager", "Project", { "package", "shipping", "manifest" }, "", {},
        [this] { panelRegistry.SetOpen("release-manager", true); }, 45 });
    commandRegistry.Register(EditorCommand{
        "help.context", "Help: Learning & Context Help", "Help", { "tutorial", "show me", "learn" }, "F1", {},
        [this] { panelRegistry.SetOpen("learning-help", true); }, 35 });
    commandRegistry.Register(EditorCommand{
        "script.visual-graph", "Script: Visual Graph", "Script", { "node", "pin", "blueprint" }, "Ctrl+Alt+V", {},
        [this] { panelRegistry.SetOpen("visual-scripting", true); visualGraphEditor.requestFocus = true; }, 40 });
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
