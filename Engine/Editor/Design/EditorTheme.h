#pragma once

#include <array>
#include <cstddef>
#include <filesystem>
#include <string_view>

#include <imgui.h>

enum class EditorColorRole : std::size_t
{
    Workspace,
    Panel,
    Card,
    Border,
    Text,
    MutedText,
    Accent,
    AccentHovered,
    AccentActive,
    Selection,
    Success,
    Warning,
    Error,
    Info,
    Count
};

enum class EditorDensity
{
    Compact,
    Comfortable
};

struct EditorThemeSettings
{
    float dpiScale = 1.0f;
    EditorDensity density = EditorDensity::Compact;
    bool highContrast = false;
    bool reducedAnimation = false;
};

struct EditorSpacingTokens
{
    float xSmallGap = 2.0f;
    float smallGap = 4.0f;
    float mediumGap = 8.0f;
    float largeGap = 12.0f;
    float xLargeGap = 18.0f;
    float panelRounding = 5.0f;
    float cardRounding = 4.0f;
};

struct EditorTypographyScale
{
    float title = 1.35f;
    float section = 1.10f;
    float body = 1.0f;
    float code = 0.95f;
    float muted = 0.92f;
    float status = 0.88f;
};

class EditorTheme
{
public:
    static constexpr float MinimumDpiScale = 0.75f;
    static constexpr float MaximumDpiScale = 3.0f;

    static EditorThemeSettings Sanitize(EditorThemeSettings settings);
    static void Apply(const EditorThemeSettings& settings);
    static ImVec4 Color(EditorColorRole role);
    static const EditorSpacingTokens& Spacing();
    static const EditorTypographyScale& Typography();
    static const char* Icon(std::string_view semanticName);

    static bool Load(const std::filesystem::path& path, EditorThemeSettings& settings);
    static bool Save(const std::filesystem::path& path, const EditorThemeSettings& settings);

private:
    static std::array<ImVec4, static_cast<std::size_t>(EditorColorRole::Count)> s_Colors;
    static EditorSpacingTokens s_Spacing;
    static EditorTypographyScale s_Typography;
};
