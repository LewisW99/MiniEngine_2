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
    void DrawCreateScriptPopup();
    void DrawConsoleWindow();
    void DrawScriptErrorsPanel();
    void DrawScriptDocsPanel();
    void DrawProjectSettingsPanel();
    void DrawInputBindingsPanel();
    void DrawMachineTuningPanel();
    void DrawOnboardingPanel();
    void DrawEnvironmentPanel();
    void DrawPostProcessPanel();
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

    void CreateLuaScript(const std::string& name, ScriptTemplate templateType);
    void RefreshAssetDatabase();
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

    bool requestCreateScriptPopup = false;
    char newScriptName[64] = "";

    std::vector<OpenScript> openScripts;
    int activeScriptIndex = -1;

    // Script editor helpers
    void DrawScriptEditor();
    void OpenScriptFile(const std::string& path);
    void SaveScript(OpenScript& script);
    ScriptTemplate selectedScriptTemplate = ScriptTemplate::Empty;

    std::string pendingScriptInsert;

    int FindOrOpenScript(const std::string& path);

    bool showInputDebug = false;
    bool showInputBindingsPanel = false;
    bool showBuildSettingsPanel = false;
    bool showEnvironmentPanel = false;
    bool showPostProcessPanel = false;
    bool showProjectHealthPanel = true;
    bool showScriptErrorsPanel = true;
    bool showMachineTuningPanel = false;
    bool showOnboardingPanel = false;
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

};
