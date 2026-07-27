#pragma once

#include <filesystem>
#include <string>
#include <vector>
#include <GL/glew.h>


enum class AssetType
{
    Unknown,
    Model,
    Texture,
    Audio,
    Script,
    Prefab,
    Scene,
    Material,
    Lut
};

struct AssetInfo
{
    GLuint previewID = 0;
    std::string name;
    std::string path;
    std::string guid;
    std::string metadataPath;
    AssetType type = AssetType::Unknown;

    int width = 0;
    int height = 0;
    int channels = 0;
    int audioChannels = 0;
    int sampleRate = 0;
    double durationSeconds = 0.0;
    bool previewLoaded = false;
    bool metadataValid = false;
    std::string sourceHash;
    std::string settingsHash;
    std::string importCachePath;
    std::string thumbnailCachePath;
    std::string thumbnailStatus;
    std::vector<std::string> dependencies;
    std::vector<std::string> outputs;
    std::vector<std::string> importWarnings;
};

class AssetDatabase
{
public:
    void Scan(const std::string& directory);
    const std::vector<AssetInfo>& GetAssets() const { return assets; }
    std::vector<AssetInfo>& GetAssets() { return assets; }
    const std::vector<std::string>& GetWarnings() const { return warnings; }
    const AssetInfo* FindByGuid(const std::string& guid) const;
    std::vector<const AssetInfo*> GetDependants(const std::string& guid) const;
    void ClearPreviews();
    void SetRootPath(const std::filesystem::path& rootPath) { projectRoot = rootPath; }
    bool ReimportAsset(const std::string& projectRelativePath, std::string* messageOut = nullptr);

    inline const char* AssetTypeToString(AssetType type)
    {
        switch (type)
        {
        case AssetType::Model:   return "Model";
        case AssetType::Texture: return "Texture";
        case AssetType::Audio:   return "Audio";
        case AssetType::Script:  return "Script";
        case AssetType::Prefab:  return "Prefab";
        case AssetType::Scene:   return "Scene";
        case AssetType::Material: return "Material";
        case AssetType::Lut: return "LUT";
        default:                 return "Unknown";
        }
    }

private:
    std::vector<AssetInfo> assets;
    std::vector<std::string> warnings;
    std::filesystem::path projectRoot;
    AssetType DetectType(const std::filesystem::path& ext);
    bool EnsureMetadata(AssetInfo& asset, const std::filesystem::path& absolutePath);
    void ValidateDependencyGraph();
};
