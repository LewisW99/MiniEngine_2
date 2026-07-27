#include "EditorLayout.h"

#include <algorithm>
#include <fstream>

namespace
{
    const std::vector<EditorLayoutSpec> kPresets = {
        { EditorLayoutPreset::General, "General", 0.20f, 0.25f, 0.25f,
            { "Hierarchy" }, { "Scene", "Script Editor" }, { "Details", "Project Health" },
            { "Assets", "Console", "Importer Diagnostics" } },
        { EditorLayoutPreset::Scripting, "Scripting", 0.18f, 0.28f, 0.30f,
            { "Hierarchy", "Assets" }, { "Script Editor", "Scene" }, { "Script Docs", "Details" },
            { "Script Errors", "Console" } },
        { EditorLayoutPreset::VisualGraph, "Visual Graph", 0.18f, 0.24f, 0.28f,
            { "Hierarchy", "Assets" }, { "Visual Graph", "Scene" }, { "Details", "Script Docs" },
            { "Graph Diagnostics", "Console" } },
        { EditorLayoutPreset::Lighting, "Lighting", 0.18f, 0.28f, 0.26f,
            { "Hierarchy" }, { "Scene" }, { "Details", "Environment", "Post Processing" },
            { "Assets", "Console" } },
        { EditorLayoutPreset::Vfx, "VFX", 0.18f, 0.28f, 0.28f,
            { "Hierarchy", "Assets" }, { "Scene" }, { "Details" }, { "Console", "Profiler" } },
        { EditorLayoutPreset::Ui, "UI", 0.18f, 0.26f, 0.28f,
            { "Hierarchy", "Assets" }, { "Scene" }, { "Details" }, { "Console", "Script Errors" } },
        { EditorLayoutPreset::Profiling, "Profiling", 0.16f, 0.22f, 0.40f,
            { "Hierarchy" }, { "Scene" }, { "Details" }, { "Profiler", "Console", "Importer Diagnostics" } }
    };
}

const std::vector<EditorLayoutSpec>& EditorLayout::Presets()
{
    return kPresets;
}

const EditorLayoutSpec& EditorLayout::Describe(const EditorLayoutPreset preset)
{
    const auto found = std::find_if(kPresets.begin(), kPresets.end(),
        [preset](const EditorLayoutSpec& spec) { return spec.preset == preset; });
    return found == kPresets.end() ? kPresets.front() : *found;
}

const char* EditorLayout::Name(const EditorLayoutPreset preset)
{
    return Describe(preset).name.c_str();
}

bool EditorLayout::IsSafeViewport(
    const float x,
    const float y,
    const float width,
    const float height,
    const float displayWidth,
    const float displayHeight)
{
    if (width < 160.0f || height < 100.0f || displayWidth < 320.0f || displayHeight < 200.0f)
    {
        return false;
    }
    const float visibleX = std::min(x + width, displayWidth) - std::max(x, 0.0f);
    const float visibleY = std::min(y + height, displayHeight) - std::max(y, 0.0f);
    return visibleX >= 96.0f && visibleY >= 64.0f;
}

std::filesystem::path EditorLayout::ProjectIniPath(const std::filesystem::path& projectRoot)
{
    return projectRoot / ".miniengine" / "editor-layout.ini";
}

bool EditorLayout::ValidateOrQuarantine(const std::filesystem::path& iniPath)
{
    if (!std::filesystem::exists(iniPath))
    {
        return true;
    }

    std::ifstream file(iniPath, std::ios::binary);
    if (!file.is_open())
    {
        return false;
    }
    const std::string contents((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    file.close();
    const bool plausible = contents.size() <= 2 * 1024 * 1024 &&
        (contents.empty() || contents.find("[Window][") != std::string::npos);
    if (plausible)
    {
        return true;
    }

    std::error_code ec;
    const std::filesystem::path quarantined = iniPath.string() + ".invalid";
    std::filesystem::remove(quarantined, ec);
    ec.clear();
    std::filesystem::rename(iniPath, quarantined, ec);
    return false;
}
