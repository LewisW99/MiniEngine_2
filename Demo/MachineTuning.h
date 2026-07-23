#pragma once

#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

struct MachineTuningRequest
{
    std::filesystem::path configPath;
    std::filesystem::path reportPath;
    std::filesystem::path progressPath;
    std::filesystem::path executableDir;
    std::string mode = "standard";
    bool force = false;
};

struct MachineTuningProbeSummary
{
    std::string category;
    std::string name;
    long long microseconds = 0;
    size_t workItems = 0;
    size_t workerCount = 0;
    std::string allocator;
};

struct MachineTuningSummary
{
    bool success = false;
    bool fallbackUsed = false;
    bool configSchemaCurrent = false;
    int exitCode = -1;
    int configSchemaVersion = 0;
    std::filesystem::path configPath;
    std::filesystem::path reportPath;
    std::filesystem::path testsExecutable;
    std::string selectedAllocator;
    std::string mode;
    std::string engineVersion;
    int selectedJobWorkerCount = 0;
    double totalBenchmarkMilliseconds = 0.0;
    std::vector<MachineTuningProbeSummary> probes;
    std::vector<std::string> warnings;
    std::string message;
};

struct MachineTuningProgress
{
    std::string mode;
    std::string phase;
    double ratio = 0.0;
    double elapsedMilliseconds = 0.0;
    double estimatedRemainingMilliseconds = 0.0;
    bool completed = false;
};

struct MachineTuningConfigHealth
{
    bool exists = false;
    bool usable = false;
    bool schemaCurrent = false;
    bool machineTuned = false;
    bool shouldTune = true;
    int schemaVersion = 0;
    int jobWorkerCount = 0;
    std::filesystem::path configPath;
    std::string format;
    std::string engineVersion;
    std::string allocator;
    std::string mode;
    std::string message;
    std::vector<std::string> warnings;
};

std::filesystem::path GetExecutableDirectory();
std::filesystem::path GetDefaultEngineConfigPath();
std::filesystem::path GetDefaultMachineTuningReportPath();
std::filesystem::path FindTestsExecutable(const std::filesystem::path& executableDir);

MachineTuningSummary RunMachineTuning(const MachineTuningRequest& request);
MachineTuningProgress ReadMachineTuningProgress(const std::filesystem::path& progressPath);
MachineTuningConfigHealth InspectEngineConfig(const std::filesystem::path& configPath);
bool WriteFallbackEngineConfig(const std::filesystem::path& configPath, const std::string& reason);
MachineTuningSummary ReadMachineTuningSummary(const std::filesystem::path& configPath,
    const std::filesystem::path& reportPath);
bool RestartMiniEngineProcess(const std::filesystem::path& executablePath,
    const std::filesystem::path& workingDirectory);
