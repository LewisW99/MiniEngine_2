#include "Editor.h"

#include "../Engine/EditorConsole.h"
#include "../Engine/ProjectContext.h"
#include "Editor/Managers/ProjectManager.h"
#include <imgui.h>
#include <algorithm>
#include <cctype>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>

namespace
{
    std::string MakeProfileId(std::string value)
    {
        std::string result;
        result.reserve(value.size());
        bool separator = false;
        for (const unsigned char character : value)
        {
            if (std::isalnum(character) != 0)
            {
                if (separator && !result.empty()) result.push_back('-');
                result.push_back(static_cast<char>(std::tolower(character)));
                separator = false;
            }
            else separator = true;
        }
        return result.empty() ? "custom-profile" : result;
    }

    const char* PipelineLabel(const RenderPipelineFamily pipeline)
    {
        return pipeline == RenderPipelineFamily::RetroForward ? "Retro Forward" : "Modern Forward";
    }
}

void Editor::DrawRenderProfilesPanel()
{
    if (!renderer || !ImGui::Begin("Render Profiles", &showRenderProfilesPanel))
    {
        ImGui::End();
        return;
    }

    static RenderProfileAsset draft;
    static std::string sourceProfileId;
    static char profileName[128]{};
    static char profileId[128]{};
    const RenderProfileAsset& active = renderer->GetActiveRenderProfile();
    if (sourceProfileId.empty())
    {
        draft = active;
        sourceProfileId = active.id;
        strncpy_s(profileName, draft.name.c_str(), _TRUNCATE);
        strncpy_s(profileId, draft.id.c_str(), _TRUNCATE);
    }

    ImGui::TextDisabled("Render style and machine quality are deliberately separate.");
    ImGui::SameLine();
    if (ImGui::Button("Reset from Active"))
    {
        draft = active;
        sourceProfileId = active.id;
        strncpy_s(profileName, draft.name.c_str(), _TRUNCATE);
        strncpy_s(profileId, draft.id.c_str(), _TRUNCATE);
    }

    ImGui::SeparatorText("Preset Library");
    const auto& presets = RenderProfileAsset::Presets();
    for (std::size_t index = 0; index < presets.size(); ++index)
    {
        const auto& preset = presets[index];
        ImGui::PushID(static_cast<int>(index));
        if (ImGui::Selectable(preset.name.c_str(), active.id == preset.id, 0, ImVec2(190.0f, 0.0f)))
        {
            draft = preset;
            sourceProfileId = preset.id;
            strncpy_s(profileName, draft.name.c_str(), _TRUNCATE);
            strncpy_s(profileId, draft.id.c_str(), _TRUNCATE);
            std::string error;
            if (!renderer->ApplyRenderProfile(preset, &error)) EditorConsole::Error("[RenderProfile] " + error);
        }
        ImGui::SameLine();
        ImGui::TextDisabled("%s | %s", PipelineLabel(preset.pipeline), preset.cost.c_str());
        ImGui::PopID();
    }

    ImGui::SeparatorText("Editable Copy");
    if (ImGui::InputText("Name", profileName, IM_ARRAYSIZE(profileName)))
    {
        draft.name = profileName;
        if (draft.id == sourceProfileId)
        {
            draft.id = MakeProfileId(draft.name);
            strncpy_s(profileId, draft.id.c_str(), _TRUNCATE);
        }
    }
    if (ImGui::InputText("Stable ID", profileId, IM_ARRAYSIZE(profileId))) draft.id = MakeProfileId(profileId);

    int pipeline = static_cast<int>(draft.pipeline);
    const char* pipelines[] = { "Modern Forward", "Retro Forward" };
    if (ImGui::Combo("Pipeline", &pipeline, pipelines, IM_ARRAYSIZE(pipelines)))
        draft.pipeline = static_cast<RenderPipelineFamily>(pipeline);
    int quality = static_cast<int>(draft.quality);
    const char* qualities[] = { "Low", "Balanced", "High", "Ultra" };
    if (ImGui::Combo("Quality Budget", &quality, qualities, IM_ARRAYSIZE(qualities)))
        draft.quality = static_cast<RenderQualityTier>(quality);
    int shading = static_cast<int>(draft.shading);
    const char* shadingModels[] = { "Metallic/Roughness PBR", "Vertex Lit", "Unlit" };
    if (ImGui::Combo("Shading", &shading, shadingModels, IM_ARRAYSIZE(shadingModels)))
        draft.shading = static_cast<RenderShadingModel>(shading);

    ImGui::DragFloat("Internal Resolution", &draft.internalResolutionScale, 0.05f, 0.25f, 2.0f, "%.2fx");
    ImGui::SliderInt("Light Limit", &draft.lightLimit, 0, 64);
    ImGui::SliderInt("Shadow Cascades", &draft.shadowCascades, 0, 4);
    ImGui::SliderInt("Shadow Resolution", &draft.shadowResolution, 0, 4096);
    ImGui::Checkbox("HDR", &draft.hdr);
    ImGui::SameLine(); ImGui::Checkbox("Post Processing", &draft.postProcessing);
    ImGui::SameLine(); ImGui::Checkbox("Fog", &draft.fog);
    const char* colorOutputs[] = { "sRGB", "Linear", "HDR10" };
    int colorOutputIndex = draft.colorOutput == "Linear" ? 1 : (draft.colorOutput == "HDR10" ? 2 : 0);
    if (ImGui::Combo("Colour Output", &colorOutputIndex, colorOutputs, IM_ARRAYSIZE(colorOutputs))) draft.colorOutput = colorOutputs[colorOutputIndex];
    ImGui::Checkbox("Allow Authoring Debug Overrides", &draft.allowDebugOverrides);
    ImGui::Checkbox("Mipmaps", &draft.mipmaps);
    ImGui::SameLine(); ImGui::Checkbox("Linear Filtering", &draft.linearFiltering);

    if (draft.pipeline == RenderPipelineFamily::ModernForward)
    {
        ImGui::TextWrapped("Modern profiles use the metallic/roughness material workflow: base colour, normal, metallic, roughness, AO, emission and opacity. Data maps are sampled in linear space; colour maps are sRGB.");
    }
    else
    {
        ImGui::SeparatorText("Retro Semantics");
        ImGui::DragInt("Internal Width", &draft.retroWidth, 1.0f, 64, 1920);
        ImGui::DragInt("Internal Height", &draft.retroHeight, 1.0f, 64, 1080);
        int upscale = static_cast<int>(draft.upscale);
        const char* upscaleModes[] = { "Stretch", "Integer Nearest", "Aspect Nearest" };
        if (ImGui::Combo("Upscale", &upscale, upscaleModes, IM_ARRAYSIZE(upscaleModes)))
            draft.upscale = static_cast<RenderUpscaleMode>(upscale);
        ImGui::SliderInt("Texture Resolution Limit", &draft.textureResolutionLimit, 32, 4096);
        ImGui::Checkbox("Vertex Snapping", &draft.vertexSnapping);
        if (draft.vertexSnapping) ImGui::SliderFloat("Snap Strength", &draft.vertexSnapStrength, 0.0f, 4.0f);
        ImGui::Checkbox("Affine UV Warp (Experimental)", &draft.affineWarpExperimental);
        ImGui::Checkbox("Colour Quantization", &draft.colorQuantization);
        if (draft.colorQuantization) ImGui::SliderInt("Colour Levels", &draft.colorLevels, 2, 256);
        ImGui::Checkbox("Ordered Dithering", &draft.orderedDithering);
        if (draft.orderedDithering)
        {
            const int matrix = static_cast<int>(draft.ditherMatrix);
            int matrixIndex = matrix == 2 ? 0 : (matrix == 8 ? 2 : 1);
            const char* matrices[] = { "2x2", "4x4", "8x8" };
            if (ImGui::Combo("Dither Matrix", &matrixIndex, matrices, IM_ARRAYSIZE(matrices)))
                draft.ditherMatrix = matrixIndex == 0 ? RenderDitherMatrix::Bayer2x2 : (matrixIndex == 2 ? RenderDitherMatrix::Bayer8x8 : RenderDitherMatrix::Bayer4x4);
        }
        ImGui::Checkbox("Distance Fog", &draft.distanceFog);
        ImGui::SameLine(); ImGui::Checkbox("Flat Shading", &draft.flatShading);
    }

    const RenderProfileValidation validation = draft.Validate();
    for (const auto& warning : validation.warnings)
    {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.72f, 0.22f, 1.0f));
        ImGui::TextWrapped("Warning: %s", warning.c_str());
        ImGui::PopStyleColor();
    }
    for (const auto& error : validation.errors)
    {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.3f, 0.3f, 1.0f));
        ImGui::TextWrapped("Error: %s", error.c_str());
        ImGui::PopStyleColor();
    }

    if (!validation.IsValid()) ImGui::BeginDisabled();
    if (ImGui::Button("Apply Draft", ImVec2(120.0f, 30.0f)))
    {
        std::string error;
        if (renderer->ApplyRenderProfile(draft, &error)) EditorConsole::Log("[RenderProfile] Applied " + draft.name);
        else EditorConsole::Error("[RenderProfile] " + error);
    }
    ImGui::SameLine();
    if (ImGui::Button("Save Copy to Project", ImVec2(175.0f, 30.0f)))
    {
        if (!ProjectManager::HasActiveProject())
        {
            EditorConsole::Error("[RenderProfile] Open a project before saving a profile copy.");
        }
        else
        {
            draft.id = MakeProfileId(draft.id);
            const std::filesystem::path directory = ProjectManager::GetActive().rootPath / "Assets" / "RenderProfiles";
            const std::filesystem::path output = directory / (draft.id + ".renderprofile");
            std::string error;
            if (draft.Save(output, error))
            {
                const std::string guid = "render-profile-" + draft.id + "-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
                std::ofstream metadata(output.string() + ".meta");
                if (metadata) metadata << nlohmann::json{{"guid", guid}, {"type", "RenderProfile"}, {"version", 1}}.dump(2) << '\n';
                RefreshAssetDatabase();
                sourceProfileId = draft.id;
                EditorConsole::Log("[RenderProfile] Saved " + ProjectContext::ToProjectRelativeString(output));
            }
            else EditorConsole::Error("[RenderProfile] " + error);
        }
    }
    if (!validation.IsValid()) ImGui::EndDisabled();

    ImGui::SeparatorText("Compatibility Inspector");
    const RenderProfileAsset& inspection = renderer->GetActiveRenderProfile();
    ImGui::Text("Active: %s", inspection.name.c_str());
    ImGui::TextDisabled("Texture budget: %d px | mipmaps %s | filtering %s", inspection.textureResolutionLimit,
        inspection.mipmaps ? "on" : "off", inspection.linearFiltering ? "linear" : "nearest");
    int oversizedTextures = 0;
    if (inspection.pipeline == RenderPipelineFamily::RetroForward)
    {
        for (const auto& asset : assetDB.GetAssets())
        {
            if (asset.type != AssetType::Texture || (asset.width <= inspection.textureResolutionLimit && asset.height <= inspection.textureResolutionLimit)) continue;
            ++oversizedTextures;
            ImGui::BulletText("%s: %dx%d exceeds %d", asset.path.c_str(), asset.width, asset.height, inspection.textureResolutionLimit);
        }
        if (oversizedTextures == 0) ImGui::TextDisabled("No imported textures exceed the active retro budget.");
        ImGui::TextWrapped("Oversized textures are warnings, not destructive imports. Source assets remain untouched so changing profile never loses data.");
    }
    else ImGui::TextDisabled("Modern PBR compatibility: all supported material fields are active.");

    if (ImGui::TreeNode("Profile Comparison And Cost"))
    {
        const auto differences = MiniEngine::RenderWorkflow::CompareProfiles(active, draft);
        if (differences.empty()) ImGui::TextDisabled("Draft matches the active profile.");
        for (const auto& difference : differences)
        {
            ImGui::Text("%s: %s -> %s", difference.setting.c_str(), difference.left.c_str(), difference.right.c_str());
            ImGui::TextDisabled("%s", difference.costHint.c_str());
        }
        ImGui::TreePop();
    }

    if (ImGui::TreeNode("Shader Reachability"))
    {
        static bool shippingReachability = true;
        ImGui::Checkbox("Shipping", &shippingReachability);
        std::vector<MaterialComponent> materials;
        if (entityMgr != nullptr && compMgr != nullptr)
        {
            for (EntityID id = 0; id < entityMgr->GetMaxEntities(); ++id)
            {
                const Entity entity = entityMgr->GetEntity(id);
                if (entityMgr->IsAlive(entity) && compMgr->HasComponent<MaterialComponent>(entity))
                    materials.push_back(compMgr->GetComponent<MaterialComponent>(entity));
            }
        }
        const auto reachability = MiniEngine::RenderWorkflow::ResolveShaderReachability(materials, active, {},
            shippingReachability ? MiniEngine::PackageRenderProfile::Shipping : MiniEngine::PackageRenderProfile::Development);
        ImGui::Text("Included %zu | stripped %zu", reachability.included.size(), reachability.stripped.size());
        for (const auto& shader : reachability.included) ImGui::BulletText("Keep %s", shader.c_str());
        for (const auto& shader : reachability.stripped) ImGui::BulletText("Strip %s", shader.c_str());
        for (const auto& diagnostic : reachability.diagnostics)
            ImGui::TextColored(ImVec4(1.0f, 0.72f, 0.22f, 1.0f), "%s", diagnostic.c_str());
        ImGui::TextDisabled("The same deterministic list is captured by Shipping package metadata.");
        ImGui::TreePop();
    }

    const char* debugLabels[] = { "Lit", "Overdraw", "Vertex Density", "Texture Resolution", "Colour Bands" };
    const Renderer::ViewMode debugModes[] = { Renderer::ViewMode::Lit, Renderer::ViewMode::OverdrawDebug,
        Renderer::ViewMode::VertexDensityDebug, Renderer::ViewMode::TextureResolutionDebug, Renderer::ViewMode::ColorBandDebug };
    if (!inspection.allowDebugOverrides) ImGui::BeginDisabled();
    for (int index = 0; index < IM_ARRAYSIZE(debugLabels); ++index)
    {
        if (index > 0) ImGui::SameLine();
        if (ImGui::SmallButton(debugLabels[index])) renderer->viewMode = debugModes[index];
    }
    if (!inspection.allowDebugOverrides) ImGui::EndDisabled();

    ImGui::End();
}
