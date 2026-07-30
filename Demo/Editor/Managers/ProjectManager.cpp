#include "ProjectManager.h"
#include "../../../Engine/Core/PathEncoding.h"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <unordered_map>
#include <nlohmann/json.hpp>
#include <SDL2/SDL_scancode.h>
#include "../../../Engine/SettingsManager.h"
#include "../../../Engine/ProjectContext.h"
#include "../../../Engine/SceneSerializer.h"
#include "../../../Engine/Version.h"
#include "../../../Engine/Packaging/SecurePath.h"
#include "../../../Engine/ECS/ComponentManager.h"
#include "../../../Engine/ECS/EntityManager.h"
#include "../../../Engine/ECS/EntityMeta.h"

using json = nlohmann::json;

Project ProjectManager::s_ActiveProject{};
bool ProjectManager::s_HasProject = false;

namespace
{
    constexpr int CurrentProjectVersion = 1;

    bool ResolveProjectControlledPath(const std::filesystem::path& root, const std::string& stored,
        std::filesystem::path& resolved, const bool requireExisting = false)
    {
        const Result<std::filesystem::path> candidate = SecurePath::ResolveContained(root, stored, requireExisting);
        if (!candidate)
        {
            std::cerr << "[ProjectManager] Rejected project path " << stored << ": " << candidate.Error().message << "\n";
            return false;
        }
        resolved = candidate.Value();
        return true;
    }

    std::string SanitizeSceneName(std::string sceneName)
    {
        for (char& ch : sceneName)
        {
            const bool valid = std::isalnum(static_cast<unsigned char>(ch)) || ch == '_' || ch == '-' || ch == ' ';
            if (!valid)
            {
                ch = '_';
            }
        }

        sceneName.erase(0, sceneName.find_first_not_of(' '));
        sceneName.erase(sceneName.find_last_not_of(' ') == std::string::npos ? 0 : sceneName.find_last_not_of(' ') + 1);
        return sceneName.empty() ? "Scene" : sceneName;
    }

    std::string ToStoredPath(const std::filesystem::path& path, const std::filesystem::path& rootPath)
    {
        if (path.empty())
        {
            return {};
        }

        std::error_code ec;
        const auto relativePath = std::filesystem::relative(path, rootPath, ec);
        return ec ? path.generic_string() : relativePath.generic_string();
    }

    std::string GenerateSceneId()
    {
        const auto now = std::chrono::high_resolution_clock::now().time_since_epoch().count();
        return "scene_" + std::to_string(now);
    }

    const ProjectSceneInfo* FindSceneByPath(const Project& project, const std::filesystem::path& scenePath)
    {
        std::error_code ec;
        const auto normalizedTarget = std::filesystem::weakly_canonical(scenePath, ec);
        const auto fallbackTarget = scenePath.lexically_normal();

        for (const auto& scene : project.scenes)
        {
            std::error_code sceneEc;
            const auto normalizedScene = std::filesystem::weakly_canonical(scene.path, sceneEc);
            if ((!ec && !sceneEc && normalizedScene == normalizedTarget) ||
                scene.path.lexically_normal() == fallbackTarget)
            {
                return &scene;
            }
        }

        return nullptr;
    }

    const json* FindObject(const json& source, const char* key)
    {
        const auto it = source.find(key);
        return it != source.end() && it->is_object() ? &(*it) : nullptr;
    }

    const json* FindArray(const json& source, const char* key)
    {
        const auto it = source.find(key);
        return it != source.end() && it->is_array() ? &(*it) : nullptr;
    }

    std::string ReadString(const json& source, const char* key, const std::string& fallback)
    {
        const auto it = source.find(key);
        return it != source.end() && it->is_string() ? it->get<std::string>() : fallback;
    }

    int ReadInt(const json& source, const char* key, const int fallback)
    {
        const auto it = source.find(key);
        return it != source.end() && it->is_number_integer() ? it->get<int>() : fallback;
    }

    bool ReadBool(const json& source, const char* key, const bool fallback)
    {
        const auto it = source.find(key);
        return it != source.end() && it->is_boolean() ? it->get<bool>() : fallback;
    }

    const char* BuildProfileToString(const BuildProfile profile)
    {
        switch (profile)
        {
        case BuildProfile::DebugGame:
            return "DebugGame";
        case BuildProfile::Release:
            return "Release";
        case BuildProfile::Development:
        default:
            return "Development";
        }
    }

    BuildProfile BuildProfileFromString(const std::string& value)
    {
        if (value == "DebugGame")
        {
            return BuildProfile::DebugGame;
        }
        if (value == "Release")
        {
            return BuildProfile::Release;
        }
        return BuildProfile::Development;
    }

    BuildProfileSettings ReadBuildProfileSettings(const json& source, BuildProfileSettings fallback)
    {
        const json* buildProfile = FindObject(source, "buildProfile");
        if (buildProfile == nullptr)
        {
            return fallback;
        }

        fallback.profile = BuildProfileFromString(ReadString(*buildProfile, "profile", BuildProfileToString(fallback.profile)));
        fallback.windowWidth = std::max(320, ReadInt(*buildProfile, "windowWidth", fallback.windowWidth));
        fallback.windowHeight = std::max(200, ReadInt(*buildProfile, "windowHeight", fallback.windowHeight));
        fallback.fullscreen = ReadBool(*buildProfile, "fullscreen", fallback.fullscreen);
        fallback.renderProfile = ReadString(*buildProfile, "renderProfile", fallback.renderProfile);
        fallback.copyAssets = ReadBool(*buildProfile, "copyAssets", fallback.copyAssets);
        fallback.copyScripts = ReadBool(*buildProfile, "copyScripts", fallback.copyScripts);
        fallback.includeDebugConsole = ReadBool(*buildProfile, "includeDebugConsole", fallback.includeDebugConsole);
        fallback.cookReferencedOnly = ReadBool(*buildProfile, "cookReferencedOnly", fallback.cookReferencedOnly);
        if (const auto loose = buildProfile->find("explicitLooseAssets"); loose != buildProfile->end() && loose->is_array())
        {
            fallback.explicitLooseAssets.clear();
            for (const auto& value : *loose) if (value.is_string()) fallback.explicitLooseAssets.push_back(value.get<std::string>());
        }
        return fallback;
    }

    json WriteBuildProfileSettings(const BuildProfileSettings& settings)
    {
        return {
            { "profile", BuildProfileToString(settings.profile) },
            { "windowWidth", settings.windowWidth },
            { "windowHeight", settings.windowHeight },
            { "fullscreen", settings.fullscreen },
            { "renderProfile", settings.renderProfile },
            { "copyAssets", settings.copyAssets },
            { "copyScripts", settings.copyScripts },
            { "includeDebugConsole", settings.includeDebugConsole },
            { "cookReferencedOnly", settings.cookReferencedOnly },
            { "explicitLooseAssets", settings.explicitLooseAssets }
        };
    }

    void RefreshSceneRegistry(Project& project)
    {
        std::unordered_map<std::string, std::string> existingIdsByPath;
        for (const auto& scene : project.scenes)
        {
            existingIdsByPath[ToStoredPath(scene.path, project.rootPath)] = scene.id;
        }

        std::unordered_map<std::string, BuildSceneInfo> existingBuildInfo;
        for (const auto& buildScene : project.buildScenes)
        {
            existingBuildInfo[buildScene.sceneId] = buildScene;
        }

        std::vector<ProjectSceneInfo> refreshedScenes;
        std::error_code ec;
        if (std::filesystem::exists(project.sceneDirectory, ec))
        {
            for (const auto& entry : std::filesystem::recursive_directory_iterator(project.sceneDirectory, ec))
            {
                if (ec || !entry.is_regular_file() || entry.path().extension() != ".scene")
                {
                    continue;
                }

                ProjectSceneInfo scene;
                scene.path = entry.path();
                scene.name = MiniEngine::PathEncoding::ToUtf8(entry.path().stem());

                const std::string storedPath = ToStoredPath(scene.path, project.rootPath);
                const auto existingId = existingIdsByPath.find(storedPath);
                scene.id = existingId != existingIdsByPath.end() ? existingId->second : GenerateSceneId();
                refreshedScenes.push_back(scene);
            }
        }

        std::sort(refreshedScenes.begin(), refreshedScenes.end(), [](const ProjectSceneInfo& lhs, const ProjectSceneInfo& rhs)
            {
                return MiniEngine::PathEncoding::ToUtf8(lhs.path) < MiniEngine::PathEncoding::ToUtf8(rhs.path);
            });

        project.scenes = refreshedScenes;

        if ((project.scenePath.empty() || !std::filesystem::exists(project.scenePath)) && !project.scenes.empty())
        {
            project.scenePath = project.scenes.front().path;
        }

        if ((project.startupScenePath.empty() || !std::filesystem::exists(project.startupScenePath)) && !project.scenes.empty())
        {
            project.startupScenePath = project.scenes.front().path;
        }

        if (const auto* startupScene = FindSceneByPath(project, project.startupScenePath))
        {
            project.startupSceneId = startupScene->id;
        }
        else if (!project.scenes.empty())
        {
            project.startupSceneId = project.scenes.front().id;
            project.startupScenePath = project.scenes.front().path;
        }
        else
        {
            project.startupSceneId.clear();
        }

        int nextBuildIndex = 0;
        std::vector<BuildSceneInfo> refreshedBuildScenes;
        for (const auto& scene : project.scenes)
        {
            auto existing = existingBuildInfo.find(scene.id);
            if (existing != existingBuildInfo.end())
            {
                refreshedBuildScenes.push_back(existing->second);
                nextBuildIndex = std::max(nextBuildIndex, existing->second.buildIndex + 1);
            }
            else
            {
                BuildSceneInfo buildScene;
                buildScene.sceneId = scene.id;
                buildScene.included = scene.id == project.startupSceneId;
                buildScene.buildIndex = buildScene.included ? 0 : nextBuildIndex++;
                refreshedBuildScenes.push_back(buildScene);
            }
        }

        project.buildScenes = refreshedBuildScenes;
    }

    json BuildProjectJson(const Project& project)
    {
        json scenes = json::array();
        for (const auto& scene : project.scenes)
        {
            scenes.push_back({
                { "id", scene.id },
                { "name", scene.name },
                { "path", ToStoredPath(scene.path, project.rootPath) }
                });
        }

        json buildScenes = json::array();
        for (const auto& buildScene : project.buildScenes)
        {
            buildScenes.push_back({
                { "sceneId", buildScene.sceneId },
                { "buildIndex", buildScene.buildIndex },
                { "included", buildScene.included }
                });
        }

        return {
            { "format", "MiniEngineProject" },
            { "version", CurrentProjectVersion },
            { "name", project.name },
            { "engine", MiniEngineVersion::Name },
            { "engineVersion", MiniEngineVersion::Version },
            { "assetDir", ToStoredPath(project.assetPath, project.rootPath) },
            { "sceneDir", ToStoredPath(project.sceneDirectory, project.rootPath) },
            { "activeScene", ToStoredPath(project.scenePath, project.rootPath) },
            { "startupScene", ToStoredPath(project.startupScenePath, project.rootPath) },
            { "configDir", ToStoredPath(project.configPath.parent_path(), project.rootPath) },
            { "buildOutputDir", ToStoredPath(project.buildOutputPath, project.rootPath) },
            { "runtimeId", project.runtimeIdentifier },
            { "template", {
                { "id", project.templateId.empty() ? "blank-3d" : project.templateId },
                { "onboardingEnabled", project.onboardingEnabled },
                { "onboardingState", "Config/onboarding.json" }
            } },
            { "buildProfile", WriteBuildProfileSettings(project.buildProfile) },
            { "scenes", scenes },
            { "build", {
                { "startupSceneId", project.startupSceneId },
                { "scenes", buildScenes }
            } }
        };
    }

    void SaveProjectFile(const Project& project)
    {
        if (project.projectFile.empty())
        {
            return;
        }

        std::ofstream projectFile(project.projectFile);
        if (projectFile.is_open())
        {
            projectFile << BuildProjectJson(project).dump(4);
        }
    }

    void SaveGameConfig(const Project& project)
    {
        if (project.configPath.empty())
        {
            return;
        }

        std::ofstream configFile(project.configPath);
        if (configFile.is_open())
        {
            configFile << "startup_scene = " << ToStoredPath(project.startupScenePath, project.rootPath) << "\n";
            configFile << "build_output_dir = " << ToStoredPath(project.buildOutputPath, project.rootPath) << "\n";
            configFile << "runtime_id = " << project.runtimeIdentifier << "\n";
        }
    }

    void SaveProjectSettings(const Project& project)
    {
        EngineSettings settings;
        settings.build.runtimeIdentifier = project.runtimeIdentifier;
        settings.build.outputFolder = ToStoredPath(project.buildOutputPath, project.rootPath);
        settings.build.startupScene = ToStoredPath(project.startupScenePath, project.rootPath);
        SettingsManager::Save(project.rootPath / "Config" / "settings.json", settings);
    }

    void SaveDefaultInputBindings(const Project& project)
    {
        const std::filesystem::path bindingsPath = project.rootPath / "Config" / "input_bindings.json";
        if (std::filesystem::exists(bindingsPath))
        {
            return;
        }

        json root;
        root["actions"] = json::array({
            json{ { "name", "MoveForward" }, { "key", static_cast<int>(SDL_SCANCODE_W) } },
            json{ { "name", "MoveBackward" }, { "key", static_cast<int>(SDL_SCANCODE_S) } },
            json{ { "name", "MoveLeft" }, { "key", static_cast<int>(SDL_SCANCODE_A) } },
            json{ { "name", "MoveRight" }, { "key", static_cast<int>(SDL_SCANCODE_D) } },
            json{ { "name", "Jump" }, { "key", static_cast<int>(SDL_SCANCODE_SPACE) } },
            json{ { "name", "Interact" }, { "key", static_cast<int>(SDL_SCANCODE_E) } },
            json{ { "name", "Fire" }, { "key", static_cast<int>(SDL_SCANCODE_LCTRL) } },
            json{ { "name", "Pause" }, { "key", static_cast<int>(SDL_SCANCODE_ESCAPE) } },
            json{ { "name", "ToggleCamera" }, { "key", static_cast<int>(SDL_SCANCODE_TAB) } }
        });
        root["axes"] = json::array({
            json{
                { "name", "MoveZ" },
                { "bindings", json::array({
                    json{ { "positive", "MoveForward" }, { "negative", "MoveBackward" } }
                }) }
            },
            json{
                { "name", "MoveX" },
                { "bindings", json::array({
                    json{ { "positive", "MoveRight" }, { "negative", "MoveLeft" } }
                }) }
            }
        });

        std::ofstream file(bindingsPath);
        if (file.is_open())
        {
            file << root.dump(4);
        }
    }

    struct StarterScriptDefinition
    {
        const char* fileName;
        const char* text;
    };

    struct OnboardingChecklistDefinition
    {
        const char* id;
        const char* title;
        const char* howTo;
        const char* targetPath;
        const char* docs;
        const char* troubleshooting;
        const char* commandId = "";
    };

    struct ProjectTemplateDefinition
    {
        const char* id;
        const char* name;
        const char* description;
        bool onboardingDefault;
        std::vector<StarterScriptDefinition> starterScripts;
        std::vector<OnboardingChecklistDefinition> checklist;
    };

    const char* PlayerControllerTemplate()
    {
        return R"lua(-- MiniEngine beta template: player controller
local speed = 4.5

function OnStart(self)
    Entity.SetTag(self, "Player")
    print("Player controller ready")
end

function OnUpdate(self, dt)
    local x = Input.MoveRight()
    local z = Input.MoveForward()

    if x ~= 0 or z ~= 0 then
        Transform.Translate(self, x * speed * dt, 0, z * speed * dt)
    end

    if Input.JumpPressed() and Entity.HasComponent(self, "Physics") then
        Physics.AddImpulse(self, 0, 4, 0)
    end
end
)lua";
    }

    const char* TriggerInteractableTemplate()
    {
        return R"lua(-- MiniEngine beta template: trigger interactable
local playerInside = false
local used = false

function OnTriggerEnter(self, other)
    if Entity.GetTag(other) == "Player" then
        playerInside = true
        print("Press Interact")
    end
end

function OnTriggerExit(self, other)
    if Entity.GetTag(other) == "Player" then
        playerInside = false
    end
end

function OnUpdate(self, dt)
    Transform.Rotate(self, 0, 35 * dt, 0)

    if used or not playerInside then
        return
    end

    if Input.Pressed("Interact") then
        used = true
        Save.SetBool("tutorial_interactable_used", true)
        Save.WriteSlot("slot1")
        print("Interaction saved")
    end
end
)lua";
    }

    const char* RuntimeUIPromptTemplate()
    {
        return R"lua(-- MiniEngine beta template: runtime UI prompt callbacks
local promptVisible = true

function OnStart(self)
    print("Runtime UI prompt ready")
end

function OnUpdate(self, dt)
    if Input.Pressed("Interact") then
        promptVisible = not promptVisible
        print(promptVisible and "Prompt visible" or "Prompt hidden")
    end
end

function OnPlayButtonClicked(self, buildIndex)
    Scene.LoadByBuildIndex(buildIndex or 0)
end

function OnSceneButtonClicked(self, sceneName)
    Scene.LoadByName(sceneName or "Main")
end
)lua";
    }

    const char* SaveLoadPointTemplate()
    {
        return R"lua(-- MiniEngine beta template: save/load checkpoint
local slot = "slot1"
local saveCount = 0

function OnStart(self)
    Save.LoadSlot(slot)
    saveCount = Save.GetNumber("save_count", 0)
    print("Loaded save_count=" .. tostring(saveCount))
end

function OnUpdate(self, dt)
    Transform.Rotate(self, 0, 45 * dt, 0)

    if Input.Pressed("Interact") then
        saveCount = saveCount + 1
        Save.SetNumber("save_count", saveCount)
        Save.SetString("last_checkpoint", "tutorial_checkpoint")

        if Save.WriteSlot(slot) then
            print("Saved checkpoint to " .. slot)
        end
    end
end
)lua";
    }

    const std::vector<ProjectTemplateDefinition>& ProjectTemplates()
    {
        static const std::vector<StarterScriptDefinition> gameplayScripts = {
            { "PlayerController.lua", PlayerControllerTemplate() },
            { "TriggerInteractable.lua", TriggerInteractableTemplate() },
            { "RuntimeUIPrompt.lua", RuntimeUIPromptTemplate() },
            { "SaveLoadPoint.lua", SaveLoadPointTemplate() }
        };

        static const std::vector<OnboardingChecklistDefinition> guidedChecklist = {
            {
                "open_scene",
                "Open the starter scene",
                "Open Scenes/Main.scene from the project browser and confirm it appears in the scene list.",
                "Scenes/Main.scene",
                "docs/TUTORIAL_CREATE_PROJECT.md",
                "docs/TROUBLESHOOTING.md"
            },
            {
                "move_player",
                "Move the player",
                "Enter play mode and use W/A/S/D. If the player does not move, check input bindings and the PlayerController script.",
                "Assets/Scripts/PlayerController.lua",
                "docs/FIRST_GAME_TUTORIAL.md",
                "docs/TROUBLESHOOTING_SCRIPT_ERRORS.md"
            },
            {
                "edit_interaction",
                "Edit one Lua interaction",
                "Open Assets/Scripts/TriggerInteractable.lua and change the printed text or saved key.",
                "Assets/Scripts/TriggerInteractable.lua",
                "docs/TUTORIAL_LUA_INTERACTABLE.md",
                "docs/TROUBLESHOOTING_MISSING_SCRIPTS.md"
            },
            {
                "enter_play_mode",
                "Enter play mode",
                "Press Play, trigger the interactable, and confirm the Script Errors panel stays clean.",
                "Assets/Scripts/RuntimeUIPrompt.lua",
                "docs/GETTING_STARTED.md",
                "docs/TROUBLESHOOTING_SCRIPT_ERRORS.md"
            },
            {
                "package_development",
                "Package a Development build",
                "Open Build Settings, choose Development, save settings, and build the project.",
                "PackagedBuild",
                "docs/TUTORIAL_PACKAGE_DEVELOPMENT.md",
                "docs/TROUBLESHOOTING_PACKAGE_STARTUP.md"
            }
        };

        static const std::vector<OnboardingChecklistDefinition> luaChecklist = {
            {
                "attach_player_script",
                "Attach PlayerController.lua",
                "Add a ScriptComponent to the player entity and assign Assets/Scripts/PlayerController.lua.",
                "Assets/Scripts/PlayerController.lua",
                "docs/TUTORIAL_LUA_INTERACTABLE.md",
                "docs/TROUBLESHOOTING_MISSING_SCRIPTS.md"
            },
            {
                "attach_interactable_script",
                "Attach TriggerInteractable.lua",
                "Assign the trigger/interactable script to an entity with a trigger collider.",
                "Assets/Scripts/TriggerInteractable.lua",
                "docs/TUTORIAL_LUA_INTERACTABLE.md",
                "docs/TROUBLESHOOTING_SCRIPT_ERRORS.md"
            },
            {
                "test_save_loop",
                "Test save/load",
                "Interact in play mode, stop, play again, and confirm the saved count loads.",
                "Assets/Scripts/SaveLoadPoint.lua",
                "docs/FIRST_GAME_TUTORIAL.md",
                "docs/TROUBLESHOOTING_SCRIPT_ERRORS.md"
            }
        };

        static const std::vector<OnboardingChecklistDefinition> visualChecklist = {
            { "open_visual_graph", "Open the starter graph", "Open Assets/Graphs/Starter.visualgraph and inspect Begin Play and Tick.", "Assets/Graphs/Starter.visualgraph", "docs/VISUAL_SCRIPTING.md", "docs/TROUBLESHOOTING.md", "script.visual-graph" },
            { "play_visual_graph", "Run visual logic", "Enter Play and confirm the starter message appears without graph errors.", "Scenes/Main.scene", "docs/VISUAL_SCRIPTING.md", "docs/TROUBLESHOOTING_SCRIPT_ERRORS.md", "play.toggle" },
            { "package_visual", "Package the graph", "Use Release Manager preflight, then build Development.", "PackagedBuild", "docs/PACKAGING.md", "docs/TROUBLESHOOTING_PACKAGE_STARTUP.md", "project.release-manager" }
        };
        static const std::vector<OnboardingChecklistDefinition> modernChecklist = {
            { "render_modern", "Inspect Modern 3D", "Open Render Profiles and inspect modern-balanced lighting and scalability.", "Config/settings.json", "docs/RENDER_PROFILES.md", "docs/TROUBLESHOOTING.md", "project.render-profiles" },
            { "play_modern", "Test the lit scene", "Enter Play and confirm the scene remains readable.", "Scenes/Main.scene", "docs/FIRST_GAME_TUTORIAL.md", "docs/TROUBLESHOOTING.md", "play.toggle" },
            { "package_modern", "Package Modern 3D", "Run Release Manager preflight and build Development.", "PackagedBuild", "docs/PACKAGING.md", "docs/TROUBLESHOOTING_PACKAGE_STARTUP.md", "project.release-manager" }
        };
        static const std::vector<OnboardingChecklistDefinition> retroChecklist = {
            { "render_retro", "Inspect Retro 3D", "Open Render Profiles and inspect psx-clean without affecting editor UI.", "Config/settings.json", "docs/RENDER_PROFILES.md", "docs/TROUBLESHOOTING.md", "project.render-profiles" },
            { "play_retro", "Test the retro profile", "Enter Play and confirm low-resolution rendering and readable UI.", "Scenes/Main.scene", "docs/FIRST_GAME_TUTORIAL.md", "docs/TROUBLESHOOTING.md", "play.toggle" },
            { "package_retro", "Package Retro 3D", "Run Release Manager preflight and build Development.", "PackagedBuild", "docs/PACKAGING.md", "docs/TROUBLESHOOTING_PACKAGE_STARTUP.md", "project.release-manager" }
        };
        static const std::vector<OnboardingChecklistDefinition> dialogueChecklist = {
            { "dialogue_asset", "Inspect starter dialogue", "Open Audio, Dialogue & Runtime UI and inspect the starter dialogue script.", "Assets/Scripts/DialogueStarter.lua", "docs/RUNTIME_UI.md", "docs/TROUBLESHOOTING_SCRIPT_ERRORS.md", "project.media-ui" },
            { "dialogue_play", "Trigger dialogue", "Enter Play and exercise the dialogue callback.", "Scenes/Main.scene", "docs/FIRST_GAME_TUTORIAL.md", "docs/TROUBLESHOOTING_SCRIPT_ERRORS.md", "play.toggle" },
            { "package_dialogue", "Package dialogue", "Run Release Manager preflight and build Development.", "PackagedBuild", "docs/PACKAGING.md", "docs/TROUBLESHOOTING_PACKAGE_STARTUP.md", "project.release-manager" }
        };
        static const std::vector<OnboardingChecklistDefinition> uiChecklist = {
            { "ui_asset", "Inspect starter runtime UI", "Open Audio, Dialogue & Runtime UI and inspect the starter callbacks.", "Assets/Scripts/RuntimeUIStarter.lua", "docs/RUNTIME_UI.md", "docs/TROUBLESHOOTING_SCRIPT_ERRORS.md", "project.media-ui" },
            { "ui_play", "Navigate runtime UI", "Enter Play and test keyboard/controller focus.", "Scenes/Main.scene", "docs/FIRST_GAME_TUTORIAL.md", "docs/TROUBLESHOOTING.md", "play.toggle" },
            { "package_ui", "Package runtime UI", "Run Release Manager preflight and build Development.", "PackagedBuild", "docs/PACKAGING.md", "docs/TROUBLESHOOTING_PACKAGE_STARTUP.md", "project.release-manager" }
        };

        static const std::vector<ProjectTemplateDefinition> templates = {
            { "blank-3d", "Blank 3D", "A minimal 3D project with no tutorial checklist.", false, {}, {} },
            { "guided-first-game", "Guided First Game", "A complete first-project mission.", true, gameplayScripts, guidedChecklist },
            { "lua-gameplay", "Lua Gameplay", "Reusable Lua player, interaction, UI, and save/load scripts.", true, gameplayScripts, luaChecklist },
            { "visual-scripting", "Visual Scripting", "A pin-based event graph with Lua translation.", true, gameplayScripts, visualChecklist },
            { "modern-3d", "Modern 3D", "Modern-forward lighting with scalable defaults.", true, gameplayScripts, modernChecklist },
            { "retro-3d", "Retro 3D", "A clean Retro PSX profile starter.", true, gameplayScripts, retroChecklist },
            { "dialogue", "Dialogue", "A trigger-to-dialogue Lua starter.", true, gameplayScripts, dialogueChecklist },
            { "runtime-ui", "Runtime UI", "A controller-friendly menu and HUD starter.", true, gameplayScripts, uiChecklist }
        };
        return templates;
    }

    const ProjectTemplateDefinition& ResolveTemplateDefinition(const std::string& id)
    {
        const auto& templates = ProjectTemplates();
        for (const auto& definition : templates)
        {
            if (id == definition.id)
            {
                return definition;
            }
        }
        return templates.front();
    }

    void WriteStarterScripts(const Project& project, const ProjectTemplateDefinition& definition)
    {
        if (definition.starterScripts.empty())
        {
            return;
        }

        const std::filesystem::path scriptsDir = project.assetPath / "Scripts";
        std::filesystem::create_directories(scriptsDir);
        for (const auto& script : definition.starterScripts)
        {
            const std::filesystem::path scriptPath = scriptsDir / script.fileName;
            if (std::filesystem::exists(scriptPath))
            {
                continue;
            }

            std::ofstream file(scriptPath);
            if (file.is_open())
            {
                file << script.text;
            }
        }
    }

    void WriteTemplateArtifacts(const Project& project, const ProjectTemplateDefinition& definition)
    {
        const auto writeIfMissing = [&](const std::filesystem::path& relativePath, const std::string& contents)
        {
            const auto resolved = SecurePath::ResolveContained(project.rootPath, relativePath, false);
            if (!resolved || std::filesystem::exists(resolved.Value())) return;
            std::filesystem::create_directories(resolved.Value().parent_path());
            std::ofstream output(resolved.Value(), std::ios::binary | std::ios::trunc);
            if (output.is_open()) output << contents;
        };

        if (std::string(definition.id) == "visual-scripting")
        {
            writeIfMissing("Assets/Graphs/Starter.visualgraph", R"json({
  "format":"MiniEngineVisualGraph","version":2,"guid":"template-visual-starter","kind":"EntityBehaviour",
  "variables":[],"dependencies":[],
  "nodes":[
    {"guid":"begin","type":"Event.Start","next":"hello","editor":{"position":[0,0]}},
    {"guid":"hello","type":"Debug.Log","inputs":{"message":"Visual script started"},"editor":{"position":[260,0]}},
    {"guid":"tick","type":"Event.Tick","editor":{"position":[0,180]}}
  ],"links":[],"notes":[{"guid":"note","title":"Start here","text":"Drag from execution pins or right-click to add compatible nodes.","position":[-40,-80],"size":[620,360]}]
})json");
        }
        else if (std::string(definition.id) == "dialogue")
        {
            writeIfMissing("Assets/Scripts/DialogueStarter.lua", R"lua(-- Dialogue template
function OnStart(self)
    print("Dialogue starter ready")
end

function OnTriggerEnter(self, other)
    print("Hello from the dialogue trigger")
end
)lua");
        }
        else if (std::string(definition.id) == "runtime-ui")
        {
            writeIfMissing("Assets/Scripts/RuntimeUIStarter.lua", R"lua(-- Runtime UI template
function OnStart(self)
    print("Runtime UI starter ready")
end

function OnPlayButtonClicked(self)
    Scene.LoadByBuildIndex(0)
end
)lua");
        }
    }
    void WriteOnboardingState(const Project& project, const ProjectTemplateDefinition& definition)
    {
        const std::filesystem::path onboardingPath = project.rootPath / "Config" / "onboarding.json";

        json checklist = json::array();
        for (const auto& item : definition.checklist)
        {
            checklist.push_back({
                { "id", item.id },
                { "title", item.title },
                { "howTo", item.howTo },
                { "targetPath", item.targetPath },
                { "docs", item.docs },
                { "troubleshooting", item.troubleshooting },
                { "commandId", item.commandId[0] != '\0' ? item.commandId :
                    (std::string(item.id).find("package") != std::string::npos ? "project.release-manager" :
                    std::string(item.id).find("scene") != std::string::npos ? "scene.save" :
                    std::string(item.id).find("visual") != std::string::npos ? "script.visual-graph" :
                    std::string(item.id).find("render") != std::string::npos ? "project.render-profiles" :
                    std::string(item.id).find("dialogue") != std::string::npos || std::string(item.id).find("ui") != std::string::npos ? "project.media-ui" :
                    std::string(item.id).find("script") != std::string::npos ? "script.new-lua" : "play.toggle") },
                { "completed", false },
                { "completedAtUtc", "" }
            });
        }

        json state = {
            { "format", "MiniEngineOnboardingState" },
            { "version", 1 },
            { "templateId", definition.id },
            { "templateName", definition.name },
            { "enabled", project.onboardingEnabled },
            { "hidden", false },
            { "currentStep", definition.checklist.empty() ? "" : definition.checklist.front().id },
            { "checklist", checklist },
            { "tips", json::array({
                "The guide is optional; it should help, not block.",
                "Use Assets/Scripts for Lua files so packaging and script inspection agree.",
                "Run tools/write-onboarding-status.ps1 for a reactive next-step report."
            }) }
        };

        std::ofstream file(onboardingPath);
        if (file.is_open())
        {
            file << state.dump(4);
        }
    }
}

void ProjectManager::Create(const std::filesystem::path& rootPath, const ProjectCreateOptions& options)
{
    std::filesystem::create_directories(rootPath / "Assets");
    std::filesystem::create_directories(rootPath / "Assets" / "Scripts");
    std::filesystem::create_directories(rootPath / "Scenes");
    std::filesystem::create_directories(rootPath / "Config");

    s_ActiveProject.name = MiniEngine::PathEncoding::ToUtf8(rootPath.filename());
    s_ActiveProject.runtimeIdentifier = s_ActiveProject.name;
    s_ActiveProject.rootPath = rootPath;
    s_ActiveProject.projectFile = rootPath / (s_ActiveProject.name + ".meproj");
    s_ActiveProject.assetPath = rootPath / "Assets";
    s_ActiveProject.sceneDirectory = rootPath / "Scenes";
    s_ActiveProject.scenePath = s_ActiveProject.sceneDirectory / (SanitizeSceneName(options.initialSceneName) + ".scene");
    s_ActiveProject.startupScenePath = s_ActiveProject.scenePath;
    s_ActiveProject.configPath = rootPath / "Config" / "game.cfg";
    s_ActiveProject.buildOutputPath = rootPath / "PackagedBuild";
    const auto& templateDefinition = ResolveTemplateDefinition(options.templateId);
    s_ActiveProject.templateId = templateDefinition.id;
    s_ActiveProject.onboardingEnabled = options.onboardingEnabled;
    s_ActiveProject.scenes.clear();
    s_ActiveProject.buildScenes.clear();
    s_ActiveProject.startupSceneId.clear();
    s_ActiveProject.buildProfile = BuildProfileSettings{};
    s_ActiveProject.buildProfile.renderProfile = std::string(templateDefinition.id) == "retro-3d"
        ? "psx-clean" : "modern-balanced";

    EntityManager entities(1);
    ComponentManager components;
    EntityMeta meta;
    SceneSerializer::RegisterSceneComponentTypes(components);
    SceneSerializer::Save(s_ActiveProject.scenePath.string(), entities, components, meta);

    s_HasProject = true;
    ProjectContext::SetActiveProjectRoot(s_ActiveProject.rootPath);
    ProjectContext::SetActiveAssetRoot(s_ActiveProject.assetPath);
    RefreshSceneRegistry(s_ActiveProject);

    SaveProjectFile(s_ActiveProject);
    SaveGameConfig(s_ActiveProject);
    SaveProjectSettings(s_ActiveProject);
    SaveDefaultInputBindings(s_ActiveProject);
    WriteStarterScripts(s_ActiveProject, templateDefinition);
    WriteTemplateArtifacts(s_ActiveProject, templateDefinition);
    WriteOnboardingState(s_ActiveProject, templateDefinition);
    std::filesystem::current_path(rootPath);
}

bool ProjectManager::Load(const std::filesystem::path& meprojPath)
{
    std::error_code pathError;
    const std::filesystem::path projectPath = std::filesystem::absolute(meprojPath, pathError).lexically_normal();
    if (pathError || !std::filesystem::exists(projectPath) ||
        projectPath.extension() != ".meproj")
    {
        return false;
    }

    const auto root = projectPath.parent_path();

    if (!std::filesystem::exists(root / "Assets") ||
        !std::filesystem::exists(root / "Scenes"))
    {
        return false;
    }

    s_ActiveProject.projectFile = projectPath;
    s_ActiveProject.rootPath = root;

    std::ifstream file(projectPath);
    if (!file.is_open())
    {
        return false;
    }

    const json projectJson = json::parse(file, nullptr, false);
    if (projectJson.is_discarded() || !projectJson.is_object())
    {
        return false;
    }

    const int projectVersion = ReadInt(projectJson, "version", 0);
    if (projectVersion > CurrentProjectVersion)
    {
        std::cerr << "[ProjectManager] Project version " << projectVersion
            << " is newer than supported version " << CurrentProjectVersion
            << ": " << projectPath << "\n";
        return false;
    }
    if (projectVersion == 0)
    {
        std::cerr << "[ProjectManager] Loading legacy project without a version field: "
            << projectPath << "\n";
    }

    s_ActiveProject.name = ReadString(projectJson, "name", MiniEngine::PathEncoding::ToUtf8(projectPath.stem()));
    s_ActiveProject.runtimeIdentifier = ReadString(projectJson, "runtimeId", s_ActiveProject.name);
    std::filesystem::path configDir;
    if (!ResolveProjectControlledPath(root, ReadString(projectJson, "assetDir", "Assets"), s_ActiveProject.assetPath, true) ||
        !ResolveProjectControlledPath(root, ReadString(projectJson, "configDir", "Config"), configDir) ||
        !ResolveProjectControlledPath(root, ReadString(projectJson, "sceneDir", "Scenes"), s_ActiveProject.sceneDirectory, true) ||
        !ResolveProjectControlledPath(root, ReadString(projectJson, "activeScene", "Scenes/Main.scene"), s_ActiveProject.scenePath) ||
        !ResolveProjectControlledPath(root, ReadString(projectJson, "startupScene", "Scenes/Main.scene"), s_ActiveProject.startupScenePath) ||
        !ResolveProjectControlledPath(root, ReadString(projectJson, "buildOutputDir", "PackagedBuild"), s_ActiveProject.buildOutputPath))
        return false;
    s_ActiveProject.configPath = configDir / "game.cfg";
    if (!std::filesystem::exists(s_ActiveProject.configPath)) s_ActiveProject.configPath = root / "game.cfg";
    s_ActiveProject.scenes.clear();
    s_ActiveProject.buildScenes.clear();
    s_ActiveProject.startupSceneId.clear();
    s_ActiveProject.buildProfile = ReadBuildProfileSettings(projectJson, BuildProfileSettings{});
    s_ActiveProject.templateId = "blank-3d";
    s_ActiveProject.onboardingEnabled = false;

    if (const json* templateEntry = FindObject(projectJson, "template"))
    {
        s_ActiveProject.templateId = ReadString(*templateEntry, "id", s_ActiveProject.templateId);
        s_ActiveProject.onboardingEnabled = ReadBool(*templateEntry, "onboardingEnabled", s_ActiveProject.onboardingEnabled);
    }

    if (const json* scenes = FindArray(projectJson, "scenes"))
    {
        for (const auto& sceneEntry : *scenes)
        {
            if (!sceneEntry.is_object())
            {
                continue;
            }

            ProjectSceneInfo scene;
            scene.id = ReadString(sceneEntry, "id", GenerateSceneId());
            scene.name = ReadString(sceneEntry, "name", std::string{});
            if (!ResolveProjectControlledPath(root, ReadString(sceneEntry, "path", std::string{}), scene.path)) return false;
            if (scene.name.empty())
            {
                scene.name = MiniEngine::PathEncoding::ToUtf8(scene.path.stem());
            }
            s_ActiveProject.scenes.push_back(scene);
        }
    }

    if (const json* buildEntry = FindObject(projectJson, "build"))
    {
        s_ActiveProject.startupSceneId = ReadString(*buildEntry, "startupSceneId", std::string{});
        if (const json* buildScenes = FindArray(*buildEntry, "scenes"))
        {
            for (const auto& buildSceneEntry : *buildScenes)
            {
                if (!buildSceneEntry.is_object())
                {
                    continue;
                }

                BuildSceneInfo buildScene;
                buildScene.sceneId = ReadString(buildSceneEntry, "sceneId", std::string{});
                buildScene.buildIndex = ReadInt(buildSceneEntry, "buildIndex", buildScene.buildIndex);
                buildScene.included = ReadBool(buildSceneEntry, "included", buildScene.included);
                s_ActiveProject.buildScenes.push_back(buildScene);
            }
        }
    }

    EngineSettings settings;
    if (SettingsManager::Load(root / "Config" / "settings.json", settings))
    {
        s_ActiveProject.runtimeIdentifier = settings.build.runtimeIdentifier;
        if (!ResolveProjectControlledPath(root, settings.build.outputFolder.generic_string(), s_ActiveProject.buildOutputPath) ||
            !ResolveProjectControlledPath(root, settings.build.startupScene.generic_string(), s_ActiveProject.startupScenePath))
            return false;
    }

    RefreshSceneRegistry(s_ActiveProject);
    s_HasProject = true;
    ProjectContext::SetActiveProjectRoot(s_ActiveProject.rootPath);
    ProjectContext::SetActiveAssetRoot(s_ActiveProject.assetPath);
    std::filesystem::current_path(root);
    return true;
}

void ProjectManager::LoadRuntimeLayout(
    const std::string& projectName,
    const std::filesystem::path& runtimeRoot,
    const std::filesystem::path& assetDir,
    const std::filesystem::path& startupScene,
    const std::filesystem::path& configPath)
{
    s_ActiveProject.name = projectName.empty() ? MiniEngine::PathEncoding::ToUtf8(runtimeRoot.filename()) : projectName;
    s_ActiveProject.runtimeIdentifier = s_ActiveProject.name;
    s_ActiveProject.rootPath = runtimeRoot;
    s_ActiveProject.projectFile.clear();
    s_ActiveProject.assetPath = assetDir.is_absolute() ? assetDir : runtimeRoot / assetDir;
    s_ActiveProject.sceneDirectory = runtimeRoot / "Scenes";
    s_ActiveProject.scenePath = startupScene.is_absolute() ? startupScene : runtimeRoot / startupScene;
    s_ActiveProject.startupScenePath = s_ActiveProject.scenePath;
    s_ActiveProject.configPath = configPath.is_absolute() ? configPath : runtimeRoot / configPath;
    s_ActiveProject.buildOutputPath = runtimeRoot;
    s_ActiveProject.templateId = "blank-3d";
    s_ActiveProject.onboardingEnabled = false;
    s_ActiveProject.scenes.clear();
    s_ActiveProject.buildScenes.clear();
    s_ActiveProject.startupSceneId.clear();
    s_ActiveProject.buildProfile = BuildProfileSettings{};

    s_HasProject = true;
    ProjectContext::SetActiveProjectRoot(s_ActiveProject.rootPath);
    ProjectContext::SetActiveAssetRoot(s_ActiveProject.assetPath);
    const Result<void> cookedManifest = ProjectContext::SetCookedAssetRoot(runtimeRoot / "Cooked");
    if (!cookedManifest)
    {
        ProjectContext::ClearCookedAssetRoot();
        std::cerr << "[Runtime] Cooked asset manifest unavailable: " << cookedManifest.Error().message << "\n";
    }
    std::filesystem::current_path(runtimeRoot);
}


bool ProjectManager::HasActiveProject()
{
    return s_HasProject;
}

const Project& ProjectManager::GetActive()
{
    return s_ActiveProject;
}

const std::vector<ProjectSceneInfo>& ProjectManager::GetScenes()
{
    return s_ActiveProject.scenes;
}

const std::vector<BuildSceneInfo>& ProjectManager::GetBuildScenes()
{
    return s_ActiveProject.buildScenes;
}

bool ProjectManager::CreateScene(const std::string& sceneName, std::filesystem::path* createdScenePath)
{
    if (!s_HasProject)
    {
        return false;
    }

    const std::string sanitizedName = SanitizeSceneName(sceneName);
    std::filesystem::path scenePath = s_ActiveProject.sceneDirectory / (sanitizedName + ".scene");
    int suffix = 1;
    while (std::filesystem::exists(scenePath))
    {
        scenePath = s_ActiveProject.sceneDirectory / (sanitizedName + "_" + std::to_string(suffix++) + ".scene");
    }

    EntityManager entities(1);
    ComponentManager components;
    EntityMeta meta;
    SceneSerializer::RegisterSceneComponentTypes(components);
    SceneSerializer::Save(scenePath.string(), entities, components, meta);

    s_ActiveProject.scenePath = scenePath;
    if (s_ActiveProject.startupScenePath.empty())
    {
        s_ActiveProject.startupScenePath = scenePath;
    }

    RefreshSceneRegistry(s_ActiveProject);
    SaveProjectFile(s_ActiveProject);
    SaveGameConfig(s_ActiveProject);
    SaveProjectSettings(s_ActiveProject);

    if (createdScenePath != nullptr)
    {
        *createdScenePath = scenePath;
    }

    return true;
}

bool ProjectManager::OpenScene(const std::filesystem::path& scenePath)
{
    if (!s_HasProject || scenePath.empty() || !std::filesystem::exists(scenePath))
    {
        return false;
    }

    s_ActiveProject.scenePath = scenePath.is_absolute() ? scenePath : s_ActiveProject.rootPath / scenePath;
    RefreshSceneRegistry(s_ActiveProject);
    SaveProjectFile(s_ActiveProject);
    return true;
}

void ProjectManager::SetStartupScene(const std::filesystem::path& scenePath)
{
    if (!s_HasProject)
    {
        return;
    }

    s_ActiveProject.startupScenePath = scenePath;
    if (const auto* scene = FindSceneByPath(s_ActiveProject, scenePath))
    {
        s_ActiveProject.startupSceneId = scene->id;
    }
    SaveProjectFile(s_ActiveProject);
    SaveGameConfig(s_ActiveProject);
    SaveProjectSettings(s_ActiveProject);
}

void ProjectManager::UpdateBuildSettings(const std::filesystem::path& buildOutputPath,
    const std::string& runtimeIdentifier,
    const std::string& startupSceneId,
    const std::vector<BuildSceneInfo>& buildScenes,
    const BuildProfileSettings& buildProfile)
{
    if (!s_HasProject)
    {
        return;
    }

    if (!buildOutputPath.empty())
    {
        std::filesystem::path confinedOutput;
        if (!ResolveProjectControlledPath(s_ActiveProject.rootPath, buildOutputPath.generic_string(), confinedOutput)) return;
        s_ActiveProject.buildOutputPath = confinedOutput;
    }
    if (!runtimeIdentifier.empty())
    {
        s_ActiveProject.runtimeIdentifier = runtimeIdentifier;
    }
    if (!startupSceneId.empty())
    {
        s_ActiveProject.startupSceneId = startupSceneId;
        for (const auto& scene : s_ActiveProject.scenes)
        {
            if (scene.id == startupSceneId)
            {
                s_ActiveProject.startupScenePath = scene.path;
                break;
            }
        }
    }
    if (!buildScenes.empty())
    {
        s_ActiveProject.buildScenes = buildScenes;
    }
    s_ActiveProject.buildProfile = buildProfile;

    SaveProjectFile(s_ActiveProject);
    SaveGameConfig(s_ActiveProject);
    SaveProjectSettings(s_ActiveProject);
}
