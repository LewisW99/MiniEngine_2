#pragma once
#include <string>
#include <filesystem>
#include <vector>

struct ProjectSceneInfo
{
    std::string id;
    std::string name;
    std::filesystem::path path;
};

struct BuildSceneInfo
{
    std::string sceneId;
    int buildIndex = 0;
    bool included = false;
};

enum class BuildProfile
{
    DebugGame = 0,
    Development = 1,
    Release = 2
};

struct BuildProfileSettings
{
    BuildProfile profile = BuildProfile::Development;
    int windowWidth = 1280;
    int windowHeight = 720;
    bool fullscreen = false;
    std::string renderProfile{ "modern-balanced" };
    bool copyAssets = true;
    bool copyScripts = true;
    bool includeDebugConsole = true;
    bool cookReferencedOnly = true;
    std::vector<std::string> explicitLooseAssets;
};

struct ProjectCreateOptions
{
    std::string initialSceneName{ "Main" };
    std::string templateId{ "blank-3d" };
    bool onboardingEnabled = false;
};

struct Project
{
    std::string name;
    std::string runtimeIdentifier;
    std::filesystem::path rootPath;
    std::filesystem::path projectFile;
    std::filesystem::path assetPath;
    std::filesystem::path sceneDirectory;
    std::filesystem::path scenePath;
    std::filesystem::path startupScenePath;
    std::filesystem::path configPath;
    std::filesystem::path buildOutputPath;
    std::string templateId{ "blank-3d" };
    bool onboardingEnabled = false;
    std::string startupSceneId;
    std::vector<ProjectSceneInfo> scenes;
    std::vector<BuildSceneInfo> buildScenes;
    BuildProfileSettings buildProfile;
};

class ProjectManager
{
public:
    static void Create(const std::filesystem::path& rootPath, const ProjectCreateOptions& options = {});
    static bool Load(const std::filesystem::path& rootPath);
    static void LoadRuntimeLayout(
        const std::string& projectName,
        const std::filesystem::path& runtimeRoot,
        const std::filesystem::path& assetDir,
        const std::filesystem::path& startupScene,
        const std::filesystem::path& configPath);

    static bool HasActiveProject();
    static const Project& GetActive();
    static const std::vector<ProjectSceneInfo>& GetScenes();
    static const std::vector<BuildSceneInfo>& GetBuildScenes();
    static bool CreateScene(const std::string& sceneName, std::filesystem::path* createdScenePath = nullptr);
    static bool OpenScene(const std::filesystem::path& scenePath);
    static void SetStartupScene(const std::filesystem::path& scenePath);
    static void UpdateBuildSettings(const std::filesystem::path& buildOutputPath,
        const std::string& runtimeIdentifier,
        const std::string& startupSceneId,
        const std::vector<BuildSceneInfo>& buildScenes,
        const BuildProfileSettings& buildProfile);

private:
    static Project s_ActiveProject;
    static bool s_HasProject;
};
