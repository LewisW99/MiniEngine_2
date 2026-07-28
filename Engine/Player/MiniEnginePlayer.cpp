#include "../Assets/CookedAssetFormat.h"
#include "../Assets/CookedAssetManifest.h"
#include "../Packaging/PackageManifest.h"
#include <Windows.h>
#include <filesystem>
#include <iostream>
#include <string>

namespace
{
    std::filesystem::path ExecutableDirectory()
    {
        std::wstring buffer(32768, L'\0');
        const DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
        if (length == 0 || static_cast<std::size_t>(length) >= buffer.size()) return {};
        buffer.resize(length);
        return std::filesystem::path(buffer).parent_path();
    }
}

int main(int argc, char** argv)
{
    std::filesystem::path cookedRoot = ExecutableDirectory() / "Cooked";
    const std::filesystem::path packageRoot = ExecutableDirectory();
    if (std::filesystem::exists(packageRoot / "Config" / "package_manifest.json"))
    {
        const Result<PackageManifest> package = PackageManifest::Load(packageRoot / "Config" / "package_manifest.json");
        if (!package) { std::cerr << "[Player] " << package.Error().message << "\n"; return 6; }
        const Result<void> integrity = package.Value().Validate(packageRoot, true);
        if (!integrity) { std::cerr << "[Player] " << integrity.Error().message << ": " << integrity.Error().context << "\n"; return 7; }
        std::cout << "[Player] Verified package " << package.Value().buildId << "\n";
    }
    if (argc == 3 && std::string(argv[1]) == "--cooked") cookedRoot = argv[2];
    else if (argc != 1)
    {
        std::cerr << "Usage: MiniEnginePlayer [--cooked <package/Cooked>]\n";
        return 2;
    }

    const Result<CookedAssetManifest> loaded = CookedAssetManifest::Load(cookedRoot / "cooked_assets.json");
    if (!loaded)
    {
        std::cerr << "[Player] " << loaded.Error().message << ": " << loaded.Error().path << "\n";
        return 3;
    }

    std::size_t verified = 0;
    for (const CookedAssetRecord& asset : loaded.Value().assets)
    {
        const Result<std::filesystem::path> resolved = loaded.Value().Resolve(cookedRoot, asset.guid);
        if (!resolved)
        {
            std::cerr << "[Player] " << resolved.Error().message << ": " << resolved.Error().context << "\n";
            return 4;
        }
        const Result<CookedAssetKind> format = CookedAssetFormat::Validate(resolved.Value());
        if (!format)
        {
            std::cerr << "[Player] " << format.Error().message << ": " << format.Error().path << "\n";
            return 5;
        }
        ++verified;
    }

    std::cout << "[Player] Loaded " << verified << " cooked asset(s) from " << cookedRoot << "\n";
    return 0;
}
