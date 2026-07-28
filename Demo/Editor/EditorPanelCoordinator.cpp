#include "../Editor.h"
#include "EditorPanelContext.h"

void Editor::InitializeEditorPanels()
{
    panelRegistry.Register({ "scene", "Scene", "scene-viewport", true });
    panelRegistry.Register({ "hierarchy", "Hierarchy", "hierarchy", true });
    panelRegistry.Register({ "inspector", "Inspector", "inspector", true });
    panelRegistry.Register({ "assets", "Assets", "asset-browser", true });
    panelRegistry.Register({ "importer-diagnostics", "Importer Diagnostics", "diagnostics", true });
    panelRegistry.Register({ "script-editor", "Script Editor", "scripting", true });
    panelRegistry.Register({ "visual-scripting", "Visual Graph", "visual-scripting", true });
    panelRegistry.Register({ "graph-diagnostics", "Graph Diagnostics", "diagnostics", true });
    panelRegistry.Register({ "console", "Console", "diagnostics", true });
    panelRegistry.Register({ "input-debug", "Input Debug", "diagnostics", false });
}

EditorPanelContext Editor::BuildPanelContext()
{
    return {
        entityMgr, compMgr, renderer, camera, streamer, scriptSystem, inputSystem,
        &assetDB, &selectedEntity, &activeScenePath, &statusText
    };
}

void Editor::DrawOwnedPanels(const EditorPanelContext& context)
{
    if (!context.IsValid())
    {
        return;
    }

    if (panelRegistry.IsOpen("hierarchy")) DrawHierarchy();
    if (panelRegistry.IsOpen("scene")) DrawSceneView();
    if (panelRegistry.IsOpen("inspector")) DrawDetails();
    if (showBuildSettingsPanel) DrawProjectSettingsPanel();
    if (showEnvironmentPanel) DrawEnvironmentPanel();
    if (showPostProcessPanel) DrawPostProcessPanel();
    if (showRenderProfilesPanel) DrawRenderProfilesPanel();
    if (showMachineTuningPanel) DrawMachineTuningPanel();
    if (showProjectHealthPanel) DrawProjectHealthPanel();
    if (showScriptErrorsPanel) DrawScriptErrorsPanel();
    if (showInputBindingsPanel) DrawInputBindingsPanel();
    if (showOnboardingPanel) DrawOnboardingPanel();
    if (panelRegistry.IsOpen("assets")) DrawAssetsPanel();
    if (panelRegistry.IsOpen("importer-diagnostics")) DrawImporterDiagnosticsPanel();
    if (panelRegistry.IsOpen("script-editor")) DrawScriptEditor();
    if (panelRegistry.IsOpen("visual-scripting")) DrawVisualScriptingWindow();
    if (panelRegistry.IsOpen("graph-diagnostics")) DrawGraphDiagnosticsWindow();
    DrawCreateScriptPopup();
    if (panelRegistry.IsOpen("console")) DrawConsoleWindow();
    if (panelRegistry.IsOpen("input-debug")) DrawInputDebug(*context.input);
    DrawEditorPreferences();
    DrawCommandPalette();
    DrawStatusBar();
}
