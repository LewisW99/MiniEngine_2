#include "Phase15To17Tests.h"
#include "MiniTest.h"
#include "Support/RenderRegression.h"
#include "../Demo/PackagingInputPlanner.h"
#include "../Engine/Core/Sha256.h"
#include "../Engine/Diagnostics/CrashReportPrivacy.h"
#include "../Engine/Packaging/PackageManifest.h"
#include "../Engine/Packaging/SecurePath.h"
#include <nlohmann/json.hpp>
#include <filesystem>
#include <fstream>

namespace
{
    std::filesystem::path TestRoot(const char* name)
    {
        const auto root = std::filesystem::current_path() / ("_MiniEngineTest_RC_" + std::string(name));
        std::error_code ec;
        std::filesystem::remove_all(root, ec);
        std::filesystem::create_directories(root, ec);
        return root;
    }

    void Write(const std::filesystem::path& path, const std::string& text)
    {
        std::filesystem::create_directories(path.parent_path());
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        output << text;
    }
}

bool RunPhase15PackagingSecurityTests()
{
    MiniTestSuite tests;
    tests.Add("SHA-256 matches the published abc vector", [] {
        MiniRequire(MiniEngineCrypto::Sha256Text("abc") ==
            "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
            "SHA-256 implementation returned the wrong digest");
    });
    tests.Add("Secure paths reject traversal and absolute paths", [] {
        const auto root = TestRoot("paths");
        Write(root / "inside.txt", "inside");
        MiniRequire(static_cast<bool>(SecurePath::ResolveContained(root, "inside.txt", true)), "contained file was rejected");
        MiniRequire(!SecurePath::ResolveContained(root, "../outside.txt"), "traversal path was accepted");
        MiniRequire(!SecurePath::ResolveContained(root, std::filesystem::absolute(root / "inside.txt")), "absolute path was accepted");
    });
    tests.Add("Crash reports redact package and working-directory paths", [] {
        const auto root = TestRoot("crash_privacy");
        const auto packageRoot = root / "Package Ω";
        const auto workingDirectory = root / "Source Work";
        const std::string raw = MiniEngine::PathEncoding::ToUtf8(packageRoot / "Game.exe") + "\n" +
            MiniEngine::PathEncoding::ToUtf8(workingDirectory / "private.scene");
        const std::string redacted = CrashReportPrivacy::RedactText(raw, packageRoot, workingDirectory);
        MiniRequire(redacted.find(MiniEngine::PathEncoding::ToUtf8(packageRoot)) == std::string::npos,
            "package root leaked through redaction");
        MiniRequire(redacted.find(MiniEngine::PathEncoding::ToUtf8(workingDirectory)) == std::string::npos,
            "working directory leaked through redaction");
        MiniRequire(redacted.find("{PackageRoot}") != std::string::npos,
            "package root was not replaced with a useful marker");
        MiniRequire(CrashReportPrivacy::PackageRelativeDisplayPath(
            packageRoot / "Logs" / "CrashReports" / "report.json", packageRoot) ==
            "Logs/CrashReports/report.json", "crash report path was not made package-relative");
    });
    tests.Add("Package manifest is deterministic and detects corruption", [] {
        const auto root = TestRoot("manifest");
        Write(root / "Game.exe", "game");
        Write(root / "Config" / "runtime.cfg", "startup_scene = Scenes/Main.scene\n");
        Write(root / "Scenes" / "Main.scene", "{}");
        const auto first = PackageManifest::Build(root, "test", "Release", "Shipping", "release-only");
        const auto second = PackageManifest::Build(root, "test", "Release", "Shipping", "release-only");
        MiniRequire(first && second, "manifest construction failed");
        MiniRequire(first.Value().buildId == second.Value().buildId, "identical packages produced different build IDs");
        MiniRequire(static_cast<bool>(first.Value().SaveAtomic(root / "Config" / "package_manifest.json")), "manifest save failed");
        const auto loaded = PackageManifest::Load(root / "Config" / "package_manifest.json");
        MiniRequire(loaded && static_cast<bool>(loaded.Value().Validate(root, true)), "saved manifest did not validate");
        Write(root / "Game.exe", "corrupt");
        MiniRequire(!loaded.Value().Validate(root, true), "corrupt package payload was accepted");
    });
    tests.Add("Referenced-only planner keeps dependencies and strips unused assets", [] {
        const auto root = TestRoot("planner");
        const auto staged = root / "Stage";
        Write(root / "Scenes" / "Main.scene",
            R"({"format":"MiniEngineScene","version":2,"entities":[{"audioSource":{"path":"Assets/used.wav"}}]})");
        Write(root / "Scenes" / "Main.scene.meta", R"({"guid":"scene-guid","type":"Scene","dependencies":[]})");
        Write(root / "Assets" / "used.wav", "used");
        Write(root / "Assets" / "used.wav.meta",
            R"({"guid":"used-guid","type":"Audio","dependencies":["dependency-guid"]})");
        Write(root / "Assets" / "dependency.bin", "dependency");
        Write(root / "Assets" / "dependency.bin.meta",
            R"({"guid":"dependency-guid","type":"Binary","dependencies":[]})");
        Write(root / "Assets" / "unused.bin", "unused");
        Write(root / "Assets" / "unused.bin.meta",
            R"({"guid":"unused-guid","type":"Binary","dependencies":[]})");
        Project project;
        project.rootPath = root;
        project.buildProfile.cookReferencedOnly = true;
        project.scenes.push_back({ "main", "Main", root / "Scenes" / "Main.scene" });
        project.buildScenes.push_back({ "main", 0, true });
        std::string error;
        MiniRequire(PackagingInputPlanner::Stage(project, staged, error), error.c_str());
        MiniRequire(std::filesystem::exists(staged / "Assets" / "used.wav"), "direct reference was not staged");
        MiniRequire(std::filesystem::exists(staged / "Assets" / "dependency.bin"), "dependency closure was not staged");
        MiniRequire(!std::filesystem::exists(staged / "Assets" / "unused.bin"), "unused asset was staged");
    });
    return tests.Run();
}

bool RunPhase16ProductionEvidenceTests()
{
    MiniTestSuite tests;
    tests.Add("Render regression accepts bounded cross-vendor noise", [] {
        std::vector<std::uint8_t> reference(16 * 16 * 4, 100);
        auto candidate = reference;
        candidate[0] = 101;
        const auto result = CompareRenderImages(reference, candidate, 16, 16, {});
        MiniRequire(result.passed, "sub-tolerance render noise failed");
    });
    tests.Add("Render regression rejects material differences", [] {
        std::vector<std::uint8_t> reference(16 * 16 * 4, 0);
        auto candidate = reference;
        for (std::size_t index = 0; index < 64; ++index) candidate[index] = 255;
        const auto result = CompareRenderImages(reference, candidate, 16, 16, {});
        MiniRequire(!result.passed && result.mismatchedPixels > 0, "large render regression passed");
    });
    tests.Add("Malformed package manifests fail without throwing", [] {
        const auto root = TestRoot("malformed");
        Write(root / "bad.json", R"({"format":"MiniEnginePackageManifest","version":1,"files":"wrong"})");
        MiniRequire(!PackageManifest::Load(root / "bad.json"), "malformed manifest was accepted");
    });
    tests.Add("Performance threshold fixture defines every RC metric", [] {
        std::ifstream input("Config/rc-performance-thresholds.json");
        const auto json = nlohmann::json::parse(input, nullptr, false);
        MiniRequire(json.is_object() && json.value("format", "") == "MiniEnginePerformanceThresholds",
            "threshold fixture missing");
        for (const char* field : { "startupMilliseconds", "projectLoadMilliseconds", "packageBuildMilliseconds",
            "assetImportMilliseconds", "cpuFrameMilliseconds", "gpuFrameMilliseconds",
            "maximumHitchMilliseconds", "memoryHighWaterBytes", "drawCalls", "resourceCount" })
            MiniRequire(json["balanced"].contains(field), field);
    });
    return tests.Run();
}

bool RunPhase17StabilisationTests()
{
    MiniTestSuite tests;
    tests.Add("RC policy freezes features and requires two candidates", [] {
        std::ifstream input("Config/rc-policy.json");
        const auto json = nlohmann::json::parse(input, nullptr, false);
        MiniRequire(json.is_object() && json.value("format", "") == "MiniEngineRcPolicy", "RC policy missing");
        MiniRequire(json.value("featureFreeze", false), "feature freeze is not active");
        MiniRequire(json.value("requiredConsecutiveCandidates", 0) == 2, "two-candidate rule is not enforced");
        MiniRequire(json["allowedChangeCategories"].is_array(), "allowed change categories missing");
    });
    tests.Add("RC defect policy permits zero P0 and P1 defects", [] {
        std::ifstream input("Config/rc-policy.json");
        const auto json = nlohmann::json::parse(input, nullptr, false);
        MiniRequire(json["maximumOpenDefects"].value("P0", -1) == 0, "P0 policy is not zero");
        MiniRequire(json["maximumOpenDefects"].value("P1", -1) == 0, "P1 policy is not zero");
    });
    tests.Add("External RC evidence defaults to pending and cannot certify a build", [] {
        std::ifstream input("Config/rc-external-evidence.json");
        const auto json = nlohmann::json::parse(input, nullptr, false);
        MiniRequire(json.is_object() && json.value("format", "") == "MiniEngineRcExternalEvidence",
            "external evidence contract missing");
        MiniRequire(json.value("buildId", "").empty(), "unchecked evidence is bound to a build");
        for (const auto& [name, value] : json["items"].items())
        {
            (void)name;
            MiniRequire(value == "pending", "external evidence defaults to a fabricated pass");
        }
    });
    tests.Add("RC checklist covers every release acceptance area", [] {
        std::ifstream input("Config/rc-checklist.json");
        const auto json = nlohmann::json::parse(input, nullptr, false);
        MiniRequire(json.value("format", "") == "MiniEngineRcChecklist", "RC checklist missing");
        for (const char* section : { "build", "editor", "rendering", "runtime", "packaging",
            "compatibility", "performance", "quality" })
            MiniRequire(json["sections"].contains(section) && json["sections"][section].is_array(), section);
    });
    tests.Add("Empty defect ledger explicitly refuses to claim no defects", [] {
        std::ifstream input("Config/rc-defects.json");
        const auto json = nlohmann::json::parse(input, nullptr, false);
        MiniRequire(json.value("format", "") == "MiniEngineRcDefectLedger", "defect ledger missing");
        MiniRequire(json["defects"].empty(), "unexpected checked-in defect state");
        MiniRequire(json.value("note", "").find("not evidence") != std::string::npos,
            "empty ledger makes an unsafe certification claim");
    });
    return tests.Run();
}
