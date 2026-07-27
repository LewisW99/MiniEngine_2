#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

enum class EditorLayoutPreset
{
    General,
    Scripting,
    VisualGraph,
    Lighting,
    Vfx,
    Ui,
    Profiling
};

struct EditorLayoutSpec
{
    EditorLayoutPreset preset = EditorLayoutPreset::General;
    std::string name;
    float leftRatio = 0.20f;
    float rightRatio = 0.25f;
    float bottomRatio = 0.25f;
    std::vector<std::string> leftPanels;
    std::vector<std::string> centrePanels;
    std::vector<std::string> rightPanels;
    std::vector<std::string> bottomPanels;
};

class EditorLayout
{
public:
    static const std::vector<EditorLayoutSpec>& Presets();
    static const EditorLayoutSpec& Describe(EditorLayoutPreset preset);
    static const char* Name(EditorLayoutPreset preset);
    static bool IsSafeViewport(float x, float y, float width, float height, float displayWidth, float displayHeight);
    static std::filesystem::path ProjectIniPath(const std::filesystem::path& projectRoot);
    static bool ValidateOrQuarantine(const std::filesystem::path& iniPath);
};
