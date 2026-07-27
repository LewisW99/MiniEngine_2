#include "EditorTheme.h"

#include <algorithm>
#include <fstream>
#include <unordered_map>

#include <nlohmann/json.hpp>

std::array<ImVec4, static_cast<std::size_t>(EditorColorRole::Count)> EditorTheme::s_Colors{};
EditorSpacingTokens EditorTheme::s_Spacing{};
EditorTypographyScale EditorTheme::s_Typography{};

namespace
{
    using json = nlohmann::json;

    ImVec4 WithContrast(const ImVec4& normal, const ImVec4& contrast, const bool enabled)
    {
        return enabled ? contrast : normal;
    }
}

EditorThemeSettings EditorTheme::Sanitize(EditorThemeSettings settings)
{
    settings.dpiScale = std::clamp(settings.dpiScale, MinimumDpiScale, MaximumDpiScale);
    return settings;
}

void EditorTheme::Apply(const EditorThemeSettings& requested)
{
    const EditorThemeSettings settings = Sanitize(requested);
    const float density = settings.density == EditorDensity::Comfortable ? 1.25f : 1.0f;
    const float scale = settings.dpiScale * density;

    s_Spacing = {
        2.0f * scale,
        4.0f * scale,
        8.0f * scale,
        12.0f * scale,
        18.0f * scale,
        5.0f * settings.dpiScale,
        4.0f * settings.dpiScale
    };

    s_Colors[static_cast<std::size_t>(EditorColorRole::Workspace)] =
        WithContrast({ 0.045f, 0.052f, 0.066f, 1.0f }, { 0.015f, 0.018f, 0.024f, 1.0f }, settings.highContrast);
    s_Colors[static_cast<std::size_t>(EditorColorRole::Panel)] =
        WithContrast({ 0.070f, 0.080f, 0.100f, 1.0f }, { 0.035f, 0.042f, 0.055f, 1.0f }, settings.highContrast);
    s_Colors[static_cast<std::size_t>(EditorColorRole::Card)] =
        WithContrast({ 0.095f, 0.108f, 0.135f, 1.0f }, { 0.065f, 0.075f, 0.095f, 1.0f }, settings.highContrast);
    s_Colors[static_cast<std::size_t>(EditorColorRole::Border)] =
        WithContrast({ 0.185f, 0.215f, 0.270f, 1.0f }, { 0.42f, 0.47f, 0.58f, 1.0f }, settings.highContrast);
    s_Colors[static_cast<std::size_t>(EditorColorRole::Text)] = { 0.91f, 0.93f, 0.97f, 1.0f };
    s_Colors[static_cast<std::size_t>(EditorColorRole::MutedText)] =
        WithContrast({ 0.56f, 0.61f, 0.70f, 1.0f }, { 0.70f, 0.74f, 0.82f, 1.0f }, settings.highContrast);
    s_Colors[static_cast<std::size_t>(EditorColorRole::Accent)] = { 0.20f, 0.55f, 0.96f, 1.0f };
    s_Colors[static_cast<std::size_t>(EditorColorRole::AccentHovered)] = { 0.29f, 0.64f, 1.0f, 1.0f };
    s_Colors[static_cast<std::size_t>(EditorColorRole::AccentActive)] = { 0.15f, 0.43f, 0.82f, 1.0f };
    s_Colors[static_cast<std::size_t>(EditorColorRole::Selection)] = { 0.16f, 0.38f, 0.68f, 0.82f };
    s_Colors[static_cast<std::size_t>(EditorColorRole::Success)] = { 0.29f, 0.82f, 0.48f, 1.0f };
    s_Colors[static_cast<std::size_t>(EditorColorRole::Warning)] = { 1.0f, 0.72f, 0.24f, 1.0f };
    s_Colors[static_cast<std::size_t>(EditorColorRole::Error)] = { 1.0f, 0.34f, 0.38f, 1.0f };
    s_Colors[static_cast<std::size_t>(EditorColorRole::Info)] = { 0.40f, 0.70f, 1.0f, 1.0f };

    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowPadding = { s_Spacing.mediumGap, s_Spacing.mediumGap };
    style.FramePadding = { s_Spacing.mediumGap, s_Spacing.smallGap };
    style.CellPadding = { s_Spacing.mediumGap, s_Spacing.smallGap };
    style.ItemSpacing = { s_Spacing.mediumGap, s_Spacing.smallGap };
    style.ItemInnerSpacing = { s_Spacing.smallGap, s_Spacing.smallGap };
    style.ScrollbarSize = 13.0f * settings.dpiScale;
    style.GrabMinSize = 10.0f * settings.dpiScale;
    style.WindowRounding = s_Spacing.panelRounding;
    style.ChildRounding = s_Spacing.cardRounding;
    style.FrameRounding = 3.0f * settings.dpiScale;
    style.PopupRounding = s_Spacing.cardRounding;
    style.ScrollbarRounding = 6.0f * settings.dpiScale;
    style.GrabRounding = 3.0f * settings.dpiScale;
    style.TabRounding = 4.0f * settings.dpiScale;
    style.WindowBorderSize = settings.highContrast ? 1.5f : 1.0f;
    style.ChildBorderSize = 1.0f;
    style.FrameBorderSize = settings.highContrast ? 1.0f : 0.0f;

    ImVec4* colors = style.Colors;
    colors[ImGuiCol_Text] = Color(EditorColorRole::Text);
    colors[ImGuiCol_TextDisabled] = Color(EditorColorRole::MutedText);
    colors[ImGuiCol_WindowBg] = Color(EditorColorRole::Workspace);
    colors[ImGuiCol_ChildBg] = Color(EditorColorRole::Panel);
    colors[ImGuiCol_PopupBg] = Color(EditorColorRole::Panel);
    colors[ImGuiCol_Border] = Color(EditorColorRole::Border);
    colors[ImGuiCol_FrameBg] = Color(EditorColorRole::Card);
    colors[ImGuiCol_FrameBgHovered] = { 0.13f, 0.16f, 0.21f, 1.0f };
    colors[ImGuiCol_FrameBgActive] = { 0.16f, 0.20f, 0.27f, 1.0f };
    colors[ImGuiCol_TitleBg] = Color(EditorColorRole::Panel);
    colors[ImGuiCol_TitleBgActive] = Color(EditorColorRole::Card);
    colors[ImGuiCol_MenuBarBg] = Color(EditorColorRole::Panel);
    colors[ImGuiCol_Header] = Color(EditorColorRole::Selection);
    colors[ImGuiCol_HeaderHovered] = { 0.20f, 0.47f, 0.80f, 0.90f };
    colors[ImGuiCol_HeaderActive] = Color(EditorColorRole::AccentActive);
    colors[ImGuiCol_Button] = Color(EditorColorRole::Accent);
    colors[ImGuiCol_ButtonHovered] = Color(EditorColorRole::AccentHovered);
    colors[ImGuiCol_ButtonActive] = Color(EditorColorRole::AccentActive);
    colors[ImGuiCol_CheckMark] = Color(EditorColorRole::AccentHovered);
    colors[ImGuiCol_SliderGrab] = Color(EditorColorRole::Accent);
    colors[ImGuiCol_SliderGrabActive] = Color(EditorColorRole::AccentHovered);
    colors[ImGuiCol_Tab] = Color(EditorColorRole::Panel);
    colors[ImGuiCol_TabHovered] = Color(EditorColorRole::AccentHovered);
    colors[ImGuiCol_TabActive] = Color(EditorColorRole::Selection);
    colors[ImGuiCol_DockingPreview] = Color(EditorColorRole::Accent);
    colors[ImGuiCol_NavHighlight] = Color(EditorColorRole::AccentHovered);
    colors[ImGuiCol_ModalWindowDimBg] = { 0.01f, 0.015f, 0.025f, 0.78f };
}

ImVec4 EditorTheme::Color(const EditorColorRole role)
{
    return s_Colors[static_cast<std::size_t>(role)];
}

const EditorSpacingTokens& EditorTheme::Spacing()
{
    return s_Spacing;
}

const EditorTypographyScale& EditorTheme::Typography()
{
    return s_Typography;
}

const char* EditorTheme::Icon(const std::string_view semanticName)
{
    static const std::unordered_map<std::string_view, const char*> icons = {
        { "select", "[S]" }, { "move", "[W]" }, { "rotate", "[E]" }, { "scale", "[R]" },
        { "play", ">" }, { "pause", "||" }, { "step", ">|" }, { "save", "[+]" },
        { "search", "?" }, { "warning", "!" }, { "error", "x" }, { "locked", "#" },
        { "visible", "o" }, { "hidden", "-" }, { "prefab", "P" }, { "asset", "A" }
    };
    const auto found = icons.find(semanticName);
    return found == icons.end() ? "?" : found->second;
}

bool EditorTheme::Load(const std::filesystem::path& path, EditorThemeSettings& settings)
{
    std::ifstream file(path);
    if (!file.is_open())
    {
        return false;
    }

    const json root = json::parse(file, nullptr, false);
    if (root.is_discarded() || !root.is_object())
    {
        return false;
    }

    settings.dpiScale = root.value("dpiScale", settings.dpiScale);
    settings.density = root.value("density", std::string("Compact")) == "Comfortable"
        ? EditorDensity::Comfortable
        : EditorDensity::Compact;
    settings.highContrast = root.value("highContrast", settings.highContrast);
    settings.reducedAnimation = root.value("reducedAnimation", settings.reducedAnimation);
    settings = Sanitize(settings);
    return true;
}

bool EditorTheme::Save(const std::filesystem::path& path, const EditorThemeSettings& requested)
{
    const EditorThemeSettings settings = Sanitize(requested);
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    std::ofstream file(path);
    if (!file.is_open())
    {
        return false;
    }
    file << json{
        { "format", "MiniEngineEditorPreferences" },
        { "version", 1 },
        { "dpiScale", settings.dpiScale },
        { "density", settings.density == EditorDensity::Comfortable ? "Comfortable" : "Compact" },
        { "highContrast", settings.highContrast },
        { "reducedAnimation", settings.reducedAnimation }
    }.dump(2);
    return file.good();
}
