
#include "Editor.h"
#include "Editor/EditorPanelContext.h"
#include <cfloat>
#include <cctype>
#include <chrono>
#include <cmath>
#include <ctime>
#include <cstring>
#include <cstdlib>
#include <string>
#include <algorithm>
#include <iterator>
#include <unordered_set>
#include <filesystem>
#include <fstream>
#include <optional>
#include <vector>
#include <exception>
#include <nlohmann/json.hpp>
#ifdef _WIN32
#define NOMINMAX
#include <Windows.h>
#endif
#include <SDL2/SDL.h>
#include <imgui.h>
#include "ImGuiCompat.h"
#include <imgui_internal.h>
#include "../Engine/AssetDatabase/AssetImporter.h"
#include "../Engine/Components/AudioListenerComponent.h"
#include "../Engine/Components/AudioSourceComponent.h"
#include "../Engine/Components/AnimationComponent.h"
#include "../Engine/Systems/AnimationSystem.h"
#include "../Engine/Components/DialogueComponent.h"
#include "../Engine/Components/EnvironmentComponent.h"
#include "../Engine/Components/HierarchyComponent.h"
#include "../Engine/Components/LightComponent.h"
#include "../Engine/Components/MaterialComponent.h"
#include "../Engine/Components/MeshComponent.h"
#include "../Engine/Components/NavAgentComponent.h"
#include "../Engine/Components/NavWaypointComponent.h"
#include "../Engine/Components/ParticleEffectComponent.h"
#include "../Engine/Components/PopulationComponent.h"
#include "../Engine/Components/PostProcessVolumeComponent.h"
#include "../Engine/Components/RuntimeUIComponent.h"
#include "../Engine/Components/ScenePersistenceComponent.h"
#include "../Engine/Components/StaticSceneComponent.h"
#include "../Engine/Components/TagComponent.h"
#include "../Engine/ImGuizmo.h"
#include "../Engine/PrefabSerializer.h"
#include "../Engine/ProjectContext.h"
#include "../Engine/Rendering/ResourceManager.h"
#include "../Engine/SceneSerializer.h"
#include "../Engine/Serialization/AtomicJsonFile.h"
#include "Editor/Managers/ProjectManager.h"
#include "PrototypeBuilder.h"
#include <sstream>
#include "../Engine/Components/CameraFollowComponent.h"
#include "../Engine/Components/Physics/PhysicsComponent.h"
#include "../Engine/Components/PlayerControllerComponent.h"
#include "../Engine/EditorConsole.h"
#include "../Engine/InputSystem.h"
#include "../Engine/Lighting/LightmapBaker.h"
#include "../Engine/Scripting/ScriptComponent.h"
#include "../Engine/Scripting/VisualScriptRuntime.h"
#include "RuntimeUI/UISystem.h"
#include "../Engine/Systems/NavigationSystem.h"
#include "../Engine/Systems/HierarchySystem.h"
#include "Scripting/ScriptAPI.h"
#include "../Engine/Renderer.h"

#pragma comment(lib, "Comdlg32.lib")


struct ColliderPreset
{
    const char* name;
    Vec3 halfExtents;
    bool isStatic;
};

static ColliderPreset g_ColliderPresets[] =
{
    { "Player", { 0.4f, 0.9f, 0.4f }, false },
    { "Wall",   { 1.0f, 2.0f, 0.5f }, true  },
    { "Floor",  { 50.0f, 0.5f, 50.0f }, true },
    { "Crate",  { 0.5f, 0.5f, 0.5f }, false }
};

static constexpr int kColliderPresetCount =
sizeof(g_ColliderPresets) / sizeof(ColliderPreset);

namespace
{
    constexpr const char* kAssetPayloadModel = "ASSET_MODEL_PATH";
    constexpr const char* kAssetPayloadTexture = "ASSET_TEXTURE_PATH";
    constexpr const char* kAssetPayloadAudio = "ASSET_AUDIO_PATH";
    constexpr const char* kAssetPayloadScript = "ASSET_SCRIPT_PATH";
    constexpr const char* kAssetPayloadPrefab = "ASSET_PREFAB_PATH";
    constexpr const char* kAssetPayloadMaterial = "ASSET_MATERIAL_PATH";
    constexpr const char* kProjectScriptsRelativeDirectory = "Assets/Scripts";
    constexpr const char* kSceneTemplateNames[] = { "Empty", "Main Menu", "Retro PSX Starter" };
    constexpr const char* kRuntimeUIArgTypeNames[] = { "None", "String", "Bool", "Int" };
    constexpr const char* kRuntimeUIButtonArgTypeNames[] = { "String", "Bool", "Int" };
    constexpr const char* kLightTypeNames[] = { "Directional", "Point", "Spot", "Area", "Ambient" };
    constexpr const char* kLightModeNames[] = { "Realtime", "Baked", "Mixed" };
    constexpr const char* kShadowModeNames[] = { "None", "Hard", "Soft" };
    constexpr const char* kBlendModeNames[] = { "Opaque", "Cutout", "Transparent", "Additive", "Overlay" };
    constexpr const char* kToneMappingModeNames[] = { "None", "Reinhard", "Filmic", "ACES" };
    constexpr const char* kScriptLogicModeNames[] = { "Lua", "Visual" };

    struct EntityTemplateInfo
    {
        EditorEntityTemplate type;
        const char* label;
        const char* category;
        const char* description;
    };

    constexpr EntityTemplateInfo kEntityTemplates[] = {
        { EditorEntityTemplate::Cube, "Cube", "Primitives", "Renderable cube with a default material." },
        { EditorEntityTemplate::Sphere, "Sphere", "Primitives", "Renderable sphere with a default material." },
        { EditorEntityTemplate::Plane, "Plane", "Primitives", "Flat ground or wall surface." },
        { EditorEntityTemplate::Capsule, "Capsule", "Primitives", "Capsule primitive for characters or triggers." },
        { EditorEntityTemplate::Player, "Player", "Gameplay", "Player entity with controller, physics, collider, and script slot." },
        { EditorEntityTemplate::Camera, "Camera", "Gameplay", "Scene camera marker with listener-ready transform." },
        { EditorEntityTemplate::Trigger, "Trigger", "Gameplay", "Trigger collider for events and interactions." },
        { EditorEntityTemplate::DirectionalLight, "Directional Light", "Lighting", "Sun-style global light." },
        { EditorEntityTemplate::PointLight, "Point Light", "Lighting", "Omnidirectional local light." },
        { EditorEntityTemplate::SpotLight, "Spot Light", "Lighting", "Cone light with range and spot angle." },
        { EditorEntityTemplate::AreaLight, "Area Light", "Lighting", "Soft rectangular light metadata for baked/mixed lighting." },
        { EditorEntityTemplate::AmbientLight, "Ambient Light", "Lighting", "Ambient light entity for global fill." },
        { EditorEntityTemplate::AudioSource, "Audio Source", "Audio", "Spatial or 2D sound emitter." },
        { EditorEntityTemplate::ParticleEffect, "Particle Effect", "VFX", "Looping particle/effect component with preview controls." },
        { EditorEntityTemplate::PostProcessVolume, "Post Process Volume", "Volumes", "Global or local visual override volume." },
        { EditorEntityTemplate::LocalFogVolume, "Local Fog Volume", "Volumes", "Fog volume metadata backed by post-process/environment settings." },
        { EditorEntityTemplate::Sky, "Sky", "Environment", "Environment entity with sky, fog, exposure, and GI settings." },
        { EditorEntityTemplate::ReflectionProbe, "Reflection Probe", "Environment", "Probe placeholder for future reflection capture support." }
    };

    std::string EditorToLowerCopy(std::string value)
    {
        std::transform(value.begin(), value.end(), value.begin(), [](const unsigned char ch) {
            return static_cast<char>(std::tolower(ch));
            });
        return value;
    }

    const EntityTemplateInfo* FindTemplateInfo(const EditorEntityTemplate type)
    {
        for (const EntityTemplateInfo& info : kEntityTemplates)
        {
            if (info.type == type)
            {
                return &info;
            }
        }

        return nullptr;
    }

    bool LoadMaterialAsset(const std::string& materialPath, MaterialComponent& material, std::string& errorOut)
    {
        const std::filesystem::path resolvedPath = ProjectContext::ResolveAssetPath(materialPath);
        std::ifstream file(resolvedPath);
        if (!file.is_open())
        {
            errorOut = "Could not open material asset: " + materialPath;
            return false;
        }

        nlohmann::json root = nlohmann::json::parse(file, nullptr, false);
        if (root.is_discarded() || !root.is_object())
        {
            errorOut = "Invalid material asset JSON: " + materialPath;
            return false;
        }

        auto readVec3 = [](const nlohmann::json& object, const char* key, const glm::vec3& fallback)
            {
                if (!object.contains(key) || !object[key].is_array() || object[key].size() < 3)
                {
                    return fallback;
                }
                return glm::vec3(object[key][0], object[key][1], object[key][2]);
            };

        auto readVec2 = [](const nlohmann::json& object, const char* key, const glm::vec2& fallback)
            {
                if (!object.contains(key) || !object[key].is_array() || object[key].size() < 2)
                {
                    return fallback;
                }
                return glm::vec2(object[key][0], object[key][1]);
            };

        material.albedo = readVec3(root, "albedo", material.albedo);
        material.tint = readVec3(root, "tint", material.tint);
        material.tiling = readVec2(root, "tiling", material.tiling);
        material.offset = readVec2(root, "offset", material.offset);
        material.albedoTexture = root.value("albedoTexture", material.albedoTexture);
        material.normalTexture = root.value("normalTexture", material.normalTexture);
        material.roughnessTexture = root.value("roughnessTexture", material.roughnessTexture);
        material.metallicTexture = root.value("metallicTexture", material.metallicTexture);
        material.ambientOcclusionTexture = root.value("ambientOcclusionTexture", material.ambientOcclusionTexture);
        material.emissionTexture = root.value("emissionTexture", material.emissionTexture);
        material.heightTexture = root.value("heightTexture", material.heightTexture);
        material.useTexture = !material.albedoTexture.empty();
        material.useNormalMap = !material.normalTexture.empty();
        material.useRoughnessMap = !material.roughnessTexture.empty();
        material.useMetallicMap = !material.metallicTexture.empty();
        material.useAmbientOcclusionMap = !material.ambientOcclusionTexture.empty();
        material.useEmissionMap = !material.emissionTexture.empty();
        material.useHeightMap = !material.heightTexture.empty();
        material.roughness = root.value("roughness", material.roughness);
        material.metallic = root.value("metallic", material.metallic);
        material.ambientOcclusion = root.value("ambientOcclusion", material.ambientOcclusion);
        material.emissionStrength = root.value("emissionStrength", material.emissionStrength);
        material.opacity = root.value("opacity", material.opacity);
        material.blendMode = static_cast<MaterialBlendMode>(root.value("blendMode", static_cast<int>(material.blendMode)));
        material.twoSided = root.value("twoSided", material.twoSided);
        return true;
    }

    void DrawMutedWrapped(const char* text)
    {
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        ImGui::TextWrapped("%s", text);
        ImGui::PopStyleColor();
    }

    void DrawStatusPill(const char* label, const ImVec4& color)
    {
        ImGui::PushStyleColor(ImGuiCol_Text, color);
        ImGui::TextUnformatted(label);
        ImGui::PopStyleColor();
    }

    void DrawInfoBox(const char* id, const char* title, const char* body, const ImVec4& accent)
    {
        ImGui::PushID(id);
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImGui::GetStyleColorVec4(ImGuiCol_FrameBg));
        ImGui::BeginChild("box", ImVec2(0.0f, 86.0f), true);
        DrawStatusPill(title, accent);
        ImGui::Separator();
        DrawMutedWrapped(body);
        ImGui::EndChild();
        ImGui::PopStyleColor();
        ImGui::PopID();
    }

    void SameLineIfRoom(const float expectedWidth);

    glm::vec3 ColorTemperatureToRgb(float kelvin)
    {
        kelvin = glm::clamp(kelvin, 1000.0f, 12000.0f) / 100.0f;
        glm::vec3 color{ 1.0f };

        if (kelvin <= 66.0f)
        {
            color.r = 1.0f;
            color.g = glm::clamp((99.4708025861f * std::log(kelvin) - 161.1195681661f) / 255.0f, 0.0f, 1.0f);
            color.b = kelvin <= 19.0f
                ? 0.0f
                : glm::clamp((138.5177312231f * std::log(kelvin - 10.0f) - 305.0447927307f) / 255.0f, 0.0f, 1.0f);
        }
        else
        {
            color.r = glm::clamp((329.698727446f * std::pow(kelvin - 60.0f, -0.1332047592f)) / 255.0f, 0.0f, 1.0f);
            color.g = glm::clamp((288.1221695283f * std::pow(kelvin - 60.0f, -0.0755148492f)) / 255.0f, 0.0f, 1.0f);
            color.b = 1.0f;
        }

        return color;
    }

    void DrawLightColorControls(LightComponent& light)
    {
        ImGui::SeparatorText("Color");
        ImGui::ColorEdit3(
            "RGB",
            &light.color.x,
            ImGuiColorEditFlags_DisplayRGB |
            ImGuiColorEditFlags_Float |
            ImGuiColorEditFlags_PickerHueWheel);

        ImGui::SameLine();
        if (ImGui::ColorButton("Open Light Color Picker", ImVec4(light.color.x, light.color.y, light.color.z, 1.0f),
            ImGuiColorEditFlags_NoTooltip, ImVec2(34.0f, 24.0f)))
        {
            ImGui::OpenPopup("LightColorPicker");
        }
        if (ImGui::BeginPopup("LightColorPicker"))
        {
            ImGui::TextUnformatted("Light Color");
            ImGui::ColorPicker3(
                "##LightColorWheel",
                &light.color.x,
                ImGuiColorEditFlags_PickerHueWheel |
                ImGuiColorEditFlags_DisplayRGB |
                ImGuiColorEditFlags_Float);
            ImGui::EndPopup();
        }

        static float kelvin = 4500.0f;
        ImGui::DragFloat("Temperature", &kelvin, 50.0f, 1000.0f, 12000.0f, "%.0f K");
        SameLineIfRoom(170.0f);
        if (ImGui::Button("Apply Kelvin", ImVec2(120.0f, 0.0f)))
        {
            light.color = ColorTemperatureToRgb(kelvin);
        }

        struct LightColorPreset
        {
            const char* label;
            glm::vec3 color;
        };

        static const LightColorPreset presets[] = {
            { "Warm", { 1.0f, 0.72f, 0.42f } },
            { "Neutral", { 1.0f, 0.96f, 0.88f } },
            { "Cool", { 0.62f, 0.78f, 1.0f } },
            { "Sodium", { 1.0f, 0.48f, 0.12f } },
            { "Neon Blue", { 0.18f, 0.46f, 1.0f } },
            { "Warning Red", { 1.0f, 0.12f, 0.08f } }
        };

        ImGui::TextDisabled("Presets");
        for (int index = 0; index < IM_ARRAYSIZE(presets); ++index)
        {
            ImGui::PushID(index);
            if (index > 0)
            {
                SameLineIfRoom(112.0f);
            }
            ImGui::ColorButton("##presetSwatch", ImVec4(presets[index].color.x, presets[index].color.y, presets[index].color.z, 1.0f),
                ImGuiColorEditFlags_NoTooltip, ImVec2(18.0f, 18.0f));
            ImGui::SameLine();
            if (ImGui::SmallButton(presets[index].label))
            {
                light.color = presets[index].color;
            }
            ImGui::PopID();
        }

        DrawMutedWrapped("Color affects realtime lighting immediately and is written into baked/mixed lightmap atlas output when you bake.");
    }

    void SameLineIfRoom(const float expectedWidth)
    {
        if (ImGui::GetContentRegionAvail().x > expectedWidth + ImGui::GetStyle().ItemSpacing.x)
        {
            ImGui::SameLine();
        }
    }

    std::string FormatByteSize(const std::uintmax_t bytes)
    {
        std::ostringstream stream;
        stream.setf(std::ios::fixed);
        stream.precision(2);
        stream << (static_cast<double>(bytes) / (1024.0 * 1024.0)) << " MB";
        return stream.str();
    }

    std::string QuoteShellArgument(const std::string& value)
    {
        std::string quoted = "\"";
        for (const char ch : value)
        {
            if (ch == '"')
            {
                quoted += "\\\"";
            }
            else
            {
                quoted += ch;
            }
        }
        quoted += "\"";
        return quoted;
    }

    std::filesystem::path GetEditorExecutableDirectory()
    {
#ifdef _WIN32
        char pathBuffer[MAX_PATH] = {};
        const DWORD length = GetModuleFileNameA(nullptr, pathBuffer, MAX_PATH);
        if (length > 0)
        {
            return std::filesystem::path(pathBuffer).parent_path();
        }
#endif
        return std::filesystem::current_path();
    }

    std::filesystem::path FindRepoTool(const char* toolName)
    {
        const std::vector<std::filesystem::path> starts = {
            std::filesystem::current_path(),
            GetEditorExecutableDirectory()
        };

        for (const std::filesystem::path& start : starts)
        {
            std::filesystem::path cursor = start;
            for (int depth = 0; depth < 8 && !cursor.empty(); ++depth)
            {
                const std::filesystem::path candidate = cursor / "tools" / toolName;
                std::error_code ec;
                if (std::filesystem::exists(candidate, ec) && !ec)
                {
                    return candidate;
                }

                if (cursor == cursor.parent_path())
                {
                    break;
                }
                cursor = cursor.parent_path();
            }
        }

        return {};
    }

    using OnboardingJson = nlohmann::json;

    struct OnboardingStepView
    {
        std::string id;
        std::string title;
        std::string howTo;
        std::string targetPath;
        std::string docs;
        std::string troubleshooting;
        bool completed = false;
        bool targetExists = false;
    };

    struct OnboardingStateView
    {
        std::filesystem::path statePath;
        std::string templateId;
        std::string templateName;
        std::string currentStep;
        std::string error;
        bool fileExists = false;
        bool valid = false;
        bool enabled = false;
        bool hidden = false;
        std::vector<OnboardingStepView> steps;
        std::vector<std::string> tips;
    };

    std::string ReadJsonString(const OnboardingJson& source, const char* key, const std::string& fallback = {})
    {
        const auto it = source.find(key);
        return it != source.end() && it->is_string() ? it->get<std::string>() : fallback;
    }

    bool ReadJsonBool(const OnboardingJson& source, const char* key, const bool fallback = false)
    {
        const auto it = source.find(key);
        return it != source.end() && it->is_boolean() ? it->get<bool>() : fallback;
    }

    std::filesystem::path FindRepoRelativePath(const std::filesystem::path& relativePath)
    {
        if (relativePath.empty())
        {
            return {};
        }

        const std::vector<std::filesystem::path> starts = {
            std::filesystem::current_path(),
            GetEditorExecutableDirectory()
        };

        for (const std::filesystem::path& start : starts)
        {
            std::filesystem::path cursor = start;
            for (int depth = 0; depth < 8 && !cursor.empty(); ++depth)
            {
                const std::filesystem::path candidate = cursor / relativePath;
                std::error_code ec;
                if (std::filesystem::exists(candidate, ec) && !ec)
                {
                    return candidate;
                }

                if (cursor == cursor.parent_path())
                {
                    break;
                }
                cursor = cursor.parent_path();
            }
        }

        return {};
    }

    void OpenRepoRelativePath(const std::string& relativePath)
    {
        const std::filesystem::path path = FindRepoRelativePath(std::filesystem::path(relativePath));
        if (path.empty())
        {
            EditorConsole::Error("[Help] Could not find " + relativePath);
            return;
        }

#ifdef _WIN32
        const std::string pathText = path.string();
        ShellExecuteA(nullptr, "open", pathText.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#else
        (void)path;
#endif
    }

    std::string UtcNowIso8601()
    {
        const auto now = std::chrono::system_clock::now();
        const std::time_t time = std::chrono::system_clock::to_time_t(now);
        std::tm utc{};
#ifdef _WIN32
        gmtime_s(&utc, &time);
#else
        gmtime_r(&time, &utc);
#endif
        char buffer[32] = {};
        std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%SZ", &utc);
        return buffer;
    }

    OnboardingStateView LoadOnboardingState(const Project& project)
    {
        OnboardingStateView state;
        state.statePath = project.rootPath / "Config" / "onboarding.json";

        std::error_code ec;
        state.fileExists = std::filesystem::exists(state.statePath, ec) && !ec;
        if (!state.fileExists)
        {
            return state;
        }

        std::ifstream file(state.statePath);
        if (!file.is_open())
        {
            state.error = "Could not open onboarding state.";
            return state;
        }

        OnboardingJson root = OnboardingJson::parse(file, nullptr, false);
        if (root.is_discarded() || !root.is_object())
        {
            state.error = "Onboarding state is not valid JSON.";
            return state;
        }

        state.valid = true;
        state.templateId = ReadJsonString(root, "templateId", project.templateId);
        state.templateName = ReadJsonString(root, "templateName", state.templateId.empty() ? "Project Template" : state.templateId);
        state.currentStep = ReadJsonString(root, "currentStep");
        state.enabled = ReadJsonBool(root, "enabled", project.onboardingEnabled);
        state.hidden = ReadJsonBool(root, "hidden", false);

        const auto checklistIt = root.find("checklist");
        if (checklistIt != root.end() && checklistIt->is_array())
        {
            for (const OnboardingJson& item : *checklistIt)
            {
                if (!item.is_object())
                {
                    continue;
                }

                OnboardingStepView step;
                step.id = ReadJsonString(item, "id");
                step.title = ReadJsonString(item, "title", step.id.empty() ? "Onboarding Step" : step.id);
                step.howTo = ReadJsonString(item, "howTo");
                step.targetPath = ReadJsonString(item, "targetPath");
                step.docs = ReadJsonString(item, "docs");
                step.troubleshooting = ReadJsonString(item, "troubleshooting");
                step.completed = ReadJsonBool(item, "completed", false);

                if (!step.targetPath.empty())
                {
                    std::error_code targetEc;
                    step.targetExists = std::filesystem::exists(project.rootPath / std::filesystem::path(step.targetPath), targetEc) && !targetEc;
                }

                state.steps.push_back(step);
            }
        }

        const auto tipsIt = root.find("tips");
        if (tipsIt != root.end() && tipsIt->is_array())
        {
            for (const OnboardingJson& tip : *tipsIt)
            {
                if (tip.is_string())
                {
                    state.tips.push_back(tip.get<std::string>());
                }
            }
        }

        return state;
    }

    bool SaveOnboardingState(const std::filesystem::path& statePath, OnboardingJson root)
    {
        std::ofstream file(statePath);
        if (!file.is_open())
        {
            return false;
        }

        file << root.dump(4);
        return true;
    }

    bool UpdateOnboardingStepCompletion(const std::filesystem::path& statePath, const std::string& stepId, const bool completed)
    {
        std::ifstream file(statePath);
        if (!file.is_open())
        {
            return false;
        }

        OnboardingJson root = OnboardingJson::parse(file, nullptr, false);
        if (root.is_discarded() || !root.is_object())
        {
            return false;
        }

        auto checklistIt = root.find("checklist");
        if (checklistIt == root.end() || !checklistIt->is_array())
        {
            return false;
        }

        bool updated = false;
        for (OnboardingJson& item : *checklistIt)
        {
            if (!item.is_object() || ReadJsonString(item, "id") != stepId)
            {
                continue;
            }

            item["completed"] = completed;
            item["completedAtUtc"] = completed ? UtcNowIso8601() : "";
            updated = true;
            break;
        }

        if (!updated)
        {
            return false;
        }

        std::string nextStep;
        for (const OnboardingJson& item : *checklistIt)
        {
            if (!item.is_object() || ReadJsonBool(item, "completed", false))
            {
                continue;
            }

            nextStep = ReadJsonString(item, "id");
            break;
        }
        root["currentStep"] = nextStep;

        return SaveOnboardingState(statePath, root);
    }

    bool SetOnboardingHidden(const std::filesystem::path& statePath, const bool hidden)
    {
        std::ifstream file(statePath);
        if (!file.is_open())
        {
            return false;
        }

        OnboardingJson root = OnboardingJson::parse(file, nullptr, false);
        if (root.is_discarded() || !root.is_object())
        {
            return false;
        }

        root["hidden"] = hidden;
        root["enabled"] = true;
        return SaveOnboardingState(statePath, root);
    }

    bool ResetOnboardingProgress(const std::filesystem::path& statePath)
    {
        std::ifstream file(statePath);
        if (!file.is_open())
        {
            return false;
        }

        OnboardingJson root = OnboardingJson::parse(file, nullptr, false);
        if (root.is_discarded() || !root.is_object())
        {
            return false;
        }

        auto checklistIt = root.find("checklist");
        if (checklistIt != root.end() && checklistIt->is_array())
        {
            std::string firstStep;
            for (OnboardingJson& item : *checklistIt)
            {
                if (!item.is_object())
                {
                    continue;
                }

                if (firstStep.empty())
                {
                    firstStep = ReadJsonString(item, "id");
                }
                item["completed"] = false;
                item["completedAtUtc"] = "";
            }
            root["currentStep"] = firstStep;
        }

        root["hidden"] = false;
        root["enabled"] = true;
        return SaveOnboardingState(statePath, root);
    }

    bool ShouldAutoOpenOnboarding(const Project& project)
    {
        const OnboardingStateView state = LoadOnboardingState(project);
        return state.fileExists && state.valid && state.enabled && !state.hidden && !state.steps.empty();
    }

    struct LuaDiscoveredFunction
    {
        std::string name;
        std::string argumentName;
        bool supportsButtonBinding = false;
        bool requiresArgument = false;
    };

    std::string TrimCopy(std::string value)
    {
        const auto notWhitespace = [](unsigned char character)
        {
            return !std::isspace(character);
        };

        value.erase(value.begin(), std::find_if(value.begin(), value.end(), notWhitespace));
        value.erase(std::find_if(value.rbegin(), value.rend(), notWhitespace).base(), value.end());
        return value;
    }

    std::vector<std::string> SplitLuaParameters(const std::string& parameterList)
    {
        std::vector<std::string> parameters;
        std::size_t start = 0;
        while (start <= parameterList.size())
        {
            const std::size_t comma = parameterList.find(',', start);
            const std::string token = comma == std::string::npos
                ? parameterList.substr(start)
                : parameterList.substr(start, comma - start);
            const std::string trimmed = TrimCopy(token);
            if (!trimmed.empty())
            {
                parameters.push_back(trimmed);
            }

            if (comma == std::string::npos)
            {
                break;
            }

            start = comma + 1;
        }

        return parameters;
    }

    std::vector<LuaDiscoveredFunction> DiscoverLuaFunctionsForButtons(const std::filesystem::path& scriptPath)
    {
        std::vector<LuaDiscoveredFunction> functions;
        if (scriptPath.empty() || !std::filesystem::exists(scriptPath))
        {
            return functions;
        }

        std::ifstream file(scriptPath);
        if (!file.is_open())
        {
            return functions;
        }

        std::unordered_set<std::string> seenNames;
        std::string line;
        while (std::getline(file, line))
        {
            const std::size_t commentPos = line.find("--");
            const std::string uncommented = TrimCopy(line.substr(0, commentPos));
            constexpr const char* functionPrefix = "function ";
            if (uncommented.rfind(functionPrefix, 0) != 0)
            {
                continue;
            }

            const std::string declaration = uncommented.substr(std::char_traits<char>::length(functionPrefix));
            const std::size_t openParen = declaration.find('(');
            const std::size_t closeParen = declaration.find(')', openParen == std::string::npos ? 0 : openParen + 1);
            if (openParen == std::string::npos || closeParen == std::string::npos || closeParen <= openParen)
            {
                continue;
            }

            const std::string functionName = TrimCopy(declaration.substr(0, openParen));
            if (functionName.empty() ||
                functionName.find('.') != std::string::npos ||
                functionName.find(':') != std::string::npos ||
                seenNames.find(functionName) != seenNames.end())
            {
                continue;
            }

            std::vector<std::string> parameters = SplitLuaParameters(
                declaration.substr(openParen + 1, closeParen - openParen - 1));
            if (!parameters.empty() && parameters.front() == "self")
            {
                parameters.erase(parameters.begin());
            }

            LuaDiscoveredFunction function;
            function.name = functionName;
            function.requiresArgument = parameters.size() == 1;
            function.argumentName = function.requiresArgument ? parameters.front() : "";
            function.supportsButtonBinding = parameters.size() <= 1;
            if (!function.supportsButtonBinding)
            {
                continue;
            }

            seenNames.insert(function.name);
            functions.push_back(function);
        }

        return functions;
    }

    std::filesystem::path GetProjectScriptsDirectory(const Project& project)
    {
        return project.rootPath / "Assets" / "Scripts";
    }

    std::string BuildProjectLuaScriptPath(const std::string& scriptName)
    {
        return (std::filesystem::path(kProjectScriptsRelativeDirectory) / (scriptName + ".lua")).generic_string();
    }

    void CopyLegacyProjectScriptsIfNeeded(const Project& project)
    {
        const std::filesystem::path legacyScriptsDir = project.rootPath / "Scripts";
        std::error_code ec;
        if (!std::filesystem::exists(legacyScriptsDir, ec))
        {
            return;
        }

        const std::filesystem::path scriptsDir = GetProjectScriptsDirectory(project);
        std::filesystem::create_directories(scriptsDir, ec);
        ec.clear();

        for (const auto& entry : std::filesystem::directory_iterator(legacyScriptsDir, ec))
        {
            if (ec || !entry.is_regular_file() || entry.path().extension() != ".lua")
            {
                continue;
            }

            const std::filesystem::path destination = scriptsDir / entry.path().filename();
            if (std::filesystem::exists(destination, ec))
            {
                ec.clear();
                continue;
            }

            std::filesystem::copy_file(entry.path(), destination, std::filesystem::copy_options::none, ec);
            ec.clear();
        }
    }

    std::filesystem::path ResolveProjectScriptPath(const std::string& scriptPath)
    {
        if (scriptPath.empty() || !ProjectManager::HasActiveProject())
        {
            return {};
        }

        return ProjectContext::ResolveAssetPath(scriptPath).lexically_normal();
    }

    const LuaDiscoveredFunction* FindLuaFunction(
        const std::vector<LuaDiscoveredFunction>& functions,
        const std::string& functionName)
    {
        for (const auto& function : functions)
        {
            if (function.name == functionName)
            {
                return &function;
            }
        }

        return nullptr;
    }

    const char* GetPayloadType(const AssetType type)
    {
        switch (type)
        {
        case AssetType::Model:
            return kAssetPayloadModel;
        case AssetType::Texture:
            return kAssetPayloadTexture;
        case AssetType::Audio:
            return kAssetPayloadAudio;
        case AssetType::Script:
            return kAssetPayloadScript;
        case AssetType::Prefab:
            return kAssetPayloadPrefab;
        case AssetType::Material:
            return kAssetPayloadMaterial;
        default:
            return nullptr;
        }
    }

    template<typename T>
    void RemoveComponentIfPresent(ComponentManager& components, const Entity entity)
    {
        if (components.HasComponent<T>(entity))
        {
            components.RemoveComponent<T>(entity);
        }
    }

    void RemoveKnownComponents(ComponentManager& components, const Entity entity)
    {
        RemoveComponentIfPresent<TransformComponent>(components, entity);
        RemoveComponentIfPresent<MeshComponent>(components, entity);
        RemoveComponentIfPresent<MaterialComponent>(components, entity);
        RemoveComponentIfPresent<LightComponent>(components, entity);
        RemoveComponentIfPresent<StaticSceneComponent>(components, entity);
        RemoveComponentIfPresent<EnvironmentComponent>(components, entity);
        RemoveComponentIfPresent<PostProcessVolumeComponent>(components, entity);
        RemoveComponentIfPresent<ParticleEffectComponent>(components, entity);
        RemoveComponentIfPresent<ScenePersistenceComponent>(components, entity);
        RemoveComponentIfPresent<TagComponent>(components, entity);
        RemoveComponentIfPresent<AnimationComponent>(components, entity);
        RemoveComponentIfPresent<PhysicsComponent>(components, entity);
        RemoveComponentIfPresent<ColliderComponent>(components, entity);
        RemoveComponentIfPresent<NavAgentComponent>(components, entity);
        RemoveComponentIfPresent<NavWaypointComponent>(components, entity);
        RemoveComponentIfPresent<PopulationComponent>(components, entity);
        RemoveComponentIfPresent<RuntimeUIComponent>(components, entity);
        RemoveComponentIfPresent<ScriptComponent>(components, entity);
        RemoveComponentIfPresent<DialogueComponent>(components, entity);
        RemoveComponentIfPresent<AudioSourceComponent>(components, entity);
        RemoveComponentIfPresent<AudioListenerComponent>(components, entity);
        RemoveComponentIfPresent<PlayerControllerComponent>(components, entity);
        RemoveComponentIfPresent<CameraFollowComponent>(components, entity);
    }

    template<typename T>
    void CloneComponentIfPresent(ComponentManager& components, const Entity source, const Entity dest)
    {
        if (components.HasComponent<T>(source))
        {
            components.AddComponent(dest, components.GetComponent<T>(source));
        }
    }

    void CloneKnownComponents(ComponentManager& components, const Entity source, const Entity dest)
    {
        CloneComponentIfPresent<TransformComponent>(components, source, dest);
        CloneComponentIfPresent<MeshComponent>(components, source, dest);
        CloneComponentIfPresent<MaterialComponent>(components, source, dest);
        CloneComponentIfPresent<LightComponent>(components, source, dest);
        CloneComponentIfPresent<StaticSceneComponent>(components, source, dest);
        CloneComponentIfPresent<EnvironmentComponent>(components, source, dest);
        CloneComponentIfPresent<PostProcessVolumeComponent>(components, source, dest);
        CloneComponentIfPresent<ParticleEffectComponent>(components, source, dest);
        CloneComponentIfPresent<ScenePersistenceComponent>(components, source, dest);
        CloneComponentIfPresent<TagComponent>(components, source, dest);
        CloneComponentIfPresent<AnimationComponent>(components, source, dest);
        CloneComponentIfPresent<PhysicsComponent>(components, source, dest);
        CloneComponentIfPresent<ColliderComponent>(components, source, dest);
        CloneComponentIfPresent<NavAgentComponent>(components, source, dest);
        CloneComponentIfPresent<NavWaypointComponent>(components, source, dest);
        CloneComponentIfPresent<PopulationComponent>(components, source, dest);
        CloneComponentIfPresent<RuntimeUIComponent>(components, source, dest);
        CloneComponentIfPresent<ScriptComponent>(components, source, dest);
        CloneComponentIfPresent<DialogueComponent>(components, source, dest);
        CloneComponentIfPresent<AudioSourceComponent>(components, source, dest);
        CloneComponentIfPresent<AudioListenerComponent>(components, source, dest);
        CloneComponentIfPresent<PlayerControllerComponent>(components, source, dest);
        CloneComponentIfPresent<CameraFollowComponent>(components, source, dest);
    }

    std::string BuildMainMenuControllerScript()
    {
        return
            "-- Auto-generated Main Menu controller\n"
            "function OnPlayButtonClicked(self, target)\n"
            "    local targetType = type(target)\n"
            "    if targetType == \"number\" then\n"
            "        Scene.LoadByBuildIndex(target)\n"
            "        return\n"
            "    end\n"
            "    if targetType == \"string\" and target ~= \"\" then\n"
            "        Scene.LoadByName(target)\n"
            "        return\n"
            "    end\n"
            "    print(\"Main Menu button has no valid target configured.\")\n"
            "end\n";
    }

    std::string BuildRetroStarterInteractableScript()
    {
        return
            "-- Auto-generated Retro PSX starter interactable\n"
            "local used = false\n\n"
            "function OnStart(self)\n"
            "    used = Save.GetBool(\"starter_interactable_used\", false)\n"
            "end\n\n"
            "function OnUpdate(self, dt)\n"
            "    Transform.Rotate(self, 0, 35 * dt, 0)\n"
            "    if used then\n"
            "        return\n"
            "    end\n"
            "    if Input.Pressed(\"Interact\") then\n"
            "        used = true\n"
            "        Save.SetBool(\"starter_interactable_used\", true)\n"
            "        Save.WriteSlot(\"slot1\")\n"
            "        print(\"Interactable saved progress to slot1\")\n"
            "    end\n"
            "end\n";
    }
}

static std::string GetLuaTemplateText(
    ScriptTemplate type,
    const std::string& scriptName)
{
    switch (type)
    {
    case ScriptTemplate::PlayerMovement:
        return
            "-- " + scriptName + ".lua\n"
            "-- Player movement example using project input actions\n\n"
            "local speed = 4.5\n\n"
            "function OnStart(self)\n"
            "    print(\"Player started\")\n"
            "end\n\n"
            "function OnUpdate(self, dt)\n"
            "    local x = Input.MoveRight()\n"
            "    local z = Input.MoveForward()\n"
            "    if x ~= 0 or z ~= 0 then\n"
            "        Transform.Translate(self, x * speed * dt, 0, z * speed * dt)\n"
            "    end\n"
            "    if Input.JumpPressed() and Entity.HasComponent(self, \"Physics\") then\n"
            "        Physics.AddImpulse(self, 0, 4, 0)\n"
            "    end\n"
            "end\n\n"
            "function OnDestroy(self)\n"
            "end\n";

    case ScriptTemplate::CameraFollow:
        return
            "-- " + scriptName + ".lua\n"
            "-- Camera follow example\n\n"
            "local followSpeed = 3.0\n\n"
            "function OnStart(self)\n"
            "    print(\"Camera follow active\")\n"
            "end\n\n"
            "function OnUpdate(self, dt)\n"
            "    Transform.Translate(self, 0, 0, followSpeed * dt)\n"
            "end\n";

    case ScriptTemplate::SimpleAI:
        return
            "-- " + scriptName + ".lua\n"
            "-- Simple AI patrol\n\n"
            "local speed = 2.0\n"
            "local direction = 1\n"
            "local limit = 5.0\n"
            "local traveled = 0.0\n\n"
            "function OnUpdate(self, dt)\n"
            "    local move = direction * speed * dt\n"
            "    Transform.Translate(self, move, 0, 0)\n\n"
            "    traveled = traveled + math.abs(move)\n"
            "    if traveled > limit then\n"
            "        direction = -direction\n"
            "        traveled = 0.0\n"
            "    end\n"
            "end\n";

    case ScriptTemplate::Rotator:
        return
            "-- " + scriptName + ".lua\n"
            "-- Rotating object example\n\n"
            "local rotationSpeed = 45.0\n\n"
            "function OnUpdate(self, dt)\n"
            "    Transform.Rotate(self, 0, rotationSpeed * dt, 0)\n"
            "end\n";

    case ScriptTemplate::BasicMover:
        return
            "-- " + scriptName + ".lua\n"
            "-- Basic mover using Transform.Translate\n\n"
            "local speed = 2.5\n\n"
            "function OnUpdate(self, dt)\n"
            "    Transform.Translate(self, speed * dt, 0, 0)\n"
            "end\n";

    case ScriptTemplate::TriggerInteractable:
        return
            "-- " + scriptName + ".lua\n"
            "-- Trigger/interactable example\n\n"
            "local playerInside = false\n"
            "local used = false\n\n"
            "function OnStart(self)\n"
            "    print(\"Interactable ready\")\n"
            "end\n\n"
            "function OnTriggerEnter(self, other)\n"
            "    if Entity.GetTag(other) == \"Player\" then\n"
            "        playerInside = true\n"
            "        print(\"Press Interact\")\n"
            "    end\n"
            "end\n\n"
            "function OnTriggerExit(self, other)\n"
            "    if Entity.GetTag(other) == \"Player\" then\n"
            "        playerInside = false\n"
            "    end\n"
            "end\n\n"
            "function OnUpdate(self, dt)\n"
            "    if used or not playerInside then\n"
            "        return\n"
            "    end\n\n"
            "    if Input.Pressed(\"Interact\") then\n"
            "        used = true\n"
            "        print(\"Interaction triggered by player\")\n"
            "    end\n"
            "end\n";

    case ScriptTemplate::AudioTrigger:
        return
            "-- " + scriptName + ".lua\n"
            "-- Plays an audio source when Jump is pressed\n\n"
            "function OnUpdate(self, dt)\n"
            "    if Input.JumpPressed() then\n"
            "        Audio.Play(self)\n"
            "    end\n"
            "end\n";

    case ScriptTemplate::LightPulse:
        return
            "-- " + scriptName + ".lua\n"
            "-- Pulses a light intensity over time\n\n"
            "local time = 0.0\n\n"
            "function OnUpdate(self, dt)\n"
            "    time = time + dt\n"
            "    local intensity = 1.0 + math.sin(time * 3.0) * 0.5\n"
            "    Light.SetIntensity(self, intensity)\n"
            "end\n";

    case ScriptTemplate::SimplePickup:
        return
            "-- " + scriptName + ".lua\n"
            "-- Simple pickup behaviour\n\n"
            "local spinSpeed = 90.0\n\n"
            "function OnUpdate(self, dt)\n"
            "    Transform.Rotate(self, 0, spinSpeed * dt, 0)\n\n"
            "    if Input.Pressed(\"Jump\") then\n"
            "        Audio.PlayOneShot(\"Assets/Audio/pickup.wav\")\n"
            "        Entity.Destroy(self)\n"
            "    end\n"
            "end\n";

    case ScriptTemplate::RuntimeUIPrompt:
        return
            "-- " + scriptName + ".lua\n"
            "-- Runtime UI prompt and button callback example\n\n"
            "local visible = true\n\n"
            "function OnStart(self)\n"
            "    print(\"UI prompt script ready\")\n"
            "end\n\n"
            "function OnUpdate(self, dt)\n"
            "    if Input.Pressed(\"Interact\") then\n"
            "        visible = not visible\n"
            "        print(visible and \"Prompt visible\" or \"Prompt hidden\")\n"
            "    end\n"
            "end\n\n"
            "function OnPlayButtonClicked(self, buildIndex)\n"
            "    Scene.LoadByBuildIndex(buildIndex or 0)\n"
            "end\n";

    case ScriptTemplate::SaveLoadPoint:
        return
            "-- " + scriptName + ".lua\n"
            "-- Save/load checkpoint example\n\n"
            "local slot = \"slot1\"\n"
            "local saveCount = 0\n\n"
            "function OnStart(self)\n"
            "    Save.LoadSlot(slot)\n"
            "    saveCount = Save.GetNumber(\"save_count\", 0)\n"
            "    print(\"Loaded save_count=\" .. tostring(saveCount))\n"
            "end\n\n"
            "function OnUpdate(self, dt)\n"
            "    Transform.Rotate(self, 0, 45 * dt, 0)\n"
            "    if Input.Pressed(\"Interact\") then\n"
            "        saveCount = saveCount + 1\n"
            "        Save.SetNumber(\"save_count\", saveCount)\n"
            "        Save.SetString(\"last_checkpoint\", \"" + scriptName + "\")\n"
            "        if Save.WriteSlot(slot) then\n"
            "            print(\"Saved checkpoint to \" .. slot)\n"
            "        end\n"
            "    end\n"
            "end\n";

    case ScriptTemplate::Empty:
    default:
        return
            "-- " + scriptName + ".lua\n"
            "-- Docs: https://www.lua.org/manual/5.4/\n\n"
            "function OnStart(self)\n"
            "end\n\n"
            "function OnUpdate(self, dt)\n"
            "end\n\n"
            "function OnDestroy(self)\n"
            "end\n";
    }
}

static bool RayIntersectsAABB(const glm::vec3& rayOrigin,
    const glm::vec3& rayDir,
    const glm::vec3& aabbMin,
    const glm::vec3& aabbMax,
    float& tOut)
{
    float tmin = (aabbMin.x - rayOrigin.x) / rayDir.x;
    float tmax = (aabbMax.x - rayOrigin.x) / rayDir.x;
    if (tmin > tmax) std::swap(tmin, tmax);

    float tymin = (aabbMin.y - rayOrigin.y) / rayDir.y;
    float tymax = (aabbMax.y - rayOrigin.y) / rayDir.y;
    if (tymin > tymax) std::swap(tymin, tymax);

    if ((tmin > tymax) || (tymin > tmax)) return false;
    if (tymin > tmin) tmin = tymin;
    if (tymax < tmax) tmax = tymax;

    float tzmin = (aabbMin.z - rayOrigin.z) / rayDir.z;
    float tzmax = (aabbMax.z - rayOrigin.z) / rayDir.z;
    if (tzmin > tzmax) std::swap(tzmin, tzmax);

    if ((tmin > tzmax) || (tzmin > tmax)) return false;
    if (tzmin > tmin) tmin = tzmin;
    tOut = tmin;

    return true;
}


static bool IsValidLuaScriptName(const std::string& name)
{
    if (name.empty())
        return false;

    for (char c : name)
    {
        if (!isalnum(c) && c != '_' && c != '-')
            return false;
    }

    return true;
}

static void InsertTextAtEnd(OpenScript& script, const std::string& text)
{
    // Ensure newline separation
    if (!script.contents.empty() &&
        script.contents.back() != '\n')
    {
        script.contents += "\n";
    }

    script.contents += text;
    script.contents += "\n";

    // Rebuild buffer
    script.buffer.resize(script.contents.size() + 1024);
    memcpy(script.buffer.data(), script.contents.c_str(), script.contents.size());
    script.buffer[script.contents.size()] = '\0';

    script.dirty = true;
}

static std::string ReadFileText(const std::string& path)
{
    std::ifstream file(path);
    if (!file.is_open())
        return "";

    std::stringstream ss;
    ss << file.rdbuf();
    return ss.str();
}

static void WriteFileText(const std::string& path, const std::string& text)
{
    std::ofstream file(path);
    if (file.is_open())
        file << text;
}

static std::vector<std::string> GetProjectLuaScripts()
{
    std::vector<std::string> scripts;

    if (!ProjectManager::HasActiveProject())
        return scripts;

    const auto& project = ProjectManager::GetActive();
    CopyLegacyProjectScriptsIfNeeded(project);

    std::filesystem::path scriptsDir = GetProjectScriptsDirectory(project);

    if (!std::filesystem::exists(scriptsDir))
        return scripts;

    std::error_code ec;
    for (auto& entry : std::filesystem::directory_iterator(scriptsDir, ec))
    {
        if (!ec && entry.is_regular_file() && entry.path().extension() == ".lua")
        {
            scripts.push_back(ProjectContext::ToProjectRelativeString(entry.path()));
        }
    }

    std::sort(scripts.begin(), scripts.end());
    return scripts;
}



Editor::Editor(EntityManager* entities,
    ComponentManager* components,
    Renderer* renderer,
    Camera* camera,
    StreamingManager* streamer,
    ScriptSystem* scriptSystem,
    InputSystem* inputSystem)
    : entityMgr(entities)
    , compMgr(components)
    , renderer(renderer)
    , camera(camera)
    , streamer(streamer)
    , scriptSystem(scriptSystem)
    , inputSystem(inputSystem)
{
    InitializeEditorCommands();
    InitializeEditorPanels();
}

Editor::~Editor()
{
    if (sceneDirty)
    {
        WriteRecoverySnapshot("editor shutdown");
    }
    StopAudioPreview();
}

bool Editor::LoadActiveProjectScene()
{
    if (!ProjectManager::HasActiveProject())
    {
        return false;
    }

    entityMgr->Clear();
    compMgr->Clear();
    meta.Clear();
    workspace.Clear();
    selectedEntity = {};
    renamingEntity = {};

    SceneSerializer::Load(ProjectManager::GetActive().scenePath.string(), *entityMgr, *compMgr, meta);
    EnsureDefaultDirectionalLight();
    SanitizeSelection();
    ResetSceneHistory("Scene loaded");
    const auto& loadedProject = ProjectManager::GetActive();
    const std::filesystem::path recoveryManifest = loadedProject.rootPath / ".mini" / "recovery" / "recovery_manifest.json";
    std::ifstream recoveryInput(recoveryManifest, std::ios::binary);
    if (recoveryInput.is_open())
    {
        const nlohmann::json recoveryJson = nlohmann::json::parse(recoveryInput, nullptr, false);
        const auto recovery = MiniEngine::RecoveryOffer::FromJson(recoveryJson);
        if (recovery && recovery.Value().projectId == loadedProject.runtimeIdentifier)
        {
            pendingRecoveryOffer = recovery.Value();
            playModeWorkflow.BeginRecovery();
            panelRegistry.SetOpen("play-mode", true);
        }
    }
    return true;
}

bool Editor::ConsumeRestartRequest()
{
    const bool requested = machineTuningRestartRequested;
    machineTuningRestartRequested = false;
    return requested;
}

static int ScriptEditorCallback(ImGuiInputTextCallbackData* data)
{
    Editor* editor = (Editor*)data->UserData;

    if (data->EventFlag == ImGuiInputTextFlags_CallbackAlways)
    {
        editor->scriptCursorPos = data->CursorPos;
    }

    return 0;
}

void Editor::LoadAssetBrowserPreferences()
{
    if (!ProjectManager::HasActiveProject()) return;
    const auto path = ProjectManager::GetActive().rootPath / "Config" / "asset_browser.json";
    std::error_code ec;
    if (!std::filesystem::exists(path, ec)) return;
    const auto bytes = std::filesystem::file_size(path, ec);
    if (ec || bytes > 1024U * 1024U)
    {
        EditorConsole::Warn("[Assets] Asset browser preferences are unreadable or exceed 1 MiB.");
        return;
    }
    std::ifstream input(path);
    const auto root = nlohmann::json::parse(input, nullptr, false);
    const bool validFormat = !root.is_discarded() && root.is_object() && root.contains("format") &&
        root["format"].is_string() && root["format"].get<std::string>() == "MiniEngineAssetBrowser" &&
        root.contains("version") && root["version"].is_number_integer() && root["version"].get<int>() == 1;
    if (!validFormat)
    {
        EditorConsole::Warn("[Assets] Ignored malformed or unsupported asset browser preferences.");
        return;
    }
    if (root.contains("favorites") && root["favorites"].is_array())
        for (const auto& value : root["favorites"])
            if (value.is_string()) assetWorkflow.SetFavorite(value.get<std::string>(), true);
    if (root.contains("recents") && root["recents"].is_object())
        for (auto item = root["recents"].begin(); item != root["recents"].end(); ++item)
            if (item.value().is_number_unsigned())
            {
                const auto sequence = item.value().get<std::uint64_t>();
                assetWorkflow.MarkOpened(item.key(), sequence);
                assetOpenSequence = std::max(assetOpenSequence, sequence);
            }
    if (root.contains("tags") && root["tags"].is_object())
        for (auto item = root["tags"].begin(); item != root["tags"].end(); ++item)
        {
            if (!item.value().is_array()) continue;
            std::vector<std::string> values;
            for (const auto& value : item.value())
                if (value.is_string() && values.size() < 64) values.push_back(value.get<std::string>());
            assetWorkflow.SetTags(item.key(), std::move(values));
        }
    if (root.contains("collections") && root["collections"].is_object())
        for (auto item = root["collections"].begin(); item != root["collections"].end(); ++item)
        {
            if (!item.value().is_object()) continue;
            MiniEngine::AssetBrowserQuery query;
            if (item.value().contains("text") && item.value()["text"].is_string())
                query.text = item.value()["text"].get<std::string>();
            if (item.value().contains("favoritesOnly") && item.value()["favoritesOnly"].is_boolean())
                query.favoritesOnly = item.value()["favoritesOnly"].get<bool>();
            if (item.value().contains("recentsOnly") && item.value()["recentsOnly"].is_boolean())
                query.recentsOnly = item.value()["recentsOnly"].get<bool>();
            if (item.value().contains("types") && item.value()["types"].is_array())
                for (const auto& value : item.value()["types"])
                    if (value.is_string() && query.types.size() < 16) query.types.push_back(value.get<std::string>());
            if (item.value().contains("tags") && item.value()["tags"].is_array())
                for (const auto& value : item.value()["tags"])
                    if (value.is_string() && query.tags.size() < 64) query.tags.push_back(value.get<std::string>());
            assetWorkflow.SaveCollection(item.key(), std::move(query));
        }
}

void Editor::SaveAssetBrowserPreferences() const
{
    if (!ProjectManager::HasActiveProject()) return;
    nlohmann::json favorites = nlohmann::json::array();
    nlohmann::json recents = nlohmann::json::object();
    nlohmann::json tags = nlohmann::json::object();
    for (const auto& asset : assetDB.GetAssets())
    {
        const std::string id = asset.guid.empty() ? asset.path : asset.guid;
        const auto* record = assetWorkflow.Find(id);
        if (record == nullptr) continue;
        if (record->favorite) favorites.push_back(id);
        if (record->lastOpened != 0) recents[id] = record->lastOpened;
        if (!record->tags.empty()) tags[id] = record->tags;
    }
    nlohmann::json collections = nlohmann::json::object();
    for (const auto& [name, query] : assetWorkflow.SavedCollections())
        collections[name] = { { "text", query.text }, { "types", query.types }, { "tags", query.tags },
            { "favoritesOnly", query.favoritesOnly }, { "recentsOnly", query.recentsOnly } };
    const nlohmann::json root = { { "format", "MiniEngineAssetBrowser" }, { "version", 1 },
        { "favorites", std::move(favorites) }, { "recents", std::move(recents) },
        { "tags", std::move(tags) }, { "collections", std::move(collections) } };
    const auto path = ProjectManager::GetActive().rootPath / "Config" / "asset_browser.json";
    if (!AtomicJsonFile::Save(path, root, 2)) EditorConsole::Error("[Assets] Could not save asset browser preferences.");
}

void Editor::RefreshAssetDatabase()
{
    if (!ProjectManager::HasActiveProject())
    {
        return;
    }

    assetDB.ClearPreviews();
    assetDB.SetRootPath(ProjectManager::GetActive().rootPath);
    assetDB.Scan(ProjectManager::GetActive().rootPath.string());
    std::vector<MiniEngine::AssetWorkflowRecord> workflowRecords;
    workflowRecords.reserve(assetDB.GetAssets().size());
    for (const auto& asset : assetDB.GetAssets())
    {
        MiniEngine::AssetWorkflowRecord record;
        record.guid = asset.guid.empty() ? asset.path : asset.guid;
        record.path = asset.path;
        record.name = asset.name;
        record.type = assetDB.AssetTypeToString(asset.type);
        record.dependencies = asset.dependencies;
        record.cookedOutputs = asset.outputs;
        record.sourceHash = asset.sourceHash;
        record.settingsHash = asset.settingsHash;
        workflowRecords.push_back(std::move(record));
    }
    assetWorkflow.Replace(std::move(workflowRecords));
    LoadAssetBrowserPreferences();
    assetWorkflow.ConfigureThumbnailBudgets(64U * 1024U * 1024U, 64U * 1024U * 1024U);
    RefreshUniversalSearchIndex();
    selectedAsset = nullptr;
    assetsScanned = true;
}

const AssetInfo* Editor::FindAssetByPath(const std::string& assetPath) const
{
    for (const auto& asset : assetDB.GetAssets())
    {
        if (asset.path == assetPath)
        {
            return &asset;
        }
    }

    return nullptr;
}

bool Editor::AcceptAssetPayload(const char* payloadType, std::string& assetPath) const
{
    if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(payloadType))
    {
        assetPath.assign(static_cast<const char*>(payload->Data), payload->DataSize > 0 ? payload->DataSize - 1 : 0);
        return true;
    }

    return false;
}

bool Editor::PackageProject()
{
    if (!ProjectManager::HasActiveProject())
    {
        return false;
    }

    if (packageBuildRunning)
    {
        EditorConsole::Log("[Packaging] A package build is already running.");
        return false;
    }

    Project projectSnapshot = ProjectManager::GetActive();
    packageBuildRunning = true;
    packageBuildHasResult = false;
    packageBuildStartedAt = std::chrono::steady_clock::now();
    lastPackageResult = {};
    packageFuture = std::async(std::launch::async, [projectSnapshot]()
        {
            try
            {
                return PrototypeBuilder::BuildWithResult(projectSnapshot);
            }
            catch (const std::exception& ex)
            {
                PrototypeBuilder::BuildResult result;
                result.succeeded = false;
                result.report = std::string("Unexpected package build failure: ") + ex.what();
                result.outputRoot = projectSnapshot.buildOutputPath.is_absolute()
                    ? projectSnapshot.buildOutputPath
                    : projectSnapshot.rootPath / projectSnapshot.buildOutputPath;
                return result;
            }
        });

    const std::filesystem::path outputRoot = projectSnapshot.buildOutputPath.is_absolute()
        ? projectSnapshot.buildOutputPath
        : projectSnapshot.rootPath / projectSnapshot.buildOutputPath;
    EditorConsole::Log("[Packaging] Started project build for " + projectSnapshot.name + ".");
    EditorConsole::Log("[Packaging] Output: " + outputRoot.string());
    return true;
}

void Editor::PollPackageBuild()
{
    if (!packageBuildRunning || !packageFuture.valid())
    {
        return;
    }

    using namespace std::chrono_literals;
    if (packageFuture.wait_for(0ms) != std::future_status::ready)
    {
        return;
    }

    lastPackageResult = packageFuture.get();
    packageBuildRunning = false;
    packageBuildHasResult = true;

    if (!lastPackageResult.report.empty())
    {
        if (lastPackageResult.succeeded)
        {
            EditorConsole::Log(lastPackageResult.report);
        }
        else
        {
            EditorConsole::Error("[Packaging] " + lastPackageResult.report);
        }
    }

    if (lastPackageResult.succeeded)
    {
        EditorConsole::Log("[Packaging] Wrote project build to " + lastPackageResult.outputRoot.string());
        EditorConsole::Log("[Packaging] Package size: " + FormatByteSize(lastPackageResult.packageBytes) +
            " / DLLs: " + FormatByteSize(lastPackageResult.dynamicLibraryBytes));
        EditorConsole::Log("[Packaging] Launch packaged runtime with " + (lastPackageResult.outputRoot / "Game.exe").string());
    }
}

bool Editor::ReimportSelectedAsset()
{
    if (selectedAsset == nullptr || !ProjectManager::HasActiveProject())
    {
        return false;
    }

    std::string message;
    const bool ok = assetDB.ReimportAsset(selectedAsset->path, &message);
    if (ok)
    {
        EditorConsole::Log("[Assets] " + message);
        RefreshAssetDatabase();
    }
    else
    {
        EditorConsole::Error("[Assets] " + message);
    }
    return ok;
}

bool Editor::RunAssetMoveTool(const std::string& sourcePath, const std::string& destinationPath, const bool applyMove)
{
    if (!ProjectManager::HasActiveProject() || sourcePath.empty() || destinationPath.empty())
    {
        EditorConsole::Error("[Assets] Move requires an active project, source asset, and destination path.");
        return false;
    }

    const std::filesystem::path toolPath = FindRepoTool(applyMove ? "move-asset.ps1" : "plan-asset-move.ps1");
    if (toolPath.empty())
    {
        EditorConsole::Error("[Assets] Could not find asset move tool under the MiniEngine tools folder.");
        return false;
    }

    const auto& project = ProjectManager::GetActive();
    const std::filesystem::path reportPath = project.rootPath / "Build" / "Reports" /
        (applyMove ? "asset-move-report.json" : "asset-move-plan.json");
    const std::string command =
        "powershell -NoProfile -ExecutionPolicy Bypass -File " +
        QuoteShellArgument(toolPath.string()) +
        " -ProjectPath " + QuoteShellArgument(project.projectFile.string()) +
        " -SourcePath " + QuoteShellArgument(sourcePath) +
        " -DestinationPath " + QuoteShellArgument(destinationPath) +
        " -ReportPath " + QuoteShellArgument(reportPath.string());

    const int exitCode = std::system(command.c_str());
    if (exitCode != 0)
    {
        EditorConsole::Error("[Assets] Asset move tool failed. See report: " + reportPath.string());
        return false;
    }

    EditorConsole::Log(applyMove
        ? "[Assets] Asset moved and references updated. Report: " + reportPath.string()
        : "[Assets] Asset move plan written. Report: " + reportPath.string());
    if (applyMove)
    {
        RefreshAssetDatabase();
    }
    return true;
}

bool Editor::RunAssetRepairTool()
{
    if (!ProjectManager::HasActiveProject())
    {
        return false;
    }

    const std::filesystem::path toolPath = FindRepoTool("repair-asset-references.ps1");
    if (toolPath.empty())
    {
        EditorConsole::Error("[Assets] Could not find repair-asset-references.ps1.");
        return false;
    }

    const auto& project = ProjectManager::GetActive();
    const std::filesystem::path reportPath = project.rootPath / "Build" / "Reports" / "asset-repair-report.json";
    const std::string command =
        "powershell -NoProfile -ExecutionPolicy Bypass -File " +
        QuoteShellArgument(toolPath.string()) +
        " -ProjectPath " + QuoteShellArgument(project.projectFile.string()) +
        " -ReportPath " + QuoteShellArgument(reportPath.string());

    const int exitCode = std::system(command.c_str());
    if (exitCode != 0)
    {
        EditorConsole::Error("[Assets] Asset repair failed. See report: " + reportPath.string());
        return false;
    }

    EditorConsole::Log("[Assets] Asset references repaired where GUID fallbacks resolved. Report: " + reportPath.string());
    LoadActiveProjectScene();
    RefreshAssetDatabase();
    return true;
}

bool Editor::SaveSelectedAsPrefab()
{
    if (!selectedEntity || !entityMgr->IsAlive(selectedEntity) || !ProjectManager::HasActiveProject())
    {
        return false;
    }

    const auto& project = ProjectManager::GetActive();
    const std::filesystem::path prefabDir = project.rootPath / "Assets" / "Prefabs";
    std::error_code ec;
    std::filesystem::create_directories(prefabDir, ec);

    std::string prefabName = meta.GetName(selectedEntity);
    if (prefabName.empty())
    {
        prefabName = "Prefab_" + std::to_string(selectedEntity.id);
    }
    std::replace(prefabName.begin(), prefabName.end(), ' ', '_');

    const std::filesystem::path prefabPath = prefabDir / (prefabName + ".prefab");
    if (!PrefabSerializer::Save(prefabPath, selectedEntity, *compMgr, meta))
    {
        EditorConsole::Error("[Prefab] Failed to save prefab: " + prefabPath.string());
        return false;
    }

    RefreshAssetDatabase();
    EditorConsole::Log("[Prefab] Saved prefab: " + prefabPath.string());
    return true;
}

bool Editor::SaveActiveScene()
{
    if (!ProjectManager::HasActiveProject())
    {
        return false;
    }

    const auto& project = ProjectManager::GetActive();
    SceneSerializer::Save(project.scenePath.string(), *entityMgr, *compMgr, meta);
    sceneDirty = false;
    statusText = "Scene Saved!";
    statusTimer = 2.0f;
    EditorConsole::Log("[Scene] Saved: " + project.scenePath.string());
    return true;
}

void Editor::ResetSceneHistory(const std::string& label)
{
    sceneHistory.clear();
    sceneHistoryIndex = -1;
    sceneHistoryCounter = 0;
    sceneDirty = false;
    lastAutosaveTime = std::chrono::steady_clock::now();
    CommitSceneEdit(label);
    sceneDirty = false;
}

void Editor::CommitSceneEdit(const std::string& label)
{
    if (!ProjectManager::HasActiveProject() || entityMgr == nullptr || compMgr == nullptr)
    {
        return;
    }

    const auto& project = ProjectManager::GetActive();
    const std::filesystem::path historyRoot = project.rootPath / ".mini" / "cache" / "editor" / "undo";
    std::error_code ec;
    std::filesystem::create_directories(historyRoot, ec);
    if (ec)
    {
        EditorConsole::Error("[Undo] Failed to create history folder: " + ec.message());
        return;
    }

    if (sceneHistoryIndex + 1 < static_cast<int>(sceneHistory.size()))
    {
        sceneHistory.erase(sceneHistory.begin() + sceneHistoryIndex + 1, sceneHistory.end());
    }

    const std::filesystem::path snapshotPath = historyRoot /
        ("scene_" + std::to_string(++sceneHistoryCounter) + ".scene");
    SceneSerializer::Save(snapshotPath.string(), *entityMgr, *compMgr, meta);
    sceneHistory.push_back({ snapshotPath, label });
    sceneHistoryIndex = static_cast<int>(sceneHistory.size()) - 1;

    constexpr std::size_t maxHistoryEntries = 32;
    while (sceneHistory.size() > maxHistoryEntries)
    {
        std::filesystem::remove(sceneHistory.front().snapshotPath, ec);
        sceneHistory.erase(sceneHistory.begin());
        --sceneHistoryIndex;
    }

    sceneDirty = sceneHistory.size() > 1;
    statusText = label;
    statusTimer = 1.4f;
    if (engineMode == EngineMode::Play)
    {
        const std::string entityName = selectedEntity && entityMgr->IsAlive(selectedEntity)
            ? meta.GetName(selectedEntity)
            : "World";
        playModeWorkflow.AppendTimelineEvent({
            0, 0.0, entityName, "Scene", label,
            "Editor/SceneEdit", scriptJump.pending ? scriptJump.scriptPath : std::string{},
            scriptJump.pending ? scriptJump.line : 0
        });
    }
    RefreshUniversalSearchIndex();
}

void Editor::UndoSceneEdit()
{
    if (sceneHistoryIndex <= 0 || sceneHistory.empty())
    {
        return;
    }

    --sceneHistoryIndex;
    SceneSerializer::Load(sceneHistory[sceneHistoryIndex].snapshotPath.string(), *entityMgr, *compMgr, meta);
    EnsureDefaultDirectionalLight();
    SanitizeSelection();
    sceneDirty = true;
    statusText = "Undo: " + sceneHistory[sceneHistoryIndex].label;
    statusTimer = 1.4f;
}

void Editor::RedoSceneEdit()
{
    if (sceneHistoryIndex < 0 || sceneHistoryIndex + 1 >= static_cast<int>(sceneHistory.size()))
    {
        return;
    }

    ++sceneHistoryIndex;
    SceneSerializer::Load(sceneHistory[sceneHistoryIndex].snapshotPath.string(), *entityMgr, *compMgr, meta);
    EnsureDefaultDirectionalLight();
    SanitizeSelection();
    sceneDirty = true;
    statusText = "Redo: " + sceneHistory[sceneHistoryIndex].label;
    statusTimer = 1.4f;
}

void Editor::RequestSceneAction(const PendingSceneAction action, const std::filesystem::path& scenePath)
{
    pendingSceneAction = action;
    pendingScenePath = scenePath;
    if (sceneDirty)
    {
        showUnsavedSceneModal = true;
        return;
    }

    RunPendingSceneAction();
}

void Editor::RunPendingSceneAction()
{
    const PendingSceneAction action = pendingSceneAction;
    const std::filesystem::path scenePath = pendingScenePath;
    pendingSceneAction = PendingSceneAction::None;
    pendingScenePath.clear();

    if (!ProjectManager::HasActiveProject())
    {
        return;
    }

    switch (action)
    {
    case PendingSceneAction::ReloadScene:
        SceneSerializer::Load(ProjectManager::GetActive().scenePath.string(), *entityMgr, *compMgr, meta);
        EnsureDefaultDirectionalLight();
        ResetSceneHistory("Scene loaded");
        break;
    case PendingSceneAction::OpenScene:
        if (!scenePath.empty() && ProjectManager::OpenScene(scenePath))
        {
            LoadActiveProjectScene();
            statusText = "Opened scene: " + scenePath.filename().string();
            statusTimer = 2.0f;
        }
        break;
    case PendingSceneAction::ExitEditor:
        std::exit(0);
        break;
    case PendingSceneAction::None:
    default:
        break;
    }
}

void Editor::DrawUnsavedSceneChangesModal()
{
    if (showUnsavedSceneModal)
    {
        ImGui::OpenPopup("Unsaved Scene Changes");
        showUnsavedSceneModal = false;
    }

    if (ImGui::BeginPopupModal("Unsaved Scene Changes", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::TextWrapped("The current scene has unsaved edits.");
        ImGui::Separator();
        if (ImGui::Button("Save + Continue", ImVec2(150.0f, 0.0f)))
        {
            SaveActiveScene();
            RunPendingSceneAction();
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Discard", ImVec2(110.0f, 0.0f)))
        {
            RunPendingSceneAction();
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(110.0f, 0.0f)))
        {
            pendingSceneAction = PendingSceneAction::None;
            pendingScenePath.clear();
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

void Editor::WriteRecoverySnapshot(const std::string& reason)
{
    if (!ProjectManager::HasActiveProject() || entityMgr == nullptr || compMgr == nullptr)
    {
        return;
    }

    const auto& project = ProjectManager::GetActive();
    const std::filesystem::path recoveryRoot = project.rootPath / ".mini" / "recovery";
    std::error_code ec;
    std::filesystem::create_directories(recoveryRoot, ec);
    if (ec)
    {
        return;
    }

    const std::filesystem::path snapshotPath = recoveryRoot /
        (project.scenePath.stem().string() + "-autosave.scene");
    SceneSerializer::Save(snapshotPath.string(), *entityMgr, *compMgr, meta);

    const std::filesystem::path sceneRelative = std::filesystem::relative(project.scenePath, project.rootPath, ec);
    const std::filesystem::path snapshotRelative = std::filesystem::relative(snapshotPath, project.rootPath, ec);
    if (!ec)
    {
        const MiniEngine::RecoveryOffer offer{
            project.runtimeIdentifier,
            sceneRelative.generic_string(),
            snapshotRelative.generic_string(),
            reason,
            std::to_string(std::time(nullptr))
        };
        (void)AtomicJsonFile::Save(recoveryRoot / "recovery_manifest.json", offer.ToJson(), 2);
    }
}

void Editor::MaybeWriteAutosaveSnapshot()
{
    if (!sceneDirty)
    {
        return;
    }

    const auto now = std::chrono::steady_clock::now();
    if (lastAutosaveTime.time_since_epoch().count() == 0 ||
        std::chrono::duration_cast<std::chrono::seconds>(now - lastAutosaveTime).count() >= 30)
    {
        WriteRecoverySnapshot("autosave");
        lastAutosaveTime = now;
    }
}

Vec3 Editor::GetSpawnPositionInFrontOfCamera(const float distance) const
{
    if (camera == nullptr)
    {
        return {};
    }

    const glm::vec3 spawnPosition = camera->position + (camera->forward * distance);
    return Vec3(spawnPosition.x, spawnPosition.y, spawnPosition.z);
}

bool Editor::TryGetSceneDropPosition(const ImVec2& imageMin, const ImVec2& imageMax, Vec3& outPosition) const
{
    if (camera == nullptr)
    {
        return false;
    }

    const ImVec2 mousePos = ImGui::GetMousePos();
    if (mousePos.x < imageMin.x || mousePos.x > imageMax.x ||
        mousePos.y < imageMin.y || mousePos.y > imageMax.y)
    {
        return false;
    }

    const ImVec2 imageSize(imageMax.x - imageMin.x, imageMax.y - imageMin.y);
    if (imageSize.x <= 0.0f || imageSize.y <= 0.0f)
    {
        return false;
    }

    const glm::vec2 ndc(
        ((mousePos.x - imageMin.x) / imageSize.x) * 2.0f - 1.0f,
        1.0f - ((mousePos.y - imageMin.y) / imageSize.y) * 2.0f);

    const glm::mat4 proj = glm::perspective(glm::radians(camera->fov), camera->aspect, camera->nearPlane, camera->farPlane);
    const glm::mat4 view = glm::lookAt(camera->position, camera->position + camera->forward, camera->up);
    const glm::mat4 invViewProj = glm::inverse(proj * view);

    glm::vec4 nearWorld = invViewProj * glm::vec4(ndc.x, ndc.y, -1.0f, 1.0f);
    glm::vec4 farWorld = invViewProj * glm::vec4(ndc.x, ndc.y, 1.0f, 1.0f);
    nearWorld /= nearWorld.w;
    farWorld /= farWorld.w;

    const glm::vec3 rayOrigin = glm::vec3(nearWorld);
    const glm::vec3 rayDirection = glm::normalize(glm::vec3(farWorld - nearWorld));
    if (std::abs(rayDirection.y) <= 0.0001f)
    {
        return false;
    }

    const float t = -rayOrigin.y / rayDirection.y;
    if (t <= 0.0f)
    {
        return false;
    }

    const glm::vec3 hitPoint = rayOrigin + rayDirection * t;
    outPosition = Vec3(hitPoint.x, hitPoint.y, hitPoint.z);
    return true;
}

Entity Editor::CreateEntityFromAsset(const AssetInfo& asset, const Vec3* spawnPosition)
{
    Entity entity = entityMgr->CreateEntity();
    TransformComponent transform;
    transform.position = spawnPosition != nullptr ? *spawnPosition : GetSpawnPositionInFrontOfCamera();
    compMgr->AddComponent(entity, transform);
    meta.SetName(entity, std::filesystem::path(asset.path).stem().string());

    switch (asset.type)
    {
    case AssetType::Model:
    {
        MeshComponent mesh;
        mesh.meshPath = asset.path;
        compMgr->AddComponent(entity, mesh);
        compMgr->AddComponent(entity, MaterialComponent{});
        break;
    }
    case AssetType::Script:
    {
        ScriptComponent script;
        script.ScriptPath = asset.path;
        compMgr->AddComponent(entity, script);
        break;
    }
    case AssetType::Prefab:
    {
        const Vec3 resolvedSpawnPosition = spawnPosition != nullptr
            ? *spawnPosition
            : GetSpawnPositionInFrontOfCamera();
        const Entity prefabEntity = PrefabSerializer::Instantiate(asset.path, *entityMgr, *compMgr, meta, &resolvedSpawnPosition);
        if (prefabEntity)
        {
            selectedEntity = prefabEntity;
            CommitSceneEdit("Instantiate prefab");
            return prefabEntity;
        }
        break;
    }
    default:
        break;
    }

    selectedEntity = entity;
    CommitSceneEdit("Create entity from asset");
    return entity;
}

Entity Editor::CreateDirectionalLightEntity(const Vec3* spawnPosition, const bool selectEntity)
{
    Entity entity = entityMgr->CreateEntity();
    TransformComponent transform;
    transform.position = spawnPosition != nullptr ? *spawnPosition : GetSpawnPositionInFrontOfCamera(8.0f);
    compMgr->AddComponent(entity, transform);

    LightComponent light;
    light.type = LightType::Directional;
    light.mode = LightMode::Realtime;
    light.direction = glm::normalize(glm::vec3(-0.35f, -1.0f, -0.2f));
    light.color = glm::vec3(1.0f, 0.98f, 0.92f);
    light.intensity = 1.25f;
    compMgr->AddComponent(entity, light);

    meta.SetName(entity, "Directional Light");
    if (selectEntity)
    {
        selectedEntity = entity;
        renamingEntity = entity;
    }

    return entity;
}

Entity Editor::FindOrCreateEnvironmentEntity(const bool selectEntity)
{
    for (uint32_t id = 0; id < entityMgr->GetMaxEntities(); ++id)
    {
        const Entity entity = entityMgr->GetEntity(id);
        if (entityMgr->IsAlive(entity) && compMgr->HasComponent<EnvironmentComponent>(entity))
        {
            if (selectEntity)
            {
                selectedEntity = entity;
            }
            return entity;
        }
    }

    Entity entity = entityMgr->CreateEntity();
    compMgr->AddComponent(entity, TransformComponent{});
    compMgr->AddComponent(entity, EnvironmentComponent{});
    meta.SetName(entity, "Environment");
    if (selectEntity)
    {
        selectedEntity = entity;
        renamingEntity = entity;
    }
    CommitSceneEdit("Create Environment entity");
    return entity;
}

void Editor::RequestAddEntityModal()
{
    addEntitySearch[0] = '\0';
    std::vector<MiniEngine::EditorSearchItem> items;
    items.reserve(std::size(kEntityTemplates));
    for (const EntityTemplateInfo& info : kEntityTemplates)
    {
        MiniEngine::EditorSearchItem item;
        item.id = "entity." + std::to_string(static_cast<int>(info.type));
        item.label = info.label;
        item.category = info.category;
        item.keywords = { info.description, "entity", "component" };
        item.contexts = { "add-entity", info.category };
        const auto recent = std::find(recentEntityTemplates.begin(), recentEntityTemplates.end(), info.type);
        if (recent != recentEntityTemplates.end())
        {
            item.recentWeight = 400 - static_cast<int>(std::distance(recentEntityTemplates.begin(), recent)) * 50;
        }
        items.push_back(std::move(item));
    }
    entitySearchIndex.ReplaceOwner("scene.entity-templates", std::move(items));
    entitySearchSession.Open();
    showAddEntityModal = true;
}

Entity Editor::CreateEntityFromTemplate(const EditorEntityTemplate entityTemplate, const Vec3* spawnPosition)
{
    const EntityTemplateInfo* info = FindTemplateInfo(entityTemplate);
    const std::string label = info != nullptr ? info->label : "Entity";
    const Vec3 position = spawnPosition != nullptr ? *spawnPosition : GetSpawnPositionInFrontOfCamera();

    Entity entity;
    auto addTransform = [&]() -> TransformComponent&
        {
            if (!entity)
            {
                entity = entityMgr->CreateEntity();
            }
            TransformComponent transform;
            transform.position = position;
            compMgr->AddComponent(entity, transform);
            return compMgr->GetComponent<TransformComponent>(entity);
        };

    auto addRenderable = [&](const std::string& meshPath)
        {
            addTransform();
            MeshComponent mesh;
            mesh.meshPath = meshPath;
            compMgr->AddComponent(entity, mesh);
            compMgr->AddComponent(entity, MaterialComponent{});
        };

    switch (entityTemplate)
    {
    case EditorEntityTemplate::Cube:
        addRenderable("builtin://cube");
        break;
    case EditorEntityTemplate::Sphere:
        addRenderable("builtin://sphere");
        break;
    case EditorEntityTemplate::Plane:
        addRenderable("builtin://plane");
        compMgr->AddComponent(entity, StaticSceneComponent{});
        break;
    case EditorEntityTemplate::Capsule:
        addRenderable("builtin://capsule");
        break;
    case EditorEntityTemplate::Player:
    {
        addRenderable("builtin://capsule");
        ColliderComponent collider;
        collider.halfExtents = { 0.4f, 0.9f, 0.4f };
        collider.isStatic = false;
        compMgr->AddComponent(entity, collider);
        compMgr->AddComponent(entity, PhysicsComponent{});
        compMgr->AddComponent(entity, PlayerControllerComponent{});
        compMgr->AddComponent(entity, ScriptComponent{});
        break;
    }
    case EditorEntityTemplate::Camera:
        addTransform();
        compMgr->AddComponent(entity, AudioListenerComponent{});
        break;
    case EditorEntityTemplate::Trigger:
    {
        addTransform();
        ColliderComponent collider;
        collider.mode = CollisionMode::Trigger;
        collider.halfExtents = { 1.0f, 1.0f, 1.0f };
        compMgr->AddComponent(entity, collider);
        break;
    }
    case EditorEntityTemplate::DirectionalLight:
        entity = CreateDirectionalLightEntity(&position, true);
        break;
    case EditorEntityTemplate::PointLight:
    case EditorEntityTemplate::SpotLight:
    case EditorEntityTemplate::AreaLight:
    case EditorEntityTemplate::AmbientLight:
    {
        addTransform();
        LightComponent light;
        light.type = entityTemplate == EditorEntityTemplate::PointLight ? LightType::Point :
            entityTemplate == EditorEntityTemplate::SpotLight ? LightType::Spot :
            entityTemplate == EditorEntityTemplate::AreaLight ? LightType::Area :
            LightType::Ambient;
        light.direction = glm::vec3(0.0f, -1.0f, 0.0f);
        light.range = light.type == LightType::Ambient ? 0.0f : 10.0f;
        light.intensity = light.type == LightType::Ambient ? 0.35f : 1.0f;
        compMgr->AddComponent(entity, light);
        break;
    }
    case EditorEntityTemplate::AudioSource:
        addTransform();
        compMgr->AddComponent(entity, AudioSourceComponent{});
        break;
    case EditorEntityTemplate::ParticleEffect:
        addTransform();
        compMgr->AddComponent(entity, ParticleEffectComponent{});
        break;
    case EditorEntityTemplate::PostProcessVolume:
    {
        auto& transform = addTransform();
        transform.scale = { 6.0f, 4.0f, 6.0f };
        compMgr->AddComponent(entity, PostProcessVolumeComponent{});
        break;
    }
    case EditorEntityTemplate::LocalFogVolume:
    {
        auto& transform = addTransform();
        transform.scale = { 8.0f, 4.0f, 8.0f };
        PostProcessVolumeComponent post;
        post.vignette = true;
        post.vignetteStrength = 0.15f;
        post.saturation = 0.85f;
        compMgr->AddComponent(entity, post);
        TagComponent tag;
        tag.tag = "LocalFogVolume";
        compMgr->AddComponent(entity, tag);
        break;
    }
    case EditorEntityTemplate::Sky:
        entity = FindOrCreateEnvironmentEntity(true);
        break;
    case EditorEntityTemplate::ReflectionProbe:
    {
        addTransform();
        TagComponent tag;
        tag.tag = "ReflectionProbe";
        compMgr->AddComponent(entity, tag);
        break;
    }
    }

    if (entity)
    {
        meta.SetName(entity, label);
        selectedEntity = entity;
        renamingEntity = entity;
        recentEntityTemplates.erase(
            std::remove(recentEntityTemplates.begin(), recentEntityTemplates.end(), entityTemplate),
            recentEntityTemplates.end());
        recentEntityTemplates.insert(recentEntityTemplates.begin(), entityTemplate);
        if (recentEntityTemplates.size() > 5)
        {
            recentEntityTemplates.resize(5);
        }
        CommitSceneEdit("Add " + label);
    }

    return entity;
}

void Editor::StartLightingBake()
{
    lightingBake.running = true;
    lightingBake.hasResult = false;
    lightingBake.progress = 0.0f;
    lightingBake.staticObjectCount = 0;
    lightingBake.lightCount = 0;
    lightingBake.step = "Collecting static geometry";
    lightingBake.lastSummary.clear();
    lightingBake.atlasPath.clear();
    lightingBake.manifestPath.clear();
    lightingBake.startedAt = std::chrono::steady_clock::now();

    for (uint32_t id = 0; id < entityMgr->GetMaxEntities(); ++id)
    {
        const Entity entity = entityMgr->GetEntity(id);
        if (!entityMgr->IsAlive(entity))
        {
            continue;
        }

        if (compMgr->HasComponent<StaticSceneComponent>(entity) &&
            compMgr->GetComponent<StaticSceneComponent>(entity).includeInLightBake)
        {
            ++lightingBake.staticObjectCount;
        }

        if (compMgr->HasComponent<LightComponent>(entity))
        {
            const auto& light = compMgr->GetComponent<LightComponent>(entity);
            if (light.includeInBake || light.mode == LightMode::Baked || light.mode == LightMode::Mixed)
            {
                ++lightingBake.lightCount;
            }
        }
    }

    const std::string bakeInputHash = std::to_string(lightingBake.staticObjectCount) + ":" +
        std::to_string(lightingBake.lightCount) + ":" + activeScenePath.generic_string();
    const auto preflight = MiniEngine::RenderWorkflow::PreflightBake(
        static_cast<std::size_t>(lightingBake.staticObjectCount), static_cast<std::size_t>(lightingBake.lightCount),
        2048, 256, bakeInputHash);
    if (!preflight.valid)
    {
        lightingBake.running = false;
        lightingBake.step = "Preflight failed";
        lightingBake.lastSummary = preflight.warnings.empty() ? "Lighting bake preflight failed." : preflight.warnings.front();
        EditorConsole::Warn("[Lighting] " + lightingBake.lastSummary);
        return;
    }
    lightingBake.lastSummary = "Preflight: estimated " + std::to_string(preflight.estimatedSeconds) + " seconds";
    EditorConsole::Log("[Lighting] Started bake preview for " +
        std::to_string(lightingBake.staticObjectCount) + " static object(s) and " +
        std::to_string(lightingBake.lightCount) + " bake light(s); estimated " +
        std::to_string(preflight.estimatedSeconds) + " seconds.");
}

void Editor::CompleteLightingBake()
{
    lightingBake.running = false;
    lightingBake.hasResult = true;
    lightingBake.progress = 1.0f;
    lightingBake.step = "Bake complete";

    LightmapBakeSettings settings;
    settings.sceneName = activeScenePath.empty() ? "Scene" : activeScenePath.stem().string();
    if (ProjectManager::HasActiveProject())
    {
        settings.outputDirectory = ProjectManager::GetActive().rootPath / "Assets" / "Generated" / "Lightmaps";
    }
    else
    {
        settings.outputDirectory = std::filesystem::path("Assets") / "Generated" / "Lightmaps";
    }

    const LightmapBakeResult result = LightmapBaker::BakeScene(*entityMgr, *compMgr, meta, settings);
    lightingBake.staticObjectCount = result.staticObjectCount;
    lightingBake.lightCount = result.lightCount;
    lightingBake.lastSummary = result.message;
    lightingBake.atlasPath = result.atlasPath.generic_string();
    lightingBake.manifestPath = result.manifestPath.generic_string();

    if (result.success)
    {
        EditorConsole::Log("[Lighting] " + result.message);
        EditorConsole::Log("[Lighting] Atlas: " + lightingBake.atlasPath);
        CommitSceneEdit("Bake lighting atlas");
    }
    else
    {
        EditorConsole::Warn("[Lighting] Bake did not produce an atlas: " + result.message);
    }
}

void Editor::PollLightingBake()
{
    if (!lightingBake.running)
    {
        return;
    }

    const auto elapsed = std::chrono::duration<float>(
        std::chrono::steady_clock::now() - lightingBake.startedAt).count();
    lightingBake.progress = std::clamp(elapsed / 4.5f, 0.0f, 1.0f);

    if (lightingBake.progress < 0.18f)
    {
        lightingBake.step = "Collecting static geometry";
    }
    else if (lightingBake.progress < 0.38f)
    {
        lightingBake.step = "Building lightmap charts";
    }
    else if (lightingBake.progress < 0.62f)
    {
        lightingBake.step = "Solving direct and mixed light";
    }
    else if (lightingBake.progress < 0.82f)
    {
        lightingBake.step = "Tracing bounce lighting and ambient occlusion";
    }
    else if (lightingBake.progress < 1.0f)
    {
        lightingBake.step = "Compositing preview lightmaps";
    }
    else
    {
        CompleteLightingBake();
    }
}

bool Editor::PopulateSceneTemplate(const std::filesystem::path& scenePath, const int templateIndex)
{
    if (scenePath.empty() || !ProjectManager::HasActiveProject())
    {
        std::cerr << "[SceneTemplate] Missing active project or scene path for template generation.\n";
        return false;
    }

    if (templateIndex == 0)
    {
        return true;
    }

    EntityManager templateEntities(32);
    ComponentManager templateComponents;
    EntityMeta templateMeta;
    SceneSerializer::RegisterSceneComponentTypes(templateComponents);

    if (templateIndex == 1)
    {
        const std::string canvasId = "MainMenuCanvas";
        std::filesystem::path controllerScriptPath;
        {
            const auto& project = ProjectManager::GetActive();
            const std::filesystem::path scriptDir = project.rootPath / "Assets" / "Scripts";
            std::error_code ec;
            std::filesystem::create_directories(scriptDir, ec);
            controllerScriptPath = scriptDir / (scenePath.stem().string() + "_MainMenu.lua");
            std::ofstream scriptFile(controllerScriptPath);
            if (scriptFile.is_open())
            {
                scriptFile << BuildMainMenuControllerScript();
            }
            else
            {
                std::cerr << "[SceneTemplate] Failed to create Main Menu controller script: "
                    << controllerScriptPath << "\n";
            }
        }

        std::optional<std::string> targetSceneName;
        int targetBuildIndex = -1;
        const auto& scenes = ProjectManager::GetScenes();
        const auto& buildScenes = ProjectManager::GetBuildScenes();
        for (const auto& buildScene : buildScenes)
        {
            if (!buildScene.included)
            {
                continue;
            }

            for (const auto& projectScene : scenes)
            {
                if (projectScene.id == buildScene.sceneId && projectScene.path != scenePath)
                {
                    targetSceneName = projectScene.name;
                    targetBuildIndex = buildScene.buildIndex;
                    break;
                }
            }

            if (targetSceneName.has_value())
            {
                break;
            }
        }

        const Entity canvas = templateEntities.CreateEntity();
        templateMeta.SetName(canvas, "Main Menu Canvas");
        RuntimeUIComponent canvasUi;
        canvasUi.type = RuntimeUIElementType::Canvas;
        canvasUi.isCanvasRoot = true;
        canvasUi.canvasId = canvasId;
        canvasUi.width = 1280.0f;
        canvasUi.height = 720.0f;
        templateComponents.AddComponent(canvas, canvasUi);

        const Entity title = templateEntities.CreateEntity();
        templateMeta.SetName(title, "Title Text");
        RuntimeUIComponent titleUi;
        titleUi.type = RuntimeUIElementType::Text;
        titleUi.canvasId = canvasId;
        titleUi.anchor = RuntimeUIAnchor::TopCenter;
        titleUi.text = "Main Menu";
        titleUi.offsetX = 0.0f;
        titleUi.offsetY = 72.0f;
        titleUi.width = 420.0f;
        titleUi.height = 64.0f;
        templateComponents.AddComponent(title, titleUi);

        const Entity playButton = templateEntities.CreateEntity();
        templateMeta.SetName(playButton, "Play Button");
        RuntimeUIComponent buttonUi;
        buttonUi.type = RuntimeUIElementType::Button;
        buttonUi.canvasId = canvasId;
        buttonUi.anchor = RuntimeUIAnchor::Center;
        buttonUi.text = "Play";
        buttonUi.luaFunction = "OnPlayButtonClicked";
        buttonUi.width = 260.0f;
        buttonUi.height = 56.0f;
        if (targetBuildIndex >= 0)
        {
            buttonUi.luaArgumentType = RuntimeUIArgumentType::Int;
            buttonUi.luaIntArgument = targetBuildIndex;
        }
        else if (targetSceneName.has_value())
        {
            buttonUi.luaArgumentType = RuntimeUIArgumentType::String;
            buttonUi.luaStringArgument = *targetSceneName;
        }
        templateComponents.AddComponent(playButton, buttonUi);

        if (!controllerScriptPath.empty())
        {
            ScriptComponent script;
            script.ScriptPath = std::filesystem::relative(controllerScriptPath, ProjectManager::GetActive().rootPath).generic_string();
            templateComponents.AddComponent(playButton, script);
        }
    }
    else if (templateIndex == 2)
    {
        const auto& project = ProjectManager::GetActive();
        const std::filesystem::path scriptDir = project.rootPath / "Assets" / "Scripts";
        std::error_code ec;
        std::filesystem::create_directories(scriptDir, ec);
        const std::filesystem::path scriptPath = scriptDir / (scenePath.stem().string() + "_RetroInteractable.lua");
        {
            std::ofstream scriptFile(scriptPath);
            if (scriptFile.is_open())
            {
                scriptFile << BuildRetroStarterInteractableScript();
            }
            else
            {
                std::cerr << "[SceneTemplate] Failed to create Retro starter script: "
                    << scriptPath << "\n";
            }
        }

        const Entity floor = templateEntities.CreateEntity();
        templateMeta.SetName(floor, "Low Poly Floor");
        TransformComponent floorTransform;
        floorTransform.position = { 0.0f, -0.5f, 0.0f };
        floorTransform.scale = { 12.0f, 1.0f, 12.0f };
        templateComponents.AddComponent(floor, floorTransform);
        templateComponents.AddComponent(floor, MeshComponent{ "builtin://cube" });
        MaterialComponent floorMaterial;
        floorMaterial.albedo = { 0.24f, 0.30f, 0.28f };
        floorMaterial.specular = 0.05f;
        floorMaterial.shininess = 8.0f;
        templateComponents.AddComponent(floor, floorMaterial);
        ColliderComponent floorCollider;
        floorCollider.halfExtents = { 6.0f, 0.5f, 6.0f };
        floorCollider.isStatic = true;
        templateComponents.AddComponent(floor, floorCollider);

        const Entity player = templateEntities.CreateEntity();
        templateMeta.SetName(player, "Player");
        TransformComponent playerTransform;
        playerTransform.position = { 0.0f, 0.9f, 4.0f };
        playerTransform.scale = { 0.7f, 1.8f, 0.7f };
        templateComponents.AddComponent(player, playerTransform);
        templateComponents.AddComponent(player, MeshComponent{ "builtin://cube" });
        MaterialComponent playerMaterial;
        playerMaterial.albedo = { 0.42f, 0.58f, 0.95f };
        playerMaterial.specular = 0.1f;
        templateComponents.AddComponent(player, playerMaterial);
        ColliderComponent playerCollider;
        playerCollider.halfExtents = { 0.35f, 0.9f, 0.35f };
        templateComponents.AddComponent(player, playerCollider);
        PhysicsComponent playerPhysics;
        playerPhysics.grounded = true;
        templateComponents.AddComponent(player, playerPhysics);
        PlayerControllerComponent playerController;
        playerController.defaultCameraMode = CameraMode::FirstPerson;
        playerController.cameraMode = CameraMode::FirstPerson;
        templateComponents.AddComponent(player, playerController);
        templateComponents.AddComponent(player, TagComponent{ "Player" });

        const Entity cameraRig = templateEntities.CreateEntity();
        templateMeta.SetName(cameraRig, "Gameplay Camera");
        templateComponents.AddComponent(cameraRig, TransformComponent{});
        CameraFollowComponent cameraFollow;
        cameraFollow.target = player;
        cameraFollow.distance = 4.5f;
        cameraFollow.height = 1.55f;
        cameraFollow.smoothness = 12.0f;
        templateComponents.AddComponent(cameraRig, cameraFollow);
        templateComponents.AddComponent(cameraRig, AudioListenerComponent{});

        const Entity interactable = templateEntities.CreateEntity();
        templateMeta.SetName(interactable, "Interactable Save Cube");
        TransformComponent interactableTransform;
        interactableTransform.position = { 0.0f, 0.5f, -2.0f };
        interactableTransform.scale = { 0.8f, 0.8f, 0.8f };
        templateComponents.AddComponent(interactable, interactableTransform);
        templateComponents.AddComponent(interactable, MeshComponent{ "builtin://cube" });
        MaterialComponent interactableMaterial;
        interactableMaterial.albedo = { 0.95f, 0.58f, 0.26f };
        interactableMaterial.specular = 0.02f;
        interactableMaterial.shininess = 4.0f;
        templateComponents.AddComponent(interactable, interactableMaterial);
        ColliderComponent trigger;
        trigger.halfExtents = { 1.2f, 1.2f, 1.2f };
        trigger.mode = CollisionMode::Trigger;
        templateComponents.AddComponent(interactable, trigger);
        templateComponents.AddComponent(interactable, TagComponent{ "Interactable" });
        if (!scriptPath.empty())
        {
            ScriptComponent script;
            script.ScriptPath = std::filesystem::relative(scriptPath, project.rootPath).generic_string();
            templateComponents.AddComponent(interactable, script);
        }

        const Entity prompt = templateEntities.CreateEntity();
        templateMeta.SetName(prompt, "Interact Prompt");
        RuntimeUIComponent promptUi;
        promptUi.type = RuntimeUIElementType::Text;
        promptUi.anchor = RuntimeUIAnchor::BottomCenter;
        promptUi.text = "Press E to interact";
        promptUi.offsetX = 0.0f;
        promptUi.offsetY = 72.0f;
        promptUi.width = 360.0f;
        promptUi.height = 48.0f;
        templateComponents.AddComponent(prompt, promptUi);

        const Entity light = templateEntities.CreateEntity();
        templateMeta.SetName(light, "Retro Directional Light");
        TransformComponent lightTransform;
        lightTransform.position = { -2.0f, 4.0f, 3.0f };
        templateComponents.AddComponent(light, lightTransform);
        LightComponent lightComponent;
        lightComponent.direction = glm::normalize(glm::vec3(-0.45f, -1.0f, -0.25f));
        lightComponent.color = glm::vec3(1.0f, 0.92f, 0.78f);
        lightComponent.intensity = 1.15f;
        templateComponents.AddComponent(light, lightComponent);
    }

    SceneSerializer::Save(scenePath.string(), templateEntities, templateComponents, templateMeta);
    return true;
}

bool Editor::DrawRuntimeUIOverlay(const ImVec2& sceneImageMin, const ImVec2& sceneImageMax, const int viewportWidth, const int viewportHeight)
{
    if (viewportWidth <= 0 || viewportHeight <= 0)
    {
        return false;
    }

    if (engineMode == EngineMode::Play)
    {
        return UISystem::DrawInRegion(*entityMgr, *compMgr, sceneImageMin, viewportWidth, viewportHeight);
    }

    ImDrawList* drawList = ImGui::GetWindowDrawList();
    const ImVec2 mousePos = ImGui::GetMousePos();
    static Entity draggingEntity{};
    static ImVec2 lastMousePos{};
    static bool draggedRuntimeUi = false;
    bool consumedInput = false;

    for (EntityID id = 0; id < entityMgr->GetMaxEntities(); ++id)
    {
        const Entity entity = entityMgr->GetEntity(id);
        if (!entityMgr->IsAlive(entity) || !compMgr->HasComponent<RuntimeUIComponent>(entity))
        {
            continue;
        }

        auto& ui = compMgr->GetComponent<RuntimeUIComponent>(entity);
        if (!ui.visible || !ui.isScreenUI)
        {
            continue;
        }

        const bool isCanvas = ui.isCanvasRoot || ui.type == RuntimeUIElementType::Canvas;
        ImVec2 min = sceneImageMin;
        ImVec2 max = sceneImageMax;
        if (!isCanvas)
        {
            const auto rect = UISystem::GetRectForEditor(ui, viewportWidth, viewportHeight);
            min = ImVec2(sceneImageMin.x + rect.position.x, sceneImageMin.y + rect.position.y);
            max = ImVec2(min.x + rect.size.x, min.y + rect.size.y);
        }

        const bool hovered = mousePos.x >= min.x && mousePos.x <= max.x && mousePos.y >= min.y && mousePos.y <= max.y;
        const bool isSelected = entity.id == selectedEntity.id;
        const ImU32 outlineColor = isSelected
            ? IM_COL32(255, 220, 80, 255)
            : IM_COL32(90, 180, 255, 200);
        drawList->AddRect(min, max, outlineColor, 0.0f, 0, isSelected ? 2.5f : 1.5f);
        drawList->AddText(ImVec2(min.x + 4.0f, min.y + 4.0f), outlineColor, meta.GetName(entity).c_str());

        if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
        {
            selectedEntity = entity;
            draggingEntity = entity;
            lastMousePos = mousePos;
            consumedInput = true;
        }
    }

    if (draggingEntity && (!entityMgr->IsAlive(draggingEntity) || !compMgr->HasComponent<RuntimeUIComponent>(draggingEntity)))
    {
        draggingEntity = {};
    }

    if (draggingEntity && ImGui::IsMouseDown(ImGuiMouseButton_Left) &&
        compMgr->HasComponent<RuntimeUIComponent>(draggingEntity))
    {
        auto& ui = compMgr->GetComponent<RuntimeUIComponent>(draggingEntity);
        if (!ui.isCanvasRoot && ui.type != RuntimeUIElementType::Canvas)
        {
            const ImVec2 delta(mousePos.x - lastMousePos.x, mousePos.y - lastMousePos.y);
            ui.offsetX += delta.x;
            ui.offsetY += delta.y;
            consumedInput = consumedInput || (delta.x != 0.0f || delta.y != 0.0f);
            draggedRuntimeUi = draggedRuntimeUi || (delta.x != 0.0f || delta.y != 0.0f);
        }

        lastMousePos = mousePos;
    }
    else if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
    {
        if (draggingEntity && draggedRuntimeUi)
        {
            CommitSceneEdit("Move runtime UI");
        }
        draggingEntity = {};
        draggedRuntimeUi = false;
    }

    return consumedInput;
}

void Editor::EnsureDefaultDirectionalLight()
{
    for (uint32_t id = 0; id < entityMgr->GetMaxEntities(); ++id)
    {
        const Entity entity = entityMgr->GetEntity(id);
        if (entityMgr->IsAlive(entity) && compMgr->HasComponent<LightComponent>(entity))
        {
            if (!compMgr->HasComponent<TransformComponent>(entity))
            {
                TransformComponent transform;
                transform.position = GetSpawnPositionInFrontOfCamera(8.0f);
                compMgr->AddComponent(entity, transform);
            }
            return;
        }
    }

    CreateDirectionalLightEntity(nullptr, false);
}

void Editor::ApplyAssetToSelectedEntity(const AssetInfo& asset)
{
    if (!selectedEntity || !entityMgr->IsAlive(selectedEntity))
    {
        return;
    }

    if (asset.type == AssetType::Model)
    {
        if (!compMgr->HasComponent<TransformComponent>(selectedEntity))
        {
            compMgr->AddComponent(selectedEntity, TransformComponent{});
        }

        if (!compMgr->HasComponent<MeshComponent>(selectedEntity))
        {
            compMgr->AddComponent(selectedEntity, MeshComponent{});
        }

        auto& mesh = compMgr->GetComponent<MeshComponent>(selectedEntity);
        mesh.meshPath = asset.path;

        if (!compMgr->HasComponent<MaterialComponent>(selectedEntity))
        {
            compMgr->AddComponent(selectedEntity, MaterialComponent{});
        }
        CommitSceneEdit("Assign model asset");
    }
    else if (asset.type == AssetType::Texture && compMgr->HasComponent<MaterialComponent>(selectedEntity))
    {
        auto& material = compMgr->GetComponent<MaterialComponent>(selectedEntity);
        material.albedoTexture = asset.path;
        material.useTexture = true;
        CommitSceneEdit("Assign texture asset");
    }
    else if (asset.type == AssetType::Material)
    {
        if (!compMgr->HasComponent<MaterialComponent>(selectedEntity))
        {
            compMgr->AddComponent(selectedEntity, MaterialComponent{});
        }

        auto& material = compMgr->GetComponent<MaterialComponent>(selectedEntity);
        std::string error;
        if (LoadMaterialAsset(asset.path, material, error))
        {
            CommitSceneEdit("Assign material asset");
        }
        else
        {
            EditorConsole::Error("[Material] " + error);
        }
    }
    else if (asset.type == AssetType::Script)
    {
        if (!compMgr->HasComponent<ScriptComponent>(selectedEntity))
        {
            compMgr->AddComponent(selectedEntity, ScriptComponent{});
        }

        auto& script = compMgr->GetComponent<ScriptComponent>(selectedEntity);
        script.ScriptPath = asset.path;
        CommitSceneEdit("Assign script asset");
    }
    else if (asset.type == AssetType::Audio)
    {
        if (!compMgr->HasComponent<AudioSourceComponent>(selectedEntity))
        {
            compMgr->AddComponent(selectedEntity, AudioSourceComponent{});
        }

        auto& audio = compMgr->GetComponent<AudioSourceComponent>(selectedEntity);
        audio.path = asset.path;
        CommitSceneEdit("Assign audio asset");
    }
}

// Editor Drawing
void Editor::Draw()
{
	

    if(!ProjectManager::HasActiveProject())
		return;

    PollPackageBuild();
    PollLightingBake();
    (void)universalSearchBuildQueue.Tick(commandSearchIndex, 512);
    SanitizeSelection();


    const auto& project = ProjectManager::GetActive();
    RefreshProjectEditorPreferences();
    if (defaultLightProjectFile != project.projectFile)
    {
        defaultLightProjectFile = project.projectFile;
        EnsureDefaultDirectionalLight();
    }
    if (onboardingProjectFile != project.projectFile)
    {
        onboardingProjectFile = project.projectFile;
        showOnboardingPanel = ShouldAutoOpenOnboarding(project);
    }
	AppState appState = AppState::Editor;
    
    BeginDockSpace();

    ImGui::TextColored(
        engineMode == EngineMode::Play
        ? ImVec4(0.2f, 1.0f, 0.2f, 1.0f)
        : ImVec4(1.0f, 1.0f, 0.2f, 1.0f),
        engineMode == EngineMode::Play ? "MODE: PLAY" : "MODE: EDITOR"
    );
    if (sceneDirty)
    {
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(1.0f, 0.74f, 0.25f, 1.0f), "Unsaved scene");
    }


    ImGuiIO& io = ImGui::GetIO();

    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_S))
    {
        (void)commandRegistry.Execute("scene.save");
    }

    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_O))
    {
        RequestSceneAction(PendingSceneAction::ReloadScene);
    }

    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Z))
    {
        UndoSceneEdit();
    }

    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Y))
    {
        RedoSceneEdit();
    }

    const bool allowGlobalShortcut = !io.WantTextInput;
    if (allowGlobalShortcut && ImGui::IsKeyPressed(ImGuiKey_F5))
    {
        (void)commandRegistry.Execute("play.toggle");
    }

    if (allowGlobalShortcut && ImGui::IsKeyPressed(ImGuiKey_F1))
    {
        showOnboardingPanel = true;
        panelRegistry.SetOpen("learning-help", true);
    }

    if (allowGlobalShortcut && io.KeyCtrl && !io.KeyShift && ImGui::IsKeyPressed(ImGuiKey_B))
    {
        showBuildSettingsPanel = true;
    }

    if (allowGlobalShortcut && io.KeyCtrl && io.KeyShift && ImGui::IsKeyPressed(ImGuiKey_B))
    {
        showBuildSettingsPanel = true;
        if (buildSettingsDirty)
        {
            EditorConsole::Error("[Project] Save build settings before packaging.");
        }
        else
        {
            PackageProject();
        }
    }

    if (allowGlobalShortcut && io.KeyCtrl && io.KeyShift && ImGui::IsKeyPressed(ImGuiKey_A))
    {
        (void)commandRegistry.Execute("scene.add-entity");
    }
    if (allowGlobalShortcut && io.KeyCtrl && io.KeyShift && ImGui::IsKeyPressed(ImGuiKey_P))
    {
        showCommandPalette = true;
    }
    if (allowGlobalShortcut && io.KeyCtrl && io.KeyAlt && ImGui::IsKeyPressed(ImGuiKey_V))
    {
        showVisualScriptingWindow = true;
        ApplyLayoutPreset(EditorLayoutPreset::VisualGraph);
        visualGraphEditor.requestFocus = true;
    }

    static char newSceneNameBuffer[128] = "Main";
    static int newSceneTemplateIndex = 0;
    static bool requestSceneCreatePopup = false;

// Top Bar
    if (ImGui::BeginMainMenuBar())
    {
        if (ImGui::BeginMenu("File"))
        {
            if (ImGui::MenuItem("Add Scene..."))
            {
                newSceneTemplateIndex = 0;
                requestSceneCreatePopup = true;
            }

            if (ImGui::MenuItem("Save Scene", "Ctrl+S"))
                (void)commandRegistry.Execute("scene.save");

            if (ImGui::MenuItem("Load Scene", "Ctrl+O"))
            {
                RequestSceneAction(PendingSceneAction::ReloadScene);
            }

            if (selectedEntity && entityMgr->IsAlive(selectedEntity) && ImGui::MenuItem("Save Selected As Prefab"))
            {
                SaveSelectedAsPrefab();
            }

            if (ImGui::MenuItem("Close Project"))
            {
                appState = AppState::Startup;
            }

            if (ImGui::MenuItem("Exit"))
                RequestSceneAction(PendingSceneAction::ExitEditor);

            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Edit"))
        {
            if (ImGui::MenuItem("Undo", "Ctrl+Z", false, sceneHistoryIndex > 0))
            {
                UndoSceneEdit();
            }
            if (ImGui::MenuItem("Redo", "Ctrl+Y", false, sceneHistoryIndex >= 0 && sceneHistoryIndex + 1 < static_cast<int>(sceneHistory.size())))
            {
                RedoSceneEdit();
            }
            ImGui::Separator();

            if (ImGui::MenuItem("Add Entity", "Ctrl+Shift+A"))
            {
                (void)commandRegistry.Execute("scene.add-entity");
            }

            if (ImGui::MenuItem("Add Directional Light"))
            {
                CreateDirectionalLightEntity();
                CommitSceneEdit("Add directional light");
            }

            if (selectedEntity && entityMgr->IsAlive(selectedEntity))
            {
                if (ImGui::MenuItem("Duplicate Selected"))
                {
                    Entity clone = entityMgr->CreateEntity();
                    CloneKnownComponents(*compMgr, selectedEntity, clone);
                    meta.SetName(clone, meta.GetName(selectedEntity) + " (1)");
                    selectedEntity = clone;
                    CommitSceneEdit("Duplicate entity");
                }

                if (ImGui::MenuItem("Delete Selected"))
                {
                    RemoveKnownComponents(*compMgr, selectedEntity);
                    entityMgr->DestroyEntity(selectedEntity);
                    meta.Remove(selectedEntity);
                    selectedEntity = {};
                    CommitSceneEdit("Delete entity");
                }
            }

            
            

            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("View"))
        {
            if (ImGui::BeginMenu("Layout Preset"))
            {
                for (const EditorLayoutSpec& spec : EditorLayout::Presets())
                {
                    const bool active = activeLayoutPreset == spec.preset;
                    if (ImGui::MenuItem(spec.name.c_str(), nullptr, active))
                    {
                        ApplyLayoutPreset(spec.preset);
                    }
                }
                ImGui::EndMenu();
            }
            if (ImGui::MenuItem("Reset Current Layout")) rebuildDockLayout = true;
            if (ImGui::BeginMenu("Panels"))
            {
                for (const auto& panel : panelRegistry.Panels())
                {
                    bool open = panelRegistry.IsOpen(panel.id);
                    if (ImGui::MenuItem(panel.title.c_str(), nullptr, &open))
                    {
                        panelRegistry.SetOpen(panel.id, open);
                    }
                }
                ImGui::Separator();
                if (ImGui::MenuItem("Reset Panel Visibility")) panelRegistry.ResetDefaults();
                ImGui::EndMenu();
            }
            ImGui::Separator();
            ImGui::MenuItem("Editor Preferences", nullptr, &showEditorPreferences);
            if (ImGui::MenuItem("Command Palette", "Ctrl+Shift+P")) showCommandPalette = true;
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Scripts"))
        {
            if (ImGui::MenuItem("Visual Scripting", "Ctrl+Alt+V"))
            {
                showVisualScriptingWindow = true;
                ApplyLayoutPreset(EditorLayoutPreset::VisualGraph);
                visualGraphEditor.requestFocus = true;
            }
            if (ImGui::MenuItem("New Script"))
            {
                requestCreateScriptPopup = true;
            }

            if (activeScriptIndex >= 0)
            {
                if (ImGui::MenuItem("Save Active Script", "Ctrl+S"))
                {
                    SaveScript(openScripts[activeScriptIndex]);
                }
            }

            ImGui::Separator();

            ImGui::MenuItem("Script Errors", nullptr, &showScriptErrorsPanel);
            if (ImGui::MenuItem("Generate Lua API Docs / Stubs") && scriptSystem != nullptr && ProjectManager::HasActiveProject())
            {
                const auto output = ProjectManager::GetActive().rootPath / "Generated" / "Lua";
                const bool generated = scriptSystem->GenerateApiArtifacts(output / "MiniEngine-Lua-API.md", output / "MiniEngine.lua");
                statusText = generated ? "Generated Lua API docs and language-server stub" : "Lua API generation failed";
                statusTimer = 3.0f;
            }

            ImGui::Separator();

            if (ImGui::MenuItem("Lua Documentation"))
            {
                ShellExecuteA(
                    nullptr,
                    "open",
                    "https://www.lua.org/manual/5.4/",
                    nullptr,
                    nullptr,
                    SW_SHOWNORMAL
                );
            }

            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Tools"))
        {
            if (ImGui::MenuItem("Render Profiles...")) showRenderProfilesPanel = true;
            if (ImGui::MenuItem("Machine Tuning..."))
            {
                showMachineTuningPanel = true;
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Physics & Navigation...")) panelRegistry.SetOpen("physics-navigation", true);
            if (ImGui::MenuItem("Audio, Dialogue & Runtime UI...")) panelRegistry.SetOpen("media-ui", true);
            if (ImGui::MenuItem("World Streaming...")) panelRegistry.SetOpen("world-streaming", true);

            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Debug"))
        {
            ImGui::MenuItem(
                "Project Health",
                nullptr,
                &showProjectHealthPanel
            );
            ImGui::MenuItem(
                "Input Debug Overlay",
                nullptr,
                &showInputDebug
            );
            ImGui::MenuItem(
                "Input Bindings",
                nullptr,
                &showInputBindingsPanel
            );
            if (renderer != nullptr)
            {
                ImGui::MenuItem(
                    "Collision Debug Overlay",
                    nullptr,
                    &renderer->collisionDebugVisible
                );
                ImGui::MenuItem(
                    "Grounded Indicator",
                    nullptr,
                    &renderer->collisionGroundedVisible
                );
                ImGui::MenuItem(
                    "Velocity Indicator",
                    nullptr,
                    &renderer->collisionVelocityVisible
                );
                ImGui::MenuItem(
                    "Navigation Links",
                    nullptr,
                    &renderer->navigationDebugVisible
                );
                ImGui::MenuItem(
                    "Light Gizmos",
                    nullptr,
                    &renderer->lightGizmoVisible
                );
            }

            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Scene"))
        {
            if (ImGui::MenuItem("Add Scene..."))
            {
                newSceneTemplateIndex = 0;
                requestSceneCreatePopup = true;
            }

            ImGui::Separator();
            if (ImGui::MenuItem("Environment"))
            {
                showEnvironmentPanel = true;
                FindOrCreateEnvironmentEntity(false);
            }
            if (ImGui::MenuItem("Post Processing"))
            {
                showPostProcessPanel = true;
            }
            if (ImGui::MenuItem("Bake Lighting", nullptr, false, !lightingBake.running))
            {
                (void)commandRegistry.Execute("scene.bake-lighting");
            }

            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Build"))
        {
            if (ImGui::MenuItem("Build Settings", "Ctrl+B"))
            {
                showBuildSettingsPanel = true;
            }

            if (ImGui::MenuItem("Release Manager"))
            {
                panelRegistry.SetOpen("release-manager", true);
            }

            if (ImGui::MenuItem("Build Project", "Ctrl+Shift+B", false, !packageBuildRunning))
            {
                if (buildSettingsDirty)
                {
                    EditorConsole::Error("[Project] Save build settings before packaging.");
                }
                else
                {
                    PackageProject();
                }
            }

            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Help"))
        {
            ImGui::MenuItem("Onboarding Guide", "F1", &showOnboardingPanel);
            if (ImGui::MenuItem("Learning & Context Help"))
            {
                panelRegistry.SetOpen("learning-help", true);
            }

            if (ImGui::MenuItem("Getting Started"))
            {
                OpenRepoRelativePath("docs/GETTING_STARTED.md");
            }

            if (ImGui::MenuItem("First Game Tutorial"))
            {
                OpenRepoRelativePath("docs/FIRST_GAME_TUTORIAL.md");
            }

            if (ImGui::MenuItem("Troubleshooting"))
            {
                OpenRepoRelativePath("docs/TROUBLESHOOTING.md");
            }

            ImGui::EndMenu();
        }

        if(ImGui::Button(engineMode == EngineMode::Play ? "Stop (F5)" : "Play (F5)"))
        {
            (void)commandRegistry.Execute("play.toggle");
		}

        ImGui::EndMainMenuBar();
    }

    if (requestSceneCreatePopup)
    {
        ImGui::OpenPopup("Create Scene");
        requestSceneCreatePopup = false;
    }

    if (ImGui::BeginPopupModal("Create Scene", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::InputText("Scene Name", newSceneNameBuffer, IM_ARRAYSIZE(newSceneNameBuffer));
        ImGui::Combo("Scene Type", &newSceneTemplateIndex, kSceneTemplateNames, IM_ARRAYSIZE(kSceneTemplateNames));

        const bool canCreateScene = newSceneNameBuffer[0] != '\0';
        if (!canCreateScene)
        {
            ImGui::BeginDisabled();
        }

        if (ImGui::Button("Create", ImVec2(120.0f, 0.0f)))
        {
            std::filesystem::path createdScenePath;
            if (ProjectManager::CreateScene(newSceneNameBuffer, &createdScenePath))
            {
                PopulateSceneTemplate(createdScenePath, newSceneTemplateIndex);
                LoadActiveProjectScene();
                RefreshAssetDatabase();
                statusText = "Created scene: " + createdScenePath.filename().string();
                statusTimer = 2.0f;
            }

            strcpy_s(newSceneNameBuffer, "Main");
            newSceneTemplateIndex = 0;
            ImGui::CloseCurrentPopup();
        }

        if (!canCreateScene)
        {
            ImGui::EndDisabled();
        }

        ImGui::SameLine();

        if (ImGui::Button("Cancel", ImVec2(120.0f, 0.0f)))
        {
            strcpy_s(newSceneNameBuffer, "Main");
            newSceneTemplateIndex = 0;
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }

    DrawUnsavedSceneChangesModal();
    MaybeWriteAutosaveSnapshot();
    DrawAddEntityModal();



    if (requestCreateScriptPopup)
    {
        ImGui::OpenPopup("Create Lua Script");
        requestCreateScriptPopup = false;
    }

    if (!openScripts.empty())
    {
		DrawScriptDocsPanel();
    }

    DrawOwnedPanels(BuildPanelContext());
}

void Editor::SanitizeSelection()
{
    if (selectedEntity && !entityMgr->IsAlive(selectedEntity))
    {
        selectedEntity = {};
    }

    if (renamingEntity && !entityMgr->IsAlive(renamingEntity))
    {
        renamingEntity = {};
    }
    if (selectedEntity && entityMgr->IsAlive(selectedEntity) && !workspace.IsSelected(selectedEntity))
    {
        workspace.Select(selectedEntity, false);
    }
}

void Editor::DrawAddEntityModal()
{
    if (showAddEntityModal)
    {
        ImGui::OpenPopup("Add Entity");
        showAddEntityModal = false;
    }

    ImGui::SetNextWindowSize(ImVec2(620.0f, 520.0f), ImGuiCond_FirstUseEver);
    if (!ImGui::BeginPopupModal("Add Entity", nullptr, ImGuiWindowFlags_NoSavedSettings))
    {
        return;
    }

    DrawStatusPill("Create Scene Object", EditorTheme::Color(EditorColorRole::Info));
    ImGui::SameLine();
    ImGui::TextDisabled("Search, pick a category, or reuse a recent template.");
    ImGui::Separator();
    if (entitySearchSession.ConsumeFocusRequest())
    {
        ImGui::SetKeyboardFocusHere();
    }
    ImGui::InputTextWithHint("##AddEntitySearch", "Search entities, lighting, audio, VFX, volumes...", addEntitySearch, IM_ARRAYSIZE(addEntitySearch));

    entitySearchSession.SetQuery(addEntitySearch);
    MiniEngine::EditorSearchQuery entityQuery;
    entityQuery.text = entitySearchSession.Query();
    entityQuery.contexts = { "add-entity" };
    entityQuery.maximumResults = std::size(kEntityTemplates);
    const auto entityResults = entitySearchIndex.Search(entityQuery);
    std::unordered_set<std::string> matchingEntityIds;
    for (const auto& result : entityResults)
    {
        matchingEntityIds.insert(result.item.id);
    }
    bool created = false;

    if (!recentEntityTemplates.empty())
    {
        ImGui::SeparatorText("Recent");
        for (const EditorEntityTemplate recent : recentEntityTemplates)
        {
            const EntityTemplateInfo* info = FindTemplateInfo(recent);
            if (info == nullptr)
            {
                continue;
            }

            if (ImGui::Button(info->label, ImVec2(132.0f, 28.0f)))
            {
                CreateEntityFromTemplate(recent);
                created = true;
            }
            SameLineIfRoom(146.0f);
        }
        ImGui::NewLine();
    }

    const char* currentCategory = "";
    for (const EntityTemplateInfo& info : kEntityTemplates)
    {
        const std::string searchId = "entity." + std::to_string(static_cast<int>(info.type));
        if (!matchingEntityIds.contains(searchId))
        {
            continue;
        }

        if (std::string(currentCategory) != info.category)
        {
            currentCategory = info.category;
            ImGui::SeparatorText(currentCategory);
        }

        ImGui::PushID(static_cast<int>(info.type));
        ImGui::BeginChild("TemplateCard", ImVec2(0.0f, 76.0f), true);
        DrawStatusPill(info.label, EditorTheme::Color(EditorColorRole::Info));
        ImGui::SameLine();
        ImGui::TextDisabled("%s", info.category);
        const auto reason = std::find_if(entityResults.begin(), entityResults.end(), [&](const auto& result)
            { return result.item.id == searchId; });
        if (reason != entityResults.end() && !reason->reasons.empty())
        {
            ImGui::SameLine();
            ImGui::TextDisabled("(%s)", MiniEngine::EditorSearchReasonText(reason->reasons.front()));
        }
        ImGui::TextWrapped("%s", info.description);
        if (ImGui::Button("Create", ImVec2(78.0f, 28.0f)))
        {
            CreateEntityFromTemplate(info.type);
            created = true;
        }
        ImGui::EndChild();
        ImGui::PopID();
    }

    ImGui::Separator();
    if (ImGui::Button("Close", ImVec2(120.0f, 0.0f)) || created)
    {
        ImGui::CloseCurrentPopup();
    }

    ImGui::EndPopup();
}

void Editor::DrawLightingBakeOverlay(const ImVec2& sceneImageMin, const ImVec2& sceneImageMax)
{
    if (!lightingBake.running && !lightingBake.hasResult)
    {
        return;
    }

    const float width = sceneImageMax.x - sceneImageMin.x;
    if (width <= 120.0f)
    {
        return;
    }

    const float overlayHeight = 44.0f;
    const ImVec2 min(sceneImageMin.x + 16.0f, sceneImageMax.y - overlayHeight - 16.0f);
    const ImVec2 max(sceneImageMax.x - 16.0f, sceneImageMax.y - 16.0f);
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    drawList->AddRectFilled(min, max, IM_COL32(18, 20, 26, 230), 6.0f);
    drawList->AddRect(min, max, IM_COL32(90, 120, 165, 210), 6.0f);

    const float progress = std::clamp(lightingBake.progress, 0.0f, 1.0f);
    const ImVec2 barMin(min.x + 12.0f, max.y - 16.0f);
    const ImVec2 barMax(max.x - 12.0f, max.y - 8.0f);
    drawList->AddRectFilled(barMin, barMax, IM_COL32(45, 50, 62, 255), 4.0f);
    drawList->AddRectFilled(
        barMin,
        ImVec2(barMin.x + (barMax.x - barMin.x) * progress, barMax.y),
        IM_COL32(238, 192, 42, 255),
        4.0f);

    const std::string title = lightingBake.running ? "Baking Lighting" : "Lighting Bake";
    const std::string body = lightingBake.running
        ? lightingBake.step + "  " + std::to_string(static_cast<int>(progress * 100.0f)) + "%"
        : lightingBake.lastSummary;
    drawList->AddText(ImVec2(min.x + 12.0f, min.y + 7.0f), IM_COL32(245, 247, 252, 255), title.c_str());
    drawList->AddText(ImVec2(min.x + 138.0f, min.y + 7.0f), IM_COL32(176, 186, 204, 255), body.c_str());
}

void Editor::DrawEnvironmentPanel()
{
    if (!ImGui::Begin("Environment", &showEnvironmentPanel))
    {
        ImGui::End();
        return;
    }

    const Entity environmentEntity = FindOrCreateEnvironmentEntity(false);
    if (!environmentEntity || !compMgr->HasComponent<EnvironmentComponent>(environmentEntity))
    {
        DrawInfoBox("environment-missing", "Environment Unavailable", "The scene environment entity could not be created.", EditorTheme::Color(EditorColorRole::Error));
        ImGui::End();
        return;
    }

    auto& environment = compMgr->GetComponent<EnvironmentComponent>(environmentEntity);
    DrawStatusPill("Scene Environment", EditorTheme::Color(EditorColorRole::Info));
    ImGui::SameLine();
    if (ImGui::SmallButton("Select"))
    {
        selectedEntity = environmentEntity;
    }
    ImGui::Separator();

    ImGui::ColorEdit3("Ambient Color", &environment.ambientColor.x);
    ImGui::ColorEdit3("Sky Color", &environment.skyColor.x);
    char skyboxBuffer[260] = {};
    strncpy_s(skyboxBuffer, environment.skyboxPath.c_str(), sizeof(skyboxBuffer) - 1);
    if (ImGui::InputText("Skybox / LUT Path", skyboxBuffer, IM_ARRAYSIZE(skyboxBuffer)))
    {
        environment.skyboxPath = skyboxBuffer;
    }
    if (ImGui::BeginDragDropTarget())
    {
        std::string assetPath;
        if (AcceptAssetPayload(kAssetPayloadTexture, assetPath))
        {
            environment.skyboxPath = assetPath;
        }
        ImGui::EndDragDropTarget();
    }

    ImGui::SeparatorText("Fog");
    ImGui::Checkbox("Global Fog", &environment.globalFog);
    ImGui::ColorEdit3("Fog Color", &environment.fogColor.x);
    ImGui::DragFloat("Fog Start", &environment.fogStart, 0.25f, 0.0f, environment.fogEnd);
    ImGui::DragFloat("Fog End", &environment.fogEnd, 0.25f, environment.fogStart + 0.1f, 1000.0f);
    ImGui::DragFloat("Fog Density", &environment.fogDensity, 0.001f, 0.0f, 1.0f);

    ImGui::SeparatorText("Exposure / Time");
    ImGui::DragFloat("Exposure", &environment.exposure, 0.01f, 0.1f, 8.0f);
    ImGui::Checkbox("Time-of-Day Hooks", &environment.timeOfDayEnabled);
    ImGui::SliderFloat("Time of Day", &environment.timeOfDay, 0.0f, 24.0f, "%.2f");

    ImGui::SeparatorText("GI / Bounce Lighting");
    ImGui::Checkbox("Global Illumination", &environment.globalIllumination);
    ImGui::DragInt("Bounce Count", &environment.bounceCount, 1.0f, 0, 8);
    ImGui::DragFloat("Bounce Intensity", &environment.bounceIntensity, 0.01f, 0.0f, 4.0f);

    if (renderer != nullptr)
    {
        renderer->exposure = environment.exposure;
        renderer->retroSettings.distanceFog = environment.globalFog;
        renderer->retroSettings.fogStart = environment.fogStart;
        renderer->retroSettings.fogEnd = environment.fogEnd;
        renderer->retroSettings.fogColor = environment.fogColor;
        const auto& lighting = renderer->GetLightingFrame();
        ImGui::SeparatorText("Realtime Lighting Budget");
        ImGui::Text("Lights: %zu / %zu considered", lighting.lights.size(), lighting.considered);
        ImGui::TextDisabled("Range culled %zu | frustum culled %zu | budget culled %zu | shadow slices %zu", lighting.culledByRange, lighting.culledByFrustum, lighting.culledByBudget, lighting.shadowAtlas.size());
        if (lighting.shadowAtlasSize > 0) ImGui::TextDisabled("Shadow atlas: %dx%d (profile/device bounded)", lighting.shadowAtlasSize, lighting.shadowAtlasSize);
        for (const auto& warning : lighting.warnings) DrawMutedWrapped(warning.c_str());
        if (ImGui::TreeNode("Per-Light Estimated Cost"))
        {
            std::vector<LightComponent> lightComponents;
            for (EntityID id = 0; id < entityMgr->GetMaxEntities(); ++id)
            {
                const Entity entity = entityMgr->GetEntity(id);
                if (entityMgr->IsAlive(entity) && compMgr->HasComponent<LightComponent>(entity))
                    lightComponents.push_back(compMgr->GetComponent<LightComponent>(entity));
            }
            const int quality = static_cast<int>(renderer->GetActiveRenderProfile().quality);
            const auto preset = MiniEngine::RenderWorkflow::Preset(quality <= 0 ? "Potato" : (quality >= 2 ? "High" : "Balanced"));
            const auto budget = MiniEngine::RenderWorkflow::BuildLightingBudget(lightComponents, preset);
            ImGui::Text("Estimated %.2f ms | shadow %.2f MiB / %.2f MiB", budget.estimatedMilliseconds,
                static_cast<double>(budget.totalShadowBytes) / (1024.0 * 1024.0),
                static_cast<double>(preset.atlasBudgetBytes) / (1024.0 * 1024.0));
            for (const auto& item : budget.lights)
                ImGui::BulletText("Light %zu: %.2f ms, %.2f MiB - %s", item.index, item.estimatedMilliseconds,
                    static_cast<double>(item.shadowBytes) / (1024.0 * 1024.0), item.explanation.c_str());
            for (const auto& warning : budget.warnings)
                ImGui::TextColored(EditorTheme::Color(EditorColorRole::Warning), "%s", warning.c_str());
            ImGui::TreePop();
        }
        if (renderer->GetShadowAtlasTextureID() != 0 && ImGui::TreeNode("Shadow Atlas Preview"))
        {
            ImGui::Image((ImTextureID)(intptr_t)renderer->GetShadowAtlasTextureID(), ImVec2(192.0f, 192.0f), ImVec2(0, 1), ImVec2(1, 0));
            for (const auto& slice : lighting.shadowAtlas)
                ImGui::BulletText("Light %u cascade %d: %d,%d %dx%d%s", slice.light.id, slice.cascade, slice.x, slice.y, slice.size, slice.size, slice.cached ? " cache eligible" : "");
            ImGui::TreePop();
        }
    }

    ImGui::Separator();
    if (ImGui::Button("Add Local Fog Volume", ImVec2(180.0f, 30.0f)))
    {
        CreateEntityFromTemplate(EditorEntityTemplate::LocalFogVolume);
    }
    SameLineIfRoom(140.0f);
    if (!lightingBake.running)
    {
        if (ImGui::Button("Bake Lighting", ImVec2(130.0f, 30.0f))) StartLightingBake();
    }
    else
    {
        ImGui::ProgressBar(lightingBake.progress, ImVec2(220.0f, 0.0f), lightingBake.step.c_str());
        ImGui::SameLine();
        if (ImGui::Button("Cancel Bake"))
        {
            lightingBake.running = false;
            lightingBake.hasResult = false;
            lightingBake.step = "Cancelled";
            lightingBake.lastSummary = "Bake cancelled before publication; no partial result was published.";
            EditorConsole::Warn("[Lighting] " + lightingBake.lastSummary);
        }
    }
    if (!lightingBake.lastSummary.empty()) ImGui::TextDisabled("%s", lightingBake.lastSummary.c_str());

    ImGui::End();
}

void Editor::DrawPostProcessPanel()
{
    if (!ImGui::Begin("Post Processing", &showPostProcessPanel))
    {
        ImGui::End();
        return;
    }

    if (renderer == nullptr)
    {
        DrawInfoBox("post-no-renderer", "Renderer Unavailable", "Post-process settings need an active renderer.", EditorTheme::Color(EditorColorRole::Error));
        ImGui::End();
        return;
    }

    DrawStatusPill("Global Post Process", EditorTheme::Color(EditorColorRole::Info));
    ImGui::Separator();
    ImGui::Checkbox("Enabled", &renderer->postProcessingEnabled);
    ImGui::DragFloat("Exposure", &renderer->exposure, 0.01f, 0.1f, 8.0f);
    ImGui::DragFloat("Contrast", &renderer->contrast, 0.01f, 0.0f, 3.0f);
    ImGui::DragFloat("Saturation", &renderer->saturation, 0.01f, 0.0f, 3.0f);
    ImGui::Checkbox("Vignette", &renderer->vignette);
    ImGui::DragFloat("Vignette Strength", &renderer->vignetteStrength, 0.01f, 0.0f, 1.5f);
    ImGui::DragFloat("Chromatic Aberration", &renderer->chromaticAberration, 0.001f, 0.0f, 0.03f);
    DrawMutedWrapped("The ordered HDR chain resolves volume overrides, bloom, exposure, tone mapping, .cube LUT grading, lens effects, FXAA, and one final sRGB conversion. Low profiles skip bloom.");
    const auto& activePost = renderer->GetResolvedPostProcess();
    ImGui::TextDisabled("Active contributors: %zu | passes: %zu", activePost.contributors.size(), renderer->GetPostProcessPasses().size());
    if (ImGui::TreeNode("Contribution Breakdown"))
    {
        const auto contributions = MiniEngine::RenderWorkflow::ExplainPostStack(activePost, {});
        for (const auto& contribution : contributions)
        {
            ImGui::Text("%s: %.2f", contribution.pass.c_str(), contribution.weight);
            ImGui::SameLine();
            ImGui::TextDisabled("%s", contribution.explanation.c_str());
        }
        ImGui::TreePop();
    }
    if (ImGui::TreeNode("LUT Before / After"))
    {
        static float lutSplit = 0.5f;
        ImGui::SliderFloat("Split", &lutSplit, 0.0f, 1.0f);
        if (!activePost.lutPath.empty() && ProjectManager::HasActiveProject())
        {
            const auto lutPath = ProjectManager::GetActive().rootPath / activePost.lutPath;
            const auto loadedLut = PostProcessPipeline::LoadCubeLut(lutPath);
            if (loadedLut)
            {
                const auto preview = MiniEngine::RenderWorkflow::PreviewLut(
                    loadedLut.Value(), glm::vec3(0.72f, 0.42f, 0.18f), activePost.lutIntensity, lutSplit);
                ImGui::ColorButton("Before", ImVec4(preview.before.r, preview.before.g, preview.before.b, 1.0f), 0, ImVec2(96.0f, 48.0f));
                ImGui::SameLine();
                ImGui::ColorButton("After", ImVec4(preview.after.r, preview.after.g, preview.after.b, 1.0f), 0, ImVec2(96.0f, 48.0f));
                ImGui::TextDisabled("Split %.0f%% | intensity %.2f | %s", preview.split * 100.0f,
                    activePost.lutIntensity, activePost.lutPath.c_str());
            }
            else ImGui::TextColored(EditorTheme::Color(EditorColorRole::Warning), "Could not load %s", activePost.lutPath.c_str());
        }
        else ImGui::TextDisabled("Assign and enable a .cube LUT on a contributing volume.");
        ImGui::TreePop();
    }

    ImGui::SeparatorText("Volumes");
    if (ImGui::Button("Add Global Volume", ImVec2(150.0f, 30.0f)))
    {
        const Entity entity = CreateEntityFromTemplate(EditorEntityTemplate::PostProcessVolume);
        if (entity && compMgr->HasComponent<PostProcessVolumeComponent>(entity))
        {
            compMgr->GetComponent<PostProcessVolumeComponent>(entity).isGlobal = true;
        }
    }
    SameLineIfRoom(150.0f);
    if (ImGui::Button("Add Local Volume", ImVec2(140.0f, 30.0f)))
    {
        CreateEntityFromTemplate(EditorEntityTemplate::PostProcessVolume);
    }

    int volumeCount = 0;
    for (uint32_t id = 0; id < entityMgr->GetMaxEntities(); ++id)
    {
        const Entity entity = entityMgr->GetEntity(id);
        if (!entityMgr->IsAlive(entity) || !compMgr->HasComponent<PostProcessVolumeComponent>(entity))
        {
            continue;
        }

        ++volumeCount;
        auto& post = compMgr->GetComponent<PostProcessVolumeComponent>(entity);
        ImGui::PushID(entity.id);
        ImGui::BeginChild("PostVolumeRow", ImVec2(0.0f, 58.0f), true);
        DrawStatusPill(meta.GetName(entity).c_str(), post.isGlobal ? EditorTheme::Color(EditorColorRole::Success) : EditorTheme::Color(EditorColorRole::Info));
        ImGui::SameLine();
        ImGui::TextDisabled(post.isGlobal ? "Global" : "Local");
        ImGui::TextDisabled("Priority %.1f  Weight %.2f  Exposure %.2f", post.priority, post.blendWeight, post.exposure);
        if (ImGui::SmallButton("Select"))
        {
            selectedEntity = entity;
        }
        ImGui::SameLine();
        ImGui::Checkbox("Enabled", &post.enabled);
        ImGui::EndChild();
        ImGui::PopID();
    }

    if (volumeCount == 0)
    {
        DrawMutedWrapped("No post-process volumes in this scene yet.");
    }

    ImGui::End();
}

// scene view panel (center)
void Editor::DrawSceneView()
{
    ImGui::Begin("Scene");

    if (renderer && camera && entityMgr && compMgr)
    {
        renderer->editorMode = true;
        static const char* renderModeNames[] = { "Lit", "Unlit", "Reflections", "Wireframe", "Normals", "Overdraw", "Vertex Density", "Texture Resolution", "Colour Bands" };
        int renderModeIndex = static_cast<int>(renderer->viewMode);
        const bool retroPreview = renderer->GetActiveRenderProfile().pipeline == RenderPipelineFamily::RetroForward;

        ImGui::BeginChild("SceneToolbar", ImVec2(0.0f, retroPreview ? 148.0f : 100.0f), true);
        ImGui::SetNextItemWidth(140.0f);
        if (ImGui::Combo("##SceneRenderMode", &renderModeIndex, renderModeNames, IM_ARRAYSIZE(renderModeNames)))
            renderer->viewMode = static_cast<Renderer::ViewMode>(renderModeIndex);
        SameLineIfRoom(300.0f);
        const auto& renderPresets = RenderProfileAsset::Presets();
        int profileIndex = 0;
        for (int i=0;i<static_cast<int>(renderPresets.size());++i) if(renderPresets[i].id==renderer->GetActiveRenderProfile().id) profileIndex=i;
        ImGui::SetNextItemWidth(180.0f);
        if (ImGui::BeginCombo("Profile", renderer->GetActiveRenderProfile().name.c_str()))
        {
            for (int i=0;i<static_cast<int>(renderPresets.size());++i)
                if (ImGui::Selectable(renderPresets[i].name.c_str(),profileIndex==i))
                {
                    std::string error; if(!renderer->ApplyRenderProfile(renderPresets[i],&error)) EditorConsole::Error("[RenderProfile] "+error);
                }
            ImGui::EndCombo();
        }
        SameLineIfRoom(170.0f);
        static const char* qualityNames[]={"Low","Balanced","High","Ultra"};
        int qualityIndex=static_cast<int>(renderer->GetActiveRenderProfile().quality);
        ImGui::SetNextItemWidth(110.0f);
        if(ImGui::Combo("Quality",&qualityIndex,qualityNames,IM_ARRAYSIZE(qualityNames)))
        {
            RenderProfileAsset layered=renderer->GetActiveRenderProfile();const char* budgetIds[]={"modern-low","modern-balanced","modern-high","modern-ultra"};
            if(const auto* budget=RenderProfileAsset::FindPreset(budgetIds[qualityIndex])){layered.quality=static_cast<RenderQualityTier>(qualityIndex);layered.lightLimit=budget->lightLimit;layered.shadowCascades=budget->shadowCascades;layered.shadowResolution=budget->shadowResolution;layered.internalResolutionScale=budget->internalResolutionScale;layered.cost=budget->cost;std::string error;renderer->ApplyRenderProfile(layered,&error);}
        }
        SameLineIfRoom(90.0f);ImGui::Checkbox("Post FX", &renderer->postProcessingEnabled);
        SameLineIfRoom(150.0f);ImGui::SetNextItemWidth(70.0f);ImGui::DragFloat("Exposure", &renderer->exposure, 0.01f, 0.1f, 4.0f);
        SameLineIfRoom(135.0f);if (ImGui::Button(lightingBake.running ? "Baking..." : "Bake Lighting", ImVec2(118.0f, 0.0f)) && !lightingBake.running) StartLightingBake();

        const ImGuiIO& frameIo = ImGui::GetIO();
        const float editorFrameMilliseconds = frameIo.Framerate > 0.0f ? 1000.0f / frameIo.Framerate : 0.0f;
        const auto& stats = renderer->GetStats();
        ImGui::Separator();
        ImGui::TextDisabled("Frame %.2fms / %.0f FPS   Draws %u   Meshes %u/%u   Tris %u   Tex %u   Mat %u   Target %dx%d",
            editorFrameMilliseconds,frameIo.Framerate,stats.drawCalls,stats.visibleMeshCount,stats.submittedMeshCount,stats.triangleCount,stats.textureBinds,stats.materialSwitches,stats.renderTargetWidth,stats.renderTargetHeight);
        if (stats.gpuTimingAvailable){SameLineIfRoom(90.0f);ImGui::TextDisabled("GPU %.2fms", stats.gpuFrameTimeMs);}
        const auto& extractedFrame = renderer->GetFrameSnapshot();
        ImGui::TextDisabled("Extracted %u  Visible %u  State changes %u  Upload %.1f KiB  Cost %s",extractedFrame.extractedObjects,extractedFrame.visibleObjects,stats.stateChanges,static_cast<double>(stats.uploadBytes)/1024.0,renderer->GetActiveRenderProfile().cost.c_str());
#if defined(_DEBUG)
        ImGui::TextDisabled("GL live FBO/RBO/Tex/VAO/VBO/Q %d/%d/%d/%d/%d/%d",
            stats.liveFramebuffers, stats.liveRenderbuffers, stats.liveTextures,
            stats.liveVertexArrays, stats.liveBuffers, stats.liveQueries);
#endif
        if (ImGui::TreeNode("Renderer Foundation"))
        {
            const std::string capabilityReport=renderer->GetCapabilities().Report();ImGui::TextWrapped("%s",capabilityReport.c_str());for(const auto& fallback:renderer->GetCapabilities().fallbacks)ImGui::BulletText("Fallback: %s",fallback.c_str());
            ImGui::TextDisabled("Active render passes:");for(const auto& passName:renderer->GetRenderGraph().ActivePassNames())ImGui::BulletText("%s",passName.c_str());ImGui::TreePop();
        }
        if (retroPreview)
        {
            ImGui::Separator();DrawStatusPill(renderer->GetActiveRenderProfile().name.c_str(),EditorTheme::Color(EditorColorRole::Info));ImGui::SameLine();ImGui::TextDisabled("%dx%d -> %s | texture budget %d",renderer->retroSettings.internalWidth,renderer->retroSettings.internalHeight,renderer->retroSettings.upscaleMode==1?"Integer nearest":"Aspect/stretch",renderer->retroSettings.textureResolutionLimit);
            ImGui::Checkbox("Vertex Snap",&renderer->retroSettings.vertexSnapping);ImGui::SameLine();ImGui::Checkbox("Quantize",&renderer->retroSettings.colorBanding);ImGui::SameLine();ImGui::Checkbox("Dither",&renderer->retroSettings.orderedDithering);ImGui::SameLine();ImGui::Checkbox("Fog",&renderer->retroSettings.distanceFog);ImGui::SameLine();ImGui::Checkbox("Affine Warp (Experimental)",&renderer->retroSettings.affineTextureWarping);
        }
        ImGui::EndChild();

        ImVec2 avail = ImGui::GetContentRegionAvail();
        avail.x = std::max(1.0f, avail.x);
        avail.y = std::max(1.0f, avail.y);
        int texW = static_cast<int>(avail.x);
        int texH = static_cast<int>(avail.y);
        renderer->RenderToTexture(*entityMgr, *compMgr, *camera, texW, texH, selectedEntity);
        ImTextureID tex = (ImTextureID)(intptr_t)renderer->GetSceneTextureID();

        ImVec2 sceneImageMin = ImGui::GetCursorScreenPos();
        ImVec2 sceneImageMax(sceneImageMin.x + avail.x, sceneImageMin.y + avail.y);
        if (tex)
        {
            ImGui::Image(tex, avail, ImVec2(0, 1), ImVec2(1, 0));
            sceneImageMin = ImGui::GetItemRectMin();
            sceneImageMax = ImGui::GetItemRectMax();
        }

        DrawLightingBakeOverlay(sceneImageMin, sceneImageMax);

        if (ImGui::BeginDragDropTarget())
        {
            std::string assetPath;
            Vec3 dropPosition = GetSpawnPositionInFrontOfCamera();
            TryGetSceneDropPosition(sceneImageMin, sceneImageMax, dropPosition);

            if (AcceptAssetPayload(kAssetPayloadModel, assetPath))
            {
                if (const AssetInfo* asset = FindAssetByPath(assetPath))
                {
                    CreateEntityFromAsset(*asset, &dropPosition);
                }
            }
            else if (AcceptAssetPayload(kAssetPayloadScript, assetPath))
            {
                if (const AssetInfo* asset = FindAssetByPath(assetPath))
                {
                    CreateEntityFromAsset(*asset, &dropPosition);
                }
            }
            else if (AcceptAssetPayload(kAssetPayloadPrefab, assetPath))
            {
                if (const AssetInfo* asset = FindAssetByPath(assetPath))
                {
                    CreateEntityFromAsset(*asset, &dropPosition);
                }
            }

            ImGui::EndDragDropTarget();
        }

        const bool consumedByRuntimeUI = DrawRuntimeUIOverlay(sceneImageMin, sceneImageMax, texW, texH);
        if (consumedByRuntimeUI)
        {
            ImGui::End();
            return;
        }
    }
    else
    {
        ImGui::TextDisabled("Renderer, Camera, or Streamer not assigned.");
        ImGui::End();
        return;
    }

	//Click selection
    ImVec2 windowPos = ImGui::GetWindowPos();
    ImVec2 contentMin = ImGui::GetWindowContentRegionMin();
    ImVec2 contentMax = ImGui::GetWindowContentRegionMax();

    ImVec2 sceneOrigin = { windowPos.x + contentMin.x, windowPos.y + contentMin.y };
    ImVec2 sceneSize = { contentMax.x - contentMin.x, contentMax.y - contentMin.y };

    if (ImGui::IsWindowHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
    {
        ImVec2 mousePos = ImGui::GetMousePos();
        ImVec2 localMouse = { mousePos.x - sceneOrigin.x, mousePos.y - sceneOrigin.y };

        if (localMouse.x >= 0 && localMouse.y >= 0 &&
            localMouse.x < sceneSize.x && localMouse.y < sceneSize.y)
        {
            glm::vec2 ndc;
            ndc.x = (2.0f * localMouse.x) / sceneSize.x - 1.0f;
            ndc.y = 1.0f - (2.0f * localMouse.y) / sceneSize.y;

            glm::mat4 proj = glm::perspective(glm::radians(camera->fov), camera->aspect, camera->nearPlane, camera->farPlane);
            glm::mat4 view = glm::lookAt(camera->position, camera->position + camera->forward, camera->up);
            glm::mat4 invVP = glm::inverse(proj * view);

            glm::vec4 nearWorld = invVP * glm::vec4(ndc.x, ndc.y, -1.0f, 1.0f);
            glm::vec4 farWorld = invVP * glm::vec4(ndc.x, ndc.y, 1.0f, 1.0f);
            nearWorld /= nearWorld.w;
            farWorld /= farWorld.w;

            glm::vec3 rayOrigin = glm::vec3(nearWorld);
            glm::vec3 rayDir = glm::normalize(glm::vec3(farWorld - nearWorld));

            float closestT = FLT_MAX;
            Entity closestEntity;

            for (uint32_t id = 0; id < entityMgr->GetMaxEntities(); ++id)
            {
                Entity e = entityMgr->GetEntity(id);
                if (!entityMgr->IsAlive(e) ||
                    !compMgr->HasComponent<TransformComponent>(e) ||
                    !compMgr->HasComponent<MeshComponent>(e))
                {
                    continue;
                }

                const auto& t = compMgr->GetComponent<TransformComponent>(e);
                const glm::vec3 pos(t.position.x, t.position.y, t.position.z);
                const glm::vec3 half(0.5f * t.scale.x, 0.5f * t.scale.y, 0.5f * t.scale.z);

                const glm::vec3 aabbMin = pos - half;
                const glm::vec3 aabbMax = pos + half;

                float tHit = 0.0f;
                if (RayIntersectsAABB(rayOrigin, rayDir, aabbMin, aabbMax, tHit) &&
                    tHit < closestT &&
                    tHit > 0.0f)
                {
                    closestT = tHit;
                    closestEntity = e;
                }
            }

            //  Select or deselect
            if (closestEntity) selectedEntity = closestEntity;
            else selectedEntity = {};
        }
    }

    //ImGuizmo Manipulation
    if (selectedEntity &&
        entityMgr->IsAlive(selectedEntity) &&
        compMgr->HasComponent<TransformComponent>(selectedEntity))
    {
        auto& transform = compMgr->GetComponent<TransformComponent>(selectedEntity);

        ImGuizmo::BeginFrame();
        ImGuizmo::SetOrthographic(false);
        ImGuizmo::SetDrawlist();

        // Restrict gizmo to Scene window content area
        ImGuizmo::SetRect(sceneOrigin.x, sceneOrigin.y, sceneSize.x, sceneSize.y);

        glm::mat4 view = glm::lookAt(camera->position, camera->position + camera->forward, camera->up);
        glm::mat4 proj = glm::perspective(glm::radians(camera->fov), camera->aspect, camera->nearPlane, camera->farPlane);

        glm::mat4 model(1.0f);
        model = glm::translate(model, glm::vec3(transform.position.x, transform.position.y, transform.position.z));
        model = glm::rotate(model, glm::radians(transform.rotation.x), glm::vec3(1, 0, 0));
        model = glm::rotate(model, glm::radians(transform.rotation.y), glm::vec3(0, 1, 0));
        model = glm::rotate(model, glm::radians(transform.rotation.z), glm::vec3(0, 0, 1));
        model = glm::scale(model, glm::vec3(transform.scale.x, transform.scale.y, transform.scale.z));

        // ---------------- Gizmo controls ----------------
        EditorGizmoController::TickHotkeys(gizmoState);
		renderer->snapGridVisible = gizmoState.snapEnabled;
        renderer->snapStep = gizmoState.snapValues[0];

        // Disable camera control while dragging
        if (ImGuizmo::IsUsing())
            SDL_SetRelativeMouseMode(SDL_FALSE);
        else if (!ImGui::IsAnyItemActive() && !ImGuizmo::IsOver())
            SDL_SetRelativeMouseMode(SDL_FALSE);

    

        static bool wasUsingGizmo = false;

        // Manipulate
        if (ImGuizmo::Manipulate(&view[0][0], &proj[0][0],
            gizmoState.operation, gizmoState.mode,
            &model[0][0],
            nullptr,
            gizmoState.snapEnabled ? gizmoState.snapValues : nullptr))
        {
            glm::vec3 trans, rot, scl;
            ImGuizmo::DecomposeMatrixToComponents(&model[0][0],
                &trans.x, &rot.x, &scl.x);
            transform.position = { trans.x, trans.y, trans.z };
            transform.rotation = { rot.x, rot.y, rot.z };
            transform.scale = { scl.x, scl.y, scl.z };
            wasUsingGizmo = true;
        }
        else if (wasUsingGizmo && !ImGuizmo::IsUsing())
        {
            CommitSceneEdit("Transform gizmo edit");
            wasUsingGizmo = false;
        }

        // Optional HUD
        ImVec2 hudPos = { sceneOrigin.x + 10.0f, sceneOrigin.y + 10.0f };
        ImGui::SetCursorScreenPos(hudPos);
        ImGui::Text("Gizmo: %s | Space: %s | Snap: %s",
            gizmoState.operation == ImGuizmo::TRANSLATE ? "Translate" :
            gizmoState.operation == ImGuizmo::ROTATE ? "Rotate" : "Scale",
            gizmoState.mode == ImGuizmo::WORLD ? "World" : "Local",
            gizmoState.snapEnabled ? "ON (Ctrl)" : "OFF");
    }
    else if (selectedEntity && entityMgr->IsAlive(selectedEntity))
    {
        ImVec2 hudPos = { sceneOrigin.x + 10.0f, sceneOrigin.y + 10.0f };
        ImGui::SetCursorScreenPos(hudPos);
        ImGui::TextDisabled("Selected entity has no TransformComponent.");
    }

    if (statusTimer > 0.0f)
    {
        statusTimer -= ImGui::GetIO().DeltaTime;
        //float alpha = std::min(statusTimer / 2.0f, 1.0f); // fade out near end

        ImGui::SetCursorScreenPos(ImVec2(ImGui::GetWindowPos().x + 10, ImGui::GetWindowPos().y + 10));
       // ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.8f, 0.9f, 1.0f, alpha));
        ImVec2 center = ImVec2(ImGui::GetWindowPos().x + ImGui::GetContentRegionAvail().x * 0.5f,
            ImGui::GetWindowPos().y + 40.0f);
        ImGui::SetCursorScreenPos(center);
        ImGui::SetWindowFontScale(1.3f);
        ImGui::Text("%s", statusText.c_str());
    }

    ImGui::End();
}


//Hierarchy Panel (left)
void Editor::DrawHierarchy()
{

    

    ImGui::Begin("Hierarchy");

    if (!entityMgr || !compMgr) {
        ImGui::TextDisabled("Error: missing ECS references!");
        ImGui::End();
        return;
    }

    ImGui::TextDisabled("Entities");
    ImGui::Separator();
    ImGui::InputTextWithHint("##HierarchySearch", "Search names or tags...", hierarchySearch, IM_ARRAYSIZE(hierarchySearch));
    ImGui::TextDisabled("Ctrl-click selects multiple. Drag entities to reparent; invalid cycles are rejected.");

    if (ImGui::Button("+ Add Entity", ImVec2(-1, 0)))
    {
        RequestAddEntityModal();
    }

    ImGui::Separator();

    for (uint32_t id = 0; id < entityMgr->GetMaxEntities(); ++id)
    {
        Entity e = entityMgr->GetEntity(id);
        if (!entityMgr->IsAlive(e)) continue;

        std::string& name = meta.names.count(e.id)
            ? meta.names[e.id]
            : meta.names[e.id] = "Entity " + std::to_string(e.id);

        const auto* presentationView = workspace.FindPresentation(e);
        const std::string hierarchyQuery = EditorToLowerCopy(hierarchySearch);
        std::string searchable = EditorToLowerCopy(name);
        if (presentationView != nullptr)
        {
            for (const auto& tag : presentationView->tags) searchable += " " + EditorToLowerCopy(tag);
        }
        if (!hierarchyQuery.empty() && searchable.find(hierarchyQuery) == std::string::npos) continue;

        auto& presentation = workspace.Presentation(e);
        bool selected = workspace.IsSelected(e);
        bool openForRename = (renamingEntity.id == e.id);

        ImGui::PushID(static_cast<int>(e.id));
        if (ImGui::SmallButton(presentation.visible ? EditorTheme::Icon("visible") : EditorTheme::Icon("hidden")))
            presentation.visible = !presentation.visible;
        ImGui::SameLine();
        if (ImGui::SmallButton(presentation.locked ? EditorTheme::Icon("locked") : " "))
            presentation.locked = !presentation.locked;
        ImGui::SameLine();
        if (presentation.parent)
        {
            ImGui::TextDisabled("%s", EditorTheme::Icon("prefab"));
            ImGui::SameLine();
        }

        // Inline rename mode
        if (openForRename)
        {
            ImGui::PushID(e.id);
            ImGui::SetNextItemWidth(-1);  // Make it fill full width
            ImGui::SetKeyboardFocusHere(-1); // Autofocus on open

            ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.2f, 0.2f, 0.25f, 1.0f)); // Slight contrast
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(4, 2));

            static char buffer[128];
            strncpy_s(buffer, name.c_str(), sizeof(buffer));
            buffer[sizeof(buffer) - 1] = '\0';

            // Create a dummy line so InputText isn't underneath the selectable highlight
            ImGui::Dummy(ImVec2(0.0f, ImGui::GetTextLineHeightWithSpacing() * 0.2f));

          
            if (ImGui::InputText("##edit", buffer, IM_ARRAYSIZE(buffer),
                ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll))
            {
                meta.SetName(e, buffer);
                renamingEntity = {}; // exit rename mode
                CommitSceneEdit("Rename entity");
            }

            // Cancel rename if focus lost
            if (!ImGui::IsItemActive() && !ImGui::IsItemFocused())
                renamingEntity = {};

            ImGui::PopStyleVar();
            ImGui::PopStyleColor();
            ImGui::PopID();
        }
        else
        {
            if (ImGui::Selectable(name.c_str(), selected, presentation.locked ? ImGuiSelectableFlags_Disabled : 0))
            {
                workspace.Select(e, ImGui::GetIO().KeyCtrl);
                selectedEntity = workspace.Selection().empty() ? Entity{} : workspace.Selection().back();
            }
            if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID))
            {
                ImGui::SetDragDropPayload("MINIENGINE_ENTITY", &e, sizeof(e));
                ImGui::Text("Reparent %s", name.c_str());
                ImGui::EndDragDropSource();
            }
            if (ImGui::BeginDragDropTarget())
            {
                if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("MINIENGINE_ENTITY"))
                {
                    const Entity child = *static_cast<const Entity*>(payload->Data);
                    if (workspace.Reparent(child, e))
                        CommitSceneEdit("Reparent entity");
                    else
                        EditorConsole::Warn("[Hierarchy] Reparent rejected because it would create a cycle.");
                }
                ImGui::EndDragDropTarget();
            }
        }

        if (ImGui::BeginPopupContextItem("EntityContext"))
        {
            if (ImGui::MenuItem("Rename"))
                renamingEntity = e;

            if (ImGui::MenuItem("Duplicate"))
            {
                Entity clone = entityMgr->CreateEntity();
                CloneKnownComponents(*compMgr, e, clone);
                std::string newName = name + " (1)";
                meta.SetName(clone, newName);
                selectedEntity = clone;
                CommitSceneEdit("Duplicate entity");
            }

            if (ImGui::MenuItem("Delete"))
            {
                RemoveKnownComponents(*compMgr, e);
                entityMgr->DestroyEntity(e);
                meta.Remove(e);
                if (selectedEntity.id == e.id) selectedEntity = {};
                workspace.Remove(e);
                CommitSceneEdit("Delete entity");
            }

            ImGui::EndPopup();
        }
        ImGui::PopID();
    }

    ImGui::End();
}

//Details Area
void Editor::DrawDetails()
{
    ImGui::Begin("Details");

    // ---------------- Safety gates ----------------
    if (!entityMgr || !compMgr)
    {
        DrawInfoBox("details-no-ecs", "Details Unavailable", "Entity or component data is unavailable for this frame.", EditorTheme::Color(EditorColorRole::Error));
        ImGui::End();
        return;
    }

    if (!entityMgr->IsAlive(selectedEntity))
    {
        DrawInfoBox("details-empty", "No Entity Selected", "Select an entity from Hierarchy, or create a new scene object to start editing components.", EditorTheme::Color(EditorColorRole::Info));
        if (ImGui::Button("Add Entity", ImVec2(130.0f, 30.0f)))
        {
            RequestAddEntityModal();
        }
        SameLineIfRoom(190.0f);
        if (ImGui::Button("Add Directional Light", ImVec2(180.0f, 30.0f)))
        {
            CreateDirectionalLightEntity();
            CommitSceneEdit("Add directional light");
        }
        ImGui::End();
        return;
    }

    // From here on, selectedEntity is GUARANTEED valid
    const std::string selectedName = meta.GetName(selectedEntity).empty()
        ? ("Entity " + std::to_string(selectedEntity.id))
        : meta.GetName(selectedEntity);
    const bool selectedHasTransform = compMgr->HasComponent<TransformComponent>(selectedEntity);
    const bool selectedHasScript = compMgr->HasComponent<ScriptComponent>(selectedEntity);
    const bool selectedHasCollider = compMgr->HasComponent<ColliderComponent>(selectedEntity);

    std::vector<const char*> componentLabels;
    auto addComponentLabel = [&](const bool condition, const char* label)
        {
            if (condition)
            {
                componentLabels.push_back(label);
            }
        };

    addComponentLabel(selectedHasTransform, "Transform");
    addComponentLabel(compMgr->HasComponent<TagComponent>(selectedEntity), "Tag");
    addComponentLabel(compMgr->HasComponent<MeshComponent>(selectedEntity), "Mesh");
    addComponentLabel(compMgr->HasComponent<MaterialComponent>(selectedEntity), "Material");
    addComponentLabel(compMgr->HasComponent<LightComponent>(selectedEntity), "Light");
    addComponentLabel(compMgr->HasComponent<StaticSceneComponent>(selectedEntity), "Static");
    addComponentLabel(compMgr->HasComponent<EnvironmentComponent>(selectedEntity), "Environment");
    addComponentLabel(compMgr->HasComponent<PostProcessVolumeComponent>(selectedEntity), "Post FX Volume");
    addComponentLabel(compMgr->HasComponent<ParticleEffectComponent>(selectedEntity), "Particle Effect");
    addComponentLabel(compMgr->HasComponent<ScenePersistenceComponent>(selectedEntity), "Scene Persistence");
    addComponentLabel(selectedHasScript, "Script");
    addComponentLabel(compMgr->HasComponent<DialogueComponent>(selectedEntity), "Dialogue");
    addComponentLabel(compMgr->HasComponent<PhysicsComponent>(selectedEntity), "Physics");
    addComponentLabel(selectedHasCollider, "Collider");
    addComponentLabel(compMgr->HasComponent<AudioSourceComponent>(selectedEntity), "Audio Source");
    addComponentLabel(compMgr->HasComponent<AudioListenerComponent>(selectedEntity), "Audio Listener");
    addComponentLabel(compMgr->HasComponent<AnimationComponent>(selectedEntity), "Animation");
    addComponentLabel(compMgr->HasComponent<NavAgentComponent>(selectedEntity), "Nav Agent");
    addComponentLabel(compMgr->HasComponent<NavWaypointComponent>(selectedEntity), "Nav Waypoint");
    addComponentLabel(compMgr->HasComponent<PopulationComponent>(selectedEntity), "Population");
    addComponentLabel(compMgr->HasComponent<RuntimeUIComponent>(selectedEntity), "Runtime UI");
    addComponentLabel(compMgr->HasComponent<CameraFollowComponent>(selectedEntity), "Camera Follow");
    addComponentLabel(compMgr->HasComponent<PlayerControllerComponent>(selectedEntity), "Player Controller");

    std::string componentSummary;
    for (std::size_t index = 0; index < componentLabels.size(); ++index)
    {
        if (index > 0)
        {
            componentSummary += ", ";
        }
        componentSummary += componentLabels[index];
    }

    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImGui::GetStyleColorVec4(ImGuiCol_FrameBg));
    ImGui::BeginChild("DetailsEntitySummary", ImVec2(0.0f, 168.0f), true);
    DrawStatusPill(selectedName.c_str(), EditorTheme::Color(EditorColorRole::Info));
    ImGui::SameLine();
    ImGui::TextDisabled("ID %u", selectedEntity.id);
    ImGui::Separator();
    ImGui::TextDisabled("Components: %d", static_cast<int>(componentLabels.size()));
    if (!componentSummary.empty())
    {
        ImGui::TextWrapped("%s", componentSummary.c_str());
    }
    else
    {
        DrawMutedWrapped("No components yet. Add one below to make this entity visible or interactive.");
    }

    bool drewQuickAction = false;
    if (!selectedHasTransform)
    {
        if (ImGui::Button("Add Transform", ImVec2(132.0f, 28.0f)))
        {
            TransformComponent transform;
            transform.position = GetSpawnPositionInFrontOfCamera();
            compMgr->AddComponent(selectedEntity, transform);
            CommitSceneEdit("Add Transform component");
        }
        drewQuickAction = true;
    }
    if (!selectedHasScript)
    {
        if (drewQuickAction)
        {
            SameLineIfRoom(128.0f);
        }
        if (ImGui::Button("Add Script", ImVec2(112.0f, 28.0f)))
        {
            ScriptComponent script;
            compMgr->AddComponent(selectedEntity, script);
            CommitSceneEdit("Add Script component");
        }
        drewQuickAction = true;
    }
    if (!selectedHasCollider)
    {
        if (drewQuickAction)
        {
            SameLineIfRoom(132.0f);
        }
        if (ImGui::Button("Add Collider", ImVec2(122.0f, 28.0f)))
        {
            compMgr->AddComponent(selectedEntity, ColliderComponent{});
            CommitSceneEdit("Add Collider component");
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();
    ImGui::Spacing();

    // ---------------- Transform ----------------
    if (compMgr->HasComponent<TransformComponent>(selectedEntity))
    {
        auto& transform =
            compMgr->GetComponent<TransformComponent>(selectedEntity);

        ImGui::SeparatorText("Transform");
        ImGui::DragFloat3("Position", &transform.position.x, 0.1f);
        ImGui::DragFloat3("Rotation", &transform.rotation.x, 0.1f);
        ImGui::DragFloat3("Scale", &transform.scale.x, 0.1f, 0.01f, 10.0f);
    }

    bool hasHierarchy = compMgr->HasComponent<HierarchyComponent>(selectedEntity);
    if (ImGui::Checkbox("Hierarchy", &hasHierarchy))
    {
        if (hasHierarchy) compMgr->AddComponent(selectedEntity, HierarchyComponent{});
        else
        {
            for (EntityID id = 0; id < entityMgr->GetMaxEntities(); ++id)
            {
                const Entity child = entityMgr->GetEntity(id);
                if (entityMgr->IsAlive(child) && compMgr->HasComponent<HierarchyComponent>(child) &&
                    compMgr->GetComponent<HierarchyComponent>(child).parent == selectedEntity)
                    compMgr->GetComponent<HierarchyComponent>(child).parent = {};
            }
            RemoveComponentIfPresent<HierarchyComponent>(*compMgr, selectedEntity);
        }
    }
    if (hasHierarchy && compMgr->HasComponent<HierarchyComponent>(selectedEntity))
    {
        auto& hierarchy = compMgr->GetComponent<HierarchyComponent>(selectedEntity);
        ImGui::Checkbox("Active Self", &hierarchy.activeSelf);
        ImGui::TextDisabled("Active in hierarchy: %s", hierarchy.activeInHierarchy ? "yes" : "no");
        const std::string parentName = hierarchy.parent && entityMgr->IsAlive(hierarchy.parent) ? meta.GetName(hierarchy.parent) : "<root>";
        if (ImGui::BeginCombo("Parent", parentName.c_str()))
        {
            if (ImGui::Selectable("<root>", !hierarchy.parent)) HierarchySystem::SetParent(*entityMgr, *compMgr, selectedEntity, {});
            for (EntityID id = 0; id < entityMgr->GetMaxEntities(); ++id)
            {
                const Entity candidate = entityMgr->GetEntity(id);
                if (!entityMgr->IsAlive(candidate) || candidate == selectedEntity || !HierarchySystem::CanSetParent(*entityMgr, *compMgr, selectedEntity, candidate)) continue;
                if (ImGui::Selectable(meta.GetName(candidate).c_str(), candidate == hierarchy.parent))
                    HierarchySystem::SetParent(*entityMgr, *compMgr, selectedEntity, candidate);
            }
            ImGui::EndCombo();
        }
    }

    bool hasTag =
        compMgr->HasComponent<TagComponent>(selectedEntity);

    if (ImGui::Checkbox("Tag", &hasTag))
    {
        if (hasTag)
        {
            compMgr->AddComponent(selectedEntity, TagComponent{});
        }
        else
        {
            RemoveComponentIfPresent<TagComponent>(*compMgr, selectedEntity);
        }
    }

    if (hasTag && compMgr->HasComponent<TagComponent>(selectedEntity))
    {
        auto& tag = compMgr->GetComponent<TagComponent>(selectedEntity);
        char tagBuffer[128] = {};
        strncpy_s(tagBuffer, tag.tag.c_str(), sizeof(tagBuffer) - 1);
        if (ImGui::InputText("Tag Value", tagBuffer, IM_ARRAYSIZE(tagBuffer)))
        {
            tag.tag = tagBuffer;
        }
    }

    bool hasStaticScene = compMgr->HasComponent<StaticSceneComponent>(selectedEntity);
    if (ImGui::Checkbox("Static / Baked Lighting", &hasStaticScene))
    {
        if (hasStaticScene)
        {
            compMgr->AddComponent(selectedEntity, StaticSceneComponent{});
        }
        else
        {
            RemoveComponentIfPresent<StaticSceneComponent>(*compMgr, selectedEntity);
        }
        CommitSceneEdit(hasStaticScene ? "Mark entity static" : "Clear static entity");
    }

    if (hasStaticScene && compMgr->HasComponent<StaticSceneComponent>(selectedEntity))
    {
        auto& staticScene = compMgr->GetComponent<StaticSceneComponent>(selectedEntity);
        ImGui::Indent();
        ImGui::Checkbox("Is Static", &staticScene.isStatic);
        ImGui::Checkbox("Include In Light Bake", &staticScene.includeInLightBake);
        ImGui::Checkbox("Contribute GI", &staticScene.contributeGI);
        ImGui::Checkbox("Receive Lightmap", &staticScene.receiveLightmap);
        ImGui::Checkbox("Cast Baked Shadows", &staticScene.castBakedShadows);
        ImGui::DragInt("Object Lightmap Size", &staticScene.lightmapSize, 16.0f, 64, 4096);
        if (!staticScene.lightmapPath.empty())
        {
            ImGui::TextDisabled("Atlas: %s", staticScene.lightmapPath.c_str());
            ImGui::TextDisabled("UV Scale: %.3f, %.3f", staticScene.lightmapUvScale.x, staticScene.lightmapUvScale.y);
            ImGui::TextDisabled("UV Offset: %.3f, %.3f", staticScene.lightmapUvOffset.x, staticScene.lightmapUvOffset.y);
            ImGui::ColorEdit3("Baked Light", &staticScene.bakedLighting.x, ImGuiColorEditFlags_NoInputs);
        }
        ImGui::Unindent();
    }

    bool hasScenePersistence = compMgr->HasComponent<ScenePersistenceComponent>(selectedEntity);
    if (ImGui::Checkbox("Scene Persistence", &hasScenePersistence))
    {
        if (hasScenePersistence)
        {
            compMgr->AddComponent(selectedEntity, ScenePersistenceComponent{});
        }
        else
        {
            RemoveComponentIfPresent<ScenePersistenceComponent>(*compMgr, selectedEntity);
        }
        CommitSceneEdit(hasScenePersistence ? "Add scene persistence" : "Remove scene persistence");
    }

    if (hasScenePersistence && compMgr->HasComponent<ScenePersistenceComponent>(selectedEntity))
    {
        auto& persistence = compMgr->GetComponent<ScenePersistenceComponent>(selectedEntity);
        ImGui::Indent();
        ImGui::Checkbox("Persistent Across Scenes", &persistence.persistentAcrossScenes);
        ImGui::Checkbox("Save Entity State", &persistence.saveEntityState);
        ImGui::Checkbox("Restore On Load", &persistence.restoreOnLoad);
        char keyBuffer[128] = {};
        strncpy_s(keyBuffer, persistence.persistenceKey.c_str(), sizeof(keyBuffer) - 1);
        if (ImGui::InputText("Persistence Key", keyBuffer, IM_ARRAYSIZE(keyBuffer)))
        {
            persistence.persistenceKey = keyBuffer;
        }
        char beforeBuffer[128] = {};
        strncpy_s(beforeBuffer, persistence.onBeforeSceneUnload.c_str(), sizeof(beforeBuffer) - 1);
        if (ImGui::InputText("Before Scene Unload", beforeBuffer, IM_ARRAYSIZE(beforeBuffer)))
        {
            persistence.onBeforeSceneUnload = beforeBuffer;
        }
        char afterBuffer[128] = {};
        strncpy_s(afterBuffer, persistence.onAfterSceneLoaded.c_str(), sizeof(afterBuffer) - 1);
        if (ImGui::InputText("After Scene Loaded", afterBuffer, IM_ARRAYSIZE(afterBuffer)))
        {
            persistence.onAfterSceneLoaded = afterBuffer;
        }
        DrawMutedWrapped("These hooks are serialized now and ready for the scene transition runtime pass.");
        ImGui::Unindent();
    }

    bool hasMesh =
        compMgr->HasComponent<MeshComponent>(selectedEntity);

    if (ImGui::Checkbox("Renderable Mesh", &hasMesh))
    {
        if (hasMesh)
        {
            compMgr->AddComponent(selectedEntity, MeshComponent{});
        }
        else
        {
            RemoveComponentIfPresent<MeshComponent>(*compMgr, selectedEntity);
            RemoveComponentIfPresent<MaterialComponent>(*compMgr, selectedEntity);
        }
    }

    if (hasMesh && compMgr->HasComponent<MeshComponent>(selectedEntity))
    {
        auto& mesh = compMgr->GetComponent<MeshComponent>(selectedEntity);
        char meshPathBuffer[260] = {};
        strncpy_s(meshPathBuffer, mesh.meshPath.c_str(), sizeof(meshPathBuffer) - 1);

        ImGui::SeparatorText("Mesh");
        ImGui::TextWrapped("Mesh Path: %s", mesh.meshPath.c_str());
        if (ImGui::InputText("Mesh Path", meshPathBuffer, IM_ARRAYSIZE(meshPathBuffer)))
        {
            mesh.meshPath = meshPathBuffer;
            if (mesh.meshPath.empty())
            {
                mesh.meshPath = "builtin://cube";
            }
        }
        ImGui::TextDisabled("Drop a model asset here to assign it.");
        if (ImGui::BeginDragDropTarget())
        {
            std::string assetPath;
            if (AcceptAssetPayload(kAssetPayloadModel, assetPath))
            {
                mesh.meshPath = assetPath;
            }
            ImGui::EndDragDropTarget();
        }
        if (selectedAsset != nullptr && selectedAsset->type == AssetType::Model)
        {
            if (ImGui::Button("Use Selected Model"))
            {
                mesh.meshPath = selectedAsset->path;
            }
        }
    }

    bool hasMaterial =
        compMgr->HasComponent<MaterialComponent>(selectedEntity);

    if (hasMesh)
    {
        if (!hasMaterial)
        {
            if (ImGui::Button("Add Material"))
            {
                compMgr->AddComponent(selectedEntity, MaterialComponent{});
                hasMaterial = true;
                CommitSceneEdit("Add Material component");
            }
        }
        else
        {
            auto& material =
                compMgr->GetComponent<MaterialComponent>(selectedEntity);

            ImGui::SeparatorText("Material");
            static int materialPreviewMode = 0;
            ImGui::RadioButton("Sphere Preview", &materialPreviewMode, 0);
            ImGui::SameLine();
            ImGui::RadioButton("Scene Preview", &materialPreviewMode, 1);
            const auto materialView = MiniEngine::RenderWorkflow::InspectMaterial(material,
                materialPreviewMode == 0 ? MiniEngine::MaterialPreviewShape::Sphere : MiniEngine::MaterialPreviewShape::Scene);
            ImGui::TextDisabled(materialPreviewMode == 0
                ? "Sphere preview uses the material contract; select Scene Preview to inspect it in the live viewport."
                : "The selected mesh is the live material preview in the Scene viewport.");
            if (ImGui::TreeNode("Texture Color Spaces"))
            {
                for (const auto& [slot, colorSpace] : materialView.colorSpaceLabels)
                    ImGui::BulletText("%s: %s", slot.c_str(), colorSpace.c_str());
                ImGui::TreePop();
            }
            for (const auto& warning : materialView.warnings)
                ImGui::TextColored(EditorTheme::Color(EditorColorRole::Warning), "%s", warning.c_str());
            if (renderer != nullptr && ImGui::TreeNode("Profile-Aware Material Controls"))
            {
                const auto controls = MiniEngine::RenderWorkflow::ControlsForProfile(
                    renderer->GetActiveRenderProfile(), 8192, true);
                for (const auto& control : controls)
                {
                    if (!control.visible) continue;
                    ImGui::TextColored(control.supported ? EditorTheme::Color(EditorColorRole::Success) :
                        EditorTheme::Color(EditorColorRole::Warning), "%s: %s", control.id.c_str(),
                        control.supported ? "supported" : control.fallback.c_str());
                    ImGui::SameLine();
                    ImGui::TextDisabled("%s", control.explanation.c_str());
                }
                ImGui::TreePop();
            }
            ImGui::TextDisabled("Drop a material asset here to apply a saved material.");
            if (ImGui::BeginDragDropTarget())
            {
                std::string assetPath;
                if (AcceptAssetPayload(kAssetPayloadMaterial, assetPath))
                {
                    std::string error;
                    if (!LoadMaterialAsset(assetPath, material, error))
                    {
                        EditorConsole::Error("[Material] " + error);
                    }
                    else
                    {
                        CommitSceneEdit("Apply material asset");
                    }
                }
                ImGui::EndDragDropTarget();
            }
            ImGui::ColorEdit3("Base Color", &material.albedo.x);
            ImGui::ColorEdit3("Tint", &material.tint.x);
            ImGui::DragFloat2("Tiling", &material.tiling.x, 0.01f, 0.01f, 64.0f);
            ImGui::DragFloat2("Offset", &material.offset.x, 0.01f, -64.0f, 64.0f);
            ImGui::SliderFloat("Roughness", &material.roughness, 0.0f, 1.0f);
            ImGui::SliderFloat("Metallic", &material.metallic, 0.0f, 1.0f);
            ImGui::SliderFloat("Ambient Occlusion", &material.ambientOcclusion, 0.0f, 1.0f);
            ImGui::SliderFloat("Emission Strength", &material.emissionStrength, 0.0f, 16.0f);
            ImGui::SliderFloat("Opacity", &material.opacity, 0.0f, 1.0f);
            int blendMode = static_cast<int>(material.blendMode);
            if (ImGui::Combo("Blend Mode", &blendMode, kBlendModeNames, IM_ARRAYSIZE(kBlendModeNames)))
            {
                material.blendMode = static_cast<MaterialBlendMode>(blendMode);
            }
            ImGui::Checkbox("Two Sided", &material.twoSided);

            auto drawTextureSlot = [&](const char* label, std::string& path, bool& enabled)
                {
                    ImGui::PushID(label);
                    ImGui::SeparatorText(label);
                    ImGui::Checkbox("Enabled", &enabled);
                    char texturePathBuffer[260] = {};
                    strncpy_s(texturePathBuffer, path.c_str(), sizeof(texturePathBuffer) - 1);
                    if (ImGui::InputText("Path", texturePathBuffer, IM_ARRAYSIZE(texturePathBuffer)))
                    {
                        path = texturePathBuffer;
                    }
                    if (ImGui::BeginDragDropTarget())
                    {
                        std::string assetPath;
                        if (AcceptAssetPayload(kAssetPayloadTexture, assetPath))
                        {
                            path = assetPath;
                            enabled = true;
                        }
                        ImGui::EndDragDropTarget();
                    }
                    if (selectedAsset != nullptr && selectedAsset->type == AssetType::Texture)
                    {
                        if (ImGui::SmallButton("Use Selected Texture"))
                        {
                            path = selectedAsset->path;
                            enabled = true;
                        }
                    }
                    if (enabled && path.empty())
                    {
                        DrawStatusPill("Missing texture path.", EditorTheme::Color(EditorColorRole::Warning));
                    }
                    ImGui::PopID();
                };

            drawTextureSlot("Albedo / Base Color Map", material.albedoTexture, material.useTexture);
            drawTextureSlot("Normal Map", material.normalTexture, material.useNormalMap);
            drawTextureSlot("Roughness Map", material.roughnessTexture, material.useRoughnessMap);
            drawTextureSlot("Metallic Map", material.metallicTexture, material.useMetallicMap);
            drawTextureSlot("Ambient Occlusion Map", material.ambientOcclusionTexture, material.useAmbientOcclusionMap);
            drawTextureSlot("Emission Map", material.emissionTexture, material.useEmissionMap);
            DrawMutedWrapped("Height/parallax mapping is intentionally hidden for RC until a validated implementation is available.");

            if (ImGui::Button("Save Material Asset", ImVec2(170.0f, 30.0f)))
            {
                const auto& project = ProjectManager::GetActive();
                const std::filesystem::path materialDir = project.rootPath / "Assets" / "Materials";
                std::error_code ec;
                std::filesystem::create_directories(materialDir, ec);
                const std::string baseName = meta.GetName(selectedEntity).empty()
                    ? "Material"
                    : meta.GetName(selectedEntity);
                const std::filesystem::path materialPath = materialDir / (baseName + ".material");
                nlohmann::json materialAsset = {
                    { "format", "MiniEngineMaterial" },
                    { "version", 1 },
                    { "albedo", { material.albedo.x, material.albedo.y, material.albedo.z } },
                    { "tint", { material.tint.x, material.tint.y, material.tint.z } },
                    { "albedoTexture", material.albedoTexture },
                    { "normalTexture", material.normalTexture },
                    { "roughnessTexture", material.roughnessTexture },
                    { "metallicTexture", material.metallicTexture },
                    { "ambientOcclusionTexture", material.ambientOcclusionTexture },
                    { "emissionTexture", material.emissionTexture },
                    { "roughness", material.roughness },
                    { "metallic", material.metallic },
                    { "ambientOcclusion", material.ambientOcclusion },
                    { "emissionStrength", material.emissionStrength },
                    { "tiling", { material.tiling.x, material.tiling.y } },
                    { "offset", { material.offset.x, material.offset.y } },
                    { "opacity", material.opacity },
                    { "blendMode", static_cast<int>(material.blendMode) },
                    { "twoSided", material.twoSided }
                };
                std::ofstream file(materialPath);
                if (file.is_open())
                {
                    file << materialAsset.dump(4);
                    RefreshAssetDatabase();
                    EditorConsole::Log("[Material] Saved " + materialPath.string());
                }
                else
                {
                    EditorConsole::Error("[Material] Failed to save " + materialPath.string());
                }
            }

            if (ImGui::Button("Remove Material"))
            {
                compMgr->RemoveComponent<MaterialComponent>(selectedEntity);
                hasMaterial = false;
                CommitSceneEdit("Remove Material component");
            }
        }
    }

    bool hasLight =
        compMgr->HasComponent<LightComponent>(selectedEntity);

    if (ImGui::Checkbox("Light", &hasLight))
    {
        if (hasLight)
        {
            if (!compMgr->HasComponent<TransformComponent>(selectedEntity))
            {
                compMgr->AddComponent(selectedEntity, TransformComponent{});
            }
            compMgr->AddComponent(selectedEntity, LightComponent{});
        }
        else
        {
            RemoveComponentIfPresent<LightComponent>(*compMgr, selectedEntity);
        }
    }

    if (hasLight && compMgr->HasComponent<LightComponent>(selectedEntity))
    {
        auto& light =
            compMgr->GetComponent<LightComponent>(selectedEntity);

        if (!compMgr->HasComponent<TransformComponent>(selectedEntity))
        {
            if (ImGui::Button("Add Transform For Light"))
            {
                TransformComponent transform;
                transform.position = GetSpawnPositionInFrontOfCamera(8.0f);
                compMgr->AddComponent(selectedEntity, transform);
            }
            ImGui::TextDisabled("Light direction is used for lighting. Add a transform to place the gizmo/origin in world space.");
        }

        ImGui::SeparatorText("Light");
        int lightType = static_cast<int>(light.type);
        if (ImGui::Combo("Type", &lightType, kLightTypeNames, IM_ARRAYSIZE(kLightTypeNames)))
        {
            light.type = static_cast<LightType>(lightType);
        }
        int lightMode = static_cast<int>(light.mode);
        if (ImGui::Combo("Mode", &lightMode, kLightModeNames, IM_ARRAYSIZE(kLightModeNames)))
        {
            light.mode = static_cast<LightMode>(lightMode);
            light.includeInBake = light.mode == LightMode::Baked || light.mode == LightMode::Mixed;
        }
        ImGui::TextDisabled("Realtime affects viewport lighting now. Baked/Mixed data is persisted for the bake pipeline.");
        ImGui::DragFloat3("Direction", &light.direction.x, 0.05f, -1.0f, 1.0f);
        if (glm::length(light.direction) <= 0.0001f)
        {
            light.direction = glm::vec3(0.0f, -1.0f, 0.0f);
        }
        DrawLightColorControls(light);
        ImGui::SliderFloat("Intensity", &light.intensity, 0.0f, 10.0f);
        if (light.type == LightType::Point || light.type == LightType::Spot || light.type == LightType::Area)
        {
            ImGui::DragFloat("Range", &light.range, 0.1f, 0.1f, 1000.0f);
        }
        if (light.type == LightType::Spot)
        {
            ImGui::DragFloat("Spot Inner Angle", &light.spotInnerAngle, 0.5f, 0.1f, std::max(light.spotAngle - 0.1f, 0.1f));
            ImGui::DragFloat("Spot Outer Angle", &light.spotAngle, 0.5f, light.spotInnerAngle + 0.1f, 179.0f);
        }
        if (light.type == LightType::Area)
        {
            ImGui::DragFloat("Area Width", &light.areaWidth, 0.05f, 0.01f, 100.0f);
            ImGui::DragFloat("Area Height", &light.areaHeight, 0.05f, 0.01f, 100.0f);
            ImGui::TextDisabled("Area lights use the documented point-area approximation in this RC.");
        }
        int shadowMode = static_cast<int>(light.shadowMode);
        if (ImGui::Combo("Shadows", &shadowMode, kShadowModeNames, IM_ARRAYSIZE(kShadowModeNames)))
        {
            light.shadowMode = static_cast<ShadowMode>(shadowMode);
            light.castShadows = light.shadowMode != ShadowMode::None;
        }
        ImGui::Checkbox("Cast Shadows", &light.castShadows);
        if (light.castShadows)
        {
            ImGui::DragFloat("Shadow Bias", &light.shadowBias, 0.0001f, 0.0f, 0.05f, "%.4f");
            ImGui::DragFloat("Shadow Normal Bias", &light.shadowNormalBias, 0.001f, 0.0f, 0.25f, "%.3f");
            ImGui::DragInt("Shadow Resolution", &light.shadowResolution, 64.0f, 64, 8192);
            ImGui::Checkbox("Static Shadow Cache", &light.staticShadowCache);
            if (light.type == LightType::Point) ImGui::TextDisabled("Point shadows are disabled on the baseline RC path.");
        }
        ImGui::SeparatorText("Baked Lighting");
        ImGui::Checkbox("Include In Bake", &light.includeInBake);
        ImGui::DragInt("Lightmap Size", &light.lightmapSize, 16.0f, 64, 4096);
        ImGui::DragInt("Bounce Count", &light.bounceCount, 1.0f, 0, 12);
        ImGui::SliderFloat("Ambient Occlusion", &light.ambientOcclusion, 0.0f, 1.0f);
        ImGui::SliderFloat("Fog Contribution", &light.fogContribution, 0.0f, 1.0f);
        ImGui::TextDisabled("Bake State: %s", light.baked ? "baked metadata ready" : "not baked");
        if (!light.lightmapPath.empty())
        {
            ImGui::TextDisabled("Lightmap: %s", light.lightmapPath.c_str());
        }
        if (ImGui::Button("Bake Lighting", ImVec2(130.0f, 30.0f)) && !lightingBake.running)
        {
            StartLightingBake();
        }
        ImGui::Checkbox("Light Enabled", &light.enabled);
    }

    bool hasEnvironment = compMgr->HasComponent<EnvironmentComponent>(selectedEntity);
    if (ImGui::Checkbox("Environment", &hasEnvironment))
    {
        if (hasEnvironment)
        {
            compMgr->AddComponent(selectedEntity, EnvironmentComponent{});
        }
        else
        {
            RemoveComponentIfPresent<EnvironmentComponent>(*compMgr, selectedEntity);
        }
    }

    if (hasEnvironment && compMgr->HasComponent<EnvironmentComponent>(selectedEntity))
    {
        auto& environment = compMgr->GetComponent<EnvironmentComponent>(selectedEntity);
        ImGui::SeparatorText("Environment");
        ImGui::ColorEdit3("Ambient", &environment.ambientColor.x);
        ImGui::ColorEdit3("Sky", &environment.skyColor.x);
        ImGui::Checkbox("Global Fog", &environment.globalFog);
        ImGui::ColorEdit3("Fog", &environment.fogColor.x);
        ImGui::DragFloat("Fog Start", &environment.fogStart, 0.25f, 0.0f, environment.fogEnd);
        ImGui::DragFloat("Fog End", &environment.fogEnd, 0.25f, environment.fogStart + 0.1f, 1000.0f);
        ImGui::DragFloat("Exposure", &environment.exposure, 0.01f, 0.1f, 8.0f);
        ImGui::Checkbox("Time-of-Day Hooks", &environment.timeOfDayEnabled);
        ImGui::SliderFloat("Time", &environment.timeOfDay, 0.0f, 24.0f);
        ImGui::Checkbox("GI / Bounce Lighting", &environment.globalIllumination);
        ImGui::DragInt("Environment Bounces", &environment.bounceCount, 1.0f, 0, 8);
    }

    bool hasPostVolume = compMgr->HasComponent<PostProcessVolumeComponent>(selectedEntity);
    if (ImGui::Checkbox("Post Process Volume", &hasPostVolume))
    {
        if (hasPostVolume)
        {
            compMgr->AddComponent(selectedEntity, PostProcessVolumeComponent{});
        }
        else
        {
            RemoveComponentIfPresent<PostProcessVolumeComponent>(*compMgr, selectedEntity);
        }
    }

    if (hasPostVolume && compMgr->HasComponent<PostProcessVolumeComponent>(selectedEntity))
    {
        auto& post = compMgr->GetComponent<PostProcessVolumeComponent>(selectedEntity);
        ImGui::SeparatorText("Post Process Volume");
        ImGui::Checkbox("Enabled##PostVolume", &post.enabled);
        ImGui::Checkbox("Global Volume", &post.isGlobal);
        ImGui::DragFloat("Priority", &post.priority, 0.1f, -100.0f, 100.0f);
        ImGui::DragFloat("Blend Distance", &post.blendDistance, 0.1f, 0.0f, 1000.0f);
        ImGui::SliderFloat("Blend Weight", &post.blendWeight, 0.0f, 1.0f);
        auto overrideControl = [&](const char* label, const PostProcessOverride flag)
        {
            bool active = (post.overrides & static_cast<unsigned int>(flag)) != 0u;
            if (ImGui::Checkbox(label, &active))
            {
                if (active) post.overrides |= static_cast<unsigned int>(flag);
                else post.overrides &= ~static_cast<unsigned int>(flag);
            }
            return active;
        };
        overrideControl("Override Bloom", PostProcessOverride::Bloom);
        ImGui::Checkbox("Bloom", &post.bloom);
        ImGui::SliderFloat("Bloom Intensity", &post.bloomIntensity, 0.0f, 10.0f);
        ImGui::DragFloat("Bloom Threshold", &post.bloomThreshold, 0.02f, 0.0f, 20.0f);
        ImGui::SliderFloat("Bloom Soft Knee", &post.bloomSoftKnee, 0.0f, 1.0f);
        overrideControl("Override Exposure", PostProcessOverride::Exposure);
        ImGui::DragFloat("Post Exposure", &post.exposure, 0.01f, 0.1f, 8.0f);
        overrideControl("Override Contrast", PostProcessOverride::Contrast);
        ImGui::DragFloat("Contrast", &post.contrast, 0.01f, 0.0f, 3.0f);
        overrideControl("Override Saturation", PostProcessOverride::Saturation);
        ImGui::DragFloat("Saturation", &post.saturation, 0.01f, 0.0f, 3.0f);
        overrideControl("Override Vignette", PostProcessOverride::Vignette);
        ImGui::Checkbox("Vignette##PostVolume", &post.vignette);
        ImGui::DragFloat("Vignette Strength##PostVolume", &post.vignetteStrength, 0.01f, 0.0f, 1.5f);
        overrideControl("Override Chromatic Aberration", PostProcessOverride::ChromaticAberration);
        ImGui::DragFloat("Chromatic Aberration##PostVolume", &post.chromaticAberration, 0.001f, 0.0f, 0.03f);
        overrideControl("Override LUT", PostProcessOverride::Lut);
        ImGui::Checkbox("Color Grading", &post.colorGrading);
        char lutPathBuffer[260] = {};
        strncpy_s(lutPathBuffer, post.lutPath.c_str(), sizeof(lutPathBuffer) - 1);
        if (ImGui::InputText("LUT Path", lutPathBuffer, IM_ARRAYSIZE(lutPathBuffer)))
        {
            post.lutPath = lutPathBuffer;
        }
        if (ImGui::BeginDragDropTarget())
        {
            std::string assetPath;
            if (AcceptAssetPayload(kAssetPayloadTexture, assetPath))
            {
                post.lutPath = assetPath;
                post.colorGrading = true;
            }
            ImGui::EndDragDropTarget();
        }
        ImGui::SliderFloat("LUT Intensity", &post.lutIntensity, 0.0f, 1.0f);
        overrideControl("Override Tone Mapping", PostProcessOverride::ToneMapping);
        int toneMapping = static_cast<int>(post.toneMapping);
        if (ImGui::Combo("Tonemapping", &toneMapping, kToneMappingModeNames, IM_ARRAYSIZE(kToneMappingModeNames)))
        {
            post.toneMapping = static_cast<ToneMappingMode>(toneMapping);
        }
        overrideControl("Override FXAA", PostProcessOverride::Fxaa);
        ImGui::Checkbox("FXAA", &post.fxaa);
        ImGui::TextDisabled("Depth of field is intentionally hidden until a depth-aware high-tier implementation is ready.");
    }

    bool hasParticleEffect = compMgr->HasComponent<ParticleEffectComponent>(selectedEntity);
    if (ImGui::Checkbox("Particle Effect", &hasParticleEffect))
    {
        if (hasParticleEffect)
        {
            compMgr->AddComponent(selectedEntity, ParticleEffectComponent{});
        }
        else
        {
            RemoveComponentIfPresent<ParticleEffectComponent>(*compMgr, selectedEntity);
        }
    }

    if (hasParticleEffect && compMgr->HasComponent<ParticleEffectComponent>(selectedEntity))
    {
        auto& particle = compMgr->GetComponent<ParticleEffectComponent>(selectedEntity);
        ImGui::SeparatorText("Particle Effect");
        ImGui::Checkbox("Enabled##Particle", &particle.enabled);
        ImGui::Checkbox("Looping", &particle.looping);
        ImGui::Checkbox("Play On Start##Particle", &particle.playOnStart);
        ImGui::DragFloat("Duration", &particle.duration, 0.05f, 0.01f, 120.0f);
        ImGui::DragFloat("Emission Rate", &particle.emissionRate, 0.5f, 0.0f, 10000.0f);
        ImGui::DragFloat("Start Size", &particle.startSize, 0.01f, 0.001f, 100.0f);
        ImGui::DragFloat("End Size", &particle.endSize, 0.01f, 0.001f, 100.0f);
        ImGui::ColorEdit4("Start Color", &particle.startColor.x);
        ImGui::ColorEdit4("End Color", &particle.endColor.x);
        ImGui::DragFloat("Speed", &particle.speed, 0.01f, 0.0f, 100.0f);
        ImGui::DragFloat("Spread Angle", &particle.spreadAngle, 0.5f, 0.0f, 180.0f);
        char particleTextureBuffer[260] = {};
        strncpy_s(particleTextureBuffer, particle.texturePath.c_str(), sizeof(particleTextureBuffer) - 1);
        if (ImGui::InputText("Texture", particleTextureBuffer, IM_ARRAYSIZE(particleTextureBuffer)))
        {
            particle.texturePath = particleTextureBuffer;
        }
        if (ImGui::BeginDragDropTarget())
        {
            std::string assetPath;
            if (AcceptAssetPayload(kAssetPayloadTexture, assetPath))
            {
                particle.texturePath = assetPath;
            }
            ImGui::EndDragDropTarget();
        }
        if (ImGui::Button(particle.previewPlaying ? "Stop Preview" : "Play Preview", ImVec2(130.0f, 30.0f)))
        {
            particle.previewPlaying = !particle.previewPlaying;
            particle.elapsedPreview = 0.0f;
        }
        ImGui::SameLine();
        if (ImGui::Button("Restart", ImVec2(90.0f, 30.0f)))
        {
            particle.previewPlaying = true;
            particle.elapsedPreview = 0.0f;
        }
        ImGui::TextDisabled("Preview metadata is editor-side. Runtime particle rendering is staged for the VFX system pass.");
    }

    // ---------------- Asset info ----------------
    if (selectedAsset)
    {
        ImGui::SeparatorText("Asset Info");
        ImGui::Text("Name: %s", selectedAsset->name.c_str());
        ImGui::Text("Path: %s", selectedAsset->path.c_str());

        if (selectedAsset->type == AssetType::Texture)
        {
            ImGui::Text(
                "Resolution: %d x %d",
                selectedAsset->width,
                selectedAsset->height
            );
            ImGui::Text(
                "Channels: %d",
                selectedAsset->channels
            );
        }
    }

    // ---------------- Physics ----------------
    bool hasPhysics =
        compMgr->HasComponent<PhysicsComponent>(selectedEntity);

    if (ImGui::Checkbox("Enable Physics", &hasPhysics))
    {
        if (hasPhysics &&
            !compMgr->HasComponent<PhysicsComponent>(selectedEntity))
        {
            compMgr->AddComponent(
                selectedEntity,
                PhysicsComponent{}
            );
        }
        else if (!hasPhysics &&
            compMgr->HasComponent<PhysicsComponent>(selectedEntity))
        {
            compMgr->RemoveComponent<PhysicsComponent>(selectedEntity);
        }
    }

    if (hasPhysics && compMgr->HasComponent<PhysicsComponent>(selectedEntity))
    {
        auto& physics = compMgr->GetComponent<PhysicsComponent>(selectedEntity);
        ImGui::Indent();
        ImGui::Checkbox("Use Gravity", &physics.useGravity);
        ImGui::DragFloat3("Velocity", &physics.velocity.x, 0.05f, -100.0f, 100.0f);
        ImGui::DragFloat("Mass", &physics.mass, 0.05f, 0.01f, 1000.0f);
        ImGui::DragFloat("Jump Impulse", &physics.jumpImpulse, 0.05f, 0.0f, 50.0f);
        ImGui::DragFloat("Ground Height", &physics.groundHeight, 0.05f, -100.0f, 100.0f);
        ImGui::DragFloat("Slope Limit", &physics.slopeLimitDegrees, 0.5f, 0.0f, 89.0f);
        ImGui::DragFloat("Step Offset", &physics.stepOffset, 0.01f, 0.0f, 2.0f);
        ImGui::TextDisabled("Grounded: %s", physics.grounded ? "yes" : "no");
        ImGui::TextDisabled("Overlaps: %d  Triggers: %d",
            static_cast<int>(physics.overlappingEntities.size()),
            static_cast<int>(physics.triggerEntities.size()));
        ImGui::Unindent();
    }

    ImGui::Separator();

    bool hasCollider =
        compMgr->HasComponent<ColliderComponent>(selectedEntity);

    if (ImGui::Checkbox("Enable Collision", &hasCollider))
    {
        if (hasCollider &&
            !compMgr->HasComponent<ColliderComponent>(selectedEntity))
        {
            compMgr->AddComponent(
                selectedEntity,
                ColliderComponent{}
            );
        }
        else if (!hasCollider &&
            compMgr->HasComponent<ColliderComponent>(selectedEntity))
        {
            compMgr->RemoveComponent<ColliderComponent>(selectedEntity);
        }
    }

    if (hasCollider &&
        compMgr->HasComponent<ColliderComponent>(selectedEntity))
    {
        auto& collider =
            compMgr->GetComponent<ColliderComponent>(selectedEntity);

        ImGui::Indent();

        // --------------------------------------------------------
        // PRESET DROPDOWN
        // --------------------------------------------------------
        static int selectedPreset = 0;

        if (ImGui::BeginCombo(
            "Collider Preset",
            g_ColliderPresets[selectedPreset].name))
        {
            for (int i = 0; i < kColliderPresetCount; ++i)
            {
                bool isSelected = (selectedPreset == i);
                if (ImGui::Selectable(g_ColliderPresets[i].name, isSelected))
                {
                    selectedPreset = i;

                    // APPLY PRESET IMMEDIATELY
                    collider.halfExtents =
                        g_ColliderPresets[i].halfExtents;

                    collider.isStatic =
                        g_ColliderPresets[i].isStatic;
                }

                if (isSelected)
                    ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }

        // --------------------------------------------------------
        // MANUAL OVERRIDES
        // --------------------------------------------------------
        static const char* colliderShapeNames[] = { "Box", "Sphere", "Capsule" };
        static const char* bodyTypeNames[] = { "Static", "Dynamic", "Kinematic" };
        int colliderShape = static_cast<int>(collider.shape);
        int bodyType = collider.isStatic ? static_cast<int>(PhysicsBodyType::Static) : static_cast<int>(collider.bodyType);
        if (ImGui::Combo("Shape", &colliderShape, colliderShapeNames, IM_ARRAYSIZE(colliderShapeNames))) collider.shape = static_cast<ColliderShape>(colliderShape);
        if (ImGui::Combo("Body Type", &bodyType, bodyTypeNames, IM_ARRAYSIZE(bodyTypeNames)))
        {
            collider.bodyType = static_cast<PhysicsBodyType>(bodyType);
            collider.isStatic = collider.bodyType == PhysicsBodyType::Static;
        }
        if (collider.shape != ColliderShape::Box) ImGui::DragFloat("Shape Radius", &collider.radius, 0.01f, 0.01f, 1000.0f);
        if (collider.shape == ColliderShape::Capsule) ImGui::DragFloat("Capsule Half Height", &collider.capsuleHalfHeight, 0.01f, 0.0f, 1000.0f);
        ImGui::DragFloat3(
            "Half Extents",
            &collider.halfExtents.x,
            0.05f,
            0.01f,
            1000.0f
        );

        if (ImGui::Checkbox("Legacy Static", &collider.isStatic) && collider.isStatic) collider.bodyType = PhysicsBodyType::Static;
        static const char* collisionModeNames[] = { "None", "Blocking", "Trigger" };
        int collisionMode = static_cast<int>(collider.mode);
        if (ImGui::Combo("Collision Mode", &collisionMode, collisionModeNames, IM_ARRAYSIZE(collisionModeNames)))
        {
            collider.mode = static_cast<CollisionMode>(collisionMode);
        }
        int collisionLayer = static_cast<int>(collider.layer);
        if (ImGui::InputInt("Collision Layer", &collisionLayer))
        {
            collider.layer = static_cast<std::uint32_t>(std::max(0, collisionLayer));
        }
        int collisionMask = static_cast<int>(collider.mask);
        if (ImGui::InputInt("Collision Mask", &collisionMask))
        {
            collider.mask = static_cast<std::uint32_t>(std::max(0, collisionMask));
        }
        if (compMgr->HasComponent<PhysicsComponent>(selectedEntity))
        {
            const auto& physics = compMgr->GetComponent<PhysicsComponent>(selectedEntity);
            ImGui::TextDisabled("Active overlaps: %d", static_cast<int>(physics.overlappingEntities.size()));
            ImGui::TextDisabled("Active triggers: %d", static_cast<int>(physics.triggerEntities.size()));
        }

        ImGui::Unindent();
    }

	ImGui::Separator();

    // ---------------- Script ----------------
    if (compMgr->HasComponent<ScriptComponent>(selectedEntity))
    {
        auto& sc =
            compMgr->GetComponent<ScriptComponent>(selectedEntity);

        ImGui::SeparatorText("Script");
        bool scriptEnabled = sc.Enabled;
        if (ImGui::Checkbox("Enabled", &scriptEnabled) && scriptSystem != nullptr)
            scriptSystem->SetScriptEnabled(selectedEntity, sc, scriptEnabled);
        int logicMode = static_cast<int>(sc.LogicMode);
        if (ImGui::Combo("Logic Mode", &logicMode, kScriptLogicModeNames, IM_ARRAYSIZE(kScriptLogicModeNames)))
        {
            sc.LogicMode = static_cast<ScriptLogicMode>(logicMode);
            sc.HasError = false;
            sc.LastError.clear();
            sc.LastErrorFunction.clear();
            sc.LastErrorLine = -1;
        }
        int packageMode = static_cast<int>(sc.PackageMode);
        if (ImGui::Combo("Package Lua", &packageMode, "Source + symbols\0Bytecode + symbols\0"))
            sc.PackageMode = static_cast<ScriptPackageMode>(packageMode);
        ImGui::Checkbox("Preserve State On Reload", &sc.PreserveStateOnReload);
        ImGui::SeparatorText("Lifecycle");
        ImGui::Checkbox("OnCreate", &sc.UseOnCreate); ImGui::SameLine();
        ImGui::Checkbox("OnEnable", &sc.UseOnEnable); ImGui::SameLine();
        ImGui::Checkbox("OnStart", &sc.UseOnStart);
        ImGui::Checkbox("OnUpdate", &sc.UseOnUpdate); ImGui::SameLine();
        ImGui::Checkbox("OnFixedUpdate", &sc.UseOnFixedUpdate); ImGui::SameLine();
        ImGui::Checkbox("OnDisable", &sc.UseOnDisable);
        ImGui::Checkbox("OnDestroy", &sc.UseOnDestroy); ImGui::SameLine();
        ImGui::Checkbox("OnInput", &sc.UseOnInput); ImGui::SameLine();
        ImGui::Checkbox("OnEvent", &sc.UseOnEvent);
        ImGui::Checkbox("OnCollision", &sc.UseOnCollision); ImGui::SameLine();
        ImGui::Checkbox("OnTrigger", &sc.UseOnTrigger); ImGui::SameLine();
        ImGui::Checkbox("OnSceneLoaded", &sc.UseOnSceneLoaded);
        if (scriptSystem != nullptr && !sc.ScriptPath.empty())
        {
            static bool breakOnUpdate = false;
            if (ImGui::Checkbox("Breakpoint: OnUpdate (beta)", &breakOnUpdate))
                scriptSystem->SetBreakpoint(sc.ScriptPath, "OnUpdate", breakOnUpdate);
        }

        if (sc.LogicMode == ScriptLogicMode::Visual)
        {
            char graphPathBuffer[260] = {};
            strncpy_s(graphPathBuffer, sc.VisualGraphPath.c_str(), sizeof(graphPathBuffer) - 1);
            if (ImGui::InputText("Visual Graph", graphPathBuffer, IM_ARRAYSIZE(graphPathBuffer)))
            {
                sc.VisualGraphPath = graphPathBuffer;
            }
            if (ImGui::Button("Create Starter Graph", ImVec2(150.0f, 0.0f)) && ProjectManager::HasActiveProject())
            {
                const std::string safeName = meta.GetName(selectedEntity).empty()
                    ? ("Entity_" + std::to_string(selectedEntity.id))
                    : meta.GetName(selectedEntity);
                std::string fileStem = safeName;
                for (char& ch : fileStem)
                {
                    if (!std::isalnum(static_cast<unsigned char>(ch)) && ch != '_' && ch != '-')
                    {
                        ch = '_';
                    }
                }

                const auto graphDir = ProjectManager::GetActive().rootPath / "Assets" / "Scripts" / "Visual";
                std::error_code ec;
                std::filesystem::create_directories(graphDir, ec);
                const auto graphPath = graphDir / (fileStem + ".visualgraph");
                nlohmann::json graph = {
                    { "format", "MiniEngineVisualGraph" }, { "version", 2 },
                    { "guid", "graph-" + fileStem }, { "kind", "EntityBehaviour" },
                    { "variables", nlohmann::json::array() }, { "dependencies", nlohmann::json::array() },
                    { "nodes", nlohmann::json::array({
                        { { "guid", "event-start" }, { "type", "Event.Start" }, { "next", "log-start" },
                          { "editor", { { "position", { 40, 80 } }, { "size", { 180, 80 } }, { "collapsed", false } } } },
                        { { "guid", "log-start" }, { "type", "Debug.Log" },
                          { "inputs", { { "message", "Visual graph started" } } },
                          { "editor", { { "position", { 280, 80 } }, { "size", { 200, 90 } }, { "collapsed", false } } } },
                        { { "guid", "event-update" }, { "type", "Event.Update" },
                          { "editor", { { "position", { 40, 220 } }, { "size", { 180, 80 } }, { "collapsed", false } } } }
                    }) },
                    { "links", nlohmann::json::array({
                        { { "guid", "link-start-log" }, { "kind", "Exec" },
                          { "fromNode", "event-start" }, { "fromPin", "Then" },
                          { "toNode", "log-start" }, { "toPin", "Exec" } }
                    }) },
                    { "comments", nlohmann::json::array() },
                    { "compileSettings", { { "instructionBudget", 10000 }, { "debugSourceMap", true } } }
                };
                std::ofstream file(graphPath);
                if (file.is_open())
                {
                    file << graph.dump(4);
                    sc.VisualGraphPath = ProjectContext::ToProjectRelativeString(graphPath);
                    sc.HasError = false;
                    sc.LastError.clear();
                    VisualScriptRuntime::Invalidate(sc.VisualGraphPath);
                    const nlohmann::json metadata = {
                        { "version", 2 }, { "guid", "asset-graph-" + fileStem },
                        { "type", "VisualGraph" }, { "importerVersion", 1 },
                        { "dependencies", nlohmann::json::array() }
                    };
                    std::ofstream metadataFile(graphPath.string() + ".meta");
                    if (metadataFile.is_open()) metadataFile << metadata.dump(2) << '\n';
                    RefreshAssetDatabase();
                    OpenVisualGraph(sc.VisualGraphPath);
                    EditorConsole::Log("[VisualScript] Created version 2 graph: " + sc.VisualGraphPath);
                }
                else
                {
                    EditorConsole::Error("[VisualScript] Failed to create graph: " + graphPath.string());
                }
            }
            ImGui::SameLine();
            if (ImGui::Button("Open Visual Scripting", ImVec2(165.0f, 0.0f)) && !sc.VisualGraphPath.empty())
            {
                OpenVisualGraph(sc.VisualGraphPath);
            }
            if (ImGui::Button("Compile Graph", ImVec2(130.0f, 0.0f)) && !sc.VisualGraphPath.empty())
            {
                VisualScriptRuntime::Invalidate(sc.VisualGraphPath);
                std::string compileError;
                if (VisualScriptRuntime::ValidateGraph(sc.VisualGraphPath, compileError))
                    EditorConsole::Log("[VisualScript] Compile passed: " + sc.VisualGraphPath);
                else
                    EditorConsole::Error("[VisualScript] " + compileError);
            }
            if (!sc.VisualGraphPath.empty())
            {
                const auto& diagnostics = VisualScriptRuntime::Diagnostics(sc.VisualGraphPath);
                int errors = 0, warnings = 0;
                for (const auto& diagnostic : diagnostics)
                    diagnostic.severity == VisualDiagnosticSeverity::Error ? ++errors : ++warnings;
                ImGui::TextDisabled("Compiler: %d error(s), %d warning(s) | Cached graphs: %d",
                    errors, warnings, static_cast<int>(VisualScriptRuntime::CachedGraphCount()));
                for (const auto& diagnostic : diagnostics)
                {
                    const ImVec4 color = diagnostic.severity == VisualDiagnosticSeverity::Error
                        ? EditorTheme::Color(EditorColorRole::Error) : EditorTheme::Color(EditorColorRole::Warning);
                    ImGui::TextColored(color, "%s [%s] node=%s", diagnostic.message.c_str(),
                        diagnostic.code.c_str(), diagnostic.nodeGuid.c_str());
                }
                static int paletteIndex = 0;
                const auto& palette = VisualNodeRegistry::Definitions();
                if (!palette.empty())
                {
                    paletteIndex = std::clamp(paletteIndex, 0, static_cast<int>(palette.size()) - 1);
                    if (ImGui::BeginCombo("Node Palette", palette[paletteIndex].stableTypeId.c_str()))
                    {
                        for (int index = 0; index < static_cast<int>(palette.size()); ++index)
                            if (ImGui::Selectable((palette[index].category + " / " + palette[index].stableTypeId).c_str(), paletteIndex == index))
                                paletteIndex = index;
                        ImGui::EndCombo();
                    }
                }
                const auto& visualDebug = VisualScriptRuntime::DebugState();
                if (visualDebug.paused && visualDebug.graphPath == sc.VisualGraphPath)
                {
                    DrawStatusPill("Graph Paused", EditorTheme::Color(EditorColorRole::Warning));
                    ImGui::SameLine(); if (ImGui::Button("Resume Graph")) VisualScriptRuntime::Resume();
                    ImGui::TextDisabled("Active node: %s", visualDebug.activeNodeGuid.c_str());
                    for (const auto& [name, value] : visualDebug.watches)
                        ImGui::Text("%s = %s", name.c_str(), value.dump().c_str());
                }
            }
            DrawMutedWrapped("Versioned typed graphs compile to cached IR before execution. The palette is registry-driven; source-linked diagnostics identify stable node GUIDs, and cooked packages use graph bytecode rather than editor JSON.");
        }

        if (sc.LogicMode == ScriptLogicMode::Lua)
        {

            auto scripts = GetProjectLuaScripts();
            scripts.insert(scripts.begin(), "<New Script>");

            int currentIndex = 0;
            for (int i = 1; i < (int)scripts.size(); ++i)
            {
                if (scripts[i] == sc.ScriptPath)
                {
                    currentIndex = i;
                    break;
                }
            }

            if (ImGui::BeginCombo(
                "Script File",
                scripts[currentIndex].c_str()))
            {
                for (int i = 0; i < (int)scripts.size(); ++i)
                {
                    bool selected = (i == currentIndex);
                    if (ImGui::Selectable(scripts[i].c_str(), selected))
                    {
                        if (scripts[i] == "<New Script>")
                        {
                            requestCreateScriptPopup = true;
                        }
                        else
                        {
                            sc.ScriptPath = scripts[i];
                            sc.HasError = false;
                            sc.LastError.clear();
                            sc.LastErrorFunction.clear();
                            sc.LastErrorLine = -1;

                            OpenScriptFile(
                                ResolveProjectScriptPath(sc.ScriptPath).string()
                            );
                            FocusScriptEditor();
                        }
                    }

                    if (selected)
                        ImGui::SetItemDefaultFocus();
                }
                ImGui::EndCombo();
            }

            ImGui::TextDisabled("Drop a script asset here to assign it.");
            if (ImGui::BeginDragDropTarget())
            {
                std::string assetPath;
                if (AcceptAssetPayload(kAssetPayloadScript, assetPath))
                {
                    sc.ScriptPath = assetPath;
                    sc.HasError = false;
                    sc.LastError.clear();
                    sc.LastErrorFunction.clear();
                    sc.LastErrorLine = -1;
                }
                ImGui::EndDragDropTarget();
            }
        }

        if (sc.HasError)
        {
            ImGui::TextColored(ImVec4(1.0f, 0.42f, 0.42f, 1.0f), "Script disabled after error.");
            if (!sc.LastErrorFunction.empty())
            {
                ImGui::TextDisabled("Function: %s", sc.LastErrorFunction.c_str());
            }
            if (sc.LastErrorLine >= 0)
            {
                ImGui::TextDisabled("Line: %d", sc.LastErrorLine);
            }
            ImGui::TextWrapped("%s", sc.LastError.c_str());
        }

        if (sc.LogicMode == ScriptLogicMode::Lua && !sc.ScriptPath.empty())
        {
            if (ImGui::Button("Open Script"))
            {
                OpenScriptFile(
                    ResolveProjectScriptPath(sc.ScriptPath).string()
                );
                FocusScriptEditor();
            }

            ImGui::SameLine();

            if (ImGui::Button("Reload Script"))
            {
                scriptSystem->LoadScript(sc);
            }

            if (sc.HasError)
            {
                ImGui::SameLine();
                if (ImGui::Button("Enable + Reload"))
                {
                    sc.Enabled = true;
                    scriptSystem->LoadScript(sc);
                }
            }
        }
    }
    else
    {
        if (ImGui::Button("Add Script"))
        {
            ScriptComponent sc;
            sc.ScriptPath = "";
            compMgr->AddComponent(selectedEntity, sc);
            CommitSceneEdit("Add Script component");
        }
    }

    bool hasDialogue = compMgr->HasComponent<DialogueComponent>(selectedEntity);
    if (ImGui::Checkbox("Dialogue", &hasDialogue))
    {
        if (hasDialogue)
        {
            compMgr->AddComponent(selectedEntity, DialogueComponent{});
        }
        else
        {
            RemoveComponentIfPresent<DialogueComponent>(*compMgr, selectedEntity);
        }
    }

    if (hasDialogue && compMgr->HasComponent<DialogueComponent>(selectedEntity))
    {
        auto& dialogue = compMgr->GetComponent<DialogueComponent>(selectedEntity);
        ImGui::SeparatorText("Dialogue");

        if (ImGui::Button("Add Dialogue Entry"))
        {
            DialogueEntry entry;
            entry.id = dialogue.AllocateEntryId();
            entry.text = "New dialogue line";
            dialogue.entries.push_back(entry);
            CommitSceneEdit("Add dialogue entry");
        }

        for (std::size_t i = 0; i < dialogue.entries.size(); ++i)
        {
            auto& entry = dialogue.entries[i];
            ImGui::PushID(entry.id);
            ImGui::Text("Entry %d", entry.id);
            ImGui::SameLine();
            if (i > 0 && ImGui::SmallButton("Up"))
            {
                std::swap(dialogue.entries[i], dialogue.entries[i - 1]);
            }
            ImGui::SameLine();
            if (i + 1 < dialogue.entries.size() && ImGui::SmallButton("Down"))
            {
                std::swap(dialogue.entries[i], dialogue.entries[i + 1]);
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("Remove"))
            {
                dialogue.entries.erase(dialogue.entries.begin() + static_cast<std::ptrdiff_t>(i));
                ImGui::PopID();
                CommitSceneEdit("Remove dialogue entry");
                break;
            }

            char buffer[512] = {};
            strncpy_s(buffer, entry.text.c_str(), sizeof(buffer) - 1);
            if (ImGui::InputTextMultiline("Text", buffer, IM_ARRAYSIZE(buffer), ImVec2(-1.0f, 60.0f)))
            {
                entry.text = buffer;
            }
            char speakerBuffer[96] = {};
            char localizationBuffer[160] = {};
            char eventBuffer[128] = {};
            char luaBuffer[128] = {};
            char graphBuffer[128] = {};
            strncpy_s(speakerBuffer, entry.speaker.c_str(), sizeof(speakerBuffer) - 1);
            strncpy_s(localizationBuffer, entry.localizationKey.c_str(), sizeof(localizationBuffer) - 1);
            strncpy_s(eventBuffer, entry.eventName.c_str(), sizeof(eventBuffer) - 1);
            strncpy_s(luaBuffer, entry.luaFunction.c_str(), sizeof(luaBuffer) - 1);
            strncpy_s(graphBuffer, entry.visualGraphEvent.c_str(), sizeof(graphBuffer) - 1);
            if (ImGui::InputText("Speaker", speakerBuffer, IM_ARRAYSIZE(speakerBuffer))) entry.speaker = speakerBuffer;
            if (ImGui::InputText("Localization Key", localizationBuffer, IM_ARRAYSIZE(localizationBuffer))) entry.localizationKey = localizationBuffer;
            ImGui::InputInt("Next Entry", &entry.nextEntryId);
            entry.nextEntryId = std::max(entry.nextEntryId, 0);
            if (ImGui::InputText("Event", eventBuffer, IM_ARRAYSIZE(eventBuffer))) entry.eventName = eventBuffer;
            if (ImGui::InputText("Lua Handler", luaBuffer, IM_ARRAYSIZE(luaBuffer))) entry.luaFunction = luaBuffer;
            if (ImGui::InputText("Visual Graph Event", graphBuffer, IM_ARRAYSIZE(graphBuffer))) entry.visualGraphEvent = graphBuffer;

            ImGui::Separator();
            ImGui::PopID();
        }
    }

    ImGui::Separator();

    bool hasAudioSource =
        compMgr->HasComponent<AudioSourceComponent>(selectedEntity);

    if (ImGui::Checkbox("Audio Source", &hasAudioSource))
    {
        if (hasAudioSource)
        {
            compMgr->AddComponent(selectedEntity, AudioSourceComponent{});
        }
        else
        {
            RemoveComponentIfPresent<AudioSourceComponent>(*compMgr, selectedEntity);
        }
    }

    if (hasAudioSource && compMgr->HasComponent<AudioSourceComponent>(selectedEntity))
    {
        auto& audio = compMgr->GetComponent<AudioSourceComponent>(selectedEntity);
        char audioPathBuffer[260] = {};
        strncpy_s(audioPathBuffer, audio.path.c_str(), sizeof(audioPathBuffer) - 1);

        ImGui::SeparatorText("Audio Source");
        if (ImGui::InputText("Audio Path", audioPathBuffer, IM_ARRAYSIZE(audioPathBuffer)))
        {
            audio.path = audioPathBuffer;
        }
        if (ImGui::BeginDragDropTarget())
        {
            std::string assetPath;
            if (AcceptAssetPayload(kAssetPayloadAudio, assetPath))
            {
                audio.path = assetPath;
            }
            ImGui::EndDragDropTarget();
        }
        ImGui::Checkbox("Loop", &audio.loop);
        ImGui::Checkbox("Play On Start", &audio.playOnStart);
        ImGui::SliderFloat("Volume", &audio.volume, 0.0f, 1.0f);
        ImGui::DragFloat("Pitch", &audio.pitch, 0.01f, 0.1f, 4.0f);
        static const char* audioBusNames[] = { "Master", "Music", "SFX", "UI", "Ambience", "Voice" };
        int audioBus = static_cast<int>(audio.bus);
        if (ImGui::Combo("Bus", &audioBus, audioBusNames, IM_ARRAYSIZE(audioBusNames)))
        {
            audio.bus = static_cast<AudioBus>(audioBus);
        }
        ImGui::Checkbox("Stream From Disk", &audio.streaming);
        ImGui::SliderInt("Voice Priority", &audio.priority, 0, 100);
        ImGui::Checkbox("Spatial", &audio.spatial);
        ImGui::DragFloat("Min Distance", &audio.minDistance, 0.05f, 0.01f, 100.0f);
        ImGui::DragFloat("Max Distance", &audio.maxDistance, 0.1f, 0.01f, 1000.0f);
        if (audio.maxDistance < audio.minDistance)
        {
            audio.maxDistance = audio.minDistance;
        }
        ImGui::Checkbox("Enabled", &audio.enabled);
        ImGui::TextDisabled("State: %s%s", audio.playing ? "playing" : "stopped", audio.paused ? " (paused)" : "");
        if (ImGui::Button(audio.paused ? "Resume" : "Play"))
        {
            audio.requestPlay = true;
        }
        ImGui::SameLine();
        if (ImGui::Button("Pause"))
        {
            audio.requestPause = true;
        }
        ImGui::SameLine();
        if (ImGui::Button("Stop"))
        {
            audio.requestStop = true;
        }
    }

    bool hasAudioListener =
        compMgr->HasComponent<AudioListenerComponent>(selectedEntity);

    if (ImGui::Checkbox("Audio Listener", &hasAudioListener))
    {
        if (hasAudioListener)
        {
            if (!compMgr->HasComponent<TransformComponent>(selectedEntity))
            {
                compMgr->AddComponent(selectedEntity, TransformComponent{});
            }
            compMgr->AddComponent(selectedEntity, AudioListenerComponent{});
        }
        else
        {
            RemoveComponentIfPresent<AudioListenerComponent>(*compMgr, selectedEntity);
        }
    }

    if (hasAudioListener && compMgr->HasComponent<AudioListenerComponent>(selectedEntity))
    {
        auto& listener = compMgr->GetComponent<AudioListenerComponent>(selectedEntity);
        ImGui::SeparatorText("Audio Listener");
        ImGui::Checkbox("Active Listener", &listener.active);
        ImGui::SliderFloat("Listener Gain", &listener.gain, 0.0f, 1.0f);
    }

    bool hasAnimation = compMgr->HasComponent<AnimationComponent>(selectedEntity);
    if (ImGui::Checkbox("Transform Animation", &hasAnimation))
    {
        if (hasAnimation)
        {
            compMgr->AddComponent(selectedEntity, AnimationComponent{});
        }
        else
        {
            RemoveComponentIfPresent<AnimationComponent>(*compMgr, selectedEntity);
        }
    }

    if (hasAnimation && compMgr->HasComponent<AnimationComponent>(selectedEntity))
    {
        auto& animation = compMgr->GetComponent<AnimationComponent>(selectedEntity);
        ImGui::SeparatorText("Animation");

        char animationAssetBuffer[260] = {};
        strncpy_s(animationAssetBuffer, animation.animationAsset.c_str(), sizeof(animationAssetBuffer) - 1);
        if (ImGui::InputText("Animation Asset", animationAssetBuffer, IM_ARRAYSIZE(animationAssetBuffer)))
        {
            animation.animationAsset = animationAssetBuffer;
        }
        ImGui::TextDisabled("Drop a model or animation asset here to assign it.");
        if (ImGui::BeginDragDropTarget())
        {
            std::string assetPath;
            if (AcceptAssetPayload(kAssetPayloadModel, assetPath))
            {
                animation.animationAsset = assetPath;
            }
            ImGui::EndDragDropTarget();
        }
        ImGui::BeginDisabled(animation.animationAsset.empty());
        if (ImGui::Button("Import Model Clips"))
        {
            const auto clips = AssetImporter::ImportAnimationClips(animation.animationAsset);
            std::vector<SkeletonBone> importedSkeleton;
            std::vector<SkeletalAnimationClip> importedSkeletalClips;
            AssetImporter::ImportSkeletalAnimation(animation.animationAsset, importedSkeleton, importedSkeletalClips);
            if (!clips.empty() && animation.states.empty())
            {
                for (const auto& clip : clips)
                {
                    AnimationState state{ clip.name, clip, true, 1.0f };
                    state.trimEnd = clip.duration;
                    animation.states.push_back(std::move(state));
                }
                animation.skeleton = std::move(importedSkeleton);
                animation.skeletalClips = std::move(importedSkeletalClips);
                animation.skeletalImportAttempted = true;
                AnimationSystem::Play(animation, animation.states.front().name);
            }
            else if (!clips.empty())
            {
                MiniEngine::AnimationWorkflow reimportWorkflow;
                reimportWorkflow.Load(animation);
                const auto result = reimportWorkflow.ReimportPreservingAuthoring(
                    clips, std::move(importedSkeleton), std::move(importedSkeletalClips));
                animation = reimportWorkflow.Document();
                if (!result.success) EditorConsole::Warn("[Animation] Reimport completed with no matching authored states.");
                for (const auto& warning : result.warnings) EditorConsole::Warn("[Animation] " + warning);
            }
        }
        ImGui::EndDisabled();
        ImGui::SameLine(); ImGui::TextDisabled("%zu imported state(s)", animation.states.size());

        MiniEngine::AnimationWorkflow animationWorkflow;
        animationWorkflow.Load(animation);
        if (ImGui::TreeNodeEx("State Machine And Blend Tree", ImGuiTreeNodeFlags_DefaultOpen))
        {
            ImGui::InputTextWithHint("##AnimationStateSearch", "Search states...", animationStateSearch, IM_ARRAYSIZE(animationStateSearch));
            const auto stateMatches = animationWorkflow.SearchStates(animationStateSearch);
            for (const auto& match : stateMatches)
            {
                if (ImGui::Selectable(match.stateName.c_str(), animation.currentState == match.stateName))
                    AnimationSystem::Play(animation, match.stateName, 0.15f);
            }
            for (std::size_t stateIndex = 0; stateIndex < animation.states.size(); ++stateIndex)
            {
                auto& state = animation.states[stateIndex];
                ImGui::PushID(static_cast<int>(stateIndex));
                if (ImGui::TreeNode(state.name.c_str()))
                {
                    float trimEnd = state.trimEnd > state.trimStart ? state.trimEnd : state.clip.duration;
                    ImGui::DragFloat("Trim Start", &state.trimStart, 0.01f, 0.0f, std::max(0.0f, trimEnd - 0.001f));
                    if (ImGui::DragFloat("Trim End", &trimEnd, 0.01f, state.trimStart + 0.001f, state.clip.duration))
                        state.trimEnd = trimEnd;
                    ImGui::DragFloat("State Speed", &state.speed, 0.01f, 0.01f, 8.0f);
                    ImGui::Checkbox("State Loop", &state.loop);
                    if (ImGui::SmallButton("Play State")) AnimationSystem::Play(animation, state.name, 0.15f);
                    MiniEngine::AnimationWorkflow stateWorkflow;
                    stateWorkflow.Load(animation);
                    const auto path = stateWorkflow.RootMotionPath(state.name, 16);
                    if (!path.empty()) ImGui::TextDisabled("Root path: %zu samples, (%.2f %.2f %.2f) -> (%.2f %.2f %.2f)",
                        path.size(), path.front().x, path.front().y, path.front().z,
                        path.back().x, path.back().y, path.back().z);
                    ImGui::TreePop();
                }
                ImGui::PopID();
            }

            ImGui::SeparatorText("Transitions");
            for (std::size_t transitionIndex = 0; transitionIndex < animation.transitions.size(); ++transitionIndex)
            {
                auto& transition = animation.transitions[transitionIndex];
                ImGui::PushID(static_cast<int>(transitionIndex));
                ImGui::Text("%s -> %s [%s]", transition.fromState.c_str(), transition.toState.c_str(), transition.parameter.c_str());
                ImGui::SliderInt("Priority", &transition.priority, -100, 100);
                ImGui::SameLine();
                ImGui::Checkbox("Can Interrupt", &transition.canInterrupt);
                ImGui::DragFloat("Threshold", &transition.threshold, 0.01f);
                ImGui::PopID();
            }
            if (animation.states.size() >= 2 && ImGui::Button("Add Transition"))
            {
                AnimationTransition transition;
                transition.fromState = animation.states[0].name;
                transition.toState = animation.states[1].name;
                transition.parameter = "Speed";
                animation.parameters.try_emplace(transition.parameter, 0.0f);
                animation.transitions.push_back(std::move(transition));
            }
            MiniEngine::AnimationWorkflow transitionWorkflow;
            transitionWorkflow.Load(animation);
            for (const auto& transition : transitionWorkflow.VisualizeTransitions())
                ImGui::TextColored(transition.active ? EditorTheme::Color(EditorColorRole::Success) :
                    EditorTheme::Color(EditorColorRole::Info), "%s -> %s | priority %d | %s", transition.fromState.c_str(),
                    transition.toState.c_str(), transition.priority, transition.explanation.c_str());

            ImGui::SeparatorText("Live Blend Tree");
            static float blendParameter = 0.0f;
            ImGui::DragFloat("Blend Parameter", &blendParameter, 0.01f);
            std::vector<MiniEngine::BlendTreeChild> blendChildren;
            for (std::size_t index = 0; index < animation.states.size(); ++index)
                blendChildren.push_back({ animation.states[index].name, static_cast<float>(index) });
            for (const auto& weight : MiniEngine::AnimationWorkflow::EvaluateBlendTree(blendChildren, blendParameter))
            {
                ImGui::ProgressBar(weight.weight, ImVec2(140.0f, 0.0f), weight.stateName.c_str());
            }
            ImGui::TreePop();
        }

        ImGui::Checkbox("Playing", &animation.playing);
        ImGui::Checkbox("Loop", &animation.loop);
        ImGui::DragFloat("Speed", &animation.speed, 0.01f, 0.0f, 8.0f);
        ImGui::DragFloat("Clip Duration", &animation.clip.duration, 0.01f, 0.0f, 60.0f);
        ImGui::DragFloat("Current Time", &animation.currentTime, 0.01f, 0.0f, std::max(animation.clip.duration, 0.0f));
        ImGui::Checkbox("Apply Root Motion", &animation.applyRootMotion);
        ImGui::TextDisabled("State: %s  Bones: %zu  Blend: %.2f / %.2f",
            animation.currentState.empty() ? "<direct clip>" : animation.currentState.c_str(),
            animation.bonePalette.size(), animation.crossFadeTime, animation.crossFadeDuration);
        if (ImGui::TreeNode("Runtime Animation Inspector"))
        {
            MiniEngine::AnimationWorkflow runtimeWorkflow;
            runtimeWorkflow.Load(animation);
            const auto snapshot = runtimeWorkflow.InspectRuntime();
            ImGui::Text("Current %s | Previous %s", snapshot.currentState.empty() ? "<direct>" : snapshot.currentState.c_str(),
                snapshot.previousState.empty() ? "<none>" : snapshot.previousState.c_str());
            ImGui::ProgressBar(snapshot.normalizedTime, ImVec2(180.0f, 0.0f), "Normalized Time");
            ImGui::ProgressBar(snapshot.crossFadeWeight, ImVec2(180.0f, 0.0f), "Blend Weight");
            ImGui::Text("Root motion %.2f %.2f %.2f | palette %zu bones", snapshot.rootMotionPosition.x,
                snapshot.rootMotionPosition.y, snapshot.rootMotionPosition.z, snapshot.boneCount);
            for (auto& [name, value] : animation.parameters)
            {
                ImGui::PushID(name.c_str());
                ImGui::DragFloat(name.c_str(), &value, 0.01f);
                ImGui::PopID();
            }
            for (const auto& eventName : snapshot.firedEvents) ImGui::BulletText("Fired: %s", eventName.c_str());
            std::vector<std::string> targetBones;
            targetBones.reserve(animation.skeleton.size());
            for (const auto& bone : animation.skeleton) targetBones.push_back(bone.name);
            for (const auto& diagnostic : runtimeWorkflow.DiagnoseRetarget(targetBones))
                ImGui::TextColored(diagnostic.severity == "Error" ? EditorTheme::Color(EditorColorRole::Error) :
                    EditorTheme::Color(EditorColorRole::Warning), "%s: %s", diagnostic.bone.c_str(), diagnostic.message.c_str());
            const auto budget = MiniEngine::AnimationWorkflow::ResolveSkinningBudget(
                renderer != nullptr ? renderer->GetActiveRenderProfile().quality : RenderQualityTier::Low, renderer != nullptr);
            ImGui::TextDisabled("%s skinning: %zu bones/mesh, %zu visible meshes - %s",
                budget.gpuSkinning ? "GPU" : "CPU", budget.maximumBonesPerMesh,
                budget.maximumVisibleSkinnedMeshes, budget.explanation.c_str());
            ImGui::TreePop();
        }
        if (ImGui::Button("Capture Clip As State"))
        {
            AnimationState state; state.name = "State" + std::to_string(animation.states.size() + 1);
            state.clip = animation.clip; state.loop = animation.loop; state.speed = animation.speed; animation.states.push_back(std::move(state));
        }
        ImGui::SameLine();
        if (!animation.states.empty() && ImGui::Button("Play First State")) AnimationSystem::Play(animation, animation.states.front().name, 0.15f);

        if (compMgr->HasComponent<TransformComponent>(selectedEntity))
        {
            auto& transform = compMgr->GetComponent<TransformComponent>(selectedEntity);
            if (ImGui::Button("Add Position Key"))
            {
                animation.clip.positionKeys.push_back({ animation.currentTime, transform.position });
            }
            ImGui::SameLine();
            if (ImGui::Button("Add Rotation Key"))
            {
                animation.clip.rotationKeys.push_back({ animation.currentTime, transform.rotation });
            }
            ImGui::SameLine();
            if (ImGui::Button("Add Scale Key"))
            {
                animation.clip.scaleKeys.push_back({ animation.currentTime, transform.scale });
            }
        }

        ImGui::TextDisabled(
            "Keys: P %zu / R %zu / S %zu",
            animation.clip.positionKeys.size(),
            animation.clip.rotationKeys.size(),
            animation.clip.scaleKeys.size());

        if (ImGui::TreeNode("Animation Events"))
        {
            if (ImGui::Button("Add Event"))
            {
                AnimationEvent event;
                event.name = "Event";
                event.time = animation.currentTime;
                animation.events.push_back(event);
            }

            for (std::size_t index = 0; index < animation.events.size();)
            {
                auto& event = animation.events[index];
                ImGui::PushID(static_cast<int>(index));
                char eventNameBuffer[128] = {};
                char luaFunctionBuffer[128] = {};
                char eventAudioBuffer[260] = {};
                strncpy_s(eventNameBuffer, event.name.c_str(), sizeof(eventNameBuffer) - 1);
                strncpy_s(luaFunctionBuffer, event.luaFunction.c_str(), sizeof(luaFunctionBuffer) - 1);
                strncpy_s(eventAudioBuffer, event.audioPath.c_str(), sizeof(eventAudioBuffer) - 1);

                ImGui::Separator();
                if (ImGui::InputText("Name", eventNameBuffer, IM_ARRAYSIZE(eventNameBuffer)))
                {
                    event.name = eventNameBuffer;
                }
                ImGui::DragFloat("Time", &event.time, 0.01f, 0.0f, std::max(animation.clip.duration, 0.0f));
                if (ImGui::InputText("Lua Function", luaFunctionBuffer, IM_ARRAYSIZE(luaFunctionBuffer)))
                {
                    event.luaFunction = luaFunctionBuffer;
                }
                if (ImGui::InputText("Audio Path", eventAudioBuffer, IM_ARRAYSIZE(eventAudioBuffer)))
                {
                    event.audioPath = eventAudioBuffer;
                }
                if (ImGui::BeginDragDropTarget())
                {
                    std::string assetPath;
                    if (AcceptAssetPayload(kAssetPayloadAudio, assetPath))
                    {
                        event.audioPath = assetPath;
                    }
                    ImGui::EndDragDropTarget();
                }
                MiniEngine::AnimationWorkflow insertionWorkflow;
                insertionWorkflow.Load(animation);
                const auto insertion = insertionWorkflow.CreateEventInsertion(event);
                if (ImGui::Button("Insert Lua Handler"))
                {
                    pendingScriptInsert = insertion.luaSnippet;
                    FocusScriptEditor();
                    statusText = "Animation Lua handler queued in the active script";
                    statusTimer = 3.0f;
                }
                ImGui::SameLine();
                if (ImGui::Button("Insert Graph Event"))
                {
                    if (!visualGraphEditor.loaded)
                    {
                        statusText = "Open a visual graph before inserting an animation event";
                        statusTimer = 3.0f;
                    }
                    else
                    {
                        const std::string nodeGuid = "animation-event-" + std::to_string(visualGraphEditor.nextId++);
                        visualGraphEditor.model.BeginTransaction("Insert animation event");
                        const bool added = visualGraphEditor.model.AddNode(nodeGuid,
                            insertion.graphNode.value("type", std::string("Event.Animation")),
                            visualGraphEditor.contextGraphPosition.x, visualGraphEditor.contextGraphPosition.y) &&
                            visualGraphEditor.model.SetInput(nodeGuid, "event", event.name) &&
                            visualGraphEditor.model.SetInput(nodeGuid, "luaFunction", insertion.luaFunction);
                        if (added) visualGraphEditor.model.CommitTransaction();
                        else visualGraphEditor.model.CancelTransaction();
                        showVisualScriptingWindow = true;
                        visualGraphEditor.requestFocus = true;
                    }
                }
                const bool removeEvent = ImGui::Button("Remove Event");
                ImGui::PopID();
                if (removeEvent)
                {
                    animation.events.erase(animation.events.begin() + static_cast<std::ptrdiff_t>(index));
                    continue;
                }
                ++index;
            }
            ImGui::TreePop();
        }
    }

    bool hasNavAgent = compMgr->HasComponent<NavAgentComponent>(selectedEntity);
    if (ImGui::Checkbox("Navigation Agent", &hasNavAgent))
    {
        if (hasNavAgent)
        {
            compMgr->AddComponent(selectedEntity, NavAgentComponent{});
        }
        else
        {
            RemoveComponentIfPresent<NavAgentComponent>(*compMgr, selectedEntity);
        }
    }

    if (hasNavAgent && compMgr->HasComponent<NavAgentComponent>(selectedEntity))
    {
        auto& nav = compMgr->GetComponent<NavAgentComponent>(selectedEntity);
        static const char* navModeNames[] = { "Patrol", "Follow", "Chase" };
        int navMode = static_cast<int>(nav.mode);
        ImGui::SeparatorText("Navigation");
        if (ImGui::Combo("Agent Mode", &navMode, navModeNames, IM_ARRAYSIZE(navModeNames)))
        {
            nav.mode = static_cast<NavAgentMode>(navMode);
        }
        ImGui::DragFloat("Move Speed", &nav.speed, 0.1f, 0.0f, 20.0f);
        ImGui::DragFloat("Stopping Distance", &nav.stoppingDistance, 0.01f, 0.0f, 5.0f);
        ImGui::DragFloat("Agent Radius", &nav.radius, 0.01f, 0.01f, 5.0f);
        ImGui::DragFloat("Agent Height", &nav.height, 0.01f, 0.1f, 10.0f);
        ImGui::DragFloat("Max Slope", &nav.maxSlopeDegrees, 0.5f, 0.0f, 89.0f);
        ImGui::DragFloat("Step Height", &nav.stepHeight, 0.01f, 0.0f, 2.0f);
        ImGui::DragFloat("Repath Interval", &nav.repathInterval, 0.01f, 0.05f, 10.0f);
        ImGui::TextDisabled("Smoothed path points: %zu", nav.pathPoints.size());
        ImGui::Checkbox("Loop Waypoints", &nav.loop);
        ImGui::Checkbox("Active Agent", &nav.active);

        if (ImGui::BeginCombo("Target Entity", nav.targetEntity ? meta.GetName(nav.targetEntity).c_str() : "<none>"))
        {
            if (ImGui::Selectable("<none>", !nav.targetEntity))
            {
                nav.targetEntity = {};
            }
            for (EntityID id = 0; id < entityMgr->GetMaxEntities(); ++id)
            {
                const Entity candidate = entityMgr->GetEntity(id);
                if (!entityMgr->IsAlive(candidate) ||
                    candidate == selectedEntity ||
                    !compMgr->HasComponent<TransformComponent>(candidate))
                {
                    continue;
                }

                ImGui::PushID(static_cast<int>(candidate.id));
                if (ImGui::Selectable(meta.GetName(candidate).c_str(), candidate == nav.targetEntity))
                {
                    nav.targetEntity = candidate;
                }
                ImGui::PopID();
            }
            ImGui::EndCombo();
        }

        if (ImGui::BeginCombo("Add Waypoint", "<select waypoint>"))
        {
            for (EntityID id = 0; id < entityMgr->GetMaxEntities(); ++id)
            {
                const Entity candidate = entityMgr->GetEntity(id);
                if (!entityMgr->IsAlive(candidate) ||
                    !compMgr->HasComponent<NavWaypointComponent>(candidate))
                {
                    continue;
                }

                ImGui::PushID(static_cast<int>(candidate.id));
                if (ImGui::Selectable(meta.GetName(candidate).c_str()))
                {
                    nav.waypointEntities.push_back(candidate);
                }
                ImGui::PopID();
            }
            ImGui::EndCombo();
        }

        for (std::size_t i = 0; i < nav.waypointEntities.size(); ++i)
        {
            const Entity waypoint = nav.waypointEntities[i];
            ImGui::PushID(static_cast<int>(i));
            ImGui::Text("Waypoint %d: %s", static_cast<int>(i), waypoint ? meta.GetName(waypoint).c_str() : "<invalid>");
            ImGui::SameLine();
            if (ImGui::SmallButton("Remove"))
            {
                nav.waypointEntities.erase(nav.waypointEntities.begin() + static_cast<std::ptrdiff_t>(i));
                ImGui::PopID();
                break;
            }
            ImGui::PopID();
        }
    }

    bool hasNavWaypoint = compMgr->HasComponent<NavWaypointComponent>(selectedEntity);
    if (ImGui::Checkbox("Navigation Waypoint", &hasNavWaypoint))
    {
        if (hasNavWaypoint)
        {
            if (!compMgr->HasComponent<TransformComponent>(selectedEntity))
            {
                compMgr->AddComponent(selectedEntity, TransformComponent{});
            }
            compMgr->AddComponent(selectedEntity, NavWaypointComponent{});
        }
        else
        {
            RemoveComponentIfPresent<NavWaypointComponent>(*compMgr, selectedEntity);
        }
    }

    if (hasNavWaypoint && compMgr->HasComponent<NavWaypointComponent>(selectedEntity))
    {
        auto& waypoint = compMgr->GetComponent<NavWaypointComponent>(selectedEntity);
        ImGui::SeparatorText("Waypoint Links");
        if (ImGui::BeginCombo("Add Link", "<select waypoint>"))
        {
            for (EntityID id = 0; id < entityMgr->GetMaxEntities(); ++id)
            {
                const Entity candidate = entityMgr->GetEntity(id);
                if (!entityMgr->IsAlive(candidate) ||
                    candidate == selectedEntity ||
                    !compMgr->HasComponent<NavWaypointComponent>(candidate))
                {
                    continue;
                }

                ImGui::PushID(static_cast<int>(candidate.id));
                if (ImGui::Selectable(meta.GetName(candidate).c_str()))
                {
                    if (std::find(waypoint.links.begin(), waypoint.links.end(), candidate) == waypoint.links.end())
                    {
                        waypoint.links.push_back(candidate);
                    }
                }
                ImGui::PopID();
            }
            ImGui::EndCombo();
        }

        for (std::size_t i = 0; i < waypoint.links.size(); ++i)
        {
            const Entity link = waypoint.links[i];
            ImGui::PushID(static_cast<int>(i));
            ImGui::Text("%s", link ? meta.GetName(link).c_str() : "<invalid>");
            ImGui::SameLine();
            if (ImGui::SmallButton("Select") && link && entityMgr->IsAlive(link))
            {
                selectedEntity = link;
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("Remove"))
            {
                waypoint.links.erase(waypoint.links.begin() + static_cast<std::ptrdiff_t>(i));
                ImGui::PopID();
                break;
            }
            ImGui::PopID();
        }
    }

    bool hasPopulation = compMgr->HasComponent<PopulationComponent>(selectedEntity);
    if (ImGui::Checkbox("Population / Wander", &hasPopulation))
    {
        if (hasPopulation)
        {
            if (!compMgr->HasComponent<TransformComponent>(selectedEntity))
            {
                compMgr->AddComponent(selectedEntity, TransformComponent{});
            }
            compMgr->AddComponent(selectedEntity, PopulationComponent{});
        }
        else
        {
            RemoveComponentIfPresent<PopulationComponent>(*compMgr, selectedEntity);
        }
    }

    if (hasPopulation && compMgr->HasComponent<PopulationComponent>(selectedEntity))
    {
        auto& population = compMgr->GetComponent<PopulationComponent>(selectedEntity);
        static const char* populationModes[] = { "Idle", "Wander" };
        int behavior = static_cast<int>(population.behavior);
        ImGui::SeparatorText("Population");
        ImGui::Checkbox("Active Population", &population.active);
        if (ImGui::Combo("Behavior", &behavior, populationModes, IM_ARRAYSIZE(populationModes)))
        {
            population.behavior = static_cast<PopulationBehavior>(behavior);
        }
        ImGui::DragFloat("Wander Speed", &population.moveSpeed, 0.05f, 0.0f, 20.0f);
        ImGui::DragFloat("Wander Radius", &population.wanderRadius, 0.1f, 0.0f, 100.0f);
        ImGui::DragFloat("Retarget Seconds", &population.retargetSeconds, 0.05f, 0.1f, 60.0f);
        ImGui::DragFloat("Despawn Distance", &population.despawnDistance, 0.1f, 0.0f, 1000.0f);
    }

    bool hasRuntimeUI = compMgr->HasComponent<RuntimeUIComponent>(selectedEntity);
    if (ImGui::Checkbox("Runtime UI", &hasRuntimeUI))
    {
        if (hasRuntimeUI)
        {
            compMgr->AddComponent(selectedEntity, RuntimeUIComponent{});
        }
        else
        {
            RemoveComponentIfPresent<RuntimeUIComponent>(*compMgr, selectedEntity);
        }
    }

    if (hasRuntimeUI && compMgr->HasComponent<RuntimeUIComponent>(selectedEntity))
    {
        auto& ui = compMgr->GetComponent<RuntimeUIComponent>(selectedEntity);
        static const char* uiTypeNames[] = { "Canvas", "Text", "Button", "Image", "Toggle", "Slider", "Input" };
        static const char* uiLayoutNames[] = { "Absolute", "Horizontal", "Vertical" };
        static const char* uiAnchorNames[] = { "Top Left", "Top Center", "Top Right", "Center", "Bottom Left", "Bottom Center", "Bottom Right" };
        int uiType = static_cast<int>(ui.type);
        int uiAnchor = static_cast<int>(ui.anchor);
        int uiLayout = static_cast<int>(ui.layout);
        ImGui::SeparatorText("Runtime UI");
        ImGui::Checkbox("Is Screen UI", &ui.isScreenUI);
        ImGui::Checkbox("Canvas Root", &ui.isCanvasRoot);
        if (ImGui::Combo("UI Type", &uiType, uiTypeNames, IM_ARRAYSIZE(uiTypeNames)))
        {
            ui.type = static_cast<RuntimeUIElementType>(uiType);
        }
        if (ImGui::Combo("Layout", &uiLayout, uiLayoutNames, IM_ARRAYSIZE(uiLayoutNames))) ui.layout = static_cast<RuntimeUILayout>(uiLayout);
        if (!ui.isCanvasRoot && ui.type != RuntimeUIElementType::Canvas &&
            ImGui::Combo("Anchor", &uiAnchor, uiAnchorNames, IM_ARRAYSIZE(uiAnchorNames)))
        {
            ui.anchor = static_cast<RuntimeUIAnchor>(uiAnchor);
        }
        char canvasIdBuffer[128] = {};
        strncpy_s(canvasIdBuffer, ui.canvasId.c_str(), sizeof(canvasIdBuffer) - 1);
        if (ImGui::InputText("Canvas Id", canvasIdBuffer, IM_ARRAYSIZE(canvasIdBuffer)))
        {
            ui.canvasId = canvasIdBuffer;
        }
        char uiTextBuffer[260] = {};
        strncpy_s(uiTextBuffer, ui.text.c_str(), sizeof(uiTextBuffer) - 1);
        const char* textLabel = ui.type == RuntimeUIElementType::Button ? "Button Label" : "UI Text";
        if (ImGui::InputText(textLabel, uiTextBuffer, IM_ARRAYSIZE(uiTextBuffer)))
        {
            ui.text = uiTextBuffer;
        }
        if (ui.type == RuntimeUIElementType::Button || ui.type == RuntimeUIElementType::Toggle || ui.type == RuntimeUIElementType::Slider || ui.type == RuntimeUIElementType::Input)
        {
            const ScriptComponent* script = compMgr->HasComponent<ScriptComponent>(selectedEntity)
                ? &compMgr->GetComponent<ScriptComponent>(selectedEntity)
                : nullptr;
            const std::filesystem::path scriptPath = script != nullptr
                ? ResolveProjectScriptPath(script->ScriptPath)
                : std::filesystem::path{};
            const std::vector<LuaDiscoveredFunction> callableFunctions = DiscoverLuaFunctionsForButtons(scriptPath);
            const LuaDiscoveredFunction* selectedFunction = FindLuaFunction(callableFunctions, ui.luaFunction);

            if (!ui.luaFunction.empty() && selectedFunction == nullptr)
            {
                ui.luaFunction.clear();
                ui.luaArgumentType = RuntimeUIArgumentType::None;
            }

            const bool hasScriptComponent = script != nullptr;
            const bool hasScriptPath = hasScriptComponent && !script->ScriptPath.empty();
            const bool hasCallableFunctions = !callableFunctions.empty();
            const char* previewValue = ui.luaFunction.empty() ? "Select function" : ui.luaFunction.c_str();

            ImGui::BeginDisabled(!hasScriptPath || !hasCallableFunctions);
            if (ImGui::BeginCombo("On Click Function", previewValue))
            {
                const bool clearSelected = ui.luaFunction.empty();
                if (ImGui::Selectable("None", clearSelected))
                {
                    ui.luaFunction.clear();
                    ui.luaArgumentType = RuntimeUIArgumentType::None;
                }

                for (const auto& function : callableFunctions)
                {
                    const bool isSelected = ui.luaFunction == function.name;
                    if (ImGui::Selectable(function.name.c_str(), isSelected))
                    {
                        ui.luaFunction = function.name;
                        if (!function.requiresArgument)
                        {
                            ui.luaArgumentType = RuntimeUIArgumentType::None;
                        }
                    }

                    if (isSelected)
                    {
                        ImGui::SetItemDefaultFocus();
                    }
                }

                ImGui::EndCombo();
            }
            ImGui::EndDisabled();

            if (!hasScriptComponent)
            {
                ImGui::TextDisabled("Attach a Script component to bind button callbacks.");
            }
            else if (!hasScriptPath)
            {
                ImGui::TextDisabled("Assign a Lua script path to enable button callbacks.");
            }
            else if (callableFunctions.empty())
            {
                ImGui::TextDisabled("No callable global functions found in the assigned Lua script.");
                ImGui::TextDisabled("Supported signatures: function Foo(self) or function Foo(self, arg)");
            }
            else if (selectedFunction == nullptr && !ui.luaFunction.empty())
            {
                ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.25f, 1.0f), "Selected function is no longer present in the script.");
            }

            selectedFunction = FindLuaFunction(callableFunctions, ui.luaFunction);
            if (selectedFunction != nullptr && selectedFunction->requiresArgument)
            {
                int argType = 0;
                switch (ui.luaArgumentType)
                {
                case RuntimeUIArgumentType::Bool:
                    argType = 1;
                    break;
                case RuntimeUIArgumentType::Int:
                    argType = 2;
                    break;
                case RuntimeUIArgumentType::String:
                    argType = 0;
                    break;
                case RuntimeUIArgumentType::None:
                    ui.luaArgumentType = RuntimeUIArgumentType::String;
                    argType = 0;
                    break;
                default:
                    ui.luaArgumentType = RuntimeUIArgumentType::String;
                    argType = 0;
                    break;
                }

                const std::string argTypeLabel = selectedFunction->argumentName.empty()
                    ? "Lua Arg Type"
                    : "Lua Arg Type (" + selectedFunction->argumentName + ")";
                if (ImGui::Combo(argTypeLabel.c_str(), &argType, kRuntimeUIButtonArgTypeNames, IM_ARRAYSIZE(kRuntimeUIButtonArgTypeNames)))
                {
                    ui.luaArgumentType = argType == 1
                        ? RuntimeUIArgumentType::Bool
                        : argType == 2
                        ? RuntimeUIArgumentType::Int
                        : RuntimeUIArgumentType::String;
                }

                if (ui.luaArgumentType == RuntimeUIArgumentType::String)
                {
                    char stringArgBuffer[260] = {};
                    strncpy_s(stringArgBuffer, ui.luaStringArgument.c_str(), sizeof(stringArgBuffer) - 1);
                    if (ImGui::InputText("String Arg", stringArgBuffer, IM_ARRAYSIZE(stringArgBuffer)))
                    {
                        ui.luaStringArgument = stringArgBuffer;
                    }
                }
                else if (ui.luaArgumentType == RuntimeUIArgumentType::Bool)
                {
                    ImGui::Checkbox("Bool Arg", &ui.luaBoolArgument);
                }
                else if (ui.luaArgumentType == RuntimeUIArgumentType::Int)
                {
                    ImGui::InputInt("Int Arg", &ui.luaIntArgument);
                }
            }
            else
            {
                ui.luaArgumentType = RuntimeUIArgumentType::None;
            }

            ImGui::ColorEdit4("Button Color", &ui.buttonColor.r);
            ImGui::ColorEdit4("Button Hovered", &ui.buttonHoveredColor.r);
            ImGui::ColorEdit4("Button Pressed", &ui.buttonPressedColor.r);
            ImGui::ColorEdit4("Text Color", &ui.textColor.r);
        }
        else if (ui.type == RuntimeUIElementType::Text)
        {
            ImGui::ColorEdit4("Text Color", &ui.textColor.r);
        }
        else if (ui.type == RuntimeUIElementType::Image)
        {
            char texturePathBuffer[260] = {};
            strncpy_s(texturePathBuffer, ui.texturePath.c_str(), sizeof(texturePathBuffer) - 1);
            if (ImGui::InputText("Texture Path", texturePathBuffer, IM_ARRAYSIZE(texturePathBuffer)))
            {
                ui.texturePath = texturePathBuffer;
            }
        }
        ImGui::DragFloat2("UI Offset", &ui.offsetX, 1.0f);
        ImGui::DragFloat2("UI Size", &ui.width, 1.0f, 1.0f, 1024.0f);
        ImGui::DragFloat2("Reference Resolution", &ui.referenceWidth, 1.0f, 1.0f, 8192.0f);
        ImGui::DragFloat("Layout Spacing", &ui.spacing, 0.25f, 0.0f, 256.0f);
        if (ui.type == RuntimeUIElementType::Slider)
        {
            ImGui::DragFloatRange2("Slider Range", &ui.minimum, &ui.maximum, 0.01f);
            ui.value = std::clamp(ui.value, ui.minimum, ui.maximum);
            ImGui::SliderFloat("Slider Value", &ui.value, ui.minimum, ui.maximum);
        }
        else if (ui.type == RuntimeUIElementType::Toggle)
        {
            bool toggled = ui.value >= 0.5f; if (ImGui::Checkbox("Toggle Value", &toggled)) ui.value = toggled ? 1.0f : 0.0f;
        }
        ImGui::Checkbox("Interactable", &ui.interactable);
        ImGui::Checkbox("Focusable", &ui.focusable);
        ImGui::InputInt("Navigation Order", &ui.navigationOrder);
        ImGui::Checkbox("Visible", &ui.visible);
        ImGui::TextDisabled("Drag selected UI elements directly in the Scene view to place them.");
    }

    if (compMgr->HasComponent<PlayerControllerComponent>(selectedEntity))
    {
        auto& pc =
            compMgr->GetComponent<PlayerControllerComponent>(selectedEntity);

        if (ImGui::CollapsingHeader("Player Controller", ImGuiTreeNodeFlags_DefaultOpen))
        {
            ImGui::DragFloat(
                "Move Speed",
                &pc.moveSpeed,
                0.1f, 0.0f, 50.0f
            );

            ImGui::DragFloat(
                "Look Speed",
                &pc.lookSpeed,
                0.01f, 0.0f, 5.0f
            );

            ImGui::Checkbox(
                "Allow Camera Switching",
                &pc.allowCameraSwitch
            );
        }
    }


    // ---------------- Camera Follow ----------------
    if (compMgr->HasComponent<CameraFollowComponent>(selectedEntity))
    {
        auto& c =
            compMgr->GetComponent<CameraFollowComponent>(selectedEntity);

        ImGui::Separator();

        if (ImGui::CollapsingHeader("Camera Follow"))
        {
            ImGui::DragFloat(
                "Distance",
                &c.distance,
                0.1f,
                0.0f,
                20.0f
            );
            ImGui::DragFloat(
                "Height",
                &c.height,
                0.1f,
                -5.0f,
                10.0f
            );
            ImGui::DragFloat(
                "Smoothness",
                &c.smoothness,
                0.1f,
                0.1f,
                50.0f
            );
        }
    }

    if (ImGui::Button("Repair Missing Asset References"))
    {
        RunAssetRepairTool();
    }

    ImGui::End();
}





void Editor::DrawAssetsPanel()
{

    
    ImGui::Begin("Assets");

    if (!assetsScanned)
    {
        RefreshAssetDatabase();
    }

    auto& assets = assetDB.GetAssets();
    ImGui::BeginChild("AssetBrowserSummary", ImVec2(0.0f, 76.0f), true);
    DrawStatusPill("Project Assets", EditorTheme::Color(EditorColorRole::Info));
    ImGui::Separator();
    ImGui::TextWrapped("%d asset(s) indexed. Drag models, materials, scripts, prefabs, and scenes into the viewport or inspector.", static_cast<int>(assets.size()));
    ImGui::EndChild();

    if (ImGui::Button("+ Import Asset", ImVec2(160, 32)))
        ImGui::OpenPopup("Import Asset");

    /*if (ImGui::BeginPopupModal("Create Lua Script", nullptr,
        ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::Text("Script name:");
        ImGui::InputText("##ScriptName", newScriptName, sizeof(newScriptName));

        ImGui::Spacing();

        if (ImGui::Button("Create", ImVec2(120, 0)))
        {
            if (strlen(newScriptName) > 0)
            {
                CreateLuaScript(newScriptName);
                newScriptName[0] = '\0';
                ImGui::CloseCurrentPopup();
            }
        }

        ImGui::SameLine();

        if (ImGui::Button("Cancel", ImVec2(120, 0)))
        {
            newScriptName[0] = '\0';
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }*/

    if (ImGui::BeginPopupModal("Import Asset", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::Text("Select type of asset to import:");
        ImGui::Separator();
        static int selectedType = -1;
        static MiniEngine::AssetImportPreview pendingImportPreview;
        static std::string pendingImportPath;
        static int pendingImportType = -1;
        static char importDestination[260] = "Assets";

        if (ImGui::Button("Model", ImVec2(150, 30))) selectedType = 0;
        if (ImGui::Button("Texture", ImVec2(150, 30))) selectedType = 1;
        if (ImGui::Button("Audio", ImVec2(150, 30))) selectedType = 2;

        if (selectedType != -1)
        {
            OPENFILENAMEA ofn;
            CHAR szFile[260] = { 0 };
            ZeroMemory(&ofn, sizeof(ofn));
            ofn.lStructSize = sizeof(ofn);
            ofn.hwndOwner = nullptr;
            ofn.lpstrFile = szFile;
            ofn.nMaxFile = sizeof(szFile);
            switch (selectedType)
            {
            case 0: // Model
                ofn.lpstrFilter =
                    "Model Files (*.obj;*.fbx;*.gltf;*.glb)\0*.obj;*.fbx;*.gltf;*.glb\0All Files\0*.*\0";
                break;
            case 1: // Texture
                ofn.lpstrFilter =
                    "Image Files (*.png;*.jpg;*.jpeg;*.bmp;*.tga)\0*.png;*.jpg;*.jpeg;*.bmp;*.tga\0All Files\0*.*\0";
                break;
            case 2: // Audio
                ofn.lpstrFilter =
                    "Audio Files (*.wav;*.mp3;*.ogg)\0*.wav;*.mp3;*.ogg\0All Files\0*.*\0";
                break;
            }
            ofn.nFilterIndex = 1;
            ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;

            if (GetOpenFileNameA(&ofn))
            {
                std::string filePath = ofn.lpstrFile;
                std::replace(filePath.begin(), filePath.end(), '\\', '/');

                pendingImportPath = std::move(filePath);
                pendingImportType = selectedType;
                const char* defaultDestination = selectedType == 0 ? "Assets/Models" :
                    (selectedType == 1 ? "Assets/Textures" : "Assets/Audio");
                strncpy_s(importDestination, defaultDestination, sizeof(importDestination) - 1);
                pendingImportPreview = assetWorkflow.PreviewImport({ pendingImportPath }, importDestination,
                    { { "Importer", "Default" } });
            }
            selectedType = -1;
        }

        if (!pendingImportPreview.files.empty())
        {
            ImGui::SeparatorText("Import Preview");
            ImGui::InputText("Destination", importDestination, IM_ARRAYSIZE(importDestination), ImGuiInputTextFlags_ReadOnly);
            pendingImportPreview = assetWorkflow.PreviewImport({ pendingImportPath }, importDestination,
                { { "Importer", "Default" } });
            for (const auto& file : pendingImportPreview.files)
            {
                ImGui::TextWrapped("%s -> %s", file.sourcePath.c_str(), file.destinationPath.c_str());
                ImGui::TextDisabled("Type %s | %s importer%s", file.type.c_str(), file.settings.at("Importer").c_str(),
                    file.duplicate ? " | duplicate" : "");
                if (!file.actionableError.empty())
                    ImGui::TextColored(EditorTheme::Color(EditorColorRole::Error), "%s", file.actionableError.c_str());
            }
            ImGui::BeginDisabled(!pendingImportPreview.valid);
            if (ImGui::Button("Confirm Import", ImVec2(140, 28)))
            {
                switch (pendingImportType)
                {
                case 0: AssetImporter::ImportModelAsset(pendingImportPath); break;
                case 1: AssetImporter::ImportTexture(pendingImportPath); break;
                case 2: AssetImporter::ImportAudio(pendingImportPath); break;
                }
                if (!AssetImporter::GetLastError().empty()) EditorConsole::Error(AssetImporter::GetLastError());
                else RefreshAssetDatabase();
                pendingImportPreview = {};
                pendingImportPath.clear();
                pendingImportType = -1;
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndDisabled();
        }

        if (ImGui::Button("Cancel", ImVec2(100, 25))) {
            selectedType = -1;
            pendingImportPreview = {};
            pendingImportPath.clear();
            pendingImportType = -1;
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }

    ImGui::Separator();

    static char searchBuf[128] = "";
    ImGui::InputTextWithHint("##SearchAssets", "Search assets...", searchBuf, IM_ARRAYSIZE(searchBuf));
    static const char* assetFilters[] = { "All Types", "Models", "Textures", "Audio", "Scripts", "Prefabs", "Scenes", "Materials", "LUTs" };
    ImGui::SetNextItemWidth(150.0f);
    ImGui::Combo("##AssetTypeFilter", &assetTypeFilter, assetFilters, IM_ARRAYSIZE(assetFilters));
    ImGui::SameLine();
    if (ImGui::Button(assetListView ? "Grid View" : "List View")) assetListView = !assetListView;
    ImGui::Checkbox("Favorites", &assetFavoritesOnly);
    ImGui::SameLine();
    ImGui::Checkbox("Recents", &assetRecentsOnly);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(150.0f);
    ImGui::InputTextWithHint("##AssetTag", "Tag facet...", assetTagFilter, IM_ARRAYSIZE(assetTagFilter));

    MiniEngine::AssetBrowserQuery browserQuery;
    browserQuery.text = searchBuf;
    browserQuery.favoritesOnly = assetFavoritesOnly;
    browserQuery.recentsOnly = assetRecentsOnly;
    if (assetTypeFilter > 0)
        browserQuery.types.push_back(assetDB.AssetTypeToString(static_cast<AssetType>(assetTypeFilter)));
    if (assetTagFilter[0] != 0) browserQuery.tags.emplace_back(assetTagFilter);

    ImGui::SetNextItemWidth(180.0f);
    ImGui::InputTextWithHint("##CollectionName", "Saved collection name...", assetCollectionName, IM_ARRAYSIZE(assetCollectionName));
    ImGui::SameLine();
    if (ImGui::Button("Save Collection") && assetCollectionName[0] != 0)
    {
        assetWorkflow.SaveCollection(assetCollectionName, browserQuery);
        SaveAssetBrowserPreferences();
        assetCollectionName[0] = 0;
    }
    if (!assetWorkflow.SavedCollections().empty())
    {
        ImGui::SameLine();
        if (ImGui::BeginCombo("##SavedCollections", "Open Collection"))
        {
            for (const auto& [name, saved] : assetWorkflow.SavedCollections())
            {
                if (ImGui::Selectable(name.c_str()))
                {
                    strncpy_s(searchBuf, saved.text.c_str(), sizeof(searchBuf) - 1);
                    assetFavoritesOnly = saved.favoritesOnly;
                    assetRecentsOnly = saved.recentsOnly;
                    assetTypeFilter = 0;
                    if (!saved.types.empty())
                        for (int index = 1; index < IM_ARRAYSIZE(assetFilters); ++index)
                            if (saved.types.front() == assetDB.AssetTypeToString(static_cast<AssetType>(index))) assetTypeFilter = index;
                    assetTagFilter[0] = 0;
                    if (!saved.tags.empty()) strncpy_s(assetTagFilter, saved.tags.front().c_str(), sizeof(assetTagFilter) - 1);
                }
            }
            ImGui::EndCombo();
        }
    }
    ImGui::Separator();

    // --- Virtualized grid/list of assets ---
    const float assetCardWidth = assetListView ? std::max(240.0f, ImGui::GetContentRegionAvail().x) : 104.0f;
    const float assetCardHeight = assetListView ? 82.0f : 124.0f;
    const float assetStride = assetCardWidth + ImGui::GetStyle().ItemSpacing.x;
    const int itemsPerRow = std::max(1, static_cast<int>(ImGui::GetContentRegionAvail().x / assetStride));
    const auto visibleIds = assetWorkflow.Search(browserQuery, 0, 0);
    std::unordered_map<std::string, AssetInfo*> assetsById;
    assetsById.reserve(assets.size());
    for (auto& asset : assets)
        assetsById.emplace(asset.guid.empty() ? asset.path : asset.guid, &asset);
    std::vector<AssetInfo*> visibleAssets;
    visibleAssets.reserve(visibleIds.size());
    for (const auto& id : visibleIds)
        if (const auto found = assetsById.find(id); found != assetsById.end()) visibleAssets.push_back(found->second);
    ImGui::TextDisabled("%zu matching asset(s); only visible rows are submitted.", visibleAssets.size());

    const int visibleRowCount = static_cast<int>((visibleAssets.size() + static_cast<std::size_t>(itemsPerRow) - 1) /
        static_cast<std::size_t>(itemsPerRow));
    ImGuiListClipper assetClipper;
    assetClipper.Begin(visibleRowCount, assetCardHeight + ImGui::GetStyle().ItemSpacing.y);
    while (assetClipper.Step())
    {
        for (int row = assetClipper.DisplayStart; row < assetClipper.DisplayEnd; ++row)
        {
            for (int column = 0; column < itemsPerRow; ++column)
            {
                const std::size_t visibleIndex = static_cast<std::size_t>(row * itemsPerRow + column);
                if (visibleIndex >= visibleAssets.size()) break;
                auto& a = *visibleAssets[visibleIndex];
                const std::string workflowId = a.guid.empty() ? a.path : a.guid;

        ImGui::PushID(a.path.c_str());
        ImGui::BeginChild("AssetCard", ImVec2(assetCardWidth, assetCardHeight), true);

        if (a.type == AssetType::Texture)
        {
            GLuint tex = LoadTextureForPreview(a);
            if (tex)
                ImGui::Image((ImTextureID)(intptr_t)tex, ImVec2(64, 64));
            else
                ImGui::Button("IMG", ImVec2(64, 64));
        }
        else if (a.type == AssetType::Model)
            ImGui::Button("MDL", ImVec2(64, 64));
        else if (a.type == AssetType::Audio)
            ImGui::Button("AUD", ImVec2(64, 64));
        else if (a.type == AssetType::Script)
            ImGui::Button("LUA", ImVec2(64, 64));
        else if (a.type == AssetType::Prefab)
            ImGui::Button("PFB", ImVec2(64, 64));
        else if (a.type == AssetType::Scene)
            ImGui::Button("SCN", ImVec2(64, 64));
        else if (a.type == AssetType::Material)
            ImGui::Button("MAT", ImVec2(64, 64));
        else
            ImGui::Button("?", ImVec2(64, 64));

        if (ImGui::IsItemClicked())
        {
            selectedAsset = &a;
            assetWorkflow.MarkOpened(workflowId, ++assetOpenSequence);
            SaveAssetBrowserPreferences();
        }

        if (const char* payloadType = GetPayloadType(a.type); payloadType != nullptr &&
            ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID))
        {
            ImGui::SetDragDropPayload(payloadType, a.path.c_str(), a.path.size() + 1);
            ImGui::TextUnformatted(a.name.c_str());
            ImGui::TextDisabled("%s", assetDB.AssetTypeToString(a.type));
            ImGui::EndDragDropSource();
        }

        if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
        {
            if (a.type == AssetType::Scene)
            {
                const std::filesystem::path scenePath = ProjectManager::GetActive().rootPath / a.path;
                RequestSceneAction(PendingSceneAction::OpenScene, scenePath);
            }
            else if (a.type == AssetType::Model || a.type == AssetType::Script || a.type == AssetType::Prefab)
            {
                CreateEntityFromAsset(a);
            }
            else if (a.type == AssetType::Texture || a.type == AssetType::Material || a.type == AssetType::Audio)
            {
                ApplyAssetToSelectedEntity(a);
            }
        }

        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + assetCardWidth - 12.0f);
        ImGui::TextWrapped("%s", a.name.c_str());
        ImGui::PopTextWrapPos();
        ImGui::TextDisabled("%s", assetDB.AssetTypeToString(a.type));
        ImGui::EndChild();
        ImGui::PopID();

                if (column + 1 < itemsPerRow && visibleIndex + 1 < visibleAssets.size()) ImGui::SameLine();
            }
        }
    }

    if (ImGui::TreeNode("Asset Dependency Health"))
    {
        const auto issues = assetWorkflow.ValidateDependencies();
        if (issues.empty()) DrawStatusPill("No missing or cyclic dependencies.", EditorTheme::Color(EditorColorRole::Success));
        for (const auto& issue : issues)
        {
            ImGui::TextColored(EditorTheme::Color(EditorColorRole::Warning), "%s", issue.code.c_str());
            ImGui::SameLine();
            ImGui::TextWrapped("%s", issue.message.c_str());
        }
        ImGui::TreePop();
    }

    if (selectedAsset != nullptr)
    {
        ImGui::Separator();
        ImGui::BeginChild("SelectedAssetDetails", ImVec2(0.0f, selectedAsset->type == AssetType::Audio ? 300.0f : 230.0f), true);
        DrawStatusPill("Selected Asset", EditorTheme::Color(EditorColorRole::Info));
        ImGui::Separator();
        ImGui::TextWrapped("%s", selectedAsset->name.c_str());
        DrawMutedWrapped(selectedAsset->path.c_str());
        const std::string selectedWorkflowId = selectedAsset->guid.empty() ? selectedAsset->path : selectedAsset->guid;
        if (const auto* workflowAsset = assetWorkflow.Find(selectedWorkflowId))
        {
            bool favorite = workflowAsset->favorite;
            if (ImGui::Checkbox("Favorite", &favorite))
            {
                assetWorkflow.SetFavorite(selectedWorkflowId, favorite);
                SaveAssetBrowserPreferences();
            }
            if (!workflowAsset->tags.empty())
            {
                ImGui::SameLine();
                ImGui::TextDisabled("Tags: %s", workflowAsset->tags.front().c_str());
            }
            static char newAssetTag[64] = "";
            ImGui::SetNextItemWidth(150.0f);
            ImGui::InputTextWithHint("##NewAssetTag", "Add tag...", newAssetTag, IM_ARRAYSIZE(newAssetTag));
            ImGui::SameLine();
            if (ImGui::Button("Add Tag") && newAssetTag[0] != 0)
            {
                auto tags = workflowAsset->tags;
                tags.emplace_back(newAssetTag);
                assetWorkflow.SetTags(selectedWorkflowId, std::move(tags));
                SaveAssetBrowserPreferences();
                newAssetTag[0] = 0;
            }
            if (ImGui::TreeNode("Why Included In Package"))
            {
                MiniEngine::AssetBrowserQuery rootQuery;
                rootQuery.types = { "Scene" };
                const auto roots = assetWorkflow.Search(rootQuery, 0, 0);
                const auto reason = assetWorkflow.WhyIncluded(selectedWorkflowId, roots);
                ImGui::TextWrapped("%s", reason.explanation.c_str());
                for (const auto& item : reason.chain) ImGui::BulletText("%s", item.c_str());
                ImGui::TreePop();
            }
        }
        if (!selectedAsset->guid.empty())
        {
            ImGui::Text("GUID: %s", selectedAsset->guid.c_str());
        }
        if (!selectedAsset->sourceHash.empty())
        {
            ImGui::TextDisabled("Source Hash: %.16s", selectedAsset->sourceHash.c_str());
        }
        if (!selectedAsset->importCachePath.empty())
        {
            ImGui::TextDisabled("Cache: %s", selectedAsset->importCachePath.c_str());
        }
        if (!selectedAsset->thumbnailCachePath.empty())
        {
            ImGui::TextDisabled("Thumbnail: %s", selectedAsset->thumbnailCachePath.c_str());
        }
        if (!selectedAsset->thumbnailStatus.empty())
        {
            ImGui::TextDisabled("Thumbnail Mode: %s", selectedAsset->thumbnailStatus.c_str());
        }
        if (!selectedAsset->metadataPath.empty())
        {
            ImGui::TextDisabled("Meta: %s", selectedAsset->metadataPath.c_str());
        }
        if (!selectedAsset->metadataValid)
        {
            DrawStatusPill("Metadata needs attention.", EditorTheme::Color(EditorColorRole::Warning));
        }
        for (const std::string& warning : selectedAsset->importWarnings)
        {
            ImGui::TextColored(EditorTheme::Color(EditorColorRole::Warning), "%s", warning.c_str());
        }
        if (!selectedAsset->dependencies.empty())
        {
            ImGui::SeparatorText("Dependencies");
            for (const auto& dependency : selectedAsset->dependencies) ImGui::BulletText("%s", dependency.c_str());
        }
        if (!selectedAsset->guid.empty())
        {
            const auto dependants = assetDB.GetDependants(selectedAsset->guid);
            if (!dependants.empty())
            {
                ImGui::SeparatorText("Referenced By");
                for (const auto* dependant : dependants) ImGui::BulletText("%s", dependant->path.c_str());
            }
        }
        if (ImGui::Button("Reimport", ImVec2(110.0f, 30.0f)))
        {
            ReimportSelectedAsset();
        }
        SameLineIfRoom(190.0f);
        if (ImGui::Button("Repair Missing References", ImVec2(190.0f, 30.0f)))
        {
            RunAssetRepairTool();
        }

        static std::string moveSourcePath;
        static char moveDestinationPath[260] = {};
        if (moveSourcePath != selectedAsset->path)
        {
            moveSourcePath = selectedAsset->path;
            strncpy_s(moveDestinationPath, selectedAsset->path.c_str(), sizeof(moveDestinationPath) - 1);
        }

        ImGui::SeparatorText("Move / Rename");
        ImGui::SetNextItemWidth(-1.0f);
        ImGui::InputText("Destination", moveDestinationPath, IM_ARRAYSIZE(moveDestinationPath));
        if (ImGui::Button("Plan Move", ImVec2(110.0f, 30.0f)))
        {
            RunAssetMoveTool(selectedAsset->path, moveDestinationPath, false);
        }
        SameLineIfRoom(120.0f);
        if (ImGui::Button("Apply Move", ImVec2(110.0f, 30.0f)))
        {
            RunAssetMoveTool(selectedAsset->path, moveDestinationPath, true);
        }
        if (selectedAsset->type == AssetType::Audio)
        {
            ImGui::SeparatorText("Audio Preview");
            ImGui::Text("Duration: %.2fs", selectedAsset->durationSeconds);
            ImGui::Text("Channels: %d", selectedAsset->audioChannels);
            ImGui::Text("Sample Rate: %d Hz", selectedAsset->sampleRate);
            const ImVec2 waveformSize(ImGui::GetContentRegionAvail().x, 58.0f);
            ImGui::InvisibleButton("WaveformPreview", waveformSize);
            const ImVec2 waveMin = ImGui::GetItemRectMin();
            const ImVec2 waveMax = ImGui::GetItemRectMax();
            ImDrawList* drawList = ImGui::GetWindowDrawList();
            drawList->AddRectFilled(waveMin, waveMax, IM_COL32(24, 28, 36, 255), 4.0f);
            drawList->AddRect(waveMin, waveMax, IM_COL32(70, 82, 106, 255), 4.0f);
            std::uint32_t seed = 2166136261u;
            for (const char ch : selectedAsset->sourceHash)
            {
                seed ^= static_cast<unsigned char>(ch);
                seed *= 16777619u;
            }
            constexpr int barCount = 48;
            for (int bar = 0; bar < barCount; ++bar)
            {
                seed = seed * 1664525u + 1013904223u;
                const float normalized = 0.18f + static_cast<float>((seed >> 16) & 0xff) / 255.0f * 0.72f;
                const float x = waveMin.x + 8.0f + (waveformSize.x - 16.0f) * (static_cast<float>(bar) / static_cast<float>(barCount));
                const float centerY = (waveMin.y + waveMax.y) * 0.5f;
                const float halfHeight = (waveformSize.y * 0.5f - 8.0f) * normalized;
                drawList->AddLine(
                    ImVec2(x, centerY - halfHeight),
                    ImVec2(x, centerY + halfHeight),
                    IM_COL32(92, 177, 255, 230),
                    2.0f);
            }
            if (ImGui::Button(audioPreviewInitialized && audioPreviewPath == selectedAsset->path ? "Restart Preview" : "Play Preview", ImVec2(140.0f, 30.0f)))
            {
                PlaySelectedAudioPreview();
            }
            SameLineIfRoom(120.0f);
            if (ImGui::Button("Stop Preview", ImVec2(110.0f, 30.0f)))
            {
                StopAudioPreview();
            }
        }
        ImGui::EndChild();
    }

    ImGui::End();

}

GLuint Editor::LoadTextureForPreview(AssetInfo& a)
{
    if (a.previewLoaded && a.previewID != 0)
    {
        return a.previewID;
    }

    const GLuint tex = ResourceManager::GetTexture(a.path);
    if (tex == 0)
    {
        std::cerr << "[Thumbnail] Failed to load preview: " << a.path << "\n";
        return 0;
    }

    a.previewID = tex;
    a.previewLoaded = true;
    return tex;
}

void Editor::PlaySelectedAudioPreview()
{
    if (selectedAsset == nullptr ||
        selectedAsset->type != AssetType::Audio ||
        !ProjectManager::HasActiveProject())
    {
        return;
    }

    StopAudioPreview();

    if (!AssetImporter::EnsureAudioEngine())
    {
        EditorConsole::Error("[Audio] Audio engine is not available for preview.");
        return;
    }

    ma_engine* engine = AssetImporter::GetAudioEngine();
    if (engine == nullptr)
    {
        EditorConsole::Error("[Audio] Audio engine is not initialized.");
        return;
    }

    const std::filesystem::path path = ProjectManager::GetActive().rootPath / selectedAsset->path;
    if (ma_sound_init_from_file(engine, path.string().c_str(), 0, nullptr, nullptr, &audioPreviewSound) != MA_SUCCESS)
    {
        EditorConsole::Error("[Audio] Failed to preview audio: " + path.string());
        return;
    }

    audioPreviewInitialized = true;
    audioPreviewPath = selectedAsset->path;
    ma_sound_start(&audioPreviewSound);
}

void Editor::StopAudioPreview()
{
    if (!audioPreviewInitialized)
    {
        return;
    }

    ma_sound_stop(&audioPreviewSound);
    ma_sound_uninit(&audioPreviewSound);
    audioPreviewInitialized = false;
    audioPreviewPath.clear();
}



void Editor::RefreshProjectEditorPreferences()
{
    if (!ProjectManager::HasActiveProject())
    {
        return;
    }

    const auto& project = ProjectManager::GetActive();
    if (editorPreferencesProject == project.projectFile)
    {
        return;
    }

    editorPreferencesProject = project.projectFile;
    const std::filesystem::path preferencesPath = project.rootPath / "Config" / "editor_preferences.json";
    EditorTheme::Load(preferencesPath, themeSettings);
    EditorTheme::Apply(themeSettings);

    const std::filesystem::path layoutPath = EditorLayout::ProjectIniPath(project.rootPath);
    const bool layoutValid = EditorLayout::ValidateOrQuarantine(layoutPath);
    editorLayoutIniPath = layoutPath.string();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = editorLayoutIniPath.c_str();
    if (layoutValid && std::filesystem::exists(layoutPath))
    {
        ImGui::LoadIniSettingsFromDisk(editorLayoutIniPath.c_str());
        rebuildDockLayout = false;
    }
    else
    {
        rebuildDockLayout = true;
    }
}

void Editor::DrawEditorPreferences()
{
    if (!showEditorPreferences)
    {
        return;
    }
    if (!ImGui::Begin("Editor Preferences", &showEditorPreferences))
    {
        ImGui::End();
        return;
    }

    ImGui::SeparatorText("Appearance & Accessibility");
    bool changed = false;
    changed = ImGui::SliderFloat("UI Scale", &themeSettings.dpiScale,
        EditorTheme::MinimumDpiScale, EditorTheme::MaximumDpiScale, "%.2fx") || changed;
    int density = themeSettings.density == EditorDensity::Comfortable ? 1 : 0;
    if (ImGui::Combo("Density", &density, "Compact\0Comfortable\0"))
    {
        themeSettings.density = density == 1 ? EditorDensity::Comfortable : EditorDensity::Compact;
        changed = true;
    }
    changed = ImGui::Checkbox("High Contrast", &themeSettings.highContrast) || changed;
    changed = ImGui::Checkbox("Reduced Animation", &themeSettings.reducedAnimation) || changed;
    if (changed)
    {
        themeSettings = EditorTheme::Sanitize(themeSettings);
        EditorTheme::Apply(themeSettings);
    }

    if (ProjectManager::HasActiveProject() && ImGui::Button("Save For Project"))
    {
        const auto path = ProjectManager::GetActive().rootPath / "Config" / "editor_preferences.json";
        statusText = EditorTheme::Save(path, themeSettings)
            ? "Saved editor preferences"
            : "Could not save editor preferences";
        statusTimer = 3.0f;
    }
    ImGui::SameLine();
    if (ImGui::Button("Reset Theme"))
    {
        themeSettings = {};
        EditorTheme::Apply(themeSettings);
    }
    ImGui::End();
}

void Editor::DrawCommandPalette()
{
    if (showCommandPalette)
    {
        ImGui::OpenPopup("Command Palette");
        showCommandPalette = false;
        commandSearch[0] = '\0';
        commandSearchSession.Open();
    }
    ImGui::SetNextWindowSize(ImVec2(560.0f * themeSettings.dpiScale, 430.0f * themeSettings.dpiScale), ImGuiCond_Appearing);
    if (!ImGui::BeginPopupModal("Command Palette", nullptr, ImGuiWindowFlags_NoResize))
    {
        return;
    }

    if (commandSearchSession.ConsumeFocusRequest())
    {
        ImGui::SetKeyboardFocusHere();
    }
    ImGui::InputTextWithHint("##CommandSearch", "Search commands...", commandSearch, IM_ARRAYSIZE(commandSearch));
    commandSearchSession.SetQuery(commandSearch);
    MiniEngine::EditorSearchQuery searchQuery;
    searchQuery.text = commandSearchSession.Query();
    searchQuery.contexts = { "command-palette" };
    searchQuery.maximumResults = 500;
    const auto results = commandSearchIndex.Search(searchQuery);
    if (ImGui::IsKeyPressed(ImGuiKey_DownArrow)) commandSearchSession.MoveSelection(1, results.size());
    if (ImGui::IsKeyPressed(ImGuiKey_UpArrow)) commandSearchSession.MoveSelection(-1, results.size());
    if (ImGui::IsKeyPressed(ImGuiKey_Tab)) commandSearchSession.RequestPreview();
    const std::size_t selectedResult = commandSearchSession.SelectedIndex(results.size());
    const bool acceptSelected = ImGui::IsKeyPressed(ImGuiKey_Enter) && !results.empty();
    if (commandSearchSession.ConsumePreviewRequest() && !results.empty())
    {
        statusText = results[selectedResult].item.category + ": " + results[selectedResult].item.label;
        statusTimer = 3.0f;
    }

    ImGuiListClipper clipper;
    clipper.Begin(static_cast<int>(results.size()), ImGui::GetTextLineHeightWithSpacing());
    while (clipper.Step())
    {
        for (int index = clipper.DisplayStart; index < clipper.DisplayEnd; ++index)
        {
            const auto& result = results[static_cast<std::size_t>(index)];
            const auto* command = commandRegistry.Find(result.item.id);
            if (command != nullptr && command->enabled && !command->enabled())
            {
                continue;
            }
            const bool selected = static_cast<std::size_t>(index) == selectedResult;
            if (ImGui::Selectable((result.item.label + "##" + result.item.id).c_str(), selected) ||
                (acceptSelected && selected))
            {
                (void)ExecuteUniversalSearchResult(result.item.id);
                commandSearchSession.Close();
                ImGui::CloseCurrentPopup();
            }
            const bool hovered = ImGui::IsItemHovered();
            ImGui::SameLine();
            const char* reason = result.reasons.empty() ? result.item.category.c_str() :
                MiniEngine::EditorSearchReasonText(result.reasons.front());
            ImGui::TextDisabled("%s · %s", result.item.category.c_str(), reason);
            if (hovered && command != nullptr && !command->shortcut.empty())
            {
                ImGui::SetTooltip("%s", command->shortcut.c_str());
            }
        }
    }

    ImGui::Separator();
    ImGui::TextDisabled("Esc closes. Commands execute through the same validated editor paths as menus and shortcuts.");
    if (ImGui::IsKeyPressed(ImGuiKey_Escape)) { commandSearchSession.Close(); ImGui::CloseCurrentPopup(); }
    ImGui::EndPopup();
}

void Editor::TogglePlayMode()
{
    if (engineMode == EngineMode::Editor)
    {
        std::cout << "[Editor] Entering Play Mode...\n";
		EnterPlayMode();
    }
    else
    {
		std::cout << "[Editor] Exiting Play Mode...\n";
		ExitPlayMode();
    }
}

void Editor::EnterPlayMode()
{
    if (!scriptSystem || !ProjectManager::HasActiveProject())
    {
        EditorConsole::Error("[Play] Script system or active project is unavailable.");
        return;
    }

    const auto& project = ProjectManager::GetActive();
    const std::filesystem::path playRoot = project.rootPath / ".mini" / "play";
    std::error_code error;
    std::filesystem::create_directories(playRoot, error);
    if (error)
    {
        EditorConsole::Error("[Play] Could not create the project-relative play session: " + error.message());
        return;
    }

    playEditSnapshotPath = playRoot / "edit_snapshot.scene";
    playRuntimeSnapshotPath = playRoot / "runtime_snapshot.scene";
    SceneSerializer::Save(playEditSnapshotPath.string(), *entityMgr, *compMgr, meta);
    std::ifstream editInput(playEditSnapshotPath, std::ios::binary);
    const nlohmann::json editSnapshot = nlohmann::json::parse(editInput, nullptr, false);
    if (editSnapshot.is_discarded())
    {
        EditorConsole::Error("[Play] The isolated edit snapshot could not be read.");
        return;
    }

    const std::string scenePath = std::filesystem::relative(
        project.scenePath, project.rootPath, error).generic_string();
    if (error || scenePath.empty())
    {
        EditorConsole::Error("[Play] Active scene is not contained by the active project.");
        return;
    }

    playModeWorkflow.Begin(project.runtimeIdentifier, scenePath, editSnapshot);
    playModeWorkflow.AppendTimelineEvent({
        0, 0.0, "World", "Lifecycle", "Entered play mode",
        "Editor/PlayMode", {}, 0
    });

    entityMgr->Clear();
    compMgr->Clear();
    meta.Clear();
    SceneSerializer::Load(playEditSnapshotPath.string(), *entityMgr, *compMgr, meta);
    inputSystem->SetGameplayEnabled(true);
    engineMode = EngineMode::Play;
    panelRegistry.SetOpen("play-mode", true);

    int scriptCount = 0;
    for (EntityID id = 0; id < entityMgr->GetMaxEntities(); ++id)
    {
        const Entity entity = entityMgr->GetEntity(id);
        if (!entityMgr->IsAlive(entity) || !compMgr->HasComponent<ScriptComponent>(entity)) continue;
        ++scriptCount;
        auto& script = compMgr->GetComponent<ScriptComponent>(entity);
        if (!script.ScriptPath.empty()) scriptSystem->LoadScript(script);
    }
    EditorConsole::Log("[Play] Isolated runtime started with " + std::to_string(scriptCount) + " scripts.");
}

void Editor::ExitPlayMode()
{
    if (engineMode != EngineMode::Play ||
        playModeWorkflow.State() == MiniEngine::PlaySessionState::Stopping)
        return;

    SceneSerializer::Save(playRuntimeSnapshotPath.string(), *entityMgr, *compMgr, meta);
    std::ifstream runtimeInput(playRuntimeSnapshotPath, std::ios::binary);
    const nlohmann::json runtimeSnapshot = nlohmann::json::parse(runtimeInput, nullptr, false);
    if (runtimeSnapshot.is_discarded())
    {
        EditorConsole::Error("[Play] Runtime snapshot could not be captured; changes will not be applied.");
        playChangePolicy = MiniEngine::PlayChangePolicy::Discard;
    }
    playModeWorkflow.AppendTimelineEvent({
        0, 0.0, "World", "Lifecycle", "Stop requested",
        "Editor/PlayMode", {}, 0
    });
    playModeWorkflow.RequestStop(
        playChangePolicy,
        runtimeSnapshot.is_discarded() ? playModeWorkflow.EditSnapshot() : runtimeSnapshot);
    inputSystem->SetGameplayEnabled(false);
    panelRegistry.SetOpen("play-mode", true);
}

void Editor::FinalizePlayModeStop(const MiniEngine::PlayChangePolicy policy)
{
    if (!ProjectManager::HasActiveProject() ||
        playModeWorkflow.State() != MiniEngine::PlaySessionState::Stopping)
        return;

    if (scriptSystem != nullptr)
    {
        for (EntityID id = 0; id < entityMgr->GetMaxEntities(); ++id)
        {
            const Entity entity = entityMgr->GetEntity(id);
            if (entityMgr->IsAlive(entity) && compMgr->HasComponent<ScriptComponent>(entity))
                scriptSystem->NotifyDestroy(entity, compMgr->GetComponent<ScriptComponent>(entity));
        }
        scriptSystem->FlushDeferredMutations();
    }

    const auto& project = ProjectManager::GetActive();
    std::filesystem::path reloadPath = playEditSnapshotPath;
    if (policy == MiniEngine::PlayChangePolicy::ApplySelected)
    {
        std::error_code error;
        const std::string scenePath = std::filesystem::relative(
            project.scenePath, project.rootPath, error).generic_string();
        const auto boundary = error
            ? Result<void>::Failure({ EngineErrorCode::InvalidArgument,
                "Active scene is outside the project", error.message(), project.scenePath.string() })
            : playModeWorkflow.ValidateApplyBoundary(project.runtimeIdentifier, scenePath);
        if (!boundary)
        {
            EditorConsole::Error("[Play] Apply blocked: " + boundary.Error().message + " " + boundary.Error().context);
        }
        else
        {
            const nlohmann::json applied = playModeWorkflow.BuildAppliedSnapshot();
            const bool snapshotSaved = AtomicJsonFile::Save(playEditSnapshotPath, applied, 2);
            const bool projectSaved = AtomicJsonFile::Save(project.scenePath, applied, 2);
            if (snapshotSaved && projectSaved)
            {
                statusText = "Applied selected play-mode changes";
                sceneDirty = false;
            }
            else
            {
                EditorConsole::Error("[Play] Could not atomically apply the selected changes.");
            }
        }
    }
    else if (policy == MiniEngine::PlayChangePolicy::KeepSnapshot)
    {
        statusText = "Kept runtime snapshot at .mini/play/runtime_snapshot.scene";
    }
    else
    {
        std::error_code ignored;
        std::filesystem::remove(playRuntimeSnapshotPath, ignored);
        statusText = "Discarded play-mode changes";
    }

    entityMgr->Clear();
    compMgr->Clear();
    meta.Clear();
    SceneSerializer::Load(reloadPath.string(), *entityMgr, *compMgr, meta);
    EnsureDefaultDirectionalLight();
    ResetSceneHistory("Exited play mode");
    inputSystem->SetGameplayEnabled(false);
    engineMode = EngineMode::Editor;
    playModeWorkflow.CompleteStop();
    statusTimer = 3.0f;
}
void Editor::CreateLuaScript(const std::string& scriptName, ScriptTemplate templateType)
{
    if (!ProjectManager::HasActiveProject())
        return;

    if (!IsValidLuaScriptName(scriptName))
    {
        EditorConsole::Error(
            "[Script] Invalid script name. Use letters, numbers, _ or - only."
        );
        return;
    }

    const auto& project = ProjectManager::GetActive();

    CopyLegacyProjectScriptsIfNeeded(project);

    std::filesystem::path scriptsDir =
        GetProjectScriptsDirectory(project);

    std::filesystem::create_directories(scriptsDir);

    std::filesystem::path scriptPath =
        scriptsDir / (scriptName + ".lua");
    const std::string projectScriptPath = BuildProjectLuaScriptPath(scriptName);

    //  Duplicate protection
    if (std::filesystem::exists(scriptPath))
    {
        EditorConsole::Error(
            "[Script] Script already exists: " + scriptName + ".lua"
        );
        return;
    }

    std::ofstream out(scriptPath);
    if (!out.is_open())
    {
        EditorConsole::Error(
            "[Script] Failed to create script file."
        );
        return;
    }

	out << GetLuaTemplateText(templateType, scriptName);

    out.close();

    // Auto-assign to selected entity
    if (selectedEntity && compMgr->HasComponent<ScriptComponent>(selectedEntity))
    {
        auto& sc = compMgr->GetComponent<ScriptComponent>(selectedEntity);
        sc.ScriptPath = projectScriptPath;
    }

    EditorConsole::Log(
        "[Script] Created: " + projectScriptPath
    );

    OpenScriptFile(scriptPath.string());
    FocusScriptEditor();
}


void Editor::OpenScriptFile(const std::string& path)
{
    // Already open?
    for (size_t i = 0; i < openScripts.size(); ++i)
    {
        if (openScripts[i].path == path)
        {
            activeScriptIndex = (int)i;
            return;
        }
    }

    OpenScript script;
    script.path = path;
    script.contents = ReadFileText(path);
    script.buffer.resize(script.contents.size() + 1024);
    memcpy(script.buffer.data(), script.contents.c_str(), script.contents.size());
    script.buffer[script.contents.size()] = '\0';
    script.dirty = false;

    openScripts.push_back(script);
    activeScriptIndex = (int)openScripts.size() - 1;
}

void Editor::SaveScript(OpenScript& script)
{
    WriteFileText(script.path, script.contents);
    script.dirty = false;

    std::cout << "[Editor] Saved script: " << script.path << "\n";
}

int Editor::FindOrOpenScript(const std::string& path)
{
    // Already open?
    for (int i = 0; i < (int)openScripts.size(); ++i)
    {
        if (openScripts[i].path == path)
            return i;
    }

    // Not open → load it
    OpenScript script;
    script.path = path;
    script.contents = ReadFileText(path);

    script.buffer.resize(script.contents.size() + 1024);
    memcpy(script.buffer.data(), script.contents.c_str(), script.contents.size());
    script.buffer[script.contents.size()] = '\0';

    script.dirty = false;
    script.hasError = false;
    script.errorLogged = false;
    script.highlightLine = -1;

    openScripts.push_back(script);
    return (int)openScripts.size() - 1;
}


void Editor::DrawScriptEditor()
{
    ImGui::Begin("Script Editor");
    auto syncLuaAuthoring = [this](const OpenScript& script)
    {
        std::filesystem::path logicalPath = std::filesystem::path("Assets") / "Scripts" /
            std::filesystem::path(script.path).filename();
        if (ProjectManager::HasActiveProject())
        {
            std::error_code ec;
            const auto candidate = std::filesystem::relative(script.path, ProjectManager::GetActive().rootPath, ec);
            if (!ec && !candidate.empty() && !candidate.is_absolute() &&
                candidate.generic_string().rfind("..", 0) != 0) logicalPath = candidate;
        }
        if (luaAuthoringWorkspace.ProjectRelativePath() == logicalPath.generic_string() &&
            luaAuthoringWorkspace.Text() == script.contents) return;
        std::string error;
        if (!luaAuthoringWorkspace.Open(logicalPath, script.contents, error))
            EditorConsole::Warn("[Lua Authoring] " + error);
    };


    if (scriptJump.pending)
    {
        int index = FindOrOpenScript(scriptJump.scriptPath);
        activeScriptIndex = index;

        openScripts[index].highlightLine = scriptJump.line;

        scriptJump.pending = false;
    }

    if (activeScriptIndex >= 0)
    {
        OpenScript& active = openScripts[activeScriptIndex];

        ImGui::TextUnformatted(active.path.c_str());
        ImGui::SameLine();

        if (ImGui::Button("Save"))
            SaveScript(active);

        ImGui::SameLine();

        if (ImGui::Button("Reload from Disk"))
        {
            active.contents = ReadFileText(active.path);
            active.buffer.resize(active.contents.size() + 1024);
            memcpy(active.buffer.data(), active.contents.c_str(), active.contents.size());
            active.buffer[active.contents.size()] = '\0';
            active.dirty = false;
        }
    }

    if (scriptSystem != nullptr && !scriptSystem->GetLastReloadMessage().empty())
    {
        const ImVec4 statusColor = scriptSystem->WasLastReloadSuccessful()
            ? ImVec4(0.35f, 1.0f, 0.45f, 1.0f)
            : ImVec4(1.0f, 0.4f, 0.35f, 1.0f);
        ImGui::TextColored(statusColor, "%s", scriptSystem->GetLastReloadMessage().c_str());
    }


    ImGui::Separator();

    if (openScripts.empty())
    {
        ImGui::TextDisabled("No script open.");
        ImGui::End();
        return;
    }


    if (ImGui::BeginTabBar("ScriptTabs"))
    {
        for (int i = 0; i < (int)openScripts.size(); ++i)
        {
            OpenScript& script = openScripts[i];

            std::string tabName =
                std::filesystem::path(script.path).filename().string();

            if (script.dirty)
                tabName += "*";

            bool open = true;
            if (ImGui::BeginTabItem(tabName.c_str(), &open))
            {
                activeScriptIndex = i;
                syncLuaAuthoring(script);

                // Ctrl+S
                if (ImGui::GetIO().KeyCtrl &&
                    ImGui::IsKeyPressed(ImGuiKey_S))
                {
                    SaveScript(script);
                }

                ImGui::Separator();

                if (!pendingScriptInsert.empty())
                {
                    InsertTextAtEnd(script, pendingScriptInsert);
                    pendingScriptInsert.clear();
                }

                // ---------------- Text editor ----------------
                if (ImGui::InputTextMultiline(
                    "##ScriptText",
                    script.buffer.data(),
                    script.buffer.size(),
                    ImVec2(-1, -1),
                    ImGuiInputTextFlags_AllowTabInput |
                    ImGuiInputTextFlags_CallbackAlways,
                    ScriptEditorCallback,
                    this
                ))
                {
                    if (script.highlightLine > 0)
                    {
                        int targetLine = script.highlightLine - 1;

                        float lineHeight = ImGui::GetTextLineHeight();
                        float scrollY = targetLine * lineHeight;

                        ImGui::SetScrollY(scrollY);

                        // Visual hint (minimal, non-invasive)
                        ImGui::Separator();
                        ImGui::TextColored(
                            ImVec4(1.0f, 0.4f, 0.4f, 1.0f),
                            " Error on line %d",
                            script.highlightLine
                        );

                        script.highlightLine = -1; // one-shot
                    }
                    script.contents = script.buffer.data();
                    script.dirty = true;
                    syncLuaAuthoring(script);

                    //  REALTIME VALIDATION
                    std::string error;
                    bool ok = scriptSystem->ValidateScriptText(
                        script.contents,
                        error
                    );

                    script.hasError = !ok;
                    script.lastError = error;
                }

                if (ImGui::IsItemActive())
                {

                    const auto completions = luaAuthoringWorkspace.Complete(
                        static_cast<std::size_t>(std::max(0, scriptCursorPos)));
                    if (!completions.empty())
                    {
                        ImGui::BeginTooltip();
                        ImGui::TextDisabled("API completion - type to filter, keyboard focus stays in the editor");
                        ImGui::Separator();
                        const std::size_t visible = std::min<std::size_t>(completions.size(), 8);
                        for (std::size_t completionIndex = 0; completionIndex < visible; ++completionIndex)
                        {
                            const auto& completion = completions[completionIndex];
                            ImGui::TextUnformatted(completion.signature.c_str());
                            ImGui::TextDisabled("%s", completion.documentation.c_str());
                        }
                        ImGui::EndTooltip();
                    }
                }

                // ---------------- Inline error UI ----------------
                if (script.hasError)
                {
                    ImGui::Separator();
                    ImGui::TextColored(
                        ImVec4(1.0f, 0.3f, 0.3f, 1.0f),
                        "Lua Error:"
                    );
                    ImGui::TextWrapped("%s", script.lastError.c_str());
                }

                ImGui::EndTabItem();
            }

            if (!open)
            {
                openScripts.erase(openScripts.begin() + i);
                if (activeScriptIndex >= i)
                    activeScriptIndex--;
                break;
            }
        }

        ImGui::EndTabBar();
    }

    ImGui::End();
}

void Editor::DrawScriptErrorsPanel()
{
    ImGui::SetNextWindowSize(ImVec2(620.0f, 420.0f), ImGuiCond_FirstUseEver);
    ImGui::Begin("Script Errors", &showScriptErrorsPanel);

    if (entityMgr == nullptr || compMgr == nullptr)
    {
        DrawInfoBox("script-errors-empty-scene", "No Scene Loaded", "Open a scene to inspect Lua load/runtime diagnostics.", EditorTheme::Color(EditorColorRole::Info));
        ImGui::End();
        return;
    }

    auto entityLabel = [this](const Entity entity) {
        const std::string name = meta.GetName(entity);
        return name.empty() ? ("Entity " + std::to_string(entity.id)) : name;
        };

    auto queueScriptJump = [this](const std::string& scriptPath, const int line) {
        if (scriptPath.empty() || scriptPath[0] == '<')
        {
            return;
        }

        scriptJump.pending = true;
        scriptJump.scriptPath = ResolveProjectScriptPath(scriptPath).string();
        scriptJump.line = line;
        FocusScriptEditor();
        };

    std::vector<Entity> activeScriptErrors;
    for (EntityID id = 0; id < entityMgr->GetMaxEntities(); ++id)
    {
        const Entity entity = entityMgr->GetEntity(id);
        if (!entityMgr->IsAlive(entity) || !compMgr->HasComponent<ScriptComponent>(entity))
        {
            continue;
        }

        const auto& script = compMgr->GetComponent<ScriptComponent>(entity);
        if (!script.HasError)
        {
            continue;
        }

        activeScriptErrors.push_back(entity);
    }

    const std::vector<ScriptError>* recentErrors = scriptSystem != nullptr
        ? &scriptSystem->GetErrors()
        : nullptr;
    const int groupedErrorCount = static_cast<int>(activeScriptErrors.size());
    const int recentErrorCount = recentErrors != nullptr ? static_cast<int>(recentErrors->size()) : 0;

    const ScriptDebuggerSnapshot* debugger = scriptSystem != nullptr ? &scriptSystem->GetDebuggerSnapshot() : nullptr;
    if (groupedErrorCount == 0 && recentErrorCount == 0 && (debugger == nullptr || !debugger->paused))
    {
        DrawInfoBox("script-errors-clean", "Clean", "No Lua script errors. New runtime and load diagnostics will appear here with file, line, entity, callback, and recovery actions.", EditorTheme::Color(EditorColorRole::Success));
        ImGui::End();
        return;
    }

    ImGui::BeginChild("ScriptErrorSummary", ImVec2(0.0f, 70.0f), true);
    DrawStatusPill(groupedErrorCount > 0 ? "Attention Needed" : "Recent Diagnostics", groupedErrorCount > 0 ? EditorTheme::Color(EditorColorRole::Error) : EditorTheme::Color(EditorColorRole::Warning));
    ImGui::Separator();
    ImGui::TextWrapped("Active entity errors: %d   Recent diagnostics: %d", groupedErrorCount, recentErrorCount);
    ImGui::EndChild();
    ImGui::Spacing();

    if (debugger != nullptr && debugger->paused)
    {
        ImGui::BeginChild("LuaDebugger", ImVec2(0.0f, 220.0f), true);
        DrawStatusPill("Lua Paused", EditorTheme::Color(EditorColorRole::Warning));
        ImGui::SameLine();
        if (ImGui::Button("Resume")) scriptSystem->ResumeDebugger();
        ImGui::Text("Entity %u:%u | Callback %s", debugger->entity.id, debugger->entity.generation, debugger->callback.c_str());
        ImGui::TextWrapped("%s", debugger->message.c_str());
        if (ImGui::BeginTabBar("LuaDebuggerTabs"))
        {
            if (ImGui::BeginTabItem("Call Stack"))
            {
                for (const auto& frame : debugger->callStack)
                {
                    if (ImGui::Selectable((frame.function + "  " + frame.scriptPath + ":" + std::to_string(frame.line)).c_str()))
                        queueScriptJump(frame.scriptPath, frame.line);
                }
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Locals / State"))
            {
                for (const auto& [name, value] : debugger->locals) ImGui::Text("%s = %s", name.c_str(), value.c_str());
                if (debugger->locals.empty()) ImGui::TextDisabled("No serializable State values at this frame.");
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Watch"))
            {
                ImGui::TextDisabled("Watch evaluation is read-only; serializable State values appear as debugger locals.");
                for (const auto& [name, value] : debugger->watches) ImGui::Text("%s = %s", name.c_str(), value.c_str());
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
        ImGui::EndChild();
    }

    ImGui::BeginChild("ScriptErrorList", ImVec2(0.0f, 0.0f), true);
    if (!activeScriptErrors.empty())
    {
        ImGui::SeparatorText("Active Entity Errors");
        for (const Entity entity : activeScriptErrors)
        {
            const auto& script = compMgr->GetComponent<ScriptComponent>(entity);
            ImGui::PushID(static_cast<int>(entity.id));
            const std::string header = entityLabel(entity) + " - " + script.ScriptPath;
            if (ImGui::CollapsingHeader(header.c_str(), ImGuiTreeNodeFlags_DefaultOpen))
            {
                ImGui::BeginChild("ActiveScriptErrorCard", ImVec2(0.0f, 118.0f), true);
                DrawStatusPill("Lua Error", EditorTheme::Color(EditorColorRole::Error));
                SameLineIfRoom(220.0f);
                ImGui::TextDisabled("Function: %s", script.LastErrorFunction.empty() ? "<unknown>" : script.LastErrorFunction.c_str());
                SameLineIfRoom(90.0f);
                if (script.LastErrorLine > 0)
                {
                    ImGui::TextDisabled("Line: %d", script.LastErrorLine);
                }
                else
                {
                    ImGui::TextDisabled("Line: unknown");
                }

                ImGui::Separator();
                if (ImGui::Button("Open Script", ImVec2(120.0f, 0.0f)))
                {
                    queueScriptJump(script.ScriptPath, script.LastErrorLine);
                }
                SameLineIfRoom(260.0f);
                DrawMutedWrapped("Fix the first error, save, then reload the script or re-enter play mode.");
                ImGui::TextWrapped("%s", script.LastError.c_str());
                ImGui::EndChild();
            }
            ImGui::PopID();
        }
    }

    if (recentErrors != nullptr && !recentErrors->empty())
    {
        ImGui::SeparatorText("Recent Lua Diagnostics");
        for (size_t i = 0; i < recentErrors->size(); ++i)
        {
            const ScriptError& error = (*recentErrors)[i];
            ImGui::PushID(static_cast<int>(i));
            std::string label = error.scriptPath;
            if (error.line > 0)
            {
                label += ":" + std::to_string(error.line);
            }
            label += error.runtime ? " runtime" : " load";

            if (!error.scriptPath.empty() && error.scriptPath[0] != '<')
            {
                if (ImGui::Selectable(label.c_str()))
                {
                    queueScriptJump(error.scriptPath, error.line);
                }
            }
            else
            {
                ImGui::TextDisabled("%s", label.c_str());
            }
            ImGui::TextWrapped("%s", error.message.c_str());
            ImGui::Separator();
            ImGui::PopID();
        }

        if (scriptSystem != nullptr && ImGui::Button("Clear Recent Errors"))
        {
            scriptSystem->ClearErrors();
        }
    }

    ImGui::EndChild();

    ImGui::End();
}


void Editor::DrawCreateScriptPopup()
{
    ImGui::SetNextWindowSize(ImVec2(520.0f, 0.0f), ImGuiCond_Always);
    if (!ImGui::BeginPopupModal(
        "Create Lua Script",
        nullptr,
        ImGuiWindowFlags_AlwaysAutoResize))
        return;

    DrawInfoBox("create-script-intro", "Lua Script", "Scripts are created under Assets/Scripts so editor play mode and packaged builds resolve the same project-relative path.", EditorTheme::Color(EditorColorRole::Info));

    ImGui::TextUnformatted("Script name");
    ImGui::SetNextItemWidth(-1.0f);
    ImGui::InputText(
        "##ScriptName",
        newScriptName,
        sizeof(newScriptName));

    ImGui::Spacing();

    // ---------- Template selector ----------
    static const char* templateNames[] =
    {
        "Empty",
        "Player Movement",
        "Camera Follow",
        "Simple AI",
        "Rotator",
        "Basic Mover",
        "Trigger / Interactable",
        "Audio Trigger",
        "Light Pulse",
        "Simple Pickup",
        "Runtime UI Prompt",
        "Save / Load Point"
    };
    static const char* templateDescriptions[] =
    {
        "An empty Lua file with lifecycle hooks ready for custom logic.",
        "Input-driven movement using the default action map.",
        "Camera follow helper for simple third-person or fixed camera behavior.",
        "A small AI movement example for prototype enemies.",
        "Continuous rotation for props, pickups, and debug markers.",
        "Basic transform movement with readable variables.",
        "Trigger/interactable logic using the Interact action and save state.",
        "Plays audio from a trigger or scripted interaction.",
        "Animates light intensity for mood and feedback.",
        "Simple pickup flow with hide/disable behavior.",
        "Runtime UI callback examples for buttons and prompts.",
        "Save/load checkpoint logic using a local save slot."
    };

    int templateIndex = (int)selectedScriptTemplate;

    ImGui::TextUnformatted("Template");
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::Combo(
        "##ScriptTemplate",
        &templateIndex,
        templateNames,
        IM_ARRAYSIZE(templateNames)))
    {
        selectedScriptTemplate =
            (ScriptTemplate)templateIndex;
    }

    ImGui::BeginChild("ScriptTemplatePreview", ImVec2(0.0f, 74.0f), true);
    DrawStatusPill(templateNames[templateIndex], EditorTheme::Color(EditorColorRole::Info));
    ImGui::Separator();
    DrawMutedWrapped(templateDescriptions[templateIndex]);
    ImGui::EndChild();

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    // ---------- Buttons ----------
    const bool canCreate = strlen(newScriptName) > 0;
    if (!canCreate)
    {
        DrawMutedWrapped("Enter a file name to enable creation. MiniEngine will add .lua when needed.");
        ImGui::BeginDisabled();
    }

    if (ImGui::Button("Create Script", ImVec2(140, 32)))
    {
        CreateLuaScript(
            newScriptName,
            selectedScriptTemplate
        );

        newScriptName[0] = '\0';
        selectedScriptTemplate = ScriptTemplate::Empty;

        ImGui::CloseCurrentPopup();
    }

    if (!canCreate)
    {
        ImGui::EndDisabled();
    }

    ImGui::SameLine();

    if (ImGui::Button("Cancel", ImVec2(120, 32)))
    {
        newScriptName[0] = '\0';
        selectedScriptTemplate = ScriptTemplate::Empty;
        ImGui::CloseCurrentPopup();
    }

    ImGui::EndPopup();
}

void Editor::DrawConsoleWindow()
{
    ImGui::Begin("Console");

    if (ImGui::Button("Clear"))
    {
        EditorConsole::Clear();
    }

    ImGui::Separator();

    ImGui::BeginChild("ConsoleScroll",
        ImVec2(0, 0),
        false,
        ImGuiWindowFlags_AlwaysVerticalScrollbar);

    const auto& messages = EditorConsole::GetMessages();

    for (const ConsoleMessage& msg : messages)
    {
        if (msg.level == LogLevel::Error)
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 0.3f, 0.3f, 1));

        if (msg.hasScriptLocation && !msg.scriptPath.empty() && msg.scriptPath[0] != '<')
        {
            if (ImGui::Selectable(msg.text.c_str()))
            {
                scriptJump.pending = true;
                scriptJump.scriptPath = msg.scriptPath;
                scriptJump.line = msg.line;
            }
        }
        else
        {
            ImGui::TextWrapped("%s", msg.text.c_str());
        }

        if (msg.level == LogLevel::Error)
            ImGui::PopStyleColor();
    }

    // Auto-scroll to bottom
    if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY())
        ImGui::SetScrollHereY(1.0f);

    ImGui::EndChild();
    ImGui::End();
}

void Editor::DrawImporterDiagnosticsPanel()
{
    ImGui::Begin("Importer Diagnostics");

    const auto& diagnostics = AssetImporter::GetDiagnostics();
    ImGui::TextDisabled("Recent import activity");
    ImGui::SameLine();
    if (ImGui::Button("Clear"))
    {
        AssetImporter::ClearDiagnostics();
    }
    ImGui::Separator();

    if (diagnostics.empty())
    {
        ImGui::TextDisabled("No importer diagnostics yet.");
    }
    else
    {
        for (auto it = diagnostics.rbegin(); it != diagnostics.rend(); ++it)
        {
            const bool isError = it->find("Failed") != std::string::npos ||
                it->find("Unsupported") != std::string::npos;
            if (isError)
            {
                ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.45f, 1.0f), "%s", it->c_str());
            }
            else
            {
                ImGui::TextWrapped("%s", it->c_str());
            }
        }
    }

    ImGui::End();
}

void Editor::DrawOnboardingPanel()
{
    ImGui::SetNextWindowSize(ImVec2(680.0f, 560.0f), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Onboarding Guide", &showOnboardingPanel))
    {
        ImGui::End();
        return;
    }

    if (!ProjectManager::HasActiveProject())
    {
        DrawInfoBox("onboarding-no-project", "No Project Open", "Create or open a project to show guided template steps, next actions, and troubleshooting links.", EditorTheme::Color(EditorColorRole::Info));
        ImGui::End();
        return;
    }

    const Project& project = ProjectManager::GetActive();
    OnboardingStateView state = LoadOnboardingState(project);
    if (!state.fileExists)
    {
        DrawInfoBox("onboarding-missing", "No Guide For This Project", "Guided templates create Config/onboarding.json. Existing projects still work normally; create a Guided First Game project to try the live tutorial flow.", EditorTheme::Color(EditorColorRole::Info));
        if (ImGui::Button("Open Getting Started", ImVec2(180.0f, 30.0f)))
        {
            OpenRepoRelativePath("docs/GETTING_STARTED.md");
        }
        SameLineIfRoom(220.0f);
        if (ImGui::Button("Open Template Docs", ImVec2(180.0f, 30.0f)))
        {
            OpenRepoRelativePath("docs/TEMPLATE_AUTHORING.md");
        }
        ImGui::End();
        return;
    }

    if (!state.valid)
    {
        DrawInfoBox("onboarding-invalid", "Guide Needs Attention", state.error.empty() ? "The onboarding state file could not be read." : state.error.c_str(), EditorTheme::Color(EditorColorRole::Error));
        ImGui::End();
        return;
    }

    const int totalSteps = static_cast<int>(state.steps.size());
    int completedSteps = 0;
    int readyTargets = 0;
    const OnboardingStepView* nextStep = nullptr;
    for (const OnboardingStepView& step : state.steps)
    {
        if (step.completed)
        {
            ++completedSteps;
        }
        else if (nextStep == nullptr)
        {
            nextStep = &step;
        }

        if (step.targetExists)
        {
            ++readyTargets;
        }
    }

    const float progress = totalSteps > 0
        ? static_cast<float>(completedSteps) / static_cast<float>(totalSteps)
        : 0.0f;
    const std::string progressLabel = std::to_string(completedSteps) + " / " + std::to_string(totalSteps) + " steps";

    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImGui::GetStyleColorVec4(ImGuiCol_FrameBg));
    ImGui::BeginChild("OnboardingSummary", ImVec2(0.0f, 124.0f), true);
    DrawStatusPill(state.templateName.empty() ? "Project Guide" : state.templateName.c_str(), EditorTheme::Color(EditorColorRole::Info));
    ImGui::SameLine();
    DrawStatusPill(state.enabled ? "Enabled" : "Disabled", state.enabled ? EditorTheme::Color(EditorColorRole::Success) : EditorTheme::Color(EditorColorRole::Warning));
    ImGui::SameLine();
    DrawStatusPill(state.hidden ? "Hidden At Startup" : "Auto Opens", state.hidden ? EditorTheme::Color(EditorColorRole::Warning) : EditorTheme::Color(EditorColorRole::Success));
    ImGui::Separator();
    ImGui::ProgressBar(progress, ImVec2(-1.0f, 0.0f), progressLabel.c_str());
    ImGui::TextDisabled("Ready project targets: %d / %d", readyTargets, totalSteps);

    if (ImGui::Button(state.hidden ? "Show Automatically" : "Hide At Startup", ImVec2(160.0f, 28.0f)))
    {
        if (SetOnboardingHidden(state.statePath, !state.hidden))
        {
            state.hidden = !state.hidden;
            showOnboardingPanel = !state.hidden;
        }
        else
        {
            EditorConsole::Error("[Onboarding] Failed to update guide visibility.");
        }
    }
    SameLineIfRoom(180.0f);
    if (ImGui::Button("Reset Progress", ImVec2(150.0f, 28.0f)))
    {
        ImGui::OpenPopup("Reset Onboarding Progress?");
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();

    if (ImGui::BeginPopupModal("Reset Onboarding Progress?", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::TextWrapped("Reset all onboarding checklist steps for this project?");
        if (ImGui::Button("Reset", ImVec2(120.0f, 0.0f)))
        {
            if (!ResetOnboardingProgress(state.statePath))
            {
                EditorConsole::Error("[Onboarding] Failed to reset guide progress.");
            }
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(120.0f, 0.0f)))
        {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    ImGui::Spacing();

    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImGui::GetStyleColorVec4(ImGuiCol_FrameBg));
    ImGui::BeginChild("OnboardingNextStep", ImVec2(0.0f, nextStep != nullptr ? 176.0f : 106.0f), true);
    if (nextStep == nullptr)
    {
        DrawStatusPill("Guide Complete", EditorTheme::Color(EditorColorRole::Success));
        ImGui::Separator();
        DrawMutedWrapped("All checklist steps are marked complete. Keep iterating in Project Health, Build Settings, and Script Errors before packaging a tester build.");
    }
    else
    {
        DrawStatusPill("Next Step", EditorTheme::Color(EditorColorRole::Warning));
        ImGui::SameLine();
        ImGui::TextUnformatted(nextStep->title.c_str());
        ImGui::Separator();
        DrawMutedWrapped(nextStep->howTo.c_str());

        if (!nextStep->targetPath.empty())
        {
            ImGui::TextDisabled("Target: %s", nextStep->targetPath.c_str());
            ImGui::SameLine();
            DrawStatusPill(nextStep->targetExists ? "Found" : "Missing", nextStep->targetExists ? EditorTheme::Color(EditorColorRole::Success) : EditorTheme::Color(EditorColorRole::Error));
        }

        if (ImGui::Button("Mark Step Done", ImVec2(140.0f, 30.0f)))
        {
            if (!UpdateOnboardingStepCompletion(state.statePath, nextStep->id, true))
            {
                EditorConsole::Error("[Onboarding] Failed to mark step complete.");
            }
        }
        SameLineIfRoom(150.0f);
        if (!nextStep->docs.empty() && ImGui::Button("Open Tutorial", ImVec2(130.0f, 30.0f)))
        {
            OpenRepoRelativePath(nextStep->docs);
        }
        SameLineIfRoom(130.0f);
        if (!nextStep->troubleshooting.empty() && ImGui::Button("Open Fix Page", ImVec2(130.0f, 30.0f)))
        {
            OpenRepoRelativePath(nextStep->troubleshooting);
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();

    if (!state.tips.empty())
    {
        const std::string& tip = state.tips[static_cast<std::size_t>(completedSteps) % state.tips.size()];
        ImGui::TextDisabled("Tip: %s", tip.c_str());
    }

    ImGui::SeparatorText("Checklist");
    if (state.steps.empty())
    {
        DrawInfoBox("onboarding-empty", "No Steps", "This guide file exists but does not contain checklist entries.", EditorTheme::Color(EditorColorRole::Warning));
        ImGui::End();
        return;
    }

    const ImGuiTableFlags flags =
        ImGuiTableFlags_BordersInnerV |
        ImGuiTableFlags_RowBg |
        ImGuiTableFlags_Resizable |
        ImGuiTableFlags_SizingStretchProp;
    if (ImGui::BeginTable("OnboardingChecklist", 4, flags))
    {
        ImGui::TableSetupColumn("Status", ImGuiTableColumnFlags_WidthFixed, 92.0f);
        ImGui::TableSetupColumn("Step", ImGuiTableColumnFlags_WidthStretch, 1.4f);
        ImGui::TableSetupColumn("Target", ImGuiTableColumnFlags_WidthStretch, 1.1f);
        ImGui::TableSetupColumn("Action", ImGuiTableColumnFlags_WidthFixed, 128.0f);
        ImGui::TableHeadersRow();

        for (const OnboardingStepView& step : state.steps)
        {
            ImGui::PushID(step.id.c_str());
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            if (step.completed)
            {
                DrawStatusPill("Done", EditorTheme::Color(EditorColorRole::Success));
            }
            else if (step.targetExists)
            {
                DrawStatusPill("Ready", EditorTheme::Color(EditorColorRole::Warning));
            }
            else
            {
                DrawStatusPill("Missing", EditorTheme::Color(EditorColorRole::Error));
            }

            ImGui::TableSetColumnIndex(1);
            ImGui::TextWrapped("%s", step.title.c_str());

            ImGui::TableSetColumnIndex(2);
            if (step.targetPath.empty())
            {
                ImGui::TextDisabled("<none>");
            }
            else
            {
                ImGui::TextWrapped("%s", step.targetPath.c_str());
            }

            ImGui::TableSetColumnIndex(3);
            if (step.completed)
            {
                if (ImGui::SmallButton("Reset"))
                {
                    if (!UpdateOnboardingStepCompletion(state.statePath, step.id, false))
                    {
                        EditorConsole::Error("[Onboarding] Failed to reset step.");
                    }
                }
            }
            else
            {
                if (ImGui::SmallButton("Done"))
                {
                    if (!UpdateOnboardingStepCompletion(state.statePath, step.id, true))
                    {
                        EditorConsole::Error("[Onboarding] Failed to mark step complete.");
                    }
                }
            }
            ImGui::PopID();
        }

        ImGui::EndTable();
    }

    ImGui::End();
}

void Editor::DrawProjectHealthPanel()
{
    ImGui::SetNextWindowSize(ImVec2(640.0f, 420.0f), ImGuiCond_FirstUseEver);
    ImGui::Begin("Project Health", &showProjectHealthPanel);

    if (!ProjectManager::HasActiveProject() || entityMgr == nullptr || compMgr == nullptr)
    {
        DrawInfoBox("project-health-empty", "No Active Project", "Open or create a project to inspect scene paths, assets, scripts, and entity references.", EditorTheme::Color(EditorColorRole::Info));
        ImGui::End();
        return;
    }

    if (!assetsScanned)
    {
        RefreshAssetDatabase();
    }

    struct HealthIssue
    {
        bool error = false;
        std::string text;
    };

    std::vector<HealthIssue> issues;
    const auto& project = ProjectManager::GetActive();

    auto entityLabel = [this](const Entity entity) {
        const std::string name = meta.GetName(entity);
        return name.empty() ? ("Entity " + std::to_string(entity.id)) : name;
        };

    auto addMissingAsset = [&](const Entity entity, const char* component, const std::string& path) {
        if (path.empty() || path.rfind("builtin://", 0) == 0)
        {
            return;
        }

        const std::filesystem::path resolved = ProjectContext::ResolveAssetPath(path);
        std::error_code ec;
        if (!std::filesystem::exists(resolved, ec))
        {
            issues.push_back({
                true,
                entityLabel(entity) + " " + component + " references missing asset: " + path
                });
        }
        };

    auto addInvalidReference = [&](const Entity owner, const char* component, const Entity target) {
        if (target && !entityMgr->IsAlive(target))
        {
            issues.push_back({
                true,
                entityLabel(owner) + " " + component + " references a missing entity handle."
                });
        }
        };

    if (!std::filesystem::exists(project.scenePath))
    {
        issues.push_back({ true, "Active scene file is missing: " + project.scenePath.generic_string() });
    }

    if (!std::filesystem::exists(project.assetPath))
    {
        issues.push_back({ true, "Project asset folder is missing: " + project.assetPath.generic_string() });
    }

    for (EntityID id = 0; id < entityMgr->GetMaxEntities(); ++id)
    {
        const Entity entity = entityMgr->GetEntity(id);
        if (!entityMgr->IsAlive(entity))
        {
            continue;
        }

        if (compMgr->HasComponent<MeshComponent>(entity))
        {
            addMissingAsset(entity, "Mesh", compMgr->GetComponent<MeshComponent>(entity).meshPath);
        }

        if (compMgr->HasComponent<MaterialComponent>(entity))
        {
            const auto& material = compMgr->GetComponent<MaterialComponent>(entity);
            if (material.useTexture)
            {
                addMissingAsset(entity, "Material Albedo", material.albedoTexture);
            }
            if (material.useNormalMap)
            {
                addMissingAsset(entity, "Material Normal", material.normalTexture);
            }
            if (material.useRoughnessMap)
            {
                addMissingAsset(entity, "Material Roughness", material.roughnessTexture);
            }
            if (material.useMetallicMap)
            {
                addMissingAsset(entity, "Material Metallic", material.metallicTexture);
            }
            if (material.useAmbientOcclusionMap)
            {
                addMissingAsset(entity, "Material AO", material.ambientOcclusionTexture);
            }
            if (material.useEmissionMap)
            {
                addMissingAsset(entity, "Material Emission", material.emissionTexture);
            }
            if (material.useHeightMap)
            {
                addMissingAsset(entity, "Material Height", material.heightTexture);
            }
        }

        if (compMgr->HasComponent<AudioSourceComponent>(entity))
        {
            addMissingAsset(entity, "AudioSource", compMgr->GetComponent<AudioSourceComponent>(entity).path);
        }

        if (compMgr->HasComponent<ScriptComponent>(entity))
        {
            const auto& script = compMgr->GetComponent<ScriptComponent>(entity);
            if (script.LogicMode == ScriptLogicMode::Lua)
            {
                addMissingAsset(entity, "Script", script.ScriptPath);
            }
            else
            {
                addMissingAsset(entity, "Visual Script", script.VisualGraphPath);
            }
            if (script.HasError)
            {
                issues.push_back({
                    true,
                    entityLabel(entity) + " script is disabled after error in " + script.LastErrorFunction + ": " + script.LastError
                    });
            }
        }

        if (compMgr->HasComponent<RuntimeUIComponent>(entity))
        {
            const auto& ui = compMgr->GetComponent<RuntimeUIComponent>(entity);
            if (ui.type == RuntimeUIElementType::Image)
            {
                addMissingAsset(entity, "RuntimeUI", ui.texturePath);
            }
        }

        if (compMgr->HasComponent<EnvironmentComponent>(entity))
        {
            const auto& environment = compMgr->GetComponent<EnvironmentComponent>(entity);
            addMissingAsset(entity, "Skybox", environment.skyboxPath);
        }

        if (compMgr->HasComponent<PostProcessVolumeComponent>(entity))
        {
            const auto& post = compMgr->GetComponent<PostProcessVolumeComponent>(entity);
            if (post.colorGrading)
            {
                addMissingAsset(entity, "Post LUT", post.lutPath);
            }
        }

        if (compMgr->HasComponent<ParticleEffectComponent>(entity))
        {
            const auto& particle = compMgr->GetComponent<ParticleEffectComponent>(entity);
            addMissingAsset(entity, "Particle Texture", particle.texturePath);
        }

        if (compMgr->HasComponent<CameraFollowComponent>(entity))
        {
            addInvalidReference(entity, "CameraFollow", compMgr->GetComponent<CameraFollowComponent>(entity).target);
        }

        if (compMgr->HasComponent<NavWaypointComponent>(entity))
        {
            for (const Entity target : compMgr->GetComponent<NavWaypointComponent>(entity).links)
            {
                addInvalidReference(entity, "NavWaypoint", target);
            }
        }

        if (compMgr->HasComponent<NavAgentComponent>(entity))
        {
            const auto& nav = compMgr->GetComponent<NavAgentComponent>(entity);
            addInvalidReference(entity, "NavAgent target", nav.targetEntity);
            for (const Entity waypoint : nav.waypointEntities)
            {
                addInvalidReference(entity, "NavAgent waypoint", waypoint);
            }
        }
    }

    for (const std::string& warning : assetDB.GetWarnings())
    {
        issues.push_back({
            warning.find("Duplicate GUID") != std::string::npos,
            warning
            });
    }

    const int errorCount = static_cast<int>(std::count_if(issues.begin(), issues.end(), [](const HealthIssue& issue) {
        return issue.error;
        }));
    const int warningCount = static_cast<int>(issues.size()) - errorCount;

    ImGui::BeginChild("ProjectHealthSummary", ImVec2(0.0f, 92.0f), true);
    DrawStatusPill(errorCount > 0 ? "Needs Attention" : (warningCount > 0 ? "Review" : "Healthy"),
        errorCount > 0 ? EditorTheme::Color(EditorColorRole::Error) : (warningCount > 0 ? EditorTheme::Color(EditorColorRole::Warning) : EditorTheme::Color(EditorColorRole::Success)));
    ImGui::Separator();
    ImGui::TextWrapped("Project: %s", project.name.c_str());
    ImGui::Text("Errors: %d   Warnings: %d   Assets: %d", errorCount, warningCount, static_cast<int>(assetDB.GetAssets().size()));
    ImGui::EndChild();

    if (ImGui::Button("Rescan Project", ImVec2(150.0f, 30.0f)))
    {
        RefreshAssetDatabase();
    }

    if (issues.empty())
    {
        DrawInfoBox("project-health-clean", "All Clear", "No missing assets, invalid entity references, or active Lua errors were found in the current scene.", EditorTheme::Color(EditorColorRole::Success));
    }
    else
    {
        ImGui::BeginChild("ProjectHealthIssues", ImVec2(0.0f, 0.0f), true);
        if (ImGui::BeginTable("ProjectHealthIssueTable", 2, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_SizingStretchProp))
        {
            ImGui::TableSetupColumn("Severity", ImGuiTableColumnFlags_WidthFixed, 92.0f);
            ImGui::TableSetupColumn("Issue");
            ImGui::TableHeadersRow();
            for (const HealthIssue& issue : issues)
            {
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                DrawStatusPill(issue.error ? "Error" : "Warning", issue.error ? EditorTheme::Color(EditorColorRole::Error) : EditorTheme::Color(EditorColorRole::Warning));
                ImGui::TableSetColumnIndex(1);
                ImGui::TextWrapped("%s", issue.text.c_str());
            }
            ImGui::EndTable();
        }
        ImGui::EndChild();
    }

    ImGui::End();
}

void Editor::DrawMachineTuningPanel()
{
    if (machineTuningRunning &&
        machineTuningFuture.valid() &&
        machineTuningFuture.wait_for(std::chrono::milliseconds(0)) == std::future_status::ready)
    {
        machineTuningResult = machineTuningFuture.get();
        machineTuningRunning = false;
        machineTuningHasResult = true;
        if (machineTuningResult.success)
        {
            EditorConsole::Log("[Machine Tuning] " + machineTuningResult.message);
        }
        else
        {
            EditorConsole::Error("[Machine Tuning] " + machineTuningResult.message);
        }
    }

    ImGui::SetNextWindowSize(ImVec2(560.0f, 430.0f), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Machine Tuning", &showMachineTuningPanel))
    {
        ImGui::End();
        return;
    }

    const std::filesystem::path configPath = GetDefaultEngineConfigPath();
    const std::filesystem::path reportPath = GetDefaultMachineTuningReportPath();
    const MachineTuningConfigHealth configHealth = InspectEngineConfig(configPath);
    const MachineTuningSummary currentSummary = machineTuningHasResult
        ? machineTuningResult
        : ReadMachineTuningSummary(configPath, reportPath);

    ImGui::TextUnformatted("Machine Profile");
    ImGui::Separator();
    ImGui::Text("Config: %s", configPath.string().c_str());
    ImGui::Text("Report: %s", reportPath.string().c_str());
    ImGui::Text("Profile Health: %s",
        configHealth.shouldTune ? "Needs refresh" : "Current");
    if (!configHealth.warnings.empty())
    {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.78f, 0.35f, 1.0f));
        for (const std::string& warning : configHealth.warnings)
        {
            ImGui::BulletText("%s", warning.c_str());
        }
        ImGui::PopStyleColor();
    }
    ImGui::Text("Allocator: %s",
        currentSummary.selectedAllocator.empty() ? "Not tuned yet" : currentSummary.selectedAllocator.c_str());
    if (!currentSummary.mode.empty())
    {
        ImGui::Text("Mode: %s", currentSummary.mode.c_str());
    }
    if (currentSummary.selectedJobWorkerCount > 0)
    {
        ImGui::Text("Job Workers: %d", currentSummary.selectedJobWorkerCount);
    }
    if (currentSummary.totalBenchmarkMilliseconds > 0.0)
    {
        ImGui::Text("Benchmark Time: %.2f seconds", currentSummary.totalBenchmarkMilliseconds / 1000.0);
    }

    ImGui::Spacing();
    if (machineTuningRunning)
    {
        constexpr const char* phases[] = {
            "allocator throughput",
            "job worker scaling",
            "3D transform updates",
            "visibility culling",
            "draw batch sorting"
        };
        const int phaseIndex = static_cast<int>(ImGui::GetTime() * 0.85f) % IM_ARRAYSIZE(phases);
        const MachineTuningProgress progress = ReadMachineTuningProgress(machineTuningProgressPath);
        const std::string phase = progress.phase.empty() ? phases[phaseIndex] : progress.phase;
        const float ratio = progress.ratio > 0.0
            ? static_cast<float>(progress.ratio)
            : (std::sin(static_cast<float>(ImGui::GetTime()) * 3.0f) + 1.0f) * 0.5f;
        ImGui::TextColored(ImVec4(0.45f, 0.85f, 1.0f, 1.0f), "Benchmarking %s...", phase.c_str());
        ImGui::ProgressBar(ratio, ImVec2(-1.0f, 24.0f), "Tests.exe --machine-tune");
        if (progress.elapsedMilliseconds > 0.0)
        {
            ImGui::Text("Elapsed: %.1f s", progress.elapsedMilliseconds / 1000.0);
            if (progress.estimatedRemainingMilliseconds > 0.0)
            {
                ImGui::SameLine();
                ImGui::Text("Remaining: %.1f s", progress.estimatedRemainingMilliseconds / 1000.0);
            }
        }
        ImGui::Spacing();
        ImGui::BulletText("Comparing Linear, Stack, Pool, and standard allocation paths");
        ImGui::BulletText("Measuring game-style CPU transform, culling, and draw sorting workloads");
        ImGui::BulletText("Selecting a job worker count for this PC");
        ImGui::BulletText("Writing a machine-local engine.cfg");
        ImGui::BulletText("The selected allocator applies after restart");
    }
    else
    {
        if (ImGui::Button("Run Machine Tuning", ImVec2(190.0f, 32.0f)))
        {
            ImGui::OpenPopup("Run Machine Tuning?");
        }

        if (machineTuningHasResult)
        {
            ImGui::SameLine();
            if (ImGui::Button("Restart MiniEngine", ImVec2(190.0f, 32.0f)))
            {
                machineTuningRestartRequested = true;
                showMachineTuningPanel = false;
            }
        }

        if (machineTuningHasResult)
        {
            ImGui::Spacing();
            const ImVec4 color = machineTuningResult.success
                ? ImVec4(0.45f, 1.0f, 0.55f, 1.0f)
                : ImVec4(1.0f, 0.45f, 0.35f, 1.0f);
            ImGui::TextColored(color, "%s", machineTuningResult.message.c_str());
            if (machineTuningResult.fallbackUsed)
            {
                ImGui::TextWrapped("Safe defaults were written because Tests.exe was not available.");
            }
        }

        if (!currentSummary.probes.empty())
        {
            ImGui::SeparatorText("Benchmark Summary");
            int shown = 0;
            for (const MachineTuningProbeSummary& probe : currentSummary.probes)
            {
                if (shown >= 7)
                {
                    break;
                }

                const double milliseconds = static_cast<double>(probe.microseconds) / 1000.0;
                if (probe.workerCount > 0)
                {
                    ImGui::BulletText("%s: %.2f ms (%zu workers)", probe.name.c_str(), milliseconds, probe.workerCount);
                }
                else if (!probe.allocator.empty())
                {
                    ImGui::BulletText("%s: %.2f ms (%s)", probe.name.c_str(), milliseconds, probe.allocator.c_str());
                }
                else
                {
                    ImGui::BulletText("%s: %.2f ms", probe.name.c_str(), milliseconds);
                }
                ++shown;
            }
        }
    }

    if (ImGui::BeginPopupModal("Run Machine Tuning?", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::TextWrapped("MiniEngine will run allocator, job worker, transform, culling, and draw-batch benchmarks through Tests.exe, rewrite engine.cfg, and restart so the new profile is active.");
        ImGui::Spacing();
        if (ImGui::Button("Run And Restart", ImVec2(160.0f, 0.0f)))
        {
            MachineTuningRequest request;
            request.configPath = configPath;
            request.reportPath = reportPath;
            request.progressPath = reportPath.parent_path() / "machine-tuning-progress.json";
            request.executableDir = GetExecutableDirectory();
            request.mode = "standard";
            request.force = true;
            machineTuningProgressPath = request.progressPath;
            machineTuningFuture = std::async(std::launch::async, [request]()
                {
                    return RunMachineTuning(request);
                });
            machineTuningRunning = true;
            machineTuningHasResult = false;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(120.0f, 0.0f)))
        {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    ImGui::End();
}

void Editor::DrawProjectSettingsPanel()
{
    ImGui::SetNextWindowSize(ImVec2(700.0f, 560.0f), ImGuiCond_FirstUseEver);
    ImGui::Begin("Build Settings", &showBuildSettingsPanel);

    if (!ProjectManager::HasActiveProject())
    {
        DrawInfoBox("build-settings-empty", "No Active Project", "Open or create a project before configuring package output, render profile, and startup scenes.", EditorTheme::Color(EditorColorRole::Info));
        ImGui::End();
        return;
    }

    const auto& project = ProjectManager::GetActive();
    const auto& projectScenes = ProjectManager::GetScenes();
    static std::filesystem::path cachedProjectFile;
    static char outputFolderBuffer[260] = {};
    static char runtimeIdBuffer[128] = {};
    static std::vector<BuildSceneInfo> editableBuildScenes;
    static BuildProfileSettings editableBuildProfile;
    static std::string startupSceneId;
    static std::size_t cachedSceneCount = 0;

    if (cachedProjectFile != project.projectFile || cachedSceneCount != projectScenes.size())
    {
        cachedProjectFile = project.projectFile;
        cachedSceneCount = projectScenes.size();
        strncpy_s(outputFolderBuffer, project.buildOutputPath.generic_string().c_str(), sizeof(outputFolderBuffer) - 1);
        strncpy_s(runtimeIdBuffer, project.runtimeIdentifier.c_str(), sizeof(runtimeIdBuffer) - 1);
        editableBuildScenes = project.buildScenes;
        editableBuildProfile = project.buildProfile;
        startupSceneId = project.startupSceneId;
        buildSettingsDirty = false;
    }

    ImGui::BeginChild("BuildSettingsSummary", ImVec2(0.0f, packageBuildRunning || packageBuildHasResult ? 136.0f : 96.0f), true);
    DrawStatusPill(packageBuildRunning ? "Packaging" : (buildSettingsDirty ? "Unsaved Changes" : "Ready"),
        packageBuildRunning ? EditorTheme::Color(EditorColorRole::Info) : (buildSettingsDirty ? EditorTheme::Color(EditorColorRole::Warning) : EditorTheme::Color(EditorColorRole::Success)));
    ImGui::Separator();
    ImGui::TextWrapped("Project: %s", project.name.c_str());
    DrawMutedWrapped("Save build settings before packaging so the runtime manifest, copied assets, scripts, and startup scene stay in sync.");
    if (packageBuildRunning)
    {
        const float elapsedSeconds = std::chrono::duration<float>(std::chrono::steady_clock::now() - packageBuildStartedAt).count();
        const float movingProgress = std::fmod(elapsedSeconds * 0.28f, 1.0f);
        ImGui::ProgressBar(movingProgress, ImVec2(-1.0f, 0.0f), "Copying runtime, release DLLs, assets, scenes...");
    }
    else if (packageBuildHasResult)
    {
        const ImVec4 resultColor = lastPackageResult.succeeded ? EditorTheme::Color(EditorColorRole::Success) : EditorTheme::Color(EditorColorRole::Error);
        DrawStatusPill(lastPackageResult.succeeded ? "Last Build Passed" : "Last Build Failed", resultColor);
        ImGui::SameLine();
        ImGui::TextDisabled(
            "Size %s / DLLs %s / Copied %d / Skipped debug %d",
            FormatByteSize(lastPackageResult.packageBytes).c_str(),
            FormatByteSize(lastPackageResult.dynamicLibraryBytes).c_str(),
            lastPackageResult.copiedDllCount,
            lastPackageResult.skippedDebugDllCount);
        if (!lastPackageResult.buildId.empty()) ImGui::TextDisabled("Build ID: %s", lastPackageResult.buildId.c_str());
    }
    ImGui::EndChild();

    ImGui::SeparatorText("Output");
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::InputText("Build Output Folder", outputFolderBuffer, IM_ARRAYSIZE(outputFolderBuffer)))
    {
        buildSettingsDirty = true;
    }
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::InputText("Runtime Identifier", runtimeIdBuffer, IM_ARRAYSIZE(runtimeIdBuffer)))
    {
        buildSettingsDirty = true;
    }

    ImGui::SeparatorText("Profile");
    static const char* buildProfileNames[] = { "DebugGame", "Development", "Release" };
    int profileIndex = static_cast<int>(editableBuildProfile.profile);
    ImGui::SetNextItemWidth(220.0f);
    if (ImGui::Combo("Build Profile", &profileIndex, buildProfileNames, IM_ARRAYSIZE(buildProfileNames)))
    {
        editableBuildProfile.profile = static_cast<BuildProfile>(profileIndex);
        buildSettingsDirty = true;
    }
    ImGui::SetNextItemWidth(160.0f);
    if (ImGui::InputInt("Window Width", &editableBuildProfile.windowWidth))
    {
        buildSettingsDirty = true;
    }
    SameLineIfRoom(230.0f);
    ImGui::SetNextItemWidth(160.0f);
    if (ImGui::InputInt("Window Height", &editableBuildProfile.windowHeight))
    {
        buildSettingsDirty = true;
    }
    editableBuildProfile.windowWidth = std::max(320, editableBuildProfile.windowWidth);
    editableBuildProfile.windowHeight = std::max(200, editableBuildProfile.windowHeight);
    if (ImGui::Checkbox("Fullscreen", &editableBuildProfile.fullscreen))
    {
        buildSettingsDirty = true;
    }

    const auto& packageRenderProfiles = RenderProfileAsset::Presets();
    int renderProfileIndex = 0;
    const std::string storedRenderProfile = editableBuildProfile.renderProfile == "RetroPSX" ? "psx-clean" :
        (editableBuildProfile.renderProfile == "Modern" ? "modern-balanced" : editableBuildProfile.renderProfile);
    for (int index = 0; index < static_cast<int>(packageRenderProfiles.size()); ++index)
        if (packageRenderProfiles[index].id == storedRenderProfile) renderProfileIndex = index;
    ImGui::SetNextItemWidth(220.0f);
    if (ImGui::BeginCombo("Render Profile", packageRenderProfiles[renderProfileIndex].name.c_str()))
    {
        for (int index = 0; index < static_cast<int>(packageRenderProfiles.size()); ++index)
        {
            if (ImGui::Selectable(packageRenderProfiles[index].name.c_str(), renderProfileIndex == index))
            {
                editableBuildProfile.renderProfile = packageRenderProfiles[index].id;
                buildSettingsDirty = true;
            }
        }
        ImGui::EndCombo();
    }
    if (ImGui::Checkbox("Copy Assets", &editableBuildProfile.copyAssets))
    {
        buildSettingsDirty = true;
    }
    SameLineIfRoom(120.0f);
    if (ImGui::Checkbox("Copy Scripts", &editableBuildProfile.copyScripts))
    {
        buildSettingsDirty = true;
    }
    SameLineIfRoom(190.0f);
    if (ImGui::Checkbox("Runtime Debug Console", &editableBuildProfile.includeDebugConsole))
    {
        buildSettingsDirty = true;
    }
    if (ImGui::Checkbox("Cook Referenced Assets Only", &editableBuildProfile.cookReferencedOnly))
    {
        buildSettingsDirty = true;
    }
    DrawMutedWrapped("Shipping always strips source assets, development scripts, debug UI, and unused loose files. Add package-only loose paths to buildProfile.explicitLooseAssets in the project file.");

    ImGui::SeparatorText("Scenes");

    auto getEditableBuildScene = [&](const std::string& sceneId) -> BuildSceneInfo&
    {
        for (auto& buildScene : editableBuildScenes)
        {
            if (buildScene.sceneId == sceneId)
            {
                return buildScene;
            }
        }

        BuildSceneInfo buildScene;
        buildScene.sceneId = sceneId;
        buildScene.buildIndex = static_cast<int>(editableBuildScenes.size());
        editableBuildScenes.push_back(buildScene);
        return editableBuildScenes.back();
    };

    ImGui::BeginChild("BuildSceneList", ImVec2(0.0f, 180.0f), true);
    if (projectScenes.empty())
    {
        DrawMutedWrapped("No scenes found. Create or open a scene before packaging.");
    }
    else if (ImGui::BeginTable("BuildScenes", 5, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_SizingStretchProp))
    {
        ImGui::TableSetupColumn("Include", ImGuiTableColumnFlags_WidthFixed, 68.0f);
        ImGui::TableSetupColumn("Scene");
        ImGui::TableSetupColumn("Path");
        ImGui::TableSetupColumn("Index", ImGuiTableColumnFlags_WidthFixed, 88.0f);
        ImGui::TableSetupColumn("Startup", ImGuiTableColumnFlags_WidthFixed, 82.0f);
        ImGui::TableHeadersRow();

        for (const auto& scene : projectScenes)
        {
            auto& buildScene = getEditableBuildScene(scene.id);
            const auto relativeScenePath = std::filesystem::relative(scene.path, project.rootPath).generic_string();

            ImGui::PushID(scene.id.c_str());
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            if (ImGui::Checkbox("##IncludeScene", &buildScene.included))
            {
                buildSettingsDirty = true;
            }
            ImGui::TableSetColumnIndex(1);
            ImGui::TextWrapped("%s", scene.name.c_str());
            ImGui::TableSetColumnIndex(2);
            ImGui::TextDisabled("%s", relativeScenePath.c_str());
            ImGui::TableSetColumnIndex(3);
            ImGui::SetNextItemWidth(-1.0f);
            if (ImGui::InputInt("##BuildIndex", &buildScene.buildIndex))
            {
                buildSettingsDirty = true;
            }
            if (buildScene.buildIndex < 0)
            {
                buildScene.buildIndex = 0;
            }
            ImGui::TableSetColumnIndex(4);
            if (ImGui::RadioButton("##Startup", startupSceneId == scene.id))
            {
                startupSceneId = scene.id;
                buildScene.included = true;
                buildSettingsDirty = true;
            }
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    ImGui::EndChild();

    if (ImGui::Button("Save Build Settings", ImVec2(170.0f, 34.0f)))
    {
        const std::filesystem::path buildOutput = std::filesystem::path(outputFolderBuffer);

        ProjectManager::UpdateBuildSettings(
            buildOutput,
            runtimeIdBuffer,
            startupSceneId,
            editableBuildScenes,
            editableBuildProfile);
        cachedProjectFile.clear();
        buildSettingsDirty = false;
        EditorConsole::Log("[Project] Build settings updated.");
    }

    SameLineIfRoom(160.0f);
    ImGuiDisabledScope buildButtonDisabled(packageBuildRunning);

    if (ImGui::Button("Build Project", ImVec2(150.0f, 34.0f)))
    {
        if (buildSettingsDirty)
        {
            EditorConsole::Error("[Project] Save build settings before packaging.");
        }
        else
        {
            PackageProject();
        }
    }

    ImGui::Separator();
    DrawInfoBox("build-settings-note", "Package Behavior", "Packaged builds resolve runtime paths relative to Game.exe, so they remain double-clickable even outside the engine folder.", EditorTheme::Color(EditorColorRole::Info));
    ImGui::End();
}

void Editor::DrawScriptDocsPanel()
{
    ImGui::Begin("Script Docs");

    static char searchBuf[128] = {};
    ImGui::InputTextWithHint(
        "##ScriptDocSearch",
        "Search API (e.g. Translate, Transform, print)...",
        searchBuf,
        sizeof(searchBuf)
    );

    ImGui::Separator();

    std::string query = searchBuf;
    std::transform(query.begin(), query.end(), query.begin(), ::tolower);

    const auto& api = GetScriptAPI();

    for (const auto& category : api)
    {
        // Check if category should be shown
        bool categoryMatches =
            query.empty() ||
            category.name.find(query) != std::string::npos ||
            category.description.find(query) != std::string::npos;

        bool hasVisibleFunctions = false;

        for (const auto& fn : category.functions)
        {
            std::string sig = fn.signature;
            std::string desc = fn.description;

            std::transform(sig.begin(), sig.end(), sig.begin(), ::tolower);
            std::transform(desc.begin(), desc.end(), desc.begin(), ::tolower);

            if (query.empty() ||
                sig.find(query) != std::string::npos ||
                desc.find(query) != std::string::npos)
            {
                hasVisibleFunctions = true;
                break;
            }
        }

        if (!categoryMatches && !hasVisibleFunctions)
            continue;

        if (ImGui::CollapsingHeader(
            category.name.c_str(),
            ImGuiTreeNodeFlags_DefaultOpen))
        {
            if (!category.description.empty())
            {
                ImGui::TextDisabled("%s", category.description.c_str());
                ImGui::Separator();
            }

            for (const auto& fn : category.functions)
            {
                std::string sig = fn.signature;
                std::string desc = fn.description;

                std::transform(sig.begin(), sig.end(), sig.begin(), ::tolower);
                std::transform(desc.begin(), desc.end(), desc.begin(), ::tolower);

                if (!query.empty() &&
                    sig.find(query) == std::string::npos &&
                    desc.find(query) == std::string::npos)
                    continue;

                if (ImGui::Selectable(fn.signature.c_str()))
                {
                    pendingScriptInsert = fn.signature;
                    FocusScriptEditor();
                }

                ImGui::Indent();
                ImGui::TextWrapped("%s", fn.description.c_str());
                if (!fn.example.empty())
                {
                    ImGui::TextColored(
                        ImVec4(0.65f, 0.85f, 1.0f, 1.0f),
                        "Example: %s",
                        fn.example.c_str());
                }
                ImGui::Unindent();
                ImGui::Separator();
            }
        }
    }

    ImGui::End();
}


void Editor::FocusScriptEditor()
{
    ImGui::SetWindowFocus("Script Editor");
}

void Editor::DrawInputBindingsPanel()
{
    if (!showInputBindingsPanel)
    {
        return;
    }

    ImGui::Begin("Input Bindings", &showInputBindingsPanel);

    if (inputSystem == nullptr)
    {
        ImGui::TextDisabled("Input system is not available.");
        ImGui::End();
        return;
    }

    if (!ProjectManager::HasActiveProject())
    {
        ImGui::TextDisabled("Open a project to save input bindings.");
        ImGui::End();
        return;
    }

    const auto bindingsPath = ProjectManager::GetActive().rootPath / "Config" / "input_bindings.json";

    ImGui::SeparatorText("Actions");
    for (const auto& [name, action] : inputSystem->GetActions())
    {
        ImGui::PushID(name.c_str());
        int key = action.key;
        ImGui::TextUnformatted(name.c_str());
        ImGui::SameLine(180.0f);
        ImGui::SetNextItemWidth(90.0f);
        if (ImGui::InputInt("Scancode", &key))
        {
            inputSystem->RebindAction(name, key);
        }
        ImGui::SameLine();
        ImGui::TextDisabled("%s", SDL_GetScancodeName(static_cast<SDL_Scancode>(key)));
        ImGui::PopID();
    }

    static char newActionName[64] = "";
    static int newActionScancode = SDL_SCANCODE_UNKNOWN;
    ImGui::SeparatorText("Add Action");
    ImGui::InputText("Name", newActionName, IM_ARRAYSIZE(newActionName));
    ImGui::SameLine();
    ImGui::SetNextItemWidth(90.0f);
    ImGui::InputInt("Scancode", &newActionScancode);
    ImGui::SameLine();
    if (ImGui::Button("Add Action") && newActionName[0] != '\0')
    {
        inputSystem->BindAction(newActionName, newActionScancode);
        newActionName[0] = '\0';
        newActionScancode = SDL_SCANCODE_UNKNOWN;
    }

    ImGui::SeparatorText("Axes");
    for (const auto& [name, axis] : inputSystem->GetAxes())
    {
        ImGui::Text("%s: %.2f", name.c_str(), axis.value);
        for (const auto& binding : axis.bindings)
        {
            ImGui::BulletText("%s / %s", binding.positive.c_str(), binding.negative.c_str());
        }
    }

    static char axisName[64] = "";
    static char positiveAction[64] = "";
    static char negativeAction[64] = "";
    ImGui::InputText("Axis", axisName, IM_ARRAYSIZE(axisName));
    ImGui::SameLine();
    ImGui::InputText("Positive", positiveAction, IM_ARRAYSIZE(positiveAction));
    ImGui::SameLine();
    ImGui::InputText("Negative", negativeAction, IM_ARRAYSIZE(negativeAction));
    ImGui::SameLine();
    if (ImGui::Button("Add Axis") &&
        axisName[0] != '\0' &&
        positiveAction[0] != '\0' &&
        negativeAction[0] != '\0')
    {
        inputSystem->BindAxis(axisName, positiveAction, negativeAction);
        axisName[0] = '\0';
        positiveAction[0] = '\0';
        negativeAction[0] = '\0';
    }

    ImGui::Separator();
    if (ImGui::Button("Save Bindings"))
    {
        if (inputSystem->SaveBindings(bindingsPath.string()))
        {
            EditorConsole::Log("[Input] Saved bindings to " + bindingsPath.string());
        }
        else
        {
            EditorConsole::Error("[Input] Failed to save bindings to " + bindingsPath.string());
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Reload Bindings"))
    {
        if (inputSystem->LoadBindings(bindingsPath.string()))
        {
            EditorConsole::Log("[Input] Reloaded bindings from " + bindingsPath.string());
        }
        else
        {
            EditorConsole::Warn("[Input] No saved input bindings found at " + bindingsPath.string());
        }
    }

    ImGui::End();
}

void Editor::DrawInputDebug(InputSystem& input)
{
    if (!showInputDebug)
        return;

    ImGui::Begin("Input Debug", &showInputDebug);

    ImGui::Text("Actions:");
    ImGui::Separator();

    for (const auto& [name, action] : input.GetActions())
    {
        const char* stateStr = "None";

        switch (action.state)
        {
        case InputActionState::Pressed:  stateStr = "Pressed"; break;
        case InputActionState::Held:     stateStr = "Held";    break;
        case InputActionState::Released: stateStr = "Released"; break;
        default: break;
        }

        ImGui::Text("%s : %s", name.c_str(), stateStr);
    }

    ImGui::Separator();
    ImGui::Text("Mouse DX: %.2f", input.GetMouseDX());
    ImGui::Text("Mouse DY: %.2f", input.GetMouseDY());

    ImGui::End();
}
