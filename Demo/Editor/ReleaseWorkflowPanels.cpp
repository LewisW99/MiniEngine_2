#define WIN32_LEAN_AND_MEAN
#include "../Editor.h"

#include "Managers/ProjectManager.h"
#include "../../Engine/Core/PathEncoding.h"
#include "../../Engine/Packaging/SecurePath.h"
#include "../../Engine/SceneSerializer.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <windows.h>
#include <shellapi.h>

namespace
{
    const char* PlayStateName(const MiniEngine::PlaySessionState state)
    {
        switch (state)
        {
        case MiniEngine::PlaySessionState::Playing: return "Playing";
        case MiniEngine::PlaySessionState::Paused: return "Paused";
        case MiniEngine::PlaySessionState::Stepping: return "Stepping";
        case MiniEngine::PlaySessionState::Stopping: return "Stopping";
        case MiniEngine::PlaySessionState::Recovering: return "Recovering";
        default: return "Edit";
        }
    }

    const char* DiffKindName(const MiniEngine::PackageDiffKind kind)
    {
        switch (kind)
        {
        case MiniEngine::PackageDiffKind::Added: return "Added";
        case MiniEngine::PackageDiffKind::Removed: return "Removed";
        case MiniEngine::PackageDiffKind::Changed: return "Changed";
        default: return "Unchanged";
        }
    }

    std::string CompactJson(const nlohmann::json& value)
    {
        if (value.is_discarded()) return "<removed>";
        std::string text = value.dump();
        if (text.size() > 90) text.resize(87), text += "...";
        return text;
    }

    std::filesystem::path FindEngineCommandRoot()
    {
        wchar_t modulePath[32768]{};
        const DWORD length = GetModuleFileNameW(nullptr, modulePath, static_cast<DWORD>(std::size(modulePath)));
        std::filesystem::path candidate = length > 0 ? std::filesystem::path(modulePath).parent_path() : std::filesystem::current_path();
        for (int depth = 0; depth < 8; ++depth)
        {
            if (std::filesystem::exists(candidate / "MiniEngine.sln")) return candidate;
            if (candidate == candidate.parent_path()) break;
            candidate = candidate.parent_path();
        }
        return std::filesystem::current_path();
    }
}

float Editor::ResolvePlaySimulationDelta(const float frameDeltaSeconds)
{
    return playModeWorkflow.ResolveSimulationDelta(frameDeltaSeconds);
}

bool Editor::ArePlayEventsPaused() const
{
    return playModeWorkflow.EventsPaused();
}

void Editor::RecordPlayInput(
    const std::uint64_t tick,
    const std::string& name,
    const nlohmann::json& value)
{
    if (engineMode != EngineMode::Play) return;
    (void)playModeWorkflow.RecordReplayEvent({ tick, "input", name, value });
}

void Editor::DrawPlayModePanel()
{
    bool open = panelRegistry.IsOpen("play-mode");
    ImGui::SetNextWindowSize(ImVec2(760.0f, 540.0f), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Play Mode & Replay", &open))
    {
        ImGui::End();
        panelRegistry.SetOpen("play-mode", open);
        return;
    }
    panelRegistry.SetOpen("play-mode", open);

    const auto state = playModeWorkflow.State();
    ImGui::Text("State: %s", PlayStateName(state));
    ImGui::SameLine();
    ImGui::TextDisabled("| Edit/runtime isolation uses .mini/play");

    if (state == MiniEngine::PlaySessionState::Recovering && pendingRecoveryOffer.has_value() &&
        ProjectManager::HasActiveProject())
    {
        ImGui::SeparatorText("Recovery offer");
        ImGui::TextWrapped("An autosave is available from %s (%s). Opening it changes only the in-memory editor scene; the project scene is not overwritten.",
            pendingRecoveryOffer->createdUtc.c_str(), pendingRecoveryOffer->reason.c_str());
        if (ImGui::Button("Open recovered copy"))
        {
            const auto resolved = SecurePath::ResolveContained(
                ProjectManager::GetActive().rootPath, pendingRecoveryOffer->snapshotPath, true);
            if (resolved)
            {
                entityMgr->Clear();
                compMgr->Clear();
                meta.Clear();
                SceneSerializer::Load(resolved.Value().string(), *entityMgr, *compMgr, meta);
                EnsureDefaultDirectionalLight();
                CommitSceneEdit("Opened recovered autosave");
                sceneDirty = true;
                statusText = "Recovered copy opened; Save Scene to replace the project scene";
            }
            else statusText = resolved.Error().message;
            pendingRecoveryOffer.reset();
            playModeWorkflow.CompleteRecovery();
            statusTimer = 4.0f;
        }
        ImGui::SameLine();
        if (ImGui::Button("Keep project scene"))
        {
            pendingRecoveryOffer.reset();
            playModeWorkflow.CompleteRecovery();
        }
        ImGui::Separator();
    }

    if (state == MiniEngine::PlaySessionState::Playing)
    {
        if (ImGui::Button("Pause")) playModeWorkflow.Pause();
    }
    else if (state == MiniEngine::PlaySessionState::Paused ||
        state == MiniEngine::PlaySessionState::Stepping)
    {
        if (ImGui::Button("Resume")) playModeWorkflow.Resume();
        ImGui::SameLine();
        if (ImGui::Button("Step Frame"))
            playModeWorkflow.RequestStep(MiniEngine::PlayStepKind::Frame);
        ImGui::SameLine();
        if (ImGui::Button("Step Fixed 1/60"))
            playModeWorkflow.RequestStep(MiniEngine::PlayStepKind::Fixed);
    }

    if (state == MiniEngine::PlaySessionState::Playing ||
        state == MiniEngine::PlaySessionState::Paused ||
        state == MiniEngine::PlaySessionState::Stepping)
    {
        float timeScale = playModeWorkflow.TimeScale();
        if (ImGui::SliderFloat("Timescale", &timeScale, 0.05f, 4.0f, "%.2fx"))
            playModeWorkflow.SetTimeScale(timeScale);
        bool eventsPaused = playModeWorkflow.EventsPaused();
        if (ImGui::Checkbox("Pause input/event delivery", &eventsPaused))
            playModeWorkflow.SetEventsPaused(eventsPaused);

        static const char* policies[]{ "Discard", "Keep runtime snapshot", "Apply selected" };
        int selectedPolicy = static_cast<int>(playChangePolicy);
        if (ImGui::Combo("When stopping", &selectedPolicy, policies, IM_ARRAYSIZE(policies)))
            playChangePolicy = static_cast<MiniEngine::PlayChangePolicy>(selectedPolicy);
        if (ImGui::Button("Stop and preview changes"))
            ExitPlayMode();

        ImGui::SameLine();
        if (ImGui::Button("Save replay") && ProjectManager::HasActiveProject())
        {
            const auto result = playModeWorkflow.BuildReplay().SaveProjectRelative(
                ProjectManager::GetActive().rootPath, ".mini/replays/last.mereplay");
            statusText = result ? "Saved .mini/replays/last.mereplay" : result.Error().message;
            statusTimer = 3.0f;
        }
    }

    if (state == MiniEngine::PlaySessionState::Stopping)
    {
        ImGui::SeparatorText("Play-change diff");
        ImGui::TextWrapped(
            "Choose changes explicitly. Prefab-owned fields and changes from another "
            "project/scene are blocked rather than applied silently.");
        const auto& changes = playModeWorkflow.Changes();
        if (changes.empty()) ImGui::TextDisabled("No runtime scene changes detected.");
        if (ImGui::BeginTable("PlayChanges", 4,
            ImGuiTableFlags_RowBg | ImGuiTableFlags_Borders | ImGuiTableFlags_ScrollY,
            ImVec2(0.0f, 230.0f)))
        {
            ImGui::TableSetupColumn("Apply", ImGuiTableColumnFlags_WidthFixed, 55.0f);
            ImGui::TableSetupColumn("Field");
            ImGui::TableSetupColumn("Before");
            ImGui::TableSetupColumn("After");
            ImGui::TableHeadersRow();
            for (std::size_t index = 0; index < changes.size(); ++index)
            {
                const auto& change = changes[index];
                ImGui::PushID(static_cast<int>(index));
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                bool selected = change.selected;
                if (change.crossesPrefabBoundary) ImGui::BeginDisabled();
                if (ImGui::Checkbox("##selected", &selected))
                    playModeWorkflow.SetChangeSelected(index, selected);
                if (change.crossesPrefabBoundary) ImGui::EndDisabled();
                ImGui::TableNextColumn();
                ImGui::TextWrapped("%s%s", change.jsonPointer.c_str(),
                    change.crossesPrefabBoundary ? " [prefab-owned]" : "");
                ImGui::TableNextColumn();
                ImGui::TextWrapped("%s", CompactJson(change.before).c_str());
                ImGui::TableNextColumn();
                ImGui::TextWrapped("%s", CompactJson(change.after).c_str());
                ImGui::PopID();
            }
            ImGui::EndTable();
        }
        if (ImGui::Button("Discard changes")) FinalizePlayModeStop(MiniEngine::PlayChangePolicy::Discard);
        ImGui::SameLine();
        if (ImGui::Button("Keep snapshot")) FinalizePlayModeStop(MiniEngine::PlayChangePolicy::KeepSnapshot);
        ImGui::SameLine();
        if (ImGui::Button("Apply selected")) FinalizePlayModeStop(MiniEngine::PlayChangePolicy::ApplySelected);
    }

    ImGui::SeparatorText("Entity/component timeline");
    const auto& timeline = playModeWorkflow.Timeline();
    if (timeline.empty())
        ImGui::TextDisabled("Changes recorded during play appear here with CPU-zone and script locations.");
    for (const auto& event : timeline)
        ImGui::BulletText("#%llu %s / %s: %s | zone %s | %s:%d",
            static_cast<unsigned long long>(event.sequence), event.entity.c_str(),
            event.component.c_str(), event.description.c_str(), event.cpuZone.c_str(),
            event.scriptPath.c_str(), event.scriptLine);
    ImGui::End();
}

void Editor::DrawLearningHelpPanel()
{
    bool open = panelRegistry.IsOpen("learning-help");
    ImGui::SetNextWindowSize(ImVec2(680.0f, 560.0f), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Learning & Context Help", &open))
    {
        ImGui::End();
        panelRegistry.SetOpen("learning-help", open);
        return;
    }
    panelRegistry.SetOpen("learning-help", open);
    static char query[128]{};
    static bool requestFocus = true;
    if (requestFocus)
    {
        ImGui::SetKeyboardFocusHere();
        requestFocus = false;
    }
    ImGui::InputTextWithHint("##help-search", "Search actions, problems, and workflows...",
        query, IM_ARRAYSIZE(query));
    const auto results = MiniEngine::ProjectCreationWorkflow::SearchHelp(query);
    for (const auto& result : results)
    {
        ImGui::PushID(result.id.c_str());
        ImGui::TextUnformatted(result.title.c_str());
        ImGui::TextDisabled("%s", result.summary.c_str());
        if (ImGui::Button("Show me"))
        {
            if (!commandRegistry.Execute(result.commandId))
                statusText = "Help command is unavailable: " + result.commandId;
        }
        ImGui::SameLine();
        ImGui::TextDisabled("%s", result.commandId.c_str());
        ImGui::Separator();
        ImGui::PopID();
    }

    ImGui::SeparatorText("Starter templates");
    if (ImGui::BeginTable("LearningTemplates", 3,
        ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV))
    {
        ImGui::TableSetupColumn("Template");
        ImGui::TableSetupColumn("Purpose");
        ImGui::TableSetupColumn("Version", ImGuiTableColumnFlags_WidthFixed, 62.0f);
        ImGui::TableHeadersRow();
        for (const auto& descriptor : MiniEngine::ProjectCreationWorkflow::Templates())
        {
            ImGui::TableNextRow();
            ImGui::TableNextColumn(); ImGui::TextUnformatted(descriptor.name.c_str());
            ImGui::TableNextColumn(); ImGui::TextWrapped("%s", descriptor.description.c_str());
            ImGui::TableNextColumn(); ImGui::Text("%d", descriptor.version);
        }
        ImGui::EndTable();
    }
    ImGui::End();
}

void Editor::DrawReleaseManagerPanel()
{
    bool open = panelRegistry.IsOpen("release-manager");
    ImGui::SetNextWindowSize(ImVec2(820.0f, 640.0f), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Release Manager", &open))
    {
        ImGui::End();
        panelRegistry.SetOpen("release-manager", open);
        return;
    }
    panelRegistry.SetOpen("release-manager", open);
    if (!ProjectManager::HasActiveProject())
    {
        ImGui::TextDisabled("Open a project to inspect package composition.");
        ImGui::End();
        return;
    }

    const Project& project = ProjectManager::GetActive();
    const auto profile = project.buildProfile.profile == BuildProfile::Release
        ? MiniEngine::ReleaseBuildProfile::Shipping
        : MiniEngine::ReleaseBuildProfile::Development;
    const auto policy = MiniEngine::ReleaseManagerWorkflow::Policy(profile);
    ImGui::Text("Build Profile: %s",
        profile == MiniEngine::ReleaseBuildProfile::Shipping ? "Shipping" : "Development");
    ImGui::TextWrapped("%s", policy.description.c_str());

    const std::filesystem::path manifestPath =
        project.buildOutputPath / "Config" / "package_manifest.json";
    const auto loaded = PackageManifest::Load(manifestPath);
    if (!loaded)
    {
        ImGui::SeparatorText("Package preflight");
        ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f),
            "No current package manifest: %s", loaded.Error().message.c_str());
        if (ImGui::Button("Open Build Settings")) showBuildSettingsPanel = true;
        ImGui::End();
        return;
    }

    const PackageManifest& manifest = loaded.Value();
    const auto update = MiniEngine::ReleaseManagerWorkflow::InspectUpdateChannel(
        project.rootPath, "Config/update_manifest.json");
    const bool signaturePolicyValid =
        profile == MiniEngine::ReleaseBuildProfile::Development ||
        (update && update.Value().signatureValid);
    const auto dependencyIssues = assetWorkflow.ValidateDependencies();
    std::vector<std::string> dependencyErrors;
    dependencyErrors.reserve(dependencyIssues.size());
    for (const auto& issue : dependencyIssues) dependencyErrors.push_back(issue.message);
    const auto issues = MiniEngine::ReleaseManagerWorkflow::Preflight(
        manifest, profile, dependencyIssues.empty(), dependencyErrors, signaturePolicyValid);
    ImGui::SeparatorText("Package preflight");
    for (const auto& issue : issues)
    {
        const ImVec4 color = issue.severity == MiniEngine::PackageIssueSeverity::Error
            ? ImVec4(1.0f, 0.4f, 0.3f, 1.0f)
            : issue.severity == MiniEngine::PackageIssueSeverity::Warning
                ? ImVec4(1.0f, 0.75f, 0.25f, 1.0f)
                : ImVec4(0.45f, 0.9f, 0.55f, 1.0f);
        ImGui::TextColored(color, "%s", issue.message.c_str());
        if (!issue.logicalPath.empty())
        {
            ImGui::SameLine();
            ImGui::TextDisabled("%s", issue.logicalPath.c_str());
        }
    }

    ImGui::SeparatorText("Package contents / why included");
    ImGui::Text("Build ID: %s | files: %zu", manifest.buildId.c_str(), manifest.files.size());
    if (ImGui::BeginTable("PackageContents", 4,
        ImGuiTableFlags_RowBg | ImGuiTableFlags_Borders | ImGuiTableFlags_ScrollY,
        ImVec2(0.0f, 180.0f)))
    {
        ImGui::TableSetupColumn("Path");
        ImGui::TableSetupColumn("Role");
        ImGui::TableSetupColumn("Bytes");
        ImGui::TableSetupColumn("Reason");
        ImGui::TableHeadersRow();
        ImGuiListClipper clipper;
        clipper.Begin(static_cast<int>(manifest.files.size()));
        while (clipper.Step())
        {
            for (int index = clipper.DisplayStart; index < clipper.DisplayEnd; ++index)
            {
                const auto& file = manifest.files[static_cast<std::size_t>(index)];
                const auto explanation = MiniEngine::ReleaseManagerWorkflow::Explain(
                    file.path, manifest, profile);
                ImGui::TableNextRow();
                ImGui::TableNextColumn(); ImGui::TextWrapped("%s", file.path.c_str());
                ImGui::TableNextColumn(); ImGui::TextUnformatted(file.role.c_str());
                ImGui::TableNextColumn(); ImGui::Text("%llu", static_cast<unsigned long long>(file.bytes));
                ImGui::TableNextColumn(); ImGui::TextWrapped("%s", explanation.reason.c_str());
            }
        }
        ImGui::EndTable();
    }

    ImGui::SeparatorText("Project files / why excluded");
    const auto& projectAssets = assetDB.GetAssets();
    if (ImGui::BeginTable("PackageExclusions", 3,
        ImGuiTableFlags_RowBg | ImGuiTableFlags_Borders | ImGuiTableFlags_ScrollY,
        ImVec2(0.0f, 130.0f)))
    {
        ImGui::TableSetupColumn("Project path");
        ImGui::TableSetupColumn("State", ImGuiTableColumnFlags_WidthFixed, 80.0f);
        ImGui::TableSetupColumn("Reason");
        ImGui::TableHeadersRow();
        ImGuiListClipper assetClipper;
        assetClipper.Begin(static_cast<int>(projectAssets.size()));
        while (assetClipper.Step())
        {
            for (int index = assetClipper.DisplayStart; index < assetClipper.DisplayEnd; ++index)
            {
                const auto& asset = projectAssets[static_cast<std::size_t>(index)];
                const auto explanation = MiniEngine::ReleaseManagerWorkflow::Explain(asset.path, manifest, profile);
                ImGui::TableNextRow();
                ImGui::TableNextColumn(); ImGui::TextWrapped("%s", asset.path.c_str());
                ImGui::TableNextColumn(); ImGui::TextUnformatted(explanation.included ? "Included" : "Excluded");
                ImGui::TableNextColumn(); ImGui::TextWrapped("%s", explanation.reason.c_str());
            }
        }
        ImGui::EndTable();
    }

    static std::optional<PackageManifest> baseline;
    if (ImGui::Button("Set package diff baseline")) baseline = manifest;
    if (baseline.has_value())
    {
        const auto diff = MiniEngine::ReleaseManagerWorkflow::Diff(*baseline, manifest);
        ImGui::SameLine();
        ImGui::Text("delta %+lld bytes | DLL %zu | shader %zu | cooked %zu",
            static_cast<long long>(diff.byteDelta), diff.dllChanges,
            diff.shaderChanges, diff.cookedAssetChanges);
        for (const auto& file : diff.files)
        {
            if (file.kind != MiniEngine::PackageDiffKind::Unchanged)
                ImGui::BulletText("%s: %s (%llu -> %llu bytes)",
                    DiffKindName(file.kind), file.path.c_str(),
                    static_cast<unsigned long long>(file.beforeBytes),
                    static_cast<unsigned long long>(file.afterBytes));
        }
    }

    const auto symbols = MiniEngine::ReleaseManagerWorkflow::InspectSymbols(
        project.rootPath, manifest);
    ImGui::SeparatorText("Symbols / updates / rollback");
    ImGui::Text("Symbols: %s", symbols.detail.c_str());
    if (update)
    {
        ImGui::Text("Channel %s | signature %s | retained %zu | rollbacks %zu",
            update.Value().channel.c_str(),
            update.Value().signatureValid ? "valid" : "invalid",
            update.Value().retainedVersions.size(),
            update.Value().rollbackHistory.size());
    }
    else
    {
        ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.25f, 1.0f),
            "Update channel: %s", update.Error().message.c_str());
    }

    std::error_code relativeError;
    const std::string projectRelative = std::filesystem::relative(
        project.projectFile, FindEngineCommandRoot(), relativeError).generic_string();
    const auto commands = MiniEngine::ReleaseManagerWorkflow::Commands(
        relativeError ? project.projectFile.filename().generic_string() : projectRelative, profile);
    ImGui::SeparatorText("Reproducible command");
    ImGui::TextDisabled("Run from the MiniEngine root (or use the CI command in a checkout):");
    ImGui::TextWrapped("%s", commands.localCommand.c_str());
    if (ImGui::Button("Copy local command")) ImGui::SetClipboardText(commands.localCommand.c_str());
    ImGui::SameLine();
    if (ImGui::Button("Copy CI command")) ImGui::SetClipboardText(commands.ciCommand.c_str());

    if (ImGui::Button("Stage and launch external smoke"))
    {
        const auto plan = MiniEngine::ReleaseManagerWorkflow::PrepareExternalSmoke(
            project.buildOutputPath,
            std::filesystem::temp_directory_path() / "MiniEngineExternalSmoke",
            manifest);
        if (plan)
        {
            const HINSTANCE launched = ShellExecuteW(
                nullptr, L"open", plan.Value().executable.c_str(), nullptr,
                plan.Value().externalPackage.c_str(), SW_SHOWNORMAL);
            statusText = reinterpret_cast<std::intptr_t>(launched) > 32
                ? "External package smoke launched"
                : "External package was staged but launch failed";
        }
        else
        {
            statusText = plan.Error().message;
        }
        statusTimer = 4.0f;
    }
    ImGui::End();
}
