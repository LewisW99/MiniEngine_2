#include "Phase34Tests.h"
#include "MiniTest.h"

#include "../Engine/Editor/Packaging/ReleaseManagerWorkflow.h"
#include "../Engine/Core/Sha256.h"

#include <algorithm>
#include <filesystem>
#include <fstream>

namespace
{
    PackageManifest Manifest(
        const std::string& buildId,
        const std::string& distribution,
        std::vector<PackageFileRecord> files)
    {
        PackageManifest manifest;
        manifest.engineVersion = "1.0.0";
        manifest.buildId = buildId;
        manifest.configuration = distribution == "Shipping" ? "Release" : "Debug";
        manifest.distribution = distribution;
        manifest.dependencyPolicy = "manifest-x64-windows-release-runtime";
        manifest.files = std::move(files);
        return manifest;
    }
}

bool RunPhase34ReleaseManagerWorkflowTests()
{
    MiniTestSuite tests;
    tests.Add("Development and Shipping profiles resolve distinct content policies", [] {
        const auto development = MiniEngine::ReleaseManagerWorkflow::Policy(
            MiniEngine::ReleaseBuildProfile::Development);
        const auto shipping = MiniEngine::ReleaseManagerWorkflow::Policy(
            MiniEngine::ReleaseBuildProfile::Shipping);
        MiniRequire(development.includeScripts && development.includeDebugUi &&
            !shipping.includeScripts && !shipping.includeDebugUi &&
            shipping.requireSignedUpdates && shipping.publishSymbolsSeparately,
            "release profiles did not resolve distinct safe content policies");
    });
    tests.Add("Shipping preflight rejects debug DLLs, dependency failures, and invalid signatures", [] {
        const auto manifest = Manifest("debug-contaminated", "Shipping", {
            { "MiniEnginePlayer.exe", "executable", 1, std::string(64, 'a') },
            { "SDL2d.dll", "runtime-library", 1, std::string(64, 'b') }
        });
        const auto issues = MiniEngine::ReleaseManagerWorkflow::Preflight(
            manifest, MiniEngine::ReleaseBuildProfile::Shipping, false,
            { "Assets/A depends on missing Assets/B" }, false);
        MiniRequire(std::count_if(issues.begin(), issues.end(), [](const auto& issue) {
            return issue.severity == MiniEngine::PackageIssueSeverity::Error;
        }) >= 3, "Shipping preflight failed to reject all publication blockers");
        MiniRequire(MiniEngine::ReleaseManagerWorkflow::IsObviousDebugRuntime("bin/glew32d.dll") &&
            !MiniEngine::ReleaseManagerWorkflow::IsObviousDebugRuntime("bin/SDL2.dll"),
            "debug runtime classifier accepted the wrong DLL set");
    });
    tests.Add("Package diff reports hashes, sizes, roles, shaders, cooked assets, and DLLs", [] {
        const auto before = Manifest("before", "Development", {
            { "Game.exe", "executable", 100, std::string(64, 'a') },
            { "Cooked/hero.bin", "cooked-asset", 20, std::string(64, 'b') },
            { "Shaders/main.shader", "shader", 10, std::string(64, 'c') }
        });
        const auto after = Manifest("after", "Development", {
            { "Game.exe", "executable", 110, std::string(64, 'd') },
            { "Cooked/hero.bin", "cooked-asset", 20, std::string(64, 'b') },
            { "SDL2.dll", "runtime-library", 30, std::string(64, 'e') }
        });
        const auto diff = MiniEngine::ReleaseManagerWorkflow::Diff(before, after);
        MiniRequire(diff.files.size() == 4 && diff.byteDelta == 30 &&
            diff.dllChanges == 1 && diff.shaderChanges == 1 &&
            diff.cookedAssetChanges == 0,
            "package diff omitted a required file class or byte delta");
    });
    tests.Add("Why included and excluded follows the same package manifest model", [] {
        const auto manifest = Manifest("build", "Shipping", {
            { "Cooked/hero.bin", "cooked-asset", 20, std::string(64, 'b') }
        });
        const auto included = MiniEngine::ReleaseManagerWorkflow::Explain(
            "Cooked/hero.bin", manifest, MiniEngine::ReleaseBuildProfile::Shipping);
        const auto script = MiniEngine::ReleaseManagerWorkflow::Explain(
            "Assets/Scripts/Debug.lua", manifest, MiniEngine::ReleaseBuildProfile::Shipping);
        const auto symbols = MiniEngine::ReleaseManagerWorkflow::Explain(
            "Game.pdb", manifest, MiniEngine::ReleaseBuildProfile::Shipping);
        MiniRequire(included.included && !script.included &&
            script.role == "development-script" && symbols.role == "symbol",
            "package explanations diverged from manifest/profile policy");
    });
    tests.Add("Update signature status requires a build, key, and manifest-hash-bound verification receipt", [] {
        const auto root = std::filesystem::temp_directory_path() / "MiniEnginePhase34Update";
        const auto config = root / "Config";
        std::filesystem::create_directories(config);
        const auto manifestPath = config / "update_manifest.json";
        const nlohmann::json signedManifest{
            { "payload", {
                { "format", "MiniEngineSignedUpdateManifest" }, { "version", 1 },
                { "channel", "stable" }, { "buildId", "signed-build" }
            } },
            { "signature", {
                { "algorithm", "RSA-PSS-SHA256" }, { "keyId", "trusted-key" },
                { "value", "ZmFrZS1zaWduYXR1cmU=" }
            } }
        };
        { std::ofstream output(manifestPath, std::ios::binary); output << signedManifest.dump(2); }
        const auto hash = MiniEngineCrypto::Sha256File(manifestPath);
        MiniRequire(static_cast<bool>(hash), "could not hash signed update fixture");
        const nlohmann::json receipt{
            { "format", "MiniEngineUpdateManifestVerification" }, { "version", 1 },
            { "valid", true }, { "buildId", "signed-build" }, { "keyId", "trusted-key" },
            { "manifestSha256", hash.Value() }
        };
        { std::ofstream output(config / "update_manifest.verification.json", std::ios::binary); output << receipt.dump(2); }
        const auto valid = MiniEngine::ReleaseManagerWorkflow::InspectUpdateChannel(
            root, "Config/update_manifest.json");
        MiniRequire(valid && valid.Value().signatureValid,
            "matching trusted-key verification receipt was not recognized");
        { std::ofstream output(manifestPath, std::ios::binary | std::ios::app); output << " "; }
        const auto tampered = MiniEngine::ReleaseManagerWorkflow::InspectUpdateChannel(
            root, "Config/update_manifest.json");
        MiniRequire(tampered && !tampered.Value().signatureValid,
            "signature status stayed valid after the signed manifest changed");
        std::error_code error;
        std::filesystem::remove_all(root, error);
    });    tests.Add("Release commands stay repository-relative and external smoke uses build ID isolation", [] {
        const auto commands = MiniEngine::ReleaseManagerWorkflow::Commands(
            "Samples/RuntimeGameplayAcceptance/RuntimeGameplayAcceptance.meproj",
            MiniEngine::ReleaseBuildProfile::Shipping);
        MiniRequire(commands.localCommand.find("C:\\Users\\") == std::string::npos &&
            commands.ciCommand.find("release-readiness.ps1") != std::string::npos,
            "release command preview leaked a machine path or omitted CI invocation");

        const auto package = std::filesystem::temp_directory_path() / "MiniEnginePhase34Package";
        const auto external = std::filesystem::temp_directory_path() / "MiniEnginePhase34External";
        std::filesystem::create_directories(package);
        { std::ofstream executable(package / "Game.exe", std::ios::binary); executable << "fixture"; }
        const auto manifest = Manifest("external-smoke", "Shipping", {
            { "Game.exe", "executable", 7, std::string(64, 'a') }
        });
        const auto plan = MiniEngine::ReleaseManagerWorkflow::PrepareExternalSmoke(
            package, external, manifest);
        MiniRequire(plan && plan.Value().externalPackage.filename() == "external-smoke" &&
            std::filesystem::exists(plan.Value().executable),
            "package was not staged in an isolated external build-ID folder");
        std::error_code error;
        std::filesystem::remove_all(package, error);
        std::filesystem::remove_all(external, error);
    });
    return tests.Run();
}
