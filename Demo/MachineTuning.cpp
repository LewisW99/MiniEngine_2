#include "MachineTuning.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <sstream>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>
#include <nlohmann/json.hpp>
#ifdef _WIN32
#define NOMINMAX
#include <Windows.h>
#endif

#include "../Engine/ConfigReader.h"
#include "../Engine/EngineProfile.h"
#include "../Engine/Version.h"

namespace
{
    std::string QuoteCommandArgument(const std::string& value)
    {
        std::string quoted = "\"";
        for (const char ch : value)
        {
            if (ch == '"')
            {
                quoted.push_back('\\');
            }
            quoted.push_back(ch);
        }
        quoted.push_back('"');
        return quoted;
    }

    std::string BuildCommandLine(const std::filesystem::path& executable,
        const std::vector<std::string>& arguments)
    {
        std::string command = QuoteCommandArgument(executable.string());
        for (const std::string& argument : arguments)
        {
            command += " ";
            command += QuoteCommandArgument(argument);
        }
        return command;
    }

#ifdef _WIN32
    class WinHandle
    {
    public:
        WinHandle() = default;
        explicit WinHandle(HANDLE handle) noexcept : m_Handle(handle) {}
        ~WinHandle()
        {
            if (m_Handle != nullptr)
            {
                CloseHandle(m_Handle);
            }
        }

        WinHandle(const WinHandle&) = delete;
        WinHandle& operator=(const WinHandle&) = delete;

        WinHandle(WinHandle&& other) noexcept
            : m_Handle(std::exchange(other.m_Handle, nullptr))
        {
        }

        WinHandle& operator=(WinHandle&& other) noexcept
        {
            if (this != &other)
            {
                if (m_Handle != nullptr)
                {
                    CloseHandle(m_Handle);
                }
                m_Handle = std::exchange(other.m_Handle, nullptr);
            }
            return *this;
        }

        HANDLE Get() const noexcept { return m_Handle; }

    private:
        HANDLE m_Handle = nullptr;
    };

    int RunHiddenProcess(const std::filesystem::path& executable,
        const std::vector<std::string>& arguments,
        const std::filesystem::path& workingDirectory)
    {
        std::string command = BuildCommandLine(executable, arguments);
        std::vector<char> mutableCommand(command.begin(), command.end());
        mutableCommand.push_back('\0');

        STARTUPINFOA startupInfo{};
        startupInfo.cb = sizeof(startupInfo);
        startupInfo.dwFlags = STARTF_USESHOWWINDOW;
        startupInfo.wShowWindow = SW_HIDE;

        PROCESS_INFORMATION processInfo{};
        const std::string workingDir = workingDirectory.empty()
            ? executable.parent_path().string()
            : workingDirectory.string();

        const BOOL created = CreateProcessA(
            nullptr,
            mutableCommand.data(),
            nullptr,
            nullptr,
            FALSE,
            CREATE_NO_WINDOW,
            nullptr,
            workingDir.c_str(),
            &startupInfo,
            &processInfo);

        if (!created)
        {
            return -1;
        }

        WinHandle process(processInfo.hProcess);
        WinHandle thread(processInfo.hThread);
        WaitForSingleObject(process.Get(), INFINITE);

        DWORD exitCode = 1;
        if (!GetExitCodeProcess(process.Get(), &exitCode))
        {
            return -1;
        }

        return static_cast<int>(exitCode);
    }
#else
    int RunHiddenProcess(const std::filesystem::path& executable,
        const std::vector<std::string>& arguments,
        const std::filesystem::path& workingDirectory)
    {
        const std::string command = BuildCommandLine(executable, arguments);
        const auto oldPath = std::filesystem::current_path();
        if (!workingDirectory.empty())
        {
            std::filesystem::current_path(workingDirectory);
        }
        const int exitCode = std::system(command.c_str());
        std::filesystem::current_path(oldPath);
        return exitCode;
    }
#endif

    std::string GetConfigValue(const std::filesystem::path& configPath, const std::string& key)
    {
        if (!std::filesystem::exists(configPath))
        {
            return {};
        }

        const auto config = loadConfig(configPath.string());
        if (const auto it = config.find(key); it != config.end())
        {
            return it->second;
        }

        return {};
    }

    int ParseConfigInt(const std::filesystem::path& configPath, const std::string& key)
    {
        const std::string value = GetConfigValue(configPath, key);
        if (value.empty())
        {
            return 0;
        }

        try
        {
            return std::stoi(value);
        }
        catch (...)
        {
            return 0;
        }
    }

    int ParseConfigIntValue(const std::unordered_map<std::string, std::string>& config,
        const std::string& key,
        const int fallback = 0)
    {
        const auto it = config.find(key);
        if (it == config.end())
        {
            return fallback;
        }

        try
        {
            return std::stoi(it->second);
        }
        catch (...)
        {
            return fallback;
        }
    }

    bool ParseConfigBoolValue(const std::unordered_map<std::string, std::string>& config,
        const std::string& key,
        const bool fallback = false)
    {
        const auto it = config.find(key);
        if (it == config.end())
        {
            return fallback;
        }

        const std::string& value = it->second;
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

    bool IsSupportedAllocator(const std::string& allocator)
    {
        return allocator == "Linear" || allocator == "Stack" || allocator == "Pool";
    }

    void PopulateSummaryFromReport(MachineTuningSummary& summary)
    {
        if (!std::filesystem::exists(summary.reportPath))
        {
            return;
        }

        std::ifstream file(summary.reportPath);
        const nlohmann::json report = nlohmann::json::parse(file, nullptr, false);
        if (report.is_discarded() || !report.is_object())
        {
            return;
        }

        if (summary.selectedAllocator.empty())
        {
            summary.selectedAllocator = report.value("selectedAllocator", "");
        }

        summary.engineVersion = report.value("engineVersion", summary.engineVersion);
        summary.configSchemaVersion = report.value("configSchemaVersion", summary.configSchemaVersion);
        summary.configSchemaCurrent = summary.configSchemaVersion == MiniEngineProfile::EngineConfigSchemaVersion;
        summary.mode = report.value("mode", summary.mode);
        summary.selectedJobWorkerCount = report.value("selectedJobWorkerCount",
            report.value("jobWorkerCount", summary.selectedJobWorkerCount));
        summary.totalBenchmarkMilliseconds = report.value("totalBenchmarkMilliseconds", 0.0);
        summary.probes.clear();

        if (!report.contains("probeSummary") || !report["probeSummary"].is_array())
        {
            return;
        }

        for (const nlohmann::json& probe : report["probeSummary"])
        {
            if (!probe.is_object())
            {
                continue;
            }

            MachineTuningProbeSummary row;
            row.category = probe.value("category", "");
            row.name = probe.value("name", "");
            row.microseconds = probe.value("microseconds", 0LL);
            row.workItems = static_cast<size_t>(probe.value("workItems", 0ull));
            row.workerCount = static_cast<size_t>(probe.value("workerCount", 0ull));
            row.allocator = probe.value("allocator", "");
            if (!row.name.empty())
            {
                summary.probes.push_back(row);
            }
        }
    }

    void ApplyConfigHealthToSummary(MachineTuningSummary& summary)
    {
        const MachineTuningConfigHealth health = InspectEngineConfig(summary.configPath);
        summary.configSchemaCurrent = health.schemaCurrent;
        summary.configSchemaVersion = health.schemaVersion;
        summary.engineVersion = health.engineVersion;
        summary.warnings = health.warnings;
    }

    std::string FormatIsoLikeTimestamp()
    {
        const auto now = std::chrono::system_clock::now();
        const std::time_t time = std::chrono::system_clock::to_time_t(now);
        std::tm localTime{};
#ifdef _WIN32
        localtime_s(&localTime, &time);
#else
        localtime_r(&time, &localTime);
#endif

        char buffer[32] = {};
        std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%S", &localTime);
        return buffer;
    }
}

std::filesystem::path GetExecutableDirectory()
{
#ifdef _WIN32
    char modulePath[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, modulePath, MAX_PATH);
    return std::filesystem::path(modulePath).parent_path();
#else
    return std::filesystem::current_path();
#endif
}

std::filesystem::path GetDefaultEngineConfigPath()
{
    return std::filesystem::current_path() / "engine.cfg";
}

std::filesystem::path GetDefaultMachineTuningReportPath()
{
    return std::filesystem::current_path() / "Build" / "Reports" / "machine-tuning.json";
}

std::filesystem::path FindTestsExecutable(const std::filesystem::path& executableDir)
{
    const std::vector<std::filesystem::path> candidates = {
        executableDir / "Tests.exe",
        std::filesystem::current_path() / "x64" / "Debug" / "Tests.exe",
        std::filesystem::current_path() / "x64" / "Release" / "Tests.exe",
        std::filesystem::current_path() / "Tests.exe"
    };

    for (const auto& candidate : candidates)
    {
        if (std::filesystem::exists(candidate))
        {
            std::error_code ec;
            const auto canonical = std::filesystem::weakly_canonical(candidate, ec);
            return ec ? candidate : canonical;
        }
    }

    return {};
}

MachineTuningSummary RunMachineTuning(const MachineTuningRequest& request)
{
    MachineTuningSummary summary;
    summary.configPath = request.configPath.empty() ? GetDefaultEngineConfigPath() : request.configPath;
    summary.reportPath = request.reportPath.empty() ? GetDefaultMachineTuningReportPath() : request.reportPath;
    summary.testsExecutable = FindTestsExecutable(request.executableDir.empty()
        ? GetExecutableDirectory()
        : request.executableDir);

    if (summary.testsExecutable.empty())
    {
        summary.message = "Tests.exe was not found. Build the Tests project to run machine tuning.";
        summary.fallbackUsed = WriteFallbackEngineConfig(summary.configPath, summary.message);
        summary.success = summary.fallbackUsed;
        summary.selectedAllocator = summary.fallbackUsed ? "Linear" : "";
        summary.mode = "fallback";
        summary.selectedJobWorkerCount = ParseConfigInt(summary.configPath, "job_worker_count");
        ApplyConfigHealthToSummary(summary);
        return summary;
    }

    std::vector<std::string> arguments = {
        "--machine-tune",
        "--config", summary.configPath.string(),
        "--report", summary.reportPath.string(),
        "--mode", request.mode.empty() ? "standard" : request.mode
    };
    if (!request.progressPath.empty())
    {
        arguments.emplace_back("--progress");
        arguments.emplace_back(request.progressPath.string());
    }
    if (request.force)
    {
        arguments.emplace_back("--force");
    }

    const int exitCode = RunHiddenProcess(summary.testsExecutable, arguments, summary.testsExecutable.parent_path());
    summary.exitCode = exitCode;
    summary.selectedAllocator = GetConfigValue(summary.configPath, "allocator");
    summary.mode = GetConfigValue(summary.configPath, "tuning_mode");
    summary.selectedJobWorkerCount = ParseConfigInt(summary.configPath, "job_worker_count");
    summary.success = exitCode == 0 && std::filesystem::exists(summary.configPath);
    summary.message = summary.success
        ? "Machine tuning completed."
        : "Machine tuning failed. Check Tests.exe output or the tuning report.";
    ApplyConfigHealthToSummary(summary);
    PopulateSummaryFromReport(summary);

    return summary;
}

MachineTuningProgress ReadMachineTuningProgress(const std::filesystem::path& progressPath)
{
    MachineTuningProgress progress;
    if (progressPath.empty() || !std::filesystem::exists(progressPath))
    {
        return progress;
    }

    std::ifstream file(progressPath);
    const nlohmann::json root = nlohmann::json::parse(file, nullptr, false);
    if (root.is_discarded() || !root.is_object())
    {
        return progress;
    }

    progress.phase = root.value("phase", "");
    progress.mode = root.value("mode", "");
    progress.ratio = root.value("ratio", 0.0);
    progress.elapsedMilliseconds = root.value("elapsedMilliseconds", 0.0);
    progress.estimatedRemainingMilliseconds = root.value("estimatedRemainingMilliseconds", 0.0);
    progress.completed = root.value("completed", false);
    if (progress.ratio < 0.0)
    {
        progress.ratio = 0.0;
    }
    if (progress.ratio > 1.0)
    {
        progress.ratio = 1.0;
    }
    return progress;
}

MachineTuningConfigHealth InspectEngineConfig(const std::filesystem::path& configPath)
{
    MachineTuningConfigHealth health;
    health.configPath = configPath;

    if (configPath.empty() || !std::filesystem::exists(configPath))
    {
        health.message = "Machine profile config is missing.";
        health.warnings.push_back("Run machine tuning so MiniEngine can write engine.cfg for this PC.");
        return health;
    }

    health.exists = true;
    const auto config = loadConfig(configPath.string());
    if (config.empty())
    {
        health.message = "Machine profile config exists but could not be read.";
        health.warnings.push_back("The config file is empty or unreadable.");
        return health;
    }

    const auto formatIt = config.find("format");
    health.format = formatIt != config.end() ? formatIt->second : "";
    health.schemaVersion = ParseConfigIntValue(config, "tuning_schema_version",
        ParseConfigIntValue(config, "version", 0));
    health.schemaCurrent = health.format == MiniEngineProfile::EngineConfigFormat &&
        health.schemaVersion == MiniEngineProfile::EngineConfigSchemaVersion;
    health.machineTuned = ParseConfigBoolValue(config, "machine_tuned", false);

    const auto allocatorIt = config.find("allocator");
    health.allocator = allocatorIt != config.end() ? allocatorIt->second : "";
    const auto modeIt = config.find("tuning_mode");
    health.mode = modeIt != config.end() ? modeIt->second : "";
    const auto engineVersionIt = config.find("engine_version");
    health.engineVersion = engineVersionIt != config.end() ? engineVersionIt->second : "";
    health.jobWorkerCount = ParseConfigIntValue(config, "job_worker_count", 0);

    if (!health.schemaCurrent)
    {
        health.warnings.push_back("The machine profile schema is missing or stale.");
    }
    if (!IsSupportedAllocator(health.allocator))
    {
        health.warnings.push_back("The allocator selection is missing or unsupported.");
    }
    if (health.jobWorkerCount <= 0)
    {
        health.warnings.push_back("The tuned job worker count is missing or invalid.");
    }
    if (!health.machineTuned)
    {
        health.warnings.push_back("The config was not produced by a successful machine-tuning run.");
    }

    health.usable = IsSupportedAllocator(health.allocator) && health.jobWorkerCount > 0;
    health.shouldTune = !health.usable || !health.schemaCurrent || !health.machineTuned;
    health.message = health.shouldTune
        ? "Machine profile should be refreshed for this MiniEngine build."
        : "Machine profile is current.";
    return health;
}

bool WriteFallbackEngineConfig(const std::filesystem::path& configPath, const std::string& reason)
{
    std::error_code ec;
    if (!configPath.parent_path().empty())
    {
        std::filesystem::create_directories(configPath.parent_path(), ec);
    }

    std::ofstream file(configPath);
    if (!file.is_open())
    {
        return false;
    }

    file << "# MiniEngine machine tuning config\n";
    file << "# Fallback generated because: " << reason << "\n";
    file << "format = " << MiniEngineProfile::EngineConfigFormat << "\n";
    file << "version = " << MiniEngineProfile::EngineConfigSchemaVersion << "\n";
    file << "engine_version = " << MiniEngineVersion::Version << "\n";
    file << "tuning_schema_version = " << MiniEngineProfile::EngineConfigSchemaVersion << "\n";
    file << "allocator = Linear\n";
    file << "tuning_mode = fallback\n";
    file << "block_size = 1048576\n";
    file << "num_blocks = 256\n";
    file << "show_profiler_overlay = true\n";
    const unsigned int hardwareThreads = std::max(2u, std::thread::hardware_concurrency());
    file << "hardware_threads = " << hardwareThreads << "\n";
    file << "job_worker_count = " << std::max(1u, hardwareThreads - 1u) << "\n";
    file << "machine_tuned = false\n";
    file << "tuned_at = " << FormatIsoLikeTimestamp() << "\n";
    file << "tuning_note = fallback\n";
    return true;
}

MachineTuningSummary ReadMachineTuningSummary(const std::filesystem::path& configPath,
    const std::filesystem::path& reportPath)
{
    MachineTuningSummary summary;
    summary.configPath = configPath;
    summary.reportPath = reportPath;
    summary.success = std::filesystem::exists(configPath);
    summary.selectedAllocator = GetConfigValue(configPath, "allocator");
    summary.mode = GetConfigValue(configPath, "tuning_mode");
    summary.selectedJobWorkerCount = ParseConfigInt(configPath, "job_worker_count");
    summary.totalBenchmarkMilliseconds = static_cast<double>(ParseConfigInt(configPath, "tuning_duration_ms"));
    summary.message = summary.success ? "Machine tuning config is present." : "Machine tuning config is missing.";
    ApplyConfigHealthToSummary(summary);
    PopulateSummaryFromReport(summary);
    return summary;
}

bool RestartMiniEngineProcess(const std::filesystem::path& executablePath,
    const std::filesystem::path& workingDirectory)
{
    if (executablePath.empty() || !std::filesystem::exists(executablePath))
    {
        return false;
    }

#ifdef _WIN32
    std::string command = QuoteCommandArgument(executablePath.string());
    std::vector<char> mutableCommand(command.begin(), command.end());
    mutableCommand.push_back('\0');

    STARTUPINFOA startupInfo{};
    startupInfo.cb = sizeof(startupInfo);
    PROCESS_INFORMATION processInfo{};
    const std::string workingDir = workingDirectory.empty()
        ? executablePath.parent_path().string()
        : workingDirectory.string();

    const BOOL created = CreateProcessA(
        nullptr,
        mutableCommand.data(),
        nullptr,
        nullptr,
        FALSE,
        0,
        nullptr,
        workingDir.c_str(),
        &startupInfo,
        &processInfo);

    if (!created)
    {
        return false;
    }

    CloseHandle(processInfo.hThread);
    CloseHandle(processInfo.hProcess);
    return true;
#else
    (void)workingDirectory;
    return std::system(QuoteCommandArgument(executablePath.string()).c_str()) == 0;
#endif
}
