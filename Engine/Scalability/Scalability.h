#pragma once

#include <cstdint>
#include <deque>
#include <filesystem>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include "../Rendering/RenderFoundation.h"
#include "../Rendering/RenderProfileAsset.h"

// Visual model, quality budget, and executable hardware capability are kept
// independent; the resolver is the only place allowed to combine them.
enum class QualityPreset { Potato = 0, Low, Balanced, High, Ultra };
enum class HardwareCapabilityTier { Baseline = 0, Mainstream, Enhanced };

struct HardwareProfile
{
    unsigned logicalCpuCores = 1;
    unsigned physicalCpuCores = 0;
    std::uint64_t systemRamBytes = 0;
    std::uint64_t estimatedVramBytes = 0;
    std::string gpuVendor;
    std::string gpuRenderer;
    int displayWidth = 0;
    int displayHeight = 0;
    int displayRefreshHz = 0;
    RenderDeviceCapabilities graphics{};
    HardwareCapabilityTier tier = HardwareCapabilityTier::Baseline;
    std::vector<std::string> notes;
    nlohmann::json ToJson() const;
};

struct QualityBudgets
{
    int targetFramesPerSecond = 60;
    float minimumResolutionScale = 0.5f;
    float maximumResolutionScale = 1.0f;
    int visibleLights = 8;
    int shadowCascades = 2;
    int shadowResolution = 1024;
    int particles = 4096;
    int audioVoices = 32;
    int lodBias = 0;
    std::size_t textureBytes = 512ull * 1024ull * 1024ull;
    std::size_t meshBytes = 256ull * 1024ull * 1024ull;
    std::size_t backgroundJobMicroseconds = 2000;
    bool bloom = true;
    bool expensiveEffects = false;
};

struct ScalabilityResolution
{
    RenderProfileAsset renderProfile{};
    QualityPreset requested = QualityPreset::Balanced;
    QualityPreset applied = QualityPreset::Balanced;
    HardwareCapabilityTier capability = HardwareCapabilityTier::Baseline;
    QualityBudgets budgets{};
    std::vector<std::string> fallbacks;
    nlohmann::json ToJson() const;
};

class ScalabilityResolver
{
public:
    static HardwareProfile ProbeLocal(const RenderDeviceCapabilities& graphics,
        std::string gpuVendor = {}, std::string gpuRenderer = {},
        int displayWidth = 0, int displayHeight = 0, int refreshHz = 0);
    static QualityPreset Recommend(const HardwareProfile& hardware);
    static QualityBudgets Budgets(QualityPreset preset);
    static bool LoadBudgets(const std::filesystem::path& path, QualityBudgets& budgets, std::string& error);
    static ScalabilityResolution Resolve(const RenderProfileAsset& visualProfile,
        QualityPreset requested, const HardwareProfile& hardware);
    static const char* Name(QualityPreset preset);
};

class DynamicResolutionController
{
public:
    void Configure(float minimumScale, float maximumScale, float targetFrameMilliseconds,
        float downHysteresis = 1.08f, float upHysteresis = 0.88f);
    float RecordFrame(float frameMilliseconds);
    float Scale() const { return m_Scale; }
    float RollingAverageMilliseconds() const;
private:
    std::deque<float> m_Samples;
    float m_Minimum = 0.5f, m_Maximum = 1.0f, m_Scale = 1.0f, m_Target = 16.6667f;
    float m_DownHysteresis = 1.08f, m_UpHysteresis = 0.88f;
    int m_StableFrames = 0;
};

struct LodLevel { float minimumScreenFraction = 0.0f; int level = 0; };
class LodSelector
{
public:
    static int Select(float objectRadius, float distance, float verticalFovDegrees,
        int viewportHeight, const std::vector<LodLevel>& levels, int bias = 0);
};

struct PerformanceSample
{
    double cpuFrameMilliseconds = 0.0;
    double gpuFrameMilliseconds = 0.0;
    std::uint64_t residentBytes = 0;
    std::uint64_t estimatedVramBytes = 0;
    std::uint32_t drawCalls = 0;
    double hitchMilliseconds = 0.0;
    double loadMilliseconds = 0.0;
};

struct PerformanceSummary
{
    std::string scenario;
    std::size_t frames = 0;
    double medianCpuMilliseconds = 0.0;
    double onePercentLowFps = 0.0;
    double medianGpuMilliseconds = 0.0;
    double maximumHitchMilliseconds = 0.0;
    double medianLoadMilliseconds = 0.0;
    std::uint64_t peakResidentBytes = 0;
    std::uint64_t peakEstimatedVramBytes = 0;
    std::uint32_t peakDrawCalls = 0;
    nlohmann::json ToJson() const;
};

struct BenchmarkScenarioDefinition
{
    std::string id;
    std::uint32_t seed = 1;
    int warmupFrames = 120;
    int sampleFrames = 600;
    int entities = 0;
    int materials = 0;
    int lights = 0;
    int particles = 0;
    int streamingMegabytes = 0;
    int physicsBodies = 0;
    int scriptInstances = 0;
    static bool Load(const std::filesystem::path& path, BenchmarkScenarioDefinition& definition, std::string& error);
};

class PerformanceBenchmark
{
public:
    explicit PerformanceBenchmark(std::string scenario) : m_Scenario(std::move(scenario)) {}
    void Record(PerformanceSample sample) { m_Samples.push_back(sample); }
    PerformanceSummary Summarize() const;
    bool Save(const std::filesystem::path& path, std::string& error) const;
private:
    std::string m_Scenario;
    std::vector<PerformanceSample> m_Samples;
};
