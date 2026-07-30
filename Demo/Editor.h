#pragma once
#include "../Engine/ECS/EntityManager.h"
#include "../Engine/ECS/ComponentManager.h"
#include "../Engine/TransformSystem.h"
#include "../Engine/Renderer.h"
#include "../Engine/Rendering/Camera.h"
#include "../Engine/Streaming/StreamingManager.h"
#include "../Engine/ECS/EntityMeta.h"

#include "../Engine/AssetDatabase/AssetDatabase.h"
#include <imgui.h>
#include "../Engine/Scripting/ScriptSystem.h"
#include "../Engine/Scripting/ScriptTemplates.h"
#include "EditorGizmoController.h"
#include "../Engine/Editor/Design/EditorLayout.h"
#include "../Engine/Editor/Design/EditorTheme.h"
#include "../Engine/Editor/Design/EditorWorkspace.h"
#include "../Engine/Editor/Commands/EditorCommandRegistry.h"
#include "../Engine/Editor/Search/EditorSearch.h"
#include "../Engine/Editor/Search/EditorSearchBuildQueue.h"
#include "../Engine/Editor/Workspace/EditorPanelRegistry.h"
#include "../Engine/Editor/Design/VisualGraphEditorModel.h"
#include "../Engine/Editor/Scripting/LuaAuthoringWorkspace.h"
#include "../Engine/Editor/Assets/AssetWorkflow.h"
#include "../Engine/Editor/Rendering/RenderWorkflow.h"
#include "../Engine/Editor/Animation/AnimationWorkflow.h"
#include "../Engine/Editor/Play/PlayModeWorkflow.h"
#include "../Engine/Editor/Projects/ProjectCreationWorkflow.h"
#include "../Engine/Editor/Packaging/ReleaseManagerWorkflow.h"
#include "../Engine/Scripting/VisualGraphSemantics.h"
#include "MachineTuning.h"
#include "PrototypeBuilder.h"
#include <chrono>
#include <cstdint>
#include <future>
#include <miniaudio.h>

enum class AppState {
    Startup,
    Editor
};

enum class EngineMode {
    Editor,
    Play
};

enum class PendingSceneAction {
    None,
    ReloadScene,
    OpenScene,
    ExitEditor
};

enum class EditorEntityTemplate
{
    Cube = 0,
    Sphere,
    Plane,
    Capsule,
    Player,
    Camera,
    Trigger,
    DirectionalLight,
    PointLight,
    SpotLight,
    AreaLight,
    AmbientLight,
    AudioSource,
    ParticleEffect,
    PostProcessVolume,
    LocalFogVolume,
    Sky,
    ReflectionProbe
};

struct SceneHistoryEntry
{
    std::filesystem::path snapshotPath;
    std::string label;
};

struct OpenScript
{
    std::string path;
    std::string contents;
    std::vector<char> buffer;
    bool dirty = false;
    bool hasError = false;
    std::string lastError;
    bool errorLogged = false;
    int highlightLine = -1;
};

struct ScriptJumpRequest
{
    bool pending = false;
    std::string scriptPath;
    int line = -1;
};

struct LightingBakeUiState
{
    bool running = false;
    bool hasResult = false;
    float progress = 0.0f;
    int staticObjectCount = 0;
    int lightCount = 0;
    std::string step = "Idle";
    std::string lastSummary;
    std::string atlasPath;
    std::string manifestPath;
    std::chrono::steady_clock::time_point startedAt{};
};

class InputSystem;
struct EditorPanelContext;

//Manages docking and ECU panels
class Editor
{
public:

    Editor(EntityManager* entities, ComponentManager* components, Renderer* renderer, Camera* camera, StreamingManager* streamer, ScriptSystem* scriptSystem, InputSystem* inputSystem);
    ~Editor();

    void Draw();
    bool LoadActiveProjectScene();
    bool ConsumeRestartRequest();

    std::string statusText;
    float statusTimer = 0.0f;

	AssetDatabase assetDB;

    const AssetInfo* selectedAsset = nullptr;

    std::filesystem::path activeScenePath;

	EngineMode GetEngineMode() const { return engineMode; }
    float ResolvePlaySimulationDelta(float frameDeltaSeconds);
    bool ArePlayEventsPaused() const;
    void RecordPlayInput(std::uint64_t tick, const std::string& name, const nlohmann::json& value);

    ScriptSystem* scriptSystem = nullptr;
    int scriptCursorPos = 0;
    ScriptJumpRequest scriptJump;

private:
    EntityManager* entityMgr = nullptr;
    ComponentManager* compMgr = nullptr;
    Renderer* renderer = nullptr;
    Camera* camera = nullptr;             
    StreamingManager* streamer = nullptr;  
    InputSystem* inputSystem = nullptr;

    Entity selectedEntity;
    EntityMeta meta;
	Entity renamingEntity;

    void DrawSceneView();
    void DrawHierarchy();
    void DrawDetails();
    void DrawAssetsPanel();
    void DrawImporterDiagnosticsPanel();
    void DrawProjectHealthPanel();
    void BeginDockSpace();
    void DrawCommandPalette();
    void DrawEditorPreferences();
    void DrawStatusBar();
    void ApplyLayoutPreset(EditorLayoutPreset preset);
    void RefreshProjectEditorPreferences();
    void InitializeEditorCommands();
    void RefreshUniversalSearchIndex();
    bool ExecuteUniversalSearchResult(const std::string& id);
    void InitializeEditorPanels();
    EditorPanelContext BuildPanelContext();
    void DrawOwnedPanels(const EditorPanelContext& context);
    void DrawCreateScriptPopup();
    void DrawConsoleWindow();
    void DrawScriptErrorsPanel();
    void DrawScriptDocsPanel();
    void DrawProjectSettingsPanel();
    void DrawInputBindingsPanel();
    void DrawMachineTuningPanel();
    void DrawPhysicsNavigationPanel();
    void DrawMediaUIWorkflowPanel();
    void DrawWorldStreamingPanel();
    void DrawPlayModePanel();
    void DrawLearningHelpPanel();
    void DrawReleaseManagerPanel();
    void DrawOnboardingPanel();
    void DrawEnvironmentPanel();
    void DrawPostProcessPanel();
    void DrawRenderProfilesPanel();
    void DrawAddEntityModal();
    void DrawLightingBakeOverlay(const ImVec2& sceneImageMin, const ImVec2& sceneImageMax);
    void PollPackageBuild();
    void PollLightingBake();
    bool DrawRuntimeUIOverlay(const ImVec2& sceneImageMin, const ImVec2& sceneImageMax, int viewportWidth, int viewportHeight);
    void SanitizeSelection();

    void FocusScriptEditor();

    void DrawInputDebug(InputSystem& input);

    void TogglePlayMode();

    void EnterPlayMode();
	void ExitPlayMode();
    void FinalizePlayModeStop(MiniEngine::PlayChangePolicy policy);

    void CreateLuaScript(const std::string& name, ScriptTemplate templateType);
    void RefreshAssetDatabase();
    void LoadAssetBrowserPreferences();
    void SaveAssetBrowserPreferences() const;
    Entity CreateEntityFromAsset(const AssetInfo& asset, const Vec3* spawnPosition = nullptr);
    void ApplyAssetToSelectedEntity(const AssetInfo& asset);
    bool AcceptAssetPayload(const char* payloadType, std::string& assetPath) const;
    const AssetInfo* FindAssetByPath(const std::string& assetPath) const;
    bool PackageProject();
    bool SaveSelectedAsPrefab();
    bool SaveActiveScene();
    void ResetSceneHistory(const std::string& label);
    void CommitSceneEdit(const std::string& label);
    void UndoSceneEdit();
    void RedoSceneEdit();
    void RequestSceneAction(PendingSceneAction action, const std::filesystem::path& scenePath = {});
    void RunPendingSceneAction();
    void DrawUnsavedSceneChangesModal();
    void WriteRecoverySnapshot(const std::string& reason);
    void MaybeWriteAutosaveSnapshot();
    Entity CreateDirectionalLightEntity(const Vec3* spawnPosition = nullptr, bool selectEntity = true);
    Entity CreateEntityFromTemplate(EditorEntityTemplate entityTemplate, const Vec3* spawnPosition = nullptr);
    Entity FindOrCreateEnvironmentEntity(bool selectEntity);
    void RequestAddEntityModal();
    void StartLightingBake();
    void CompleteLightingBake();
    void EnsureDefaultDirectionalLight();
    bool PopulateSceneTemplate(const std::filesystem::path& scenePath, int templateIndex);
    Vec3 GetSpawnPositionInFrontOfCamera(float distance = 5.0f) const;
    bool TryGetSceneDropPosition(const ImVec2& imageMin, const ImVec2& imageMax, Vec3& outPosition) const;

    GLuint LoadTextureForPreview(AssetInfo& a);
    void PlaySelectedAudioPreview();
    void StopAudioPreview();
    bool RunAssetMoveTool(const std::string& sourcePath, const std::string& destinationPath, bool applyMove);
    bool RunAssetRepairTool();
    bool ReimportSelectedAsset();

	EngineMode engineMode = EngineMode::Editor;
    MiniEngine::PlayModeWorkflow playModeWorkflow;
    MiniEngine::PlayChangePolicy playChangePolicy = MiniEngine::PlayChangePolicy::Discard;
    std::filesystem::path playEditSnapshotPath;
    std::filesystem::path playRuntimeSnapshotPath;
    std::optional<MiniEngine::RecoveryOffer> pendingRecoveryOffer;
    bool showPlayModePanel = true;
    bool showLearningHelpPanel = false;
    bool showReleaseManagerPanel = false;

    bool requestCreateScriptPopup = false;
    char newScriptName[64] = "";

    std::vector<OpenScript> openScripts;
    int activeScriptIndex = -1;
    MiniEngine::LuaAuthoringWorkspace luaAuthoringWorkspace;

    // Script editor helpers
    void DrawScriptEditor();
    void DrawVisualScriptingWindow();
    void DrawGraphDiagnosticsWindow();
    bool OpenVisualGraph(const std::string& path);
    bool SaveVisualGraph();
    void OpenScriptFile(const std::string& path);
    void SaveScript(OpenScript& script);
    ScriptTemplate selectedScriptTemplate = ScriptTemplate::Empty;

    std::string pendingScriptInsert;

    struct VisualGraphEditorState
    {
        VisualGraphEditorModel model;
        std::string logicalPath;
        std::filesystem::path absolutePath;
        std::string loadError;
        std::string linkFromNode;
        std::string linkFromPin;
        std::string linkFromType = "Exec";
        std::string draggingNode;
        std::string draggingComment;
        ImVec2 dragOffset{};
        ImVec2 contextGraphPosition{};
        nlohmann::json clipboard;
        char search[128]{};
        char noteTitle[96] = "Comment";
        char noteText[512] = "";
        char generatedLuaPath[260] = "Assets/Scripts/GeneratedVisual.lua";
        char renameOld[128]{};
        char renameNew[128]{};
        char extractName[128] = "NewFunction";
        VisualLuaTranslation luaPreview;
        VisualGraphRenamePreview renamePreview;
        int renameKind = 1;
        int sourceMapLine = 1;
        bool showLuaPreview = false;
        bool renamePreviewReady = false;
        bool generatedAssetWritten = false;
        float noteColor[4] = { 0.18f, 0.25f, 0.38f, 0.35f };
        std::vector<std::string> openTabs;
        std::vector<std::string> breadcrumbs;
        std::vector<std::string> recentNodeTypes;
        ImVec2 selectionBoxStart{};
        ImVec2 selectionBoxEnd{};
        bool selectionBoxActive = false;
        bool frameAllRequested = false;
        bool frameSelectionRequested = false;
        bool showMinimap = true;
        bool showSearchDetails = false;
        bool loaded = false;
        bool requestFocus = false;
        bool openCreatePopup = false;
        std::uint64_t nextId = 1;
    } visualGraphEditor;
    bool showVisualScriptingWindow = true;
    bool showGraphDiagnosticsWindow = true;

    int FindOrOpenScript(const std::string& path);

    bool showInputDebug = false;
    bool showInputBindingsPanel = false;
    bool showBuildSettingsPanel = false;
    bool showEnvironmentPanel = false;
    bool showPostProcessPanel = false;
    bool showRenderProfilesPanel = false;
    bool showProjectHealthPanel = true;
    bool showScriptErrorsPanel = true;
    bool showMachineTuningPanel = false;
    bool showOnboardingPanel = false;
    bool showCommandPalette = false;
    bool showEditorPreferences = false;
    bool machineTuningRunning = false;
    bool machineTuningHasResult = false;
    bool machineTuningRestartRequested = false;
    std::filesystem::path machineTuningProgressPath;
    std::filesystem::path onboardingProjectFile;
    std::future<MachineTuningSummary> machineTuningFuture;
    MachineTuningSummary machineTuningResult;
    std::future<PrototypeBuilder::BuildResult> packageFuture;
    PrototypeBuilder::BuildResult lastPackageResult;
    bool packageBuildRunning = false;
    bool packageBuildHasResult = false;
    std::chrono::steady_clock::time_point packageBuildStartedAt{};
    bool showAddEntityModal = false;
    char addEntitySearch[128] = "";
    std::vector<EditorEntityTemplate> recentEntityTemplates;
    LightingBakeUiState lightingBake;
    bool assetsScanned = false;
    EditorGizmoState gizmoState{};
    std::filesystem::path defaultLightProjectFile;
    ma_sound audioPreviewSound{};
    bool audioPreviewInitialized = false;
    std::string audioPreviewPath;
    std::vector<SceneHistoryEntry> sceneHistory;
    int sceneHistoryIndex = -1;
    std::uint64_t sceneHistoryCounter = 0;
    bool sceneDirty = false;
    bool buildSettingsDirty = false;
    bool showUnsavedSceneModal = false;
    PendingSceneAction pendingSceneAction = PendingSceneAction::None;
    std::filesystem::path pendingScenePath;
    std::chrono::steady_clock::time_point lastAutosaveTime{};
    EditorThemeSettings themeSettings{};
    EditorLayoutPreset activeLayoutPreset = EditorLayoutPreset::General;
    bool rebuildDockLayout = true;
    EditorWorkspace workspace;
    std::filesystem::path editorPreferencesProject;
    std::string editorLayoutIniPath;
    char hierarchySearch[128] = "";
    char commandSearch[128] = "";
    MiniEngine::EditorCommandRegistry commandRegistry;
    MiniEngine::EditorPanelRegistry panelRegistry;
    MiniEngine::EditorSearchIndex commandSearchIndex;
    MiniEngine::EditorSearchBuildQueue universalSearchBuildQueue;
    std::uint64_t universalSearchGeneration = 1;
    MiniEngine::EditorSearchSession commandSearchSession;
    MiniEngine::EditorSearchIndex entitySearchIndex;
    MiniEngine::EditorSearchSession entitySearchSession;
    MiniEngine::EditorSearchIndex visualNodeSearchIndex;
    MiniEngine::EditorSearchSession visualNodeSearchSession;
    MiniEngine::AssetWorkflow assetWorkflow;
    std::uint64_t assetOpenSequence = 0;
    int assetTypeFilter = 0;
    bool assetListView = false;
    bool assetFavoritesOnly = false;
    bool assetRecentsOnly = false;
    char assetTagFilter[64] = "";
    char assetCollectionName[96] = "";
    char animationStateSearch[96] = "";

};
