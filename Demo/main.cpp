#include <iostream>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <ctime>
#include <deque>
#include <exception>
#include <filesystem>
#include <fstream>
#include <future>
#include <iomanip>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>
#include <Psapi.h>
#include <Shellapi.h>
#pragma comment(lib, "Psapi.lib")
#pragma comment(lib, "Shell32.lib")
#ifdef near
#undef near
#endif
#ifdef far
#undef far
#endif
#endif

#include "../Engine/Core/PathEncoding.h"
#include "../Engine/Diagnostics/CrashReportPrivacy.h"
#include "../Engine/Core/Memory/LinearAllocator.h"
#include "../Engine/Core/Memory/StackAllocator.h"
#include "../Engine/Core/Memory/PoolAllocator.h"
#include "../Engine/ConfigReader.h"
#include "../Engine/EngineProfile.h"
#include "../Engine/ProfilerOverlay.h"
#include "../Engine/JobSystem.h"

#include "../Engine/ECS/EntityManager.h"
#include "../Engine/ECS/ComponentManager.h"
#include "../Engine/TransformSystem.h"

#include "Demos/SceneCullingDemo.h"
#include "../Engine/AsyncLoader.h"
#include "../Engine/EventBus.h"
#include "../Engine/SaveGameManager.h"
#include "../Engine/SettingsManager.h"
#include "../Engine/Runtime/SceneTransitionManager.h"
#include "../Engine/Streaming/StreamingManager.h"
#include "../Engine/Version.h"
#include "../Engine/Packaging/PackageManifest.h"

#include "../Engine/Renderer.h"
#include "../Engine/Rendering/Camera.h"
#include "../Engine/Scalability/Scalability.h"
#include "Editor.h"


#include <GL/glew.h>
#include "imgui.h"
#include "../Engine/Editor/Design/EditorTheme.h"
#include "ImGuiCompat.h"
#include <imgui_internal.h>
#include "backends/imgui_impl_sdl2.h"
#include "backends/imgui_impl_opengl3.h"

#define SDL_MAIN_HANDLED
#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>
#include "StartupScreen.h"
#include "Editor/Managers/ProjectManager.h"
#include "Editor/Projects/RecentProjects.h"
#include "MachineTuning.h"
#include "PrototypeBuilder.h"
#include "../Engine/Components/Physics/PhysicsComponent.h"
#include "../Engine/PhysicsSystem.h"
#include "../Engine/Scripting/ScriptComponent.h"
#include "../Engine/Scripting/ScriptSystem.h"
#include "../Engine/InputSystem.h"
#include "../Engine/EditorConsole.h"
#include "../Engine/Components/PlayerControllerComponent.h"
#include "../Engine/Components/AnimationComponent.h"
#include "../Engine/Components/AudioSourceComponent.h"
#include "../Engine/Components/AudioListenerComponent.h"
#include "../Engine/Components/NavAgentComponent.h"
#include "../Engine/Components/NavWaypointComponent.h"
#include "../Engine/Components/PopulationComponent.h"
#include "../Engine/Components/RuntimeUIComponent.h"
#include "../Engine/Systems/PlayerControllerSystem.h"
#include "../Engine/Systems/AnimationSystem.h"
#include "../Engine/Components/CameraFollowComponent.h"
#include "../Engine/Systems/CameraControllerSystem.h"
#include "../Engine/Systems/AudioSystem.h"
#include "../Engine/Systems/NavigationSystem.h"
#include "../Engine/Systems/PopulationSystem.h"
#include "RuntimeUI/UISystem.h"
#include "../Engine/Components/ColliderComponent.h"
#include "../Engine/Components/DialogueComponent.h"
#include "../Engine/Components/EnvironmentComponent.h"
#include "../Engine/Components/LightComponent.h"
#include "../Engine/Components/HierarchyComponent.h"
#include "../Engine/Systems/HierarchySystem.h"
#include "../Engine/Components/MaterialComponent.h"
#include "../Engine/Components/MeshComponent.h"
#include "../Engine/Components/ParticleEffectComponent.h"
#include "../Engine/Components/PostProcessVolumeComponent.h"
#include "../Engine/Components/ScenePersistenceComponent.h"
#include "../Engine/Components/StaticSceneComponent.h"
#include "../Engine/Components/TagComponent.h"
#include "../Engine/AssetDatabase/AssetImporter.h"
#include "../Engine/SceneSerializer.h"

namespace
{
    std::vector<std::string> BuildUtf8CommandLine(int argc, char** argv)
    {
        std::vector<std::string> arguments;
#ifdef _WIN32
        int wideArgumentCount = 0;
        LPWSTR* wideArguments = CommandLineToArgvW(GetCommandLineW(), &wideArgumentCount);
        if (wideArguments != nullptr)
        {
            arguments.reserve(static_cast<size_t>(wideArgumentCount));
            for (int index = 0; index < wideArgumentCount; ++index)
            {
                const int byteCount = WideCharToMultiByte(
                    CP_UTF8, WC_ERR_INVALID_CHARS, wideArguments[index], -1,
                    nullptr, 0, nullptr, nullptr);
                if (byteCount <= 0)
                {
                    arguments.clear();
                    break;
                }

                std::string utf8(static_cast<size_t>(byteCount), '\0');
                if (WideCharToMultiByte(
                    CP_UTF8, WC_ERR_INVALID_CHARS, wideArguments[index], -1,
                    utf8.data(), byteCount, nullptr, nullptr) <= 0)
                {
                    arguments.clear();
                    break;
                }
                utf8.pop_back();
                arguments.push_back(std::move(utf8));
            }
            LocalFree(wideArguments);
        }
#endif
        if (arguments.empty())
        {
            arguments.reserve(static_cast<size_t>(std::max(argc, 0)));
            for (int index = 0; index < argc; ++index)
                arguments.emplace_back(argv[index] != nullptr ? argv[index] : "");
        }
        return arguments;
    }
}

size_t ParseSizeValue(const std::unordered_map<std::string, std::string>& config,
    const std::string& key,
    const size_t fallback)
{
    const auto it = config.find(key);
    if (it == config.end())
    {
        return fallback;
    }

    try
    {
        return std::max<size_t>(1, std::stoull(it->second));
    }
    catch (...)
    {
        std::cerr << "[Startup] Invalid engine.cfg value for '" << key
            << "': " << it->second << ". Using " << fallback << ".\n";
        return fallback;
    }
}

//Creating memoryAllocator
std::unique_ptr<Allocator> createAllocator(const std::unordered_map<std::string, std::string>& config) {
    const auto typeIt = config.find("allocator");

    const std::string type = typeIt != config.end() ? typeIt->second : "Linear";
    const size_t blockSize = ParseSizeValue(config, "block_size", 1024 * 1024);
    const size_t numBlocks = ParseSizeValue(config, "num_blocks", 256);

    if (type == "Linear")  return std::make_unique<LinearAllocator>(blockSize);
    if (type == "Stack")   return std::make_unique<StackAllocator>(blockSize);
    if (type == "Pool")    return std::make_unique<PoolAllocator>(blockSize, numBlocks);
    if (!type.empty())
    {
        std::cerr << "[Startup] Unsupported allocator '" << type << "'. Using Linear.\n";
    }
    return std::make_unique<LinearAllocator>(blockSize);
}

namespace
{
    enum class LaunchMode
    {
        EditorShell,
        GameRuntime,
        BuildProject,
        CreateProject,
        ValidateProject
    };

    struct RuntimeOptions
    {
        LaunchMode launchMode = LaunchMode::EditorShell;
        std::filesystem::path projectPath;
        std::filesystem::path sceneOverride;
        std::filesystem::path runtimeRoot;
        std::filesystem::path assetDir;
        std::filesystem::path configDir;
        std::string gameId;
        int windowWidth = 1280;
        int windowHeight = 720;
        bool fullscreen = false;
        std::string renderProfile{ "modern-balanced" };
        bool includeDebugConsole = true;
        bool simulateCrashReport = false;
        bool trustedProjectScripts = false;
    };

    std::string EscapeJsonString(const std::string& value)
    {
        std::ostringstream escaped;
        for (const char ch : value)
        {
            switch (ch)
            {
            case '\\': escaped << "\\\\"; break;
            case '"': escaped << "\\\""; break;
            case '\n': escaped << "\\n"; break;
            case '\r': escaped << "\\r"; break;
            case '\t': escaped << "\\t"; break;
            default: escaped << ch; break;
            }
        }
        return escaped.str();
    }

    struct RuntimeTelemetry
    {
        std::chrono::high_resolution_clock::time_point startedAt = std::chrono::high_resolution_clock::now();
        double projectLoadMilliseconds = 0.0;
        double sceneLoadMilliseconds = 0.0;
        double accumulatedFrameMilliseconds = 0.0;
        double maxFrameMilliseconds = 0.0;
        std::uint64_t frameCount = 0;
        bool memoryMetricsAvailable = false;
        std::uint64_t workingSetBytes = 0;
        std::uint64_t privateUsageBytes = 0;
        std::uint64_t peakWorkingSetBytes = 0;
        std::uint64_t peakPrivateUsageBytes = 0;
        std::string loadedScene;

        void SampleMemory()
        {
#ifdef _WIN32
            PROCESS_MEMORY_COUNTERS_EX counters{};
            if (GetProcessMemoryInfo(
                GetCurrentProcess(),
                reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&counters),
                sizeof(counters)))
            {
                memoryMetricsAvailable = true;
                workingSetBytes = static_cast<std::uint64_t>(counters.WorkingSetSize);
                privateUsageBytes = static_cast<std::uint64_t>(counters.PrivateUsage);
                peakWorkingSetBytes = std::max(
                    peakWorkingSetBytes,
                    static_cast<std::uint64_t>(counters.PeakWorkingSetSize));
                peakPrivateUsageBytes = std::max(peakPrivateUsageBytes, privateUsageBytes);
            }
#endif
        }

        void RecordFrame(const float deltaSeconds)
        {
            const double deltaMilliseconds = static_cast<double>(deltaSeconds) * 1000.0;
            accumulatedFrameMilliseconds += deltaMilliseconds;
            maxFrameMilliseconds = std::max(maxFrameMilliseconds, deltaMilliseconds);
            ++frameCount;
            if (frameCount == 1 || frameCount % 30 == 0)
            {
                SampleMemory();
            }
        }

        void Write(const std::filesystem::path& path, const RuntimeOptions& options) const
        {
            std::error_code ec;
            std::filesystem::create_directories(path.parent_path(), ec);
            std::ofstream file(path);
            if (!file.is_open())
            {
                return;
            }

            const auto now = std::chrono::high_resolution_clock::now();
            const double runtimeMilliseconds =
                std::chrono::duration<double, std::milli>(now - startedAt).count();
            const double averageFrameMilliseconds = frameCount > 0
                ? accumulatedFrameMilliseconds / static_cast<double>(frameCount)
                : 0.0;

            file << std::fixed << std::setprecision(3);
            file << "{\n";
            file << "  \"engineVersion\": \"" << MiniEngineVersion::Version << "\",\n";
            file << "  \"runtimeIdentifier\": \"" << EscapeJsonString(options.gameId) << "\",\n";
            file << "  \"renderProfile\": \"" << EscapeJsonString(options.renderProfile) << "\",\n";
            file << "  \"loadedScene\": \"" << EscapeJsonString(loadedScene) << "\",\n";
            file << "  \"runtimeMilliseconds\": " << runtimeMilliseconds << ",\n";
            file << "  \"projectLoadMilliseconds\": " << projectLoadMilliseconds << ",\n";
            file << "  \"sceneLoadMilliseconds\": " << sceneLoadMilliseconds << ",\n";
            file << "  \"frameCount\": " << frameCount << ",\n";
            file << "  \"averageFrameMilliseconds\": " << averageFrameMilliseconds << ",\n";
            file << "  \"maxFrameMilliseconds\": " << maxFrameMilliseconds << ",\n";
            file << "  \"memory\": {\n";
            file << "    \"available\": " << (memoryMetricsAvailable ? "true" : "false") << ",\n";
            file << "    \"workingSetBytes\": " << workingSetBytes << ",\n";
            file << "    \"privateUsageBytes\": " << privateUsageBytes << ",\n";
            file << "    \"peakWorkingSetBytes\": " << peakWorkingSetBytes << ",\n";
            file << "    \"peakPrivateUsageBytes\": " << peakPrivateUsageBytes << "\n";
            file << "  }\n";
            file << "}\n";
        }
    };

    bool ParseBoolValue(const std::string& value, const bool fallback)
    {
        if (value == "true" || value == "1" || value == "yes" || value == "on")
        {
            return true;
        }
        if (value == "false" || value == "0" || value == "no" || value == "off")
        {
            return false;
        }
        return fallback;
    }

    int ParseIntValue(const std::string& value, const int fallback)
    {
        try
        {
            return std::stoi(value);
        }
        catch (...)
        {
            return fallback;
        }
    }

    class ScopedRuntimeLog
    {
    public:
        ~ScopedRuntimeLog()
        {
            Close();
        }

        void Open(const std::filesystem::path& path, const RuntimeOptions& options)
        {
            std::error_code ec;
            std::filesystem::create_directories(path.parent_path(), ec);
            file.open(path, std::ios::out | std::ios::app);
            if (!file.is_open())
            {
                return;
            }

            coutBuffer = std::cout.rdbuf(file.rdbuf());
            cerrBuffer = std::cerr.rdbuf(file.rdbuf());
            std::cout << "\n[Runtime] " << MiniEngineVersion::Name << " "
                << MiniEngineVersion::Version << " starting\n";
            std::cout << "[Runtime] Project: " << options.gameId << "\n";
            std::cout << "[Runtime] Root: " << options.runtimeRoot << "\n";
        }

        void Close()
        {
            if (coutBuffer != nullptr)
            {
                std::cout.rdbuf(coutBuffer);
                coutBuffer = nullptr;
            }
            if (cerrBuffer != nullptr)
            {
                std::cerr.rdbuf(cerrBuffer);
                cerrBuffer = nullptr;
            }
            if (file.is_open())
            {
                file.close();
            }
        }

    private:
        std::ofstream file;
        std::streambuf* coutBuffer = nullptr;
        std::streambuf* cerrBuffer = nullptr;
    };

    std::filesystem::path GetExecutablePath()
    {
#ifdef _WIN32
        std::vector<wchar_t> pathBuffer(32768, L'\0');
        const DWORD length = GetModuleFileNameW(nullptr, pathBuffer.data(), static_cast<DWORD>(pathBuffer.size()));
        return length > 0 && length < pathBuffer.size()
            ? std::filesystem::path(pathBuffer.data(), pathBuffer.data() + length)
            : std::filesystem::current_path();
#else
        return std::filesystem::current_path();
#endif
    }

    std::string BuildArgumentString(int argc, char** argv,
        const std::filesystem::path& packageRoot,
        const std::filesystem::path& workingDirectory)
    {
        std::ostringstream arguments;
        for (int index = 0; index < argc; ++index)
        {
            if (index > 0)
            {
                arguments << ' ';
            }
            std::string value = argv[index] != nullptr ? argv[index] : "";
            const std::filesystem::path possiblePath = MiniEngine::PathEncoding::FromUtf8(value);
            if (possiblePath.is_absolute())
            {
                value = "{AbsolutePath}/" + MiniEngine::PathEncoding::ToUtf8(possiblePath.filename());
            }
            value = CrashReportPrivacy::RedactText(std::move(value), packageRoot, workingDirectory);
            arguments << '"' << value << '"';
        }
        return arguments.str();
    }

    std::string CurrentUtcTimestampIso() noexcept
    {
        try
        {
            const std::time_t now = std::time(nullptr);
            std::tm utc{};
#ifdef _WIN32
            gmtime_s(&utc, &now);
#else
            gmtime_r(&now, &utc);
#endif
            std::ostringstream stream;
            stream << std::put_time(&utc, "%Y-%m-%dT%H:%M:%SZ");
            return stream.str();
        }
        catch (...)
        {
            return "unknown";
        }
    }

    std::string CurrentUtcTimestampFileSafe() noexcept
    {
        try
        {
            const std::time_t now = std::time(nullptr);
            std::tm utc{};
#ifdef _WIN32
            gmtime_s(&utc, &now);
#else
            gmtime_r(&now, &utc);
#endif
            std::ostringstream stream;
            stream << std::put_time(&utc, "%Y%m%d-%H%M%S");
            return stream.str();
        }
        catch (...)
        {
            return "unknown";
        }
    }

    std::string ReadTailForJson(const std::filesystem::path& path, const std::size_t maxLines) noexcept
    {
        try
        {
            std::ifstream file(path);
            if (!file.is_open())
            {
                return {};
            }

            std::deque<std::string> lines;
            std::string line;
            while (std::getline(file, line))
            {
                lines.push_back(line);
                while (lines.size() > maxLines)
                {
                    lines.pop_front();
                }
            }

            std::ostringstream output;
            bool first = true;
            for (const std::string& entry : lines)
            {
                if (!first)
                {
                    output << '\n';
                }
                first = false;
                output << entry;
            }
            return output.str();
        }
        catch (...)
        {
            return {};
        }
    }

    std::string FormatHexCode(const unsigned long code) noexcept
    {
        try
        {
            if (code == 0)
            {
                return {};
            }

            std::ostringstream stream;
            stream << "0x" << std::uppercase << std::hex << std::setw(8) << std::setfill('0') << code;
            return stream.str();
        }
        catch (...)
        {
            return {};
        }
    }

    void WriteTextFileNoThrow(const std::filesystem::path& path, const std::string& text) noexcept
    {
        try
        {
            std::ofstream file(path, std::ios::out | std::ios::trunc);
            if (file.is_open())
            {
                file << text;
            }
        }
        catch (...)
        {
        }
    }

    void WriteFatalErrorReport(const std::string& errorType,
        const std::string& message,
        int argc,
        char** argv,
        const unsigned long nativeExceptionCode = 0,
        const std::string& nativeExceptionAddress = {}) noexcept
    {
        try
        {
            const std::filesystem::path executablePath = GetExecutablePath();
            const std::filesystem::path packageRoot = executablePath.parent_path();
            std::error_code workingDirectoryError;
            const std::filesystem::path workingDirectory = std::filesystem::current_path(workingDirectoryError);
            const std::filesystem::path logsRoot = packageRoot / "Logs";
            const std::filesystem::path crashRoot = logsRoot / "CrashReports";
            std::error_code ec;
            std::filesystem::create_directories(logsRoot, ec);
            std::filesystem::create_directories(crashRoot, ec);

            const std::string timestampIso = CurrentUtcTimestampIso();
            const std::filesystem::path timestampedPath =
                crashRoot / (CurrentUtcTimestampFileSafe() + "-fatal-error.json");
            const std::string nativeCode = FormatHexCode(nativeExceptionCode);
            const std::string diagnosticTail = CrashReportPrivacy::RedactText(
                ReadTailForJson(logsRoot / "diagnostic_events.jsonl", 40), packageRoot, workingDirectory);
            const std::string runtimeLogTail = CrashReportPrivacy::RedactText(
                ReadTailForJson(logsRoot / "runtime.log", 80), packageRoot, workingDirectory);
            std::string buildId, packageProfile, activeScene;
            if (const Result<PackageManifest> manifest = PackageManifest::Load(executablePath.parent_path() / "Config" / "package_manifest.json"); manifest)
            {
                buildId = manifest.Value().buildId;
                packageProfile = manifest.Value().distribution;
            }
            const auto runtimeConfig = loadConfig(executablePath.parent_path() / "Config" / "runtime.cfg");
            if (const auto found = runtimeConfig.find("build_profile"); found != runtimeConfig.end()) packageProfile = found->second;
            if (const auto found = runtimeConfig.find("startup_scene"); found != runtimeConfig.end()) activeScene = found->second;

            std::ostringstream report;
            report
                << "{\n"
                << "  \"format\": \"MiniEngineFatalError\",\n"
                << "  \"version\": 3,\n"
                << "  \"generatedAtUtc\": \"" << EscapeJsonString(timestampIso) << "\",\n"
                << "  \"engineVersion\": \"" << EscapeJsonString(MiniEngineVersion::Version) << "\",\n"
                << "  \"buildId\": \"" << EscapeJsonString(buildId) << "\",\n"
                << "  \"packageProfile\": \"" << EscapeJsonString(packageProfile) << "\",\n"
                << "  \"scene\": \"" << EscapeJsonString(activeScene) << "\",\n"
                << "  \"errorType\": \"" << EscapeJsonString(errorType) << "\",\n"
                << "  \"message\": \"" << EscapeJsonString(message) << "\",\n"
                << "  \"nativeExceptionCode\": \"" << EscapeJsonString(nativeCode) << "\",\n"
                << "  \"nativeExceptionAddress\": \"" << EscapeJsonString(nativeExceptionAddress) << "\",\n"
                << "  \"executablePath\": \"" << EscapeJsonString(MiniEngine::PathEncoding::ToUtf8(executablePath.filename())) << "\",\n"
                << "  \"workingDirectory\": \"" << (workingDirectoryError ? "{Unavailable}" : "{Redacted}") << "\",\n"
                << "  \"arguments\": \"" << EscapeJsonString(BuildArgumentString(argc, argv, packageRoot, workingDirectory)) << "\",\n"
#ifdef _WIN32
                << "  \"processId\": " << static_cast<unsigned long>(GetCurrentProcessId()) << ",\n"
                << "  \"threadId\": " << static_cast<unsigned long>(GetCurrentThreadId()) << ",\n"
                << "  \"osVersion\": \"windows\",\n"
                << "  \"is64BitProcess\": " << (sizeof(void*) == 8 ? "true" : "false") << ",\n"
#else
                << "  \"processId\": 0,\n"
                << "  \"threadId\": 0,\n"
                << "  \"osVersion\": \"unknown\",\n"
                << "  \"is64BitProcess\": " << (sizeof(void*) == 8 ? "true" : "false") << ",\n"
#endif
                << "  \"processorCount\": " << std::thread::hardware_concurrency() << ",\n"
                << "  \"diagnosticEventsTail\": \"" << EscapeJsonString(diagnosticTail) << "\",\n"
                << "  \"runtimeLogTail\": \"" << EscapeJsonString(runtimeLogTail) << "\",\n"
                << "  \"timestampedReportPath\": \"" << EscapeJsonString(CrashReportPrivacy::PackageRelativeDisplayPath(timestampedPath, packageRoot)) << "\",\n"
                << "  \"recoveryHint\": \"Send Logs/fatal_error.json and Logs/CrashReports with a diagnostic bundle.\"\n"
                << "}\n";

            const std::string reportText = report.str();
            WriteTextFileNoThrow(logsRoot / "fatal_error.json", reportText);
            WriteTextFileNoThrow(timestampedPath, reportText);
        }
        catch (...)
        {
        }
    }

#ifdef _WIN32
    int g_LastArgc = 0;
    char** g_LastArgv = nullptr;

    LONG WINAPI MiniEngineUnhandledExceptionFilter(EXCEPTION_POINTERS* exceptionInfo) noexcept
    {
        unsigned long code = 0;
        std::string address;
        if (exceptionInfo != nullptr && exceptionInfo->ExceptionRecord != nullptr)
        {
            code = exceptionInfo->ExceptionRecord->ExceptionCode;
            std::ostringstream stream;
            stream << exceptionInfo->ExceptionRecord->ExceptionAddress;
            address = stream.str();
        }

        WriteFatalErrorReport(
            "win32_unhandled_exception",
            "A native Windows exception reached the MiniEngine top-level handler.",
            g_LastArgc,
            g_LastArgv,
            code,
            address);
        return EXCEPTION_EXECUTE_HANDLER;
    }
#endif

    const char* LaunchModeName(const LaunchMode mode)
    {
        switch (mode)
        {
        case LaunchMode::GameRuntime:
            return "GameRuntime";
        case LaunchMode::BuildProject:
            return "BuildProject";
        case LaunchMode::CreateProject:
            return "CreateProject";
        case LaunchMode::ValidateProject:
            return "ValidateProject";
        case LaunchMode::EditorShell:
        default:
            return "EditorShell";
        }
    }

    void AppendDiagnosticEvent(const std::filesystem::path& logsRoot,
        const std::string& eventName,
        const std::string& detail) noexcept
    {
        try
        {
            std::error_code ec;
            std::filesystem::create_directories(logsRoot, ec);
            std::ofstream events(logsRoot / "diagnostic_events.jsonl", std::ios::out | std::ios::app);
            if (!events.is_open())
            {
                return;
            }

            events
                << "{"
                << "\"format\":\"MiniEngineDiagnosticEvent\","
                << "\"version\":1,"
                << "\"engineVersion\":\"" << EscapeJsonString(MiniEngineVersion::Version) << "\","
                << "\"event\":\"" << EscapeJsonString(eventName) << "\","
                << "\"detail\":\"" << EscapeJsonString(detail) << "\""
                << "}\n";
        }
        catch (...)
        {
        }
    }

    bool ApplyPackagedRuntimeConfig(const std::filesystem::path& executableDir, RuntimeOptions& options)
    {
        const std::filesystem::path runtimeConfigPath = executableDir / "Config" / "runtime.cfg";
        if (!std::filesystem::exists(runtimeConfigPath))
        {
            return false;
        }

        const auto config = loadConfig(runtimeConfigPath);
        options.runtimeRoot = executableDir;
        options.assetDir = executableDir / "Assets";
        options.configDir = executableDir / "Config";
        auto resolveRuntimePath = [&](const std::string& stored, const bool requireExisting) -> std::filesystem::path
        {
            const Result<std::filesystem::path> resolved = SecurePath::ResolveContained(executableDir, stored, requireExisting);
            if (!resolved)
            {
                AppendDiagnosticEvent(executableDir / "Logs", "runtime_path_rejected", stored + ":" + resolved.Error().message);
                return {};
            }
            return resolved.Value();
        };

        if (const auto sceneIt = config.find("startup_scene"); sceneIt != config.end())
        {
            options.sceneOverride = resolveRuntimePath(sceneIt->second, true);
        }

        if (const auto assetIt = config.find("asset_dir"); assetIt != config.end())
        {
            options.assetDir = resolveRuntimePath(assetIt->second, true);
        }

        if (const auto configIt = config.find("config_dir"); configIt != config.end())
        {
            options.configDir = resolveRuntimePath(configIt->second, true);
        }

        if (const auto gameIt = config.find("game_id"); gameIt != config.end())
        {
            options.gameId = gameIt->second;
        }

        if (const auto widthIt = config.find("window_width"); widthIt != config.end())
        {
            options.windowWidth = std::max(320, ParseIntValue(widthIt->second, options.windowWidth));
        }
        if (const auto heightIt = config.find("window_height"); heightIt != config.end())
        {
            options.windowHeight = std::max(200, ParseIntValue(heightIt->second, options.windowHeight));
        }
        if (const auto fullscreenIt = config.find("fullscreen"); fullscreenIt != config.end())
        {
            options.fullscreen = ParseBoolValue(fullscreenIt->second, options.fullscreen);
        }
        if (const auto profileIt = config.find("render_profile"); profileIt != config.end())
        {
            options.renderProfile = profileIt->second;
        }
        if (const auto consoleIt = config.find("include_debug_console"); consoleIt != config.end())
        {
            options.includeDebugConsole = ParseBoolValue(consoleIt->second, options.includeDebugConsole);
        }

        options.launchMode = LaunchMode::GameRuntime;
        std::ostringstream detail;
        detail << "config=Config/runtime.cfg"
            << ";gameId=" << options.gameId
            << ";startupScene=" << CrashReportPrivacy::PackageRelativeDisplayPath(options.sceneOverride, executableDir)
            << ";assetDir=" << CrashReportPrivacy::PackageRelativeDisplayPath(options.assetDir, executableDir)
            << ";configDir=" << CrashReportPrivacy::PackageRelativeDisplayPath(options.configDir, executableDir)
            << ";renderProfile=" << options.renderProfile;
        AppendDiagnosticEvent(executableDir / "Logs", "runtime_config_applied", detail.str());
        return !options.sceneOverride.empty();
    }

    bool RunPackageSelfCheck(const std::filesystem::path& executableDir, const RuntimeOptions& options) noexcept
    {
        try
        {
            bool passed = true;
            const std::filesystem::path logsRoot = executableDir / "Logs";

            auto checkFile = [&](const std::filesystem::path& relativePath, const char* label)
                {
                    std::error_code ec;
                    const std::filesystem::path absolutePath = executableDir / relativePath;
                    const bool exists = std::filesystem::exists(absolutePath, ec) && !ec;
                    std::cout << "[RuntimeSelfCheck] " << (exists ? "Found " : "Missing ")
                        << label << ": " << relativePath.generic_string() << "\n";
                    if (!exists)
                    {
                        passed = false;
                        AppendDiagnosticEvent(logsRoot, "runtime_package_self_check_missing",
                            relativePath.generic_string());
                    }
                };

            checkFile("Config/runtime.cfg", "runtime config");
            checkFile("Config/runtime_manifest.json", "runtime manifest");
            checkFile("Config/package_manifest.json", "package integrity manifest");
            const Result<PackageManifest> packageManifest = PackageManifest::Load(executableDir / "Config" / "package_manifest.json");
            if (!packageManifest)
            {
                std::cerr << "[RuntimeSelfCheck] " << packageManifest.Error().message << "\n";
                AppendDiagnosticEvent(logsRoot, "runtime_package_integrity_failed", packageManifest.Error().message);
                passed = false;
            }
            else
            {
                const Result<void> integrity = packageManifest.Value().Validate(executableDir, true);
                if (!integrity)
                {
                    std::cerr << "[RuntimeSelfCheck] " << integrity.Error().message << ": " << integrity.Error().context << "\n";
                    AppendDiagnosticEvent(logsRoot, "runtime_package_integrity_failed", integrity.Error().message + ":" + integrity.Error().context);
                    passed = false;
                }
                else
                {
                    std::cout << "[RuntimeSelfCheck] Package integrity passed: " << packageManifest.Value().buildId << "\n";
                    AppendDiagnosticEvent(logsRoot, "runtime_package_integrity_passed", packageManifest.Value().buildId);
                }
            }

            if (options.assetDir.empty())
            {
                std::cerr << "[RuntimeSelfCheck] Missing asset directory setting.\n";
                AppendDiagnosticEvent(logsRoot, "runtime_package_self_check_missing", "asset_dir");
                passed = false;
            }
            else
            {
                std::error_code ec;
                const bool exists = std::filesystem::exists(options.assetDir, ec) && !ec;
                std::cout << "[RuntimeSelfCheck] " << (exists ? "Found " : "Missing ")
                    << "asset directory: " << options.assetDir.filename().generic_string() << "\n";
                if (!exists)
                {
                    AppendDiagnosticEvent(logsRoot, "runtime_package_self_check_missing",
                        CrashReportPrivacy::PackageRelativeDisplayPath(options.assetDir, executableDir));
                    passed = false;
                }
            }

            if (options.sceneOverride.empty())
            {
                std::cerr << "[RuntimeSelfCheck] Missing startup scene setting.\n";
                AppendDiagnosticEvent(logsRoot, "runtime_package_self_check_missing", "startup_scene");
                passed = false;
            }
            else
            {
                std::error_code ec;
                const bool exists = std::filesystem::exists(options.sceneOverride, ec) && !ec;
                std::cout << "[RuntimeSelfCheck] " << (exists ? "Found " : "Missing ")
                    << "startup scene: " << MiniEngine::PathEncoding::ToUtf8(options.sceneOverride.filename()) << "\n";
                if (!exists)
                {
                    AppendDiagnosticEvent(logsRoot, "runtime_package_self_check_missing",
                        MiniEngine::PathEncoding::ToUtf8(options.sceneOverride));
                    passed = false;
                }
            }

            AppendDiagnosticEvent(logsRoot, "runtime_package_self_check", passed ? "passed" : "failed");
            return passed;
        }
        catch (...)
        {
            AppendDiagnosticEvent(executableDir / "Logs", "runtime_package_self_check", "exception");
            return false;
        }
    }

    RuntimeOptions ParseRuntimeOptions(int argc, char** argv)
    {
        RuntimeOptions options;

        for (int i = 1; i < argc; ++i)
        {
            const std::string arg = argv[i];
            if (arg == "--game")
            {
                options.launchMode = LaunchMode::GameRuntime;
                if (i + 1 < argc && argv[i + 1][0] != '-')
                {
                    options.projectPath = MiniEngine::PathEncoding::FromUtf8(argv[++i]);
                }
            }
            else if (arg == "--project" && i + 1 < argc)
            {
                options.projectPath = MiniEngine::PathEncoding::FromUtf8(argv[++i]);
            }
            else if ((arg == "--build-project" || arg == "--build-prototype") && i + 1 < argc)
            {
                options.launchMode = LaunchMode::BuildProject;
                options.projectPath = MiniEngine::PathEncoding::FromUtf8(argv[++i]);
            }
            else if (arg == "--create-project" && i + 1 < argc)
            {
                options.launchMode = LaunchMode::CreateProject;
                options.projectPath = MiniEngine::PathEncoding::FromUtf8(argv[++i]);
            }
            else if (arg == "--validate-project" && i + 1 < argc)
            {
                options.launchMode = LaunchMode::ValidateProject;
                options.projectPath = MiniEngine::PathEncoding::FromUtf8(argv[++i]);
            }
            else if (arg == "--simulate-crash-report")
            {
                options.simulateCrashReport = true;
            }
            else if (arg == "--trusted-project-scripts")
            {
                options.trustedProjectScripts = true;
            }
            else if (arg == "--scene" && i + 1 < argc)
            {
                options.sceneOverride = MiniEngine::PathEncoding::FromUtf8(argv[++i]);
            }
            else if (!arg.empty() && arg[0] != '-')
            {
                const std::filesystem::path argumentPath = MiniEngine::PathEncoding::FromUtf8(arg.c_str());
                if (argumentPath.extension() == ".meproj")
                {
                    options.projectPath = argumentPath;
                    options.launchMode = LaunchMode::EditorShell;
                }
            }
        }

        return options;
    }

    void DrawRuntimeLogOverlay()
    {
        const auto& messages = EditorConsole::GetMessages();
        if (messages.empty())
        {
            return;
        }

        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(
            ImVec2(viewport->WorkPos.x + 16.0f, viewport->WorkPos.y + viewport->WorkSize.y - 16.0f),
            ImGuiCond_Always,
            ImVec2(0.0f, 1.0f));
        ImGui::SetNextWindowBgAlpha(0.72f);
        ImGui::SetNextWindowSizeConstraints(ImVec2(360.0f, 80.0f), ImVec2(640.0f, 260.0f));

        const ImGuiWindowFlags flags =
            ImGuiWindowFlags_NoDecoration |
            ImGuiWindowFlags_NoDocking |
            ImGuiWindowFlags_AlwaysAutoResize |
            ImGuiWindowFlags_NoSavedSettings |
            ImGuiWindowFlags_NoFocusOnAppearing |
            ImGuiWindowFlags_NoNav;

        if (!ImGui::Begin("Runtime Log Overlay", nullptr, flags))
        {
            ImGui::End();
            return;
        }

        ImGui::TextUnformatted("Runtime Log");
        ImGui::Separator();

        const std::size_t maxVisibleMessages = 6;
        const std::size_t startIndex = messages.size() > maxVisibleMessages ? messages.size() - maxVisibleMessages : 0;
        for (std::size_t index = startIndex; index < messages.size(); ++index)
        {
            const auto& message = messages[index];
            ImVec4 color = ImVec4(0.85f, 0.85f, 0.85f, 1.0f);
            if (message.level == LogLevel::Warning)
            {
                color = ImVec4(1.0f, 0.82f, 0.35f, 1.0f);
            }
            else if (message.level == LogLevel::Error)
            {
                color = ImVec4(1.0f, 0.45f, 0.40f, 1.0f);
            }

            ImGui::TextColored(color, "%s", message.text.c_str());
            if (message.hasScriptLocation && !message.scriptPath.empty())
            {
                ImGui::TextDisabled("%s:%d", message.scriptPath.c_str(), message.line);
            }
        }

        ImGui::End();
    }

    std::filesystem::path ResolveStartupScene(const RuntimeOptions& options)
    {
        const auto& project = ProjectManager::GetActive();

        if (!options.sceneOverride.empty())
        {
            return options.sceneOverride.is_absolute()
                ? options.sceneOverride
                : (!options.runtimeRoot.empty() ? options.runtimeRoot : project.rootPath) / options.sceneOverride;
        }

        if (!project.configPath.empty() && std::filesystem::exists(project.configPath))
        {
            const auto config = loadConfig(project.configPath);
            if (const auto it = config.find("startup_scene"); it != config.end())
            {
                const std::filesystem::path startup = it->second;
                return startup.is_absolute() ? startup : project.rootPath / startup;
            }
        }

        if (!project.startupScenePath.empty())
        {
            return project.startupScenePath.is_absolute()
                ? project.startupScenePath
                : project.rootPath / project.startupScenePath;
        }

        return project.scenePath;
    }

    std::optional<std::filesystem::path> FindEngineConfig(const RuntimeOptions& options)
    {
        std::vector<std::filesystem::path> candidates;

        if (!options.projectPath.empty())
        {
            const auto projectRoot = options.projectPath.has_extension()
                ? options.projectPath.parent_path()
                : options.projectPath;
            candidates.emplace_back(projectRoot / "engine.cfg");
            candidates.emplace_back(projectRoot / "Config" / "engine.cfg");
        }

        if (!options.runtimeRoot.empty())
        {
            candidates.emplace_back(options.runtimeRoot / "engine.cfg");
            if (!options.configDir.empty())
            {
                candidates.emplace_back(options.configDir / "engine.cfg");
            }
        }

        if (ProjectManager::HasActiveProject())
        {
            const auto& project = ProjectManager::GetActive();
            candidates.emplace_back(project.rootPath / "engine.cfg");
            candidates.emplace_back(project.rootPath / "Config" / "engine.cfg");
        }

        candidates.emplace_back(std::filesystem::current_path() / "engine.cfg");
        candidates.emplace_back(std::filesystem::current_path() / "Config" / "engine.cfg");
        candidates.emplace_back(std::filesystem::current_path() / "../Tests/engine.cfg");

        for (const auto& candidate : candidates)
        {
            if (!candidate.empty() && std::filesystem::exists(candidate))
            {
                return std::filesystem::weakly_canonical(candidate);
            }
        }

        return std::nullopt;
    }

    void DrawCenteredTuningCard(const char* title)
    {
        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(viewport->WorkPos);
        ImGui::SetNextWindowSize(viewport->WorkSize);
        ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration |
            ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoSavedSettings |
            ImGuiWindowFlags_NoBringToFrontOnFocus;

        ImGui::Begin("MiniEngine Machine Tuning", nullptr, flags);
        const ImVec2 windowSize = ImGui::GetWindowSize();
        const ImVec2 cardSize(
            std::max(300.0f, std::min(700.0f, windowSize.x - 40.0f)),
            std::max(260.0f, std::min(460.0f, windowSize.y - 40.0f)));
        ImGui::SetCursorPos(ImVec2(
            std::max(20.0f, (windowSize.x - cardSize.x) * 0.5f),
            std::max(20.0f, (windowSize.y - cardSize.y) * 0.5f)));

        ImGui::BeginChild("MachineTuningCard", cardSize, true);
        ImGui::TextUnformatted(title);
        ImGui::Separator();
    }

    bool CompleteCenteredTuningCard()
    {
        ImGui::EndChild();
        ImGui::End();
        return true;
    }

    void RenderImGuiPlatformWindowsIfNeeded()
    {
        if ((ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_ViewportsEnable) == 0)
        {
            return;
        }

        SDL_Window* backupCurrentWindow = SDL_GL_GetCurrentWindow();
        SDL_GLContext backupCurrentContext = SDL_GL_GetCurrentContext();

        ImGui::UpdatePlatformWindows();
        ImGui::RenderPlatformWindowsDefault();

        SDL_GL_MakeCurrent(backupCurrentWindow, backupCurrentContext);
    }

    bool RunFirstLaunchMachineTuning(SDL_Window* window,
        const std::filesystem::path& executableDir,
        const std::filesystem::path& configPath)
    {
        MachineTuningRequest request;
        request.configPath = configPath;
        request.reportPath = GetDefaultMachineTuningReportPath();
        request.progressPath = request.reportPath.parent_path() / "machine-tuning-progress.json";
        request.executableDir = executableDir;
        request.mode = "standard";
        request.force = true;

        auto future = std::async(std::launch::async, [request]()
            {
                return RunMachineTuning(request);
            });

        bool running = true;
        bool resultReady = false;
        bool fallbackWritten = false;
        MachineTuningSummary summary;

        while (running)
        {
            SDL_Event event;
            while (SDL_PollEvent(&event))
            {
                ImGui_ImplSDL2_ProcessEvent(&event);
                if (event.type == SDL_QUIT)
                {
                    return false;
                }
            }

            if (!resultReady &&
                future.wait_for(std::chrono::milliseconds(0)) == std::future_status::ready)
            {
                summary = future.get();
                resultReady = true;
                if (!summary.success && !std::filesystem::exists(configPath))
                {
                    fallbackWritten = WriteFallbackEngineConfig(configPath, summary.message);
                    summary.fallbackUsed = fallbackWritten;
                    summary.success = fallbackWritten;
                    summary.selectedAllocator = "Linear";
                }
            }

            ImGui_ImplOpenGL3_NewFrame();
            ImGui_ImplSDL2_NewFrame();
            ImGui::NewFrame();

            DrawCenteredTuningCard(resultReady ? "Machine Tuning Complete" : "Optimizing MiniEngine For This PC");
            if (!resultReady)
            {
                constexpr const char* phases[] = {
                    "allocator throughput",
                    "job worker scaling",
                    "3D transform updates",
                    "visibility culling",
                    "draw batch sorting"
                };
                const int phaseIndex = static_cast<int>(ImGui::GetTime() * 0.85f) % IM_ARRAYSIZE(phases);
                const MachineTuningProgress progress = ReadMachineTuningProgress(request.progressPath);
                const std::string phase = progress.phase.empty() ? phases[phaseIndex] : progress.phase;
                const float ratio = progress.ratio > 0.0
                    ? static_cast<float>(progress.ratio)
                    : (std::sin(static_cast<float>(ImGui::GetTime()) * 3.0f) + 1.0f) * 0.5f;
                ImGui::Spacing();
                ImGui::TextWrapped("First launch is benchmarking this PC through Tests.exe and writing engine.cfg.");
                ImGui::Spacing();
                ImGui::ProgressBar(ratio, ImVec2(-1.0f, 24.0f), phase.c_str());
                if (progress.elapsedMilliseconds > 0.0)
                {
                    ImGui::Text("Elapsed: %.1f s", progress.elapsedMilliseconds / 1000.0);
                    if (progress.estimatedRemainingMilliseconds > 0.0)
                    {
                        ImGui::SameLine();
                        ImGui::Text("Remaining: %.1f s", progress.estimatedRemainingMilliseconds / 1000.0);
                    }
                }
                ImGui::Spacing();
                ImGui::BulletText("Linear, Stack, Pool, and standard allocation paths");
                ImGui::BulletText("Job worker scaling for background engine work");
                ImGui::BulletText("3D/2D game-style transform, culling, and draw sorting probes");
                ImGui::BulletText("Machine-local config and tuning report");
                ImGui::BulletText("No project data is touched");
            }
            else
            {
                ImGui::Spacing();
                ImGui::TextWrapped("%s", summary.message.c_str());
                ImGui::Spacing();
                ImGui::Text("Allocator: %s",
                    summary.selectedAllocator.empty() ? "Linear" : summary.selectedAllocator.c_str());
                if (!summary.mode.empty())
                {
                    ImGui::Text("Mode: %s", summary.mode.c_str());
                }
                if (summary.selectedJobWorkerCount > 0)
                {
                    ImGui::Text("Job Workers: %d", summary.selectedJobWorkerCount);
                }
                if (summary.totalBenchmarkMilliseconds > 0.0)
                {
                    ImGui::Text("Benchmark Time: %.2f seconds", summary.totalBenchmarkMilliseconds / 1000.0);
                }
                ImGui::Text("Config: %s", MiniEngine::PathEncoding::ToUtf8(configPath).c_str());
                ImGui::Text("Report: %s", MiniEngine::PathEncoding::ToUtf8(request.reportPath).c_str());
                if (summary.fallbackUsed)
                {
                    ImGui::TextColored(ImVec4(1.0f, 0.80f, 0.35f, 1.0f),
                        "Safe fallback config was written. Build Tests.exe to tune later.");
                }
                if (!summary.probes.empty())
                {
                    ImGui::Spacing();
                    ImGui::TextUnformatted("Fastest probe samples:");
                    int shown = 0;
                    for (const MachineTuningProbeSummary& probe : summary.probes)
                    {
                        if (shown >= 6)
                        {
                            break;
                        }

                        const double milliseconds = static_cast<double>(probe.microseconds) / 1000.0;
                        if (probe.workerCount > 0)
                        {
                            ImGui::BulletText("%s: %.2f ms (%zu workers)", probe.name.c_str(), milliseconds, probe.workerCount);
                        }
                        else if (!probe.allocator.empty())
                        {
                            ImGui::BulletText("%s: %.2f ms (%s)", probe.name.c_str(), milliseconds, probe.allocator.c_str());
                        }
                        else
                        {
                            ImGui::BulletText("%s: %.2f ms", probe.name.c_str(), milliseconds);
                        }
                        ++shown;
                    }
                }
                ImGui::Spacing();
                if (ImGui::Button("Continue", ImVec2(160.0f, 32.0f)))
                {
                    running = false;
                }
            }
            CompleteCenteredTuningCard();

            ImGui::Render();
            int windowWidth = 1280;
            int windowHeight = 720;
            SDL_GetWindowSize(window, &windowWidth, &windowHeight);
            glViewport(0, 0, windowWidth, windowHeight);
            glClearColor(0.07f, 0.08f, 0.10f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);
            ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
            RenderImGuiPlatformWindowsIfNeeded();
            SDL_GL_SwapWindow(window);
        }

        return std::filesystem::exists(configPath);
    }
}


// ------------------------------------------------------------
// Main runtime
// ------------------------------------------------------------
int RunMiniEngine(int argc, char** argv) {
    RuntimeTelemetry telemetry;
    RuntimeOptions runtimeOptions = ParseRuntimeOptions(argc, argv);
    const std::filesystem::path executablePath = GetExecutablePath();
    const std::filesystem::path executableDir = executablePath.parent_path();
    const std::filesystem::path logsRoot = executableDir / "Logs";

    if (runtimeOptions.launchMode == LaunchMode::EditorShell &&
        executablePath.filename() == "Game.exe")
    {
        ApplyPackagedRuntimeConfig(executableDir, runtimeOptions);
    }

    const bool editorShellMode = runtimeOptions.launchMode == LaunchMode::EditorShell;
    const bool gameRuntimeMode = runtimeOptions.launchMode == LaunchMode::GameRuntime;
    AppendDiagnosticEvent(logsRoot, "process_start", LaunchModeName(runtimeOptions.launchMode));

    if (runtimeOptions.simulateCrashReport)
    {
        AppendDiagnosticEvent(logsRoot, "crash_report_simulation_requested", "manual QA");
        WriteFatalErrorReport("simulated", "Simulated fatal error report for crash-reporting QA.", argc, argv);
        std::cout << "[CrashReport] Simulated fatal report written to "
            << MiniEngine::PathEncoding::ToUtf8(logsRoot / "fatal_error.json") << "\n";
        return 0;
    }

    ScopedRuntimeLog runtimeLog;
    if (gameRuntimeMode)
    {
        runtimeLog.Open(executableDir / "Logs" / "runtime.log", runtimeOptions);
        if (!runtimeOptions.runtimeRoot.empty() || std::filesystem::exists(executableDir / "Config" / "runtime.cfg"))
            RunPackageSelfCheck(executableDir, runtimeOptions);
    }

    if (runtimeOptions.launchMode == LaunchMode::CreateProject)
    {
        AppendDiagnosticEvent(logsRoot, "create_project_requested", MiniEngine::PathEncoding::ToUtf8(runtimeOptions.projectPath));
        if (runtimeOptions.projectPath.empty())
        {
            std::cerr << "[Project] Missing project path for --create-project\n";
            AppendDiagnosticEvent(logsRoot, "create_project_failed", "missing project path");
            return -1;
        }

        ProjectManager::Create(runtimeOptions.projectPath, ProjectCreateOptions{});
        std::cout << "[Project] Created project at " << MiniEngine::PathEncoding::ToUtf8(runtimeOptions.projectPath) << "\n";
        AppendDiagnosticEvent(logsRoot, "create_project_succeeded", MiniEngine::PathEncoding::ToUtf8(runtimeOptions.projectPath));
        return 0;
    }

    if (runtimeOptions.launchMode == LaunchMode::BuildProject)
    {
        AppendDiagnosticEvent(logsRoot, "build_project_requested", MiniEngine::PathEncoding::ToUtf8(runtimeOptions.projectPath));
        std::string error;
        if (!PrototypeBuilder::Build(runtimeOptions.projectPath, &error))
        {
            std::cerr << "[Packaging] " << error << "\n";
            AppendDiagnosticEvent(logsRoot, "build_project_failed", error);
            return -1;
        }

        std::cout << "[Packaging] Project build created for " << MiniEngine::PathEncoding::ToUtf8(runtimeOptions.projectPath) << "\n";
        AppendDiagnosticEvent(logsRoot, "build_project_succeeded", MiniEngine::PathEncoding::ToUtf8(runtimeOptions.projectPath));
        return 0;
    }

    if (runtimeOptions.launchMode == LaunchMode::ValidateProject)
    {
        AppendDiagnosticEvent(logsRoot, "validate_project_requested", MiniEngine::PathEncoding::ToUtf8(runtimeOptions.projectPath));
        if (runtimeOptions.projectPath.empty())
        {
            std::cerr << "[Project] Missing project path for --validate-project\n";
            AppendDiagnosticEvent(logsRoot, "validate_project_failed", "missing project path");
            return -1;
        }

        if (!ProjectManager::Load(runtimeOptions.projectPath))
        {
            std::cerr << "[Project] Failed validation load: " << MiniEngine::PathEncoding::ToUtf8(runtimeOptions.projectPath) << "\n";
            AppendDiagnosticEvent(logsRoot, "validate_project_failed", MiniEngine::PathEncoding::ToUtf8(runtimeOptions.projectPath));
            return -1;
        }

        std::cout << "[Project] Validation load passed for " << MiniEngine::PathEncoding::ToUtf8(runtimeOptions.projectPath) << "\n";
        AppendDiagnosticEvent(logsRoot, "validate_project_succeeded", MiniEngine::PathEncoding::ToUtf8(runtimeOptions.projectPath));
        return 0;
    }

    // ---------------- SDL / OpenGL Init ----------------
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        std::cerr << "Failed to init SDL: " << SDL_GetError() << std::endl;
        AppendDiagnosticEvent(logsRoot, "sdl_init_failed", SDL_GetError());
        return -1;
    }
    AppendDiagnosticEvent(logsRoot, "sdl_init_succeeded", "video");

    std::unique_ptr<StartupScreen> startupScreen;
    std::string currentProjectPath;
    AppState appState = gameRuntimeMode ? AppState::Editor : AppState::Startup;
    if (editorShellMode)
    {
        startupScreen = std::make_unique<StartupScreen>();
        RecentProjects::Load();
    }

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);

    Uint32 windowFlags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE;
    if (gameRuntimeMode && runtimeOptions.fullscreen)
    {
        windowFlags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
    }

    SDL_Window* window = SDL_CreateWindow("MiniEngine",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        runtimeOptions.windowWidth, runtimeOptions.windowHeight, windowFlags);

    if (!window) {
        std::cerr << "Failed to create SDL window: " << SDL_GetError() << std::endl;
        AppendDiagnosticEvent(logsRoot, "window_create_failed", SDL_GetError());
        return -1;
    }

    SDL_GLContext gl_context = SDL_GL_CreateContext(window);
    if (!gl_context) {
        std::cerr << "Failed to create OpenGL context: " << SDL_GetError() << std::endl;
        AppendDiagnosticEvent(logsRoot, "gl_context_create_failed", SDL_GetError());
        return -1;
    }

    SDL_GL_MakeCurrent(window, gl_context);
    SDL_GL_SetSwapInterval(1); // Enable VSync

    // ---------------- GLEW Init ----------------
    glewExperimental = GL_TRUE;
    GLenum glewStatus = glewInit();
    if (glewStatus != GLEW_OK) {
        std::cerr << "GLEW init error: " << glewGetErrorString(glewStatus) << std::endl;
        const auto* glewMessage = glewGetErrorString(glewStatus);
        AppendDiagnosticEvent(logsRoot, "glew_init_failed",
            glewMessage != nullptr ? reinterpret_cast<const char*>(glewMessage) : "unknown");
        return -1;
    }

    std::cout << "[OpenGL] Version: " << glGetString(GL_VERSION) << "\n";
    std::cout << "[OpenGL] Vendor: " << glGetString(GL_VENDOR) << "\n";
    std::cout << "[OpenGL] Renderer: " << glGetString(GL_RENDERER) << "\n";
    std::cout << "[GLEW] Version: " << glewGetString(GLEW_VERSION) << "\n";
    const auto* glRenderer = glGetString(GL_RENDERER);
    AppendDiagnosticEvent(logsRoot, "graphics_init_succeeded",
        glRenderer != nullptr ? reinterpret_cast<const char*>(glRenderer) : "unknown");

    // ---------------- Renderer / Camera Init ----------------
    Renderer renderer;
    renderer.Init();
    SDL_DisplayMode displayMode{};
    const int displayIndex = SDL_GetWindowDisplayIndex(window);
    if (displayIndex >= 0) SDL_GetCurrentDisplayMode(displayIndex, &displayMode);
    const char* gpuVendorText = reinterpret_cast<const char*>(glGetString(GL_VENDOR));
    const char* gpuRendererText = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    const HardwareProfile hardwareProfile = ScalabilityResolver::ProbeLocal(
        renderer.GetCapabilities(), gpuVendorText != nullptr ? gpuVendorText : "",
        gpuRendererText != nullptr ? gpuRendererText : "", displayMode.w, displayMode.h, displayMode.refresh_rate);
    QualityBudgets activeQualityBudgets = ScalabilityResolver::Budgets(QualityPreset::Balanced);
    DynamicResolutionController dynamicResolution;
    auto applyRenderProfile = [&](const std::string& storedProfile)
        {
            const std::string requestedProfile = storedProfile == "RetroPSX" ? "psx-clean" :
                (storedProfile == "Modern" ? "modern-balanced" : storedProfile);
            RenderProfileAsset customProfile;
            const RenderProfileAsset* selectedProfile = RenderProfileAsset::FindPreset(requestedProfile);
            std::string profileError;
            if (selectedProfile == nullptr && std::filesystem::path(requestedProfile).extension() == ".renderprofile")
            {
                const std::filesystem::path profilePath = std::filesystem::path(requestedProfile).is_absolute()
                    ? std::filesystem::path(requestedProfile) : executableDir / requestedProfile;
                if (RenderProfileAsset::Load(profilePath, customProfile, profileError)) selectedProfile = &customProfile;
            }
            const auto requestedQuality = selectedProfile == nullptr ? QualityPreset::Balanced
                : selectedProfile->quality == RenderQualityTier::Low ? QualityPreset::Low
                : selectedProfile->quality == RenderQualityTier::High ? QualityPreset::High
                : selectedProfile->quality == RenderQualityTier::Ultra ? QualityPreset::Ultra : QualityPreset::Balanced;
            ScalabilityResolution resolved;
            if (selectedProfile != nullptr) resolved = ScalabilityResolver::Resolve(*selectedProfile, requestedQuality, hardwareProfile);
            if (selectedProfile == nullptr || !renderer.ApplyRenderProfile(resolved.renderProfile, &profileError))
            {
                std::cerr << "[RenderProfile] Could not apply '" << requestedProfile << "': " << profileError
                    << ". Falling back to Modern Balanced.\n";
                if (const auto* fallback = RenderProfileAsset::FindPreset("modern-balanced")) renderer.ApplyRenderProfile(*fallback, nullptr);
                return false;
            }
            activeQualityBudgets = resolved.budgets;
            dynamicResolution.Configure(activeQualityBudgets.minimumResolutionScale, activeQualityBudgets.maximumResolutionScale,
                1000.0f / static_cast<float>(std::max(activeQualityBudgets.targetFramesPerSecond, 1)));
            renderer.SetDynamicResolutionScale(activeQualityBudgets.maximumResolutionScale);
            renderer.SetParticleBudget(static_cast<std::size_t>(activeQualityBudgets.particles));
            std::cout << "[RenderProfile] Applied " << selectedProfile->name << " (" << selectedProfile->id
                << ") with " << ScalabilityResolver::Name(resolved.applied) << " budgets\n";
            for (const auto& fallbackReason : resolved.fallbacks) std::cout << "[Scalability] " << fallbackReason << "\n";
            return true;
        };
    applyRenderProfile(runtimeOptions.renderProfile);

    Camera camera;
    camera.SetAspect(static_cast<float>(runtimeOptions.windowWidth), static_cast<float>(runtimeOptions.windowHeight));

    auto applyProjectSettings = [&](const Project& project)
        {
            EngineSettings settings;
            if (!SettingsManager::Load(project.rootPath / "Config" / "settings.json", settings))
            {
                return;
            }

            renderer.gamma = settings.runtime.gamma;
            renderer.exposure = settings.runtime.exposure;
            renderer.vignette = settings.runtime.vignette;
        };

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    ImGuiIO& io = ImGui::GetIO();
    if (editorShellMode)
    {
        io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
        io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;
    }

    EditorTheme::Apply(EditorThemeSettings{});
    ImGui_ImplSDL2_InitForOpenGL(window, gl_context);
    ImGui_ImplOpenGL3_Init("#version 330");

    SDL_ShowCursor(SDL_TRUE);
    SDL_SetRelativeMouseMode(SDL_FALSE);

    bool rightMouseHeld = false;

    // ---------------- Engine Init ----------------
    auto configPath = FindEngineConfig(runtimeOptions);
    if (editorShellMode)
    {
        const std::filesystem::path targetConfigPath = configPath.value_or(GetDefaultEngineConfigPath());
        const MachineTuningConfigHealth configHealth = InspectEngineConfig(targetConfigPath);
        if (configHealth.shouldTune)
        {
            std::cout << "[Startup] " << configHealth.message << "\n";
            for (const std::string& warning : configHealth.warnings)
            {
                std::cout << "[Startup] " << warning << "\n";
            }
            if (RunFirstLaunchMachineTuning(window, executableDir, targetConfigPath))
            {
                configPath = targetConfigPath;
            }
        }
    }

    auto config = configPath.has_value()
        ? loadConfig(*configPath)
        : std::unordered_map<std::string, std::string>{};
    if (configPath.has_value())
    {
        const MachineTuningConfigHealth configHealth = InspectEngineConfig(*configPath);
        std::cout << "[Startup] Engine config: " << MiniEngine::PathEncoding::ToUtf8(configPath->filename()) << "\n";
        std::cout << "[Startup] Machine profile: "
            << (configHealth.schemaCurrent ? "schema current" : "schema stale")
            << ", " << (configHealth.machineTuned ? "tuned" : "fallback")
            << ", workers=" << configHealth.jobWorkerCount << "\n";
        for (const std::string& warning : configHealth.warnings)
        {
            std::cerr << "[Startup] Machine profile warning: " << warning << "\n";
        }
    }
    auto allocator = createAllocator(config);
    const std::string allocatorName = config.count("allocator") != 0 ? config["allocator"] : "Linear";
	std::cout << "[Main] Allocator created: " << allocatorName << "\n";
    ProfilerOverlay profiler(allocator.get());
    const unsigned int hardwareThreads = std::max(2u, std::thread::hardware_concurrency());
    unsigned int jobWorkerCount = hardwareThreads - 1u;
    if (const auto workerIt = config.find("job_worker_count"); workerIt != config.end())
    {
        jobWorkerCount = static_cast<unsigned int>(
            std::max(1, ParseIntValue(workerIt->second, static_cast<int>(jobWorkerCount))));
    }
    std::cout << "[Main] Job workers: " << jobWorkerCount << "\n";
    JobSystem jobSystem(jobWorkerCount);

    EntityManager entities(64);
    ComponentManager components;
    components.RegisterComponent<TransformComponent>("TransformComponent");
    components.RegisterComponent<PhysicsComponent>("PhysicsComponent");
    components.RegisterComponent<ScriptComponent>("ScriptComponent");
    components.RegisterComponent<PlayerControllerComponent>("PlayerControllerComponent");
    components.RegisterComponent<CameraFollowComponent>("CameraFollowComponent");
    components.RegisterComponent<ColliderComponent>("ColliderComponent");
    components.RegisterComponent<MaterialComponent>("MaterialComponent");
    components.RegisterComponent<MeshComponent>("MeshComponent");
    components.RegisterComponent<LightComponent>("LightComponent");
    components.RegisterComponent<HierarchyComponent>("HierarchyComponent");
    components.RegisterComponent<TagComponent>("TagComponent");
    components.RegisterComponent<AnimationComponent>("AnimationComponent");
    components.RegisterComponent<AudioSourceComponent>("AudioSourceComponent");
    components.RegisterComponent<AudioListenerComponent>("AudioListenerComponent");
    components.RegisterComponent<StaticSceneComponent>("StaticSceneComponent");
    components.RegisterComponent<PostProcessVolumeComponent>("PostProcessVolumeComponent");
    components.RegisterComponent<EnvironmentComponent>("EnvironmentComponent");
    components.RegisterComponent<ParticleEffectComponent>("ParticleEffectComponent");
    components.RegisterComponent<ScenePersistenceComponent>("ScenePersistenceComponent");
    components.RegisterComponent<NavAgentComponent>("NavAgentComponent");
    components.RegisterComponent<NavWaypointComponent>("NavWaypointComponent");
    components.RegisterComponent<PopulationComponent>("PopulationComponent");
    components.RegisterComponent<RuntimeUIComponent>("RuntimeUIComponent");
    components.RegisterComponent<DialogueComponent>("DialogueComponent");

	components.DumpRegisteredComponents();

    InputSystem inputSystem;
    inputSystem.Init();
   

    // Default gameplay bindings; project Config/input_bindings.json can override them.
    inputSystem.BindAction("MoveForward", SDL_SCANCODE_W);
    inputSystem.BindAction("MoveBackward", SDL_SCANCODE_S);
    inputSystem.BindAction("MoveLeft", SDL_SCANCODE_A);
    inputSystem.BindAction("MoveRight", SDL_SCANCODE_D);
    inputSystem.BindAction("Jump", SDL_SCANCODE_SPACE);
    inputSystem.BindAction("Interact", SDL_SCANCODE_E);
    inputSystem.BindAction("Fire", SDL_SCANCODE_LCTRL);
    inputSystem.BindAction("Pause", SDL_SCANCODE_ESCAPE);
    inputSystem.BindAction("ToggleCamera", SDL_SCANCODE_TAB);

    inputSystem.BindAxis("MoveZ", "MoveForward", "MoveBackward");
    inputSystem.BindAxis("MoveX", "MoveRight", "MoveLeft");

    ScriptSystem scriptSystem;
    ScriptSecurityPolicy scriptSecurity;
    scriptSecurity.trustedProject = runtimeOptions.trustedProjectScripts;
    scriptSystem.ConfigureSecurity(scriptSecurity);
    if (scriptSecurity.trustedProject)
    {
        std::cerr << "[ScriptSecurity] Trusted project capabilities enabled explicitly for this launch.\n";
    }
    scriptSystem.Init(&components, &entities);
    scriptSystem.SetInputSystem(&inputSystem);
    AudioSystem audioSystem;
    audioSystem.Init();
    audioSystem.SetVoiceLimit(static_cast<std::size_t>(activeQualityBudgets.audioVoices));
    scriptSystem.SetAudioSystem(&audioSystem);
    EventBus::Subscribe("AnimationAudioEvent", [&audioSystem](const EngineEvent& event)
        {
            if (!event.payload.empty())
            {
                audioSystem.PlayOneShot(event.payload);
            }
        });

	//RunLuaSmokeTest();

    AsyncLoader loader(jobSystem);
    StreamingManager streamer(jobSystem);
    const QualityPreset streamingQuality = renderer.GetActiveRenderProfile().quality == RenderQualityTier::Low ? QualityPreset::Low
        : renderer.GetActiveRenderProfile().quality == RenderQualityTier::High ? QualityPreset::High
        : renderer.GetActiveRenderProfile().quality == RenderQualityTier::Ultra ? QualityPreset::Ultra
        : QualityPreset::Balanced;
    streamer.ConfigureBudget(ResolveStreamingBudget(streamingQuality));

    bool running = true;
    bool restartAfterShutdown = false;
    SDL_Event event;
    auto last = std::chrono::high_resolution_clock::now();

    std::unique_ptr<Editor> editor;
    EntityMeta runtimeMeta;
    SceneTransitionManager sceneTransitions;
    std::optional<std::filesystem::path> pendingSceneLoad;

    auto loadSceneIntoRuntime = [&](const std::filesystem::path& scenePath)
        {
            if (scenePath.empty() || !std::filesystem::exists(scenePath))
            {
                std::cerr << "[Runtime] Scene not found: " << MiniEngine::PathEncoding::ToUtf8(scenePath) << "\n";
                AppendDiagnosticEvent(logsRoot, "runtime_scene_missing", CrashReportPrivacy::PackageRelativeDisplayPath(scenePath, executableDir));
                return false;
            }

            const auto sceneLoadStart = std::chrono::high_resolution_clock::now();
            const SceneTransitionResult transition = sceneTransitions.LoadScene(scenePath, entities, components, runtimeMeta);
            if (!transition.success)
            {
                std::cerr << "[Runtime] " << transition.message << "\n";
                AppendDiagnosticEvent(logsRoot, "runtime_scene_load_failed", transition.message);
                return false;
            }

            for (EntityID id = 0; id < entities.GetMaxEntities(); ++id)
            {
                const Entity entity = entities.GetEntity(id);
                if (!entities.IsAlive(entity) || !components.HasComponent<ScriptComponent>(entity))
                {
                    continue;
                }

                auto& script = components.GetComponent<ScriptComponent>(entity);
                if (!script.ScriptPath.empty() || !script.VisualGraphPath.empty())
                {
                    scriptSystem.LoadScript(script);
                }
            }

            telemetry.sceneLoadMilliseconds =
                std::chrono::duration<double, std::milli>(
                    std::chrono::high_resolution_clock::now() - sceneLoadStart).count();
            telemetry.loadedScene = CrashReportPrivacy::PackageRelativeDisplayPath(scenePath, executableDir);
            std::cout << "[Runtime] Loaded scene: " << MiniEngine::PathEncoding::ToUtf8(scenePath)
                << " (" << transition.restoredObjects << " persistent restored)\n";
            AppendDiagnosticEvent(logsRoot, "runtime_scene_loaded", transition.message);
            return true;
        };

    auto resolveSceneByBuildIndex = [&](const int buildIndex) -> std::optional<std::filesystem::path>
        {
            if (!ProjectManager::HasActiveProject())
            {
                return std::nullopt;
            }

            const auto& project = ProjectManager::GetActive();
            for (const auto& buildScene : project.buildScenes)
            {
                if (!buildScene.included || buildScene.buildIndex != buildIndex)
                {
                    continue;
                }

                for (const auto& scene : project.scenes)
                {
                    if (scene.id == buildScene.sceneId)
                    {
                        return scene.path;
                    }
                }
            }

            return std::nullopt;
        };

    auto tryParseBuildIndex = [](const std::string& text, int& outValue) -> bool
        {
            if (text.empty())
            {
                return false;
            }

            char* end = nullptr;
            const long parsedValue = std::strtol(text.c_str(), &end, 10);
            if (end == text.c_str() || (end != nullptr && *end != '\0'))
            {
                return false;
            }

            outValue = static_cast<int>(parsedValue);
            return true;
        };

    auto resolveSceneByName = [&](const std::string& sceneName) -> std::optional<std::filesystem::path>
        {
            if (!ProjectManager::HasActiveProject() || sceneName.empty())
            {
                return std::nullopt;
            }

            const auto& project = ProjectManager::GetActive();
            for (const auto& scene : project.scenes)
            {
                if (_stricmp(scene.name.c_str(), sceneName.c_str()) == 0 ||
                    _stricmp(scene.path.stem().string().c_str(), sceneName.c_str()) == 0)
                {
                    return scene.path;
                }
            }

            return std::nullopt;
        };

    EventBus::Subscribe("LoadSceneByBuildIndex", [&](const EngineEvent& event)
        {
            int buildIndex = -1;
            if (tryParseBuildIndex(event.payload, buildIndex))
            {
                pendingSceneLoad = resolveSceneByBuildIndex(buildIndex);
            }
        });

    EventBus::Subscribe("LoadSceneByName", [&](const EngineEvent& event)
        {
            pendingSceneLoad = resolveSceneByName(event.payload);
        });

    if (editorShellMode)
    {
        editor = std::make_unique<Editor>(&entities, &components, &renderer, &camera, &streamer, &scriptSystem, &inputSystem);

        if (!runtimeOptions.projectPath.empty() &&
            runtimeOptions.projectPath.extension() == ".meproj")
        {
            AppendDiagnosticEvent(logsRoot, "editor_project_load_requested",
                MiniEngine::PathEncoding::ToUtf8(runtimeOptions.projectPath));
            if (ProjectManager::Load(runtimeOptions.projectPath))
            {
                std::cout << "[Project] Opened project from command line: "
                    << MiniEngine::PathEncoding::ToUtf8(runtimeOptions.projectPath) << "\n";
                AppendDiagnosticEvent(logsRoot, "editor_project_load_succeeded",
                    MiniEngine::PathEncoding::ToUtf8(runtimeOptions.projectPath));
                RecentProjects::Add(runtimeOptions.projectPath);
                applyProjectSettings(ProjectManager::GetActive());
                inputSystem.LoadBindings((ProjectManager::GetActive().rootPath / "Config" / "input_bindings.json").string());
                editor->LoadActiveProjectScene();
                appState = AppState::Editor;
            }
            else
            {
                std::cerr << "[Project] Failed to open project: " << MiniEngine::PathEncoding::ToUtf8(runtimeOptions.projectPath) << "\n";
                AppendDiagnosticEvent(logsRoot, "editor_project_load_failed",
                    MiniEngine::PathEncoding::ToUtf8(runtimeOptions.projectPath));
                running = false;
            }
        }
    }
    else
    {
        const auto projectLoadStart = std::chrono::high_resolution_clock::now();
        if (!runtimeOptions.runtimeRoot.empty())
        {
            const std::filesystem::path runtimeConfigPath = runtimeOptions.configDir.empty()
                ? runtimeOptions.runtimeRoot / "Config" / "game.cfg"
                : runtimeOptions.configDir / "game.cfg";
            AppendDiagnosticEvent(logsRoot, "runtime_layout_load_requested",
                CrashReportPrivacy::PackageRelativeDisplayPath(runtimeOptions.runtimeRoot, executableDir));
            ProjectManager::LoadRuntimeLayout(
                runtimeOptions.gameId,
                runtimeOptions.runtimeRoot,
                runtimeOptions.assetDir.empty() ? runtimeOptions.runtimeRoot / "Assets" : runtimeOptions.assetDir,
                runtimeOptions.sceneOverride,
                runtimeConfigPath);
            std::ostringstream layoutDetail;
            layoutDetail << "root=" << CrashReportPrivacy::PackageRelativeDisplayPath(runtimeOptions.runtimeRoot, executableDir)
                << ";scene=" << CrashReportPrivacy::PackageRelativeDisplayPath(runtimeOptions.sceneOverride, executableDir)
                << ";assets=" << CrashReportPrivacy::PackageRelativeDisplayPath(runtimeOptions.assetDir, executableDir)
                << ";config=" << CrashReportPrivacy::PackageRelativeDisplayPath(runtimeConfigPath, executableDir)
                << ";renderProfile=" << runtimeOptions.renderProfile;
            AppendDiagnosticEvent(logsRoot, "runtime_layout_loaded", layoutDetail.str());
        }
        else
        {
            AppendDiagnosticEvent(logsRoot, "runtime_project_load_requested",
                MiniEngine::PathEncoding::ToUtf8(runtimeOptions.projectPath));
            if (runtimeOptions.projectPath.empty() || !ProjectManager::Load(runtimeOptions.projectPath))
            {
                std::cerr << "[Runtime] Failed to load project for --game mode.\n";
                AppendDiagnosticEvent(logsRoot, "runtime_project_load_failed",
                    MiniEngine::PathEncoding::ToUtf8(runtimeOptions.projectPath));
                running = false;
            }
            else
            {
                AppendDiagnosticEvent(logsRoot, "runtime_project_load_succeeded",
                    MiniEngine::PathEncoding::ToUtf8(runtimeOptions.projectPath));
            }
        }
        telemetry.projectLoadMilliseconds =
            std::chrono::duration<double, std::milli>(
                std::chrono::high_resolution_clock::now() - projectLoadStart).count();

        if (running)
        {
            if (runtimeOptions.runtimeRoot.empty()) applyRenderProfile(ProjectManager::GetActive().buildProfile.renderProfile);
            applyProjectSettings(ProjectManager::GetActive());
            inputSystem.LoadBindings((ProjectManager::GetActive().rootPath / "Config" / "input_bindings.json").string());
            const std::filesystem::path startupScene = ResolveStartupScene(runtimeOptions);
            loadSceneIntoRuntime(startupScene);
        }
    }

    int windowW = runtimeOptions.windowWidth;
    int windowH = runtimeOptions.windowHeight;

    // ---------------- Main Loop ----------------
    while (running) {

        /*ImGuiIO& io = ImGui::GetIO();

        bool allowGameplayInput =
            editor.GetEngineMode() == EngineMode::Play &&
            !io.WantCaptureKeyboard &&
            !io.WantCaptureMouse;

        inputSystem.SetGameplayEnabled(allowGameplayInput);*/
        inputSystem.BeginFrame();
        const bool gameplayHotkeysActive =
            gameRuntimeMode ||
            (editor != nullptr && editor->GetEngineMode() == EngineMode::Play);
        // --- Input events ---

      

        while (SDL_PollEvent(&event)) {
            ImGui_ImplSDL2_ProcessEvent(&event);
            if (event.type == SDL_QUIT)
                running = false;

            if (event.type == SDL_WINDOWEVENT &&
                (event.window.event == SDL_WINDOWEVENT_RESIZED ||
                    event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED))
            {
                //  Handle window resizing dynamically
                SDL_GetWindowSize(window, &windowW, &windowH);
                camera.SetAspect((float)windowW, (float)windowH);
            }

            if (event.type == SDL_KEYDOWN && !event.key.repeat)
            {
                inputSystem.OnKeyDown(event.key.keysym.scancode);

                if (gameplayHotkeysActive && event.key.keysym.scancode == SDL_SCANCODE_F5 && ProjectManager::HasActiveProject())
                {
                    const auto savePath = ProjectManager::GetActive().rootPath / "Saves" / "quicksave.sav";
                    std::filesystem::create_directories(savePath.parent_path());
                    SaveGameManager::Save(savePath, entities, components, runtimeMeta);
                    EditorConsole::Log("[SaveGame] Saved quicksave to " + savePath.string());
                }
                if (gameplayHotkeysActive && event.key.keysym.scancode == SDL_SCANCODE_F9 && ProjectManager::HasActiveProject())
                {
                    const auto savePath = ProjectManager::GetActive().rootPath / "Saves" / "quicksave.sav";
                    SaveGameManager::Load(savePath, entities, components, runtimeMeta);
                    EditorConsole::Log("[SaveGame] Loaded quicksave from " + savePath.string());
                }
            }
            else if (event.type == SDL_KEYUP)
            {
                inputSystem.OnKeyUp(event.key.keysym.scancode);
            }

            if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_RIGHT) {
                rightMouseHeld = true;
                SDL_SetRelativeMouseMode(SDL_TRUE);
            }
            if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_RIGHT) {
                rightMouseHeld = false;
                SDL_SetRelativeMouseMode(SDL_FALSE);
            }
            if (event.type == SDL_MOUSEMOTION && rightMouseHeld)
            {
                inputSystem.OnMouseMove(
                    (float)event.motion.xrel,
                    (float)event.motion.yrel
                );
            }

            if (inputSystem.Pressed("Jump"))
            {
                EditorConsole::Log("[Input] Jump pressed");
            }

            if (inputSystem.Held("MoveForward"))
            {
                EditorConsole::Log("[Input] Holding MoveForward");
            }
        }

        

        auto now = std::chrono::high_resolution_clock::now();
        float dt = std::chrono::duration<float>(now - last).count();
        last = now;
        if (gameRuntimeMode)
        {
            telemetry.RecordFrame(dt);
            if (renderer.GetActiveRenderProfile().pipeline == RenderPipelineFamily::ModernForward)
                renderer.SetDynamicResolutionScale(dynamicResolution.RecordFrame(dt * 1000.0f));
        }


        const bool gameplayActive =
            gameRuntimeMode ||
            (editor != nullptr && editor->GetEngineMode() == EngineMode::Play);

        const bool editorPlayMode =
            editor != nullptr && editor->GetEngineMode() == EngineMode::Play;

        const float gameplayDelta = editorPlayMode
            ? editor->ResolvePlaySimulationDelta(dt)
            : dt;
        const bool simulationActive = gameRuntimeMode ||
            (editorPlayMode && gameplayDelta > 0.0f);
        const bool deliverGameplayEvents = gameplayActive &&
            (!editorPlayMode || !editor->ArePlayEventsPaused());
        inputSystem.SetGameplayEnabled(deliverGameplayEvents);

        static std::uint64_t replayTick = 0;
        if (simulationActive)
        {
            ++replayTick;
            if (editorPlayMode)
            {
                for (const auto& [actionName, action] : inputSystem.GetActions())
                {
                    (void)action;
                    if (inputSystem.Pressed(actionName))
                        editor->RecordPlayInput(replayTick, actionName, true);
                }
            }
        }

        const bool editorCameraActive =
            !gameplayActive &&
            !gameRuntimeMode &&
            rightMouseHeld &&
            appState == AppState::Editor;

        if (editorCameraActive)
        {
            const Uint8* keyboardState = SDL_GetKeyboardState(nullptr);
            camera.Update(
                keyboardState[SDL_SCANCODE_W] != 0,
                keyboardState[SDL_SCANCODE_S] != 0,
                keyboardState[SDL_SCANCODE_A] != 0,
                keyboardState[SDL_SCANCODE_D] != 0,
                keyboardState[SDL_SCANCODE_E] != 0,
                keyboardState[SDL_SCANCODE_Q] != 0,
                inputSystem.GetMouseDX(),
                inputSystem.GetMouseDY(),
                dt);
        }

        if (simulationActive)
        {
            if (editorPlayMode)
            {
                scriptSystem.AutoReloadModifiedScripts(entities, components);
            }

            HierarchySystem::Update(entities, components);

            AnimationSystem::Update(
                entities,
                components,
                gameplayDelta
            );

            NavigationSystem::Update(
                entities,
                components,
                gameplayDelta
            );

            PopulationSystem::Update(
                entities,
                components,
                gameplayDelta
            );

            PlayerControllerSystem::Update(
                entities,
                components,
                inputSystem,
                camera,
                gameplayDelta
            );

            PhysicsSystem::Update(
                entities,
                components,
                gameplayDelta
            );

            CameraControllerSystem::Update(
                entities,
                components,
                camera,
                gameplayDelta
            );

            scriptSystem.BeginFrame();
            static float scriptFixedAccumulator = 0.0f;
            constexpr float scriptFixedStep = 1.0f / 60.0f;
            scriptFixedAccumulator = std::min(scriptFixedAccumulator + gameplayDelta, scriptFixedStep * 4.0f);
            while (scriptFixedAccumulator >= scriptFixedStep)
            {
                for (EntityID id = 0; id < entities.GetMaxEntities(); ++id)
                {
                    const Entity entity = entities.GetEntity(id);
                    if (entities.IsAlive(entity) && components.HasComponent<ScriptComponent>(entity))
                        scriptSystem.FixedUpdate(entity, components.GetComponent<ScriptComponent>(entity), scriptFixedStep);
                }
                scriptFixedAccumulator -= scriptFixedStep;
            }
            for (EntityID id = 0; id < entities.GetMaxEntities(); ++id)
            {
                const Entity entity = entities.GetEntity(id);
                if (!entities.IsAlive(entity) || !components.HasComponent<ScriptComponent>(entity)) continue;
                auto& script = components.GetComponent<ScriptComponent>(entity);
                scriptSystem.Update(entity, script, gameplayDelta);
                for (const auto& [actionName, action] : inputSystem.GetActions())
                {
                    (void)action;
                    if (inputSystem.Pressed(actionName))
                        scriptSystem.NotifyInput(entity, script, actionName);
                }
            }
            scriptSystem.EndFrame();

            audioSystem.Update(entities, components);
        }

        if (pendingSceneLoad.has_value())
        {
            const auto nextScene = *pendingSceneLoad;
            pendingSceneLoad.reset();
            loadSceneIntoRuntime(nextScene);
        }


        // ECS + Streaming
        
        /*if (int(SDL_GetTicks() / 500) % 2 == 0)
            loader.RequestLoad("Chunk_" + std::to_string(loadCounter++));
        loader.Update();

        streamer.SetCameraPos(camera.position.x, camera.position.z);
        streamer.Update();*/

        SDL_GetWindowSize(window, &windowW, &windowH);
        camera.SetAspect((float)windowW, (float)windowH);

        if (gameRuntimeMode)
        {
            ImGui_ImplOpenGL3_NewFrame();
            ImGui_ImplSDL2_NewFrame();
            ImGui::NewFrame();
            renderer.editorMode = false;
            renderer.snapGridVisible = false;
            renderer.RenderToScreen(entities, components, camera, windowW, windowH);
            UISystem::Draw(entities, components, windowW, windowH);
            if (runtimeOptions.includeDebugConsole)
            {
                DrawRuntimeLogOverlay();
            }
            ImGui::Render();
            ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
            RenderImGuiPlatformWindowsIfNeeded();
            SDL_GL_SwapWindow(window);
        }
        else
        {
            ImGui_ImplOpenGL3_NewFrame();
            ImGui_ImplSDL2_NewFrame();
            ImGui::NewFrame();

            if (appState == AppState::Startup)
            {
                auto result = startupScreen->Draw();

                if (result.projectChosen && !result.projectPath.empty())
                {
                    ImGui::ClearActiveID();
                    AppendDiagnosticEvent(logsRoot, "startup_project_chosen",
                        MiniEngine::PathEncoding::ToUtf8(result.projectPath));

                    bool projectReady = false;

                    if (result.projectPath.extension() == ".meproj")
                    {
                        projectReady = ProjectManager::Load(result.projectPath);
                    }
                    else
                    {
                        ProjectCreateOptions createOptions;
                        createOptions.initialSceneName = result.initialSceneName;
                        createOptions.templateId = result.projectTemplateId;
                        createOptions.onboardingEnabled = result.onboardingEnabled;
                        ProjectManager::Create(result.projectPath, createOptions);
                        projectReady = true;
                    }

                    if (projectReady)
                    {
                        AppendDiagnosticEvent(logsRoot, "startup_project_ready",
                            MiniEngine::PathEncoding::ToUtf8(result.projectPath));
                        if (ProjectManager::HasActiveProject())
                        {
                            applyProjectSettings(ProjectManager::GetActive());
                            inputSystem.LoadBindings((ProjectManager::GetActive().rootPath / "Config" / "input_bindings.json").string());
                            if (editor != nullptr)
                            {
                                editor->LoadActiveProjectScene();
                            }
                        }
                        RecentProjects::Add(
                            result.projectPath.extension() == ".meproj"
                            ? result.projectPath
                            : ProjectManager::GetActive().projectFile
                        );

                        appState = AppState::Editor;
                    }
                    else
                    {
                        AppendDiagnosticEvent(logsRoot, "startup_project_failed",
                            MiniEngine::PathEncoding::ToUtf8(result.projectPath));
                        startupScreen->NotifyLoadError();
                    }
                }
            }
            else if (appState == AppState::Editor && editor != nullptr)
            {
                editor->Draw();
                if (editor->ConsumeRestartRequest())
                {
                    restartAfterShutdown = true;
                    running = false;
                }
                if (editorPlayMode && runtimeOptions.includeDebugConsole)
                {
                    DrawRuntimeLogOverlay();
                }
            }

            ImGui::Render();
            ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
            RenderImGuiPlatformWindowsIfNeeded();
            SDL_GL_SwapWindow(window);
        }
    }

    // ---------------- Shutdown ----------------
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImGui::DestroyContext();
    renderer.Shutdown();
    AssetImporter::Shutdown();
    if (gameRuntimeMode)
    {
        telemetry.SampleMemory();
        telemetry.Write(executableDir / "Logs" / "runtime_metrics.json", runtimeOptions);
    }
    AppendDiagnosticEvent(logsRoot, "process_shutdown", restartAfterShutdown ? "restart requested" : "normal");
    SDL_GL_DeleteContext(gl_context);
    SDL_DestroyWindow(window);
    SDL_Quit();

    scriptSystem.Shutdown();
    audioSystem.Shutdown();
    EventBus::Clear();

    if (restartAfterShutdown)
    {
        AppendDiagnosticEvent(logsRoot, "process_restart_requested", MiniEngine::PathEncoding::ToUtf8(executablePath.filename()));
        RestartMiniEngineProcess(executablePath, std::filesystem::current_path());
    }

    return 0;
}

int main(int argc, char** argv)
{
    std::vector<std::string> utf8Arguments = BuildUtf8CommandLine(argc, argv);
    std::vector<char*> utf8ArgumentPointers;
    utf8ArgumentPointers.reserve(utf8Arguments.size());
    for (std::string& argument : utf8Arguments)
        utf8ArgumentPointers.push_back(argument.data());
    argc = static_cast<int>(utf8ArgumentPointers.size());
    argv = utf8ArgumentPointers.data();

#ifdef _WIN32
    g_LastArgc = argc;
    g_LastArgv = argv;
    SetUnhandledExceptionFilter(MiniEngineUnhandledExceptionFilter);
#endif
    try
    {
        return RunMiniEngine(argc, argv);
    }
    catch (const std::exception& exception)
    {
        std::cerr << "[Fatal] " << exception.what() << "\n";
        WriteFatalErrorReport("std::exception", exception.what(), argc, argv);
#ifdef _WIN32
        MessageBoxA(nullptr, exception.what(), "MiniEngine Fatal Error", MB_ICONERROR | MB_OK);
#endif
        return -1;
    }
    catch (...)
    {
        std::cerr << "[Fatal] Unknown MiniEngine exception.\n";
        WriteFatalErrorReport("unknown", "Unknown MiniEngine exception.", argc, argv);
#ifdef _WIN32
        MessageBoxA(nullptr, "Unknown MiniEngine exception.", "MiniEngine Fatal Error", MB_ICONERROR | MB_OK);
#endif
        return -1;
    }
}



