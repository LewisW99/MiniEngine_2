#include "pch.h"
#include "Scalability.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <numeric>
#include <thread>
#ifdef _WIN32
#include <windows.h>
#endif

namespace
{
    template<typename T> T Percentile(std::vector<T> values, const double percentile)
    {
        if (values.empty()) return T{};
        std::sort(values.begin(), values.end());
        const double position = (std::clamp)(percentile, 0.0, 1.0) * static_cast<double>(values.size() - 1);
        const auto lower = static_cast<std::size_t>(std::floor(position));
        const auto upper = static_cast<std::size_t>(std::ceil(position));
        if (lower == upper) return values[lower];
        const double alpha = position - static_cast<double>(lower);
        return static_cast<T>(values[lower] + (values[upper] - values[lower]) * alpha);
    }

    QualityPreset ClampToCapability(const QualityPreset requested, const HardwareCapabilityTier tier)
    {
        const QualityPreset maximum = tier == HardwareCapabilityTier::Enhanced ? QualityPreset::Ultra
            : tier == HardwareCapabilityTier::Mainstream ? QualityPreset::High : QualityPreset::Low;
        return static_cast<int>(requested) > static_cast<int>(maximum) ? maximum : requested;
    }
}

HardwareProfile ScalabilityResolver::ProbeLocal(const RenderDeviceCapabilities& graphics,
    std::string gpuVendor, std::string gpuRenderer, const int displayWidth,
    const int displayHeight, const int refreshHz)
{
    HardwareProfile result;
    result.logicalCpuCores = (std::max)(1u, std::thread::hardware_concurrency());
#ifdef _WIN32
    MEMORYSTATUSEX memory{}; memory.dwLength = sizeof(memory);
    if (GlobalMemoryStatusEx(&memory)) result.systemRamBytes = memory.ullTotalPhys;
    DWORD processorInfoBytes = 0;
    GetLogicalProcessorInformationEx(RelationProcessorCore, nullptr, &processorInfoBytes);
    if (processorInfoBytes > 0)
    {
        std::vector<unsigned char> processorInfo(processorInfoBytes);
        auto* entry = reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(processorInfo.data());
        DWORD offset = 0;
        while (offset < processorInfoBytes && entry->Size > 0)
        {
            if (entry->Relationship == RelationProcessorCore) ++result.physicalCpuCores;
            offset += entry->Size;
            entry = reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(processorInfo.data() + offset);
        }
    }
#endif
    result.estimatedVramBytes = graphics.estimatedVramBytes;
    result.gpuVendor = std::move(gpuVendor); result.gpuRenderer = std::move(gpuRenderer);
    result.displayWidth = (std::max)(displayWidth, 0); result.displayHeight = (std::max)(displayHeight, 0);
    result.displayRefreshHz = (std::max)(refreshHz, 0); result.graphics = graphics;
    if (graphics.tier == RenderCapabilityTier::EnhancedGL43Plus &&
        (result.estimatedVramBytes == 0 || result.estimatedVramBytes >= 6ull*1024ull*1024ull*1024ull) &&
        result.systemRamBytes >= 16ull*1024ull*1024ull*1024ull)
        result.tier = HardwareCapabilityTier::Enhanced;
    else if (graphics.floatRenderTargets && graphics.multipleRenderTargets &&
        result.systemRamBytes >= 8ull*1024ull*1024ull*1024ull)
        result.tier = HardwareCapabilityTier::Mainstream;
    else result.tier = HardwareCapabilityTier::Baseline;
    if (result.estimatedVramBytes == 0) result.notes.push_back("VRAM estimate unavailable; resolver used conservative graphics capabilities");
    if (result.physicalCpuCores == 0) result.notes.push_back("Physical CPU core count unavailable; logical cores were not used alone to select quality");
    return result;
}

nlohmann::json HardwareProfile::ToJson() const
{
    return {{"format","MiniEngineHardwareProfile"},{"version",1},{"logicalCpuCores",logicalCpuCores},
        {"physicalCpuCores",physicalCpuCores},{"systemRamBytes",systemRamBytes},{"estimatedVramBytes",estimatedVramBytes},
        {"gpuVendor",gpuVendor},{"gpuRenderer",gpuRenderer},{"displayWidth",displayWidth},{"displayHeight",displayHeight},
        {"displayRefreshHz",displayRefreshHz},{"capabilityTier",static_cast<int>(tier)},{"notes",notes}};
}

QualityPreset ScalabilityResolver::Recommend(const HardwareProfile& hardware)
{
    if (hardware.tier == HardwareCapabilityTier::Enhanced)
        return hardware.systemRamBytes >= 32ull*1024ull*1024ull*1024ull ? QualityPreset::Ultra : QualityPreset::High;
    if (hardware.tier == HardwareCapabilityTier::Mainstream) return QualityPreset::Balanced;
    return hardware.systemRamBytes != 0 && hardware.systemRamBytes < 6ull*1024ull*1024ull*1024ull
        ? QualityPreset::Potato : QualityPreset::Low;
}

QualityBudgets ScalabilityResolver::Budgets(const QualityPreset preset)
{
    QualityBudgets b;
    switch (preset)
    {
    case QualityPreset::Potato:
        b.targetFramesPerSecond=30; b.minimumResolutionScale=0.5f; b.maximumResolutionScale=0.67f;
        b.visibleLights=2; b.shadowCascades=1; b.shadowResolution=512; b.particles=512; b.audioVoices=12;
        b.lodBias=2; b.textureBytes=128ull<<20; b.meshBytes=64ull<<20; b.backgroundJobMicroseconds=500;
        b.bloom=false; break;
    case QualityPreset::Low:
        b.minimumResolutionScale=0.6f; b.maximumResolutionScale=0.8f; b.visibleLights=4;
        b.shadowCascades=1; b.shadowResolution=768; b.particles=1536; b.audioVoices=20; b.lodBias=1;
        b.textureBytes=256ull<<20; b.meshBytes=128ull<<20; b.backgroundJobMicroseconds=1000; b.bloom=false; break;
    case QualityPreset::High:
        b.minimumResolutionScale=0.8f; b.visibleLights=12; b.shadowCascades=3; b.shadowResolution=2048;
        b.particles=8192; b.audioVoices=48; b.textureBytes=1024ull<<20; b.meshBytes=512ull<<20;
        b.backgroundJobMicroseconds=3000; b.expensiveEffects=true; break;
    case QualityPreset::Ultra:
        b.minimumResolutionScale=0.85f; b.visibleLights=16; b.shadowCascades=3; b.shadowResolution=4096;
        b.particles=16384; b.audioVoices=64; b.textureBytes=2048ull<<20; b.meshBytes=1024ull<<20;
        b.backgroundJobMicroseconds=4000; b.expensiveEffects=true; break;
    default: break;
    }
    return b;
}

bool ScalabilityResolver::LoadBudgets(const std::filesystem::path& path, QualityBudgets& budgets, std::string& error)
{
    std::ifstream file(path);
    if (!file) { error = "Could not open quality preset: " + path.string(); return false; }
    const auto json = nlohmann::json::parse(file, nullptr, false);
    if (!json.is_object() || json.value("format", std::string{}) != "MiniEngineQualityPreset" || json.value("version", 0) != 1)
    {
        error = "Quality preset has an unsupported format or version"; return false;
    }
    const auto resolution = json.value("resolution", std::vector<float>{});
    if (resolution.size() != 2 || resolution[0] <= 0.0f || resolution[1] < resolution[0])
    {
        error = "Quality preset resolution range is invalid"; return false;
    }
    QualityBudgets parsed;
    parsed.targetFramesPerSecond = json.value("targetFps", 0);
    parsed.minimumResolutionScale = resolution[0]; parsed.maximumResolutionScale = resolution[1];
    parsed.visibleLights = json.value("lights", 0); parsed.shadowCascades = json.value("shadowCascades", 0);
    parsed.shadowResolution = json.value("shadowResolution", 0); parsed.particles = json.value("particles", 0);
    parsed.audioVoices = json.value("audioVoices", 0); parsed.lodBias = json.value("lodBias", 0);
    parsed.textureBytes = json.value("textureMiB", std::size_t{0}) << 20;
    parsed.meshBytes = json.value("meshMiB", std::size_t{0}) << 20;
    parsed.backgroundJobMicroseconds = json.value("backgroundJobMicroseconds", std::size_t{0});
    parsed.bloom = json.value("bloom", false); parsed.expensiveEffects = json.value("expensiveEffects", false);
    if (parsed.targetFramesPerSecond <= 0 || parsed.visibleLights <= 0 || parsed.shadowCascades <= 0 ||
        parsed.shadowResolution <= 0 || parsed.particles <= 0 || parsed.audioVoices <= 0 || parsed.textureBytes == 0 || parsed.meshBytes == 0)
    {
        error = "Quality preset budgets must be positive"; return false;
    }
    budgets = parsed; error.clear(); return true;
}

ScalabilityResolution ScalabilityResolver::Resolve(const RenderProfileAsset& visualProfile,
    const QualityPreset requested, const HardwareProfile& hardware)
{
    ScalabilityResolution result;
    result.renderProfile = visualProfile; result.requested = requested; result.capability = hardware.tier;
    result.applied = ClampToCapability(requested, hardware.tier); result.budgets = Budgets(result.applied);
    if (result.applied != requested)
        result.fallbacks.push_back(std::string("Quality ")+Name(requested)+" clamped to "+Name(result.applied)+" by hardware capability tier");
    if (hardware.graphics.maximumTextureSize > 0 && result.budgets.shadowResolution > hardware.graphics.maximumTextureSize)
    {
        result.budgets.shadowResolution=hardware.graphics.maximumTextureSize;
        result.fallbacks.push_back("Shadow resolution clamped to GL_MAX_TEXTURE_SIZE");
    }
    result.renderProfile.quality = result.applied <= QualityPreset::Low ? RenderQualityTier::Low
        : result.applied == QualityPreset::Balanced ? RenderQualityTier::Balanced
        : result.applied == QualityPreset::High ? RenderQualityTier::High : RenderQualityTier::Ultra;
    result.renderProfile.internalResolutionScale = (std::clamp)(result.renderProfile.internalResolutionScale,
        result.budgets.minimumResolutionScale, result.budgets.maximumResolutionScale);
    result.renderProfile.lightLimit = (std::min)(result.renderProfile.lightLimit, result.budgets.visibleLights);
    result.renderProfile.shadowCascades = (std::min)(result.renderProfile.shadowCascades, result.budgets.shadowCascades);
    result.renderProfile.shadowResolution = (std::min)(result.renderProfile.shadowResolution, result.budgets.shadowResolution);
    if (!result.budgets.bloom)
    {
        result.renderProfile.postProcessChain.erase(std::remove(result.renderProfile.postProcessChain.begin(),
            result.renderProfile.postProcessChain.end(), "Bloom"), result.renderProfile.postProcessChain.end());
    }
    result.fallbacks.insert(result.fallbacks.end(), hardware.graphics.fallbacks.begin(), hardware.graphics.fallbacks.end());
    result.fallbacks.insert(result.fallbacks.end(), hardware.notes.begin(), hardware.notes.end());
    return result;
}

nlohmann::json ScalabilityResolution::ToJson() const
{
    return {{"format","MiniEngineScalabilityResolution"},{"version",1},{"renderProfile",renderProfile.id},
        {"requested",ScalabilityResolver::Name(requested)},{"applied",ScalabilityResolver::Name(applied)},
        {"capabilityTier",static_cast<int>(capability)},{"targetFps",budgets.targetFramesPerSecond},
        {"resolution",{budgets.minimumResolutionScale,budgets.maximumResolutionScale}},{"visibleLights",budgets.visibleLights},
        {"shadowCascades",budgets.shadowCascades},{"shadowResolution",budgets.shadowResolution},
        {"particles",budgets.particles},{"audioVoices",budgets.audioVoices},{"textureBytes",budgets.textureBytes},
        {"meshBytes",budgets.meshBytes},{"backgroundJobMicroseconds",budgets.backgroundJobMicroseconds},{"fallbacks",fallbacks}};
}

const char* ScalabilityResolver::Name(const QualityPreset preset)
{
    switch(preset) { case QualityPreset::Potato:return "Potato"; case QualityPreset::Low:return "Low";
    case QualityPreset::High:return "High"; case QualityPreset::Ultra:return "Ultra"; default:return "Balanced"; }
}

void DynamicResolutionController::Configure(const float minimumScale, const float maximumScale,
    const float targetFrameMilliseconds, const float downHysteresis, const float upHysteresis)
{
    m_Minimum=(std::clamp)(minimumScale,0.25f,1.0f); m_Maximum=(std::clamp)(maximumScale,m_Minimum,2.0f);
    m_Scale=(std::clamp)(m_Scale,m_Minimum,m_Maximum); m_Target=(std::max)(targetFrameMilliseconds,1.0f);
    m_DownHysteresis=(std::max)(downHysteresis,1.0f); m_UpHysteresis=(std::clamp)(upHysteresis,0.1f,1.0f);
    m_Samples.clear(); m_StableFrames=0;
}

float DynamicResolutionController::RecordFrame(const float frameMilliseconds)
{
    m_Samples.push_back((std::clamp)(frameMilliseconds,0.0f,1000.0f)); if(m_Samples.size()>60)m_Samples.pop_front();
    if(m_Samples.size()<15)return m_Scale;
    const float average=RollingAverageMilliseconds();
    if(average>m_Target*m_DownHysteresis){if(++m_StableFrames>=8){m_Scale=(std::max)(m_Minimum,m_Scale-0.05f);m_StableFrames=0;}}
    else if(average<m_Target*m_UpHysteresis){if(++m_StableFrames>=30){m_Scale=(std::min)(m_Maximum,m_Scale+0.025f);m_StableFrames=0;}}
    else m_StableFrames=0;
    return m_Scale;
}

float DynamicResolutionController::RollingAverageMilliseconds() const
{
    if(m_Samples.empty())return 0.0f;
    return std::accumulate(m_Samples.begin(),m_Samples.end(),0.0f)/static_cast<float>(m_Samples.size());
}

int LodSelector::Select(const float objectRadius, const float distance, const float verticalFovDegrees,
    const int viewportHeight, const std::vector<LodLevel>& levels, const int bias)
{
    if(levels.empty())return 0;
    const float halfFov=(std::max)(verticalFovDegrees,1.0f)*0.00872664626f;
    const float projected=distance<=0.0001f?1.0f:(objectRadius/(std::max)(distance,0.0001f))/std::tan(halfFov);
    const float screenFraction=projected*static_cast<float>((std::max)(viewportHeight,1))/static_cast<float>((std::max)(viewportHeight,1));
    int selected=levels.back().level;
    for(const auto& level:levels)if(screenFraction>=level.minimumScreenFraction){selected=level.level;break;}
    return (std::max)(0,selected+bias);
}

bool BenchmarkScenarioDefinition::Load(const std::filesystem::path& path, BenchmarkScenarioDefinition& definition, std::string& error)
{
    std::ifstream file(path); if(!file){error="Could not open benchmark scenario: "+path.string();return false;}
    const auto json=nlohmann::json::parse(file,nullptr,false);
    if(!json.is_object()||json.value("format",std::string{})!="MiniEngineBenchmarkScenario"||json.value("version",0)!=1)
    {error="Benchmark scenario has an unsupported format or version";return false;}
    BenchmarkScenarioDefinition parsed; parsed.id=json.value("id",std::string{}); parsed.seed=json.value("seed",1u);
    parsed.warmupFrames=json.value("warmupFrames",120);parsed.sampleFrames=json.value("sampleFrames",600);
    const auto workload=json.value("workload",nlohmann::json::object());
    parsed.entities=workload.value("entities",0);parsed.materials=workload.value("materials",0);parsed.lights=workload.value("lights",0);
    parsed.particles=workload.value("particles",0);parsed.streamingMegabytes=workload.value("streamingMegabytes",0);
    parsed.physicsBodies=workload.value("physicsBodies",0);parsed.scriptInstances=workload.value("scriptInstances",0);
    if(parsed.id.empty()||parsed.seed==0||parsed.warmupFrames<0||parsed.sampleFrames<=0||parsed.entities<0||parsed.materials<0||
        parsed.lights<0||parsed.particles<0||parsed.streamingMegabytes<0||parsed.physicsBodies<0||parsed.scriptInstances<0)
    {error="Benchmark scenario contains invalid bounds";return false;}
    definition=std::move(parsed);error.clear();return true;
}

nlohmann::json PerformanceSummary::ToJson() const
{
    return {{"format","MiniEnginePerformanceSummary"},{"version",1},{"scenario",scenario},{"frames",frames},
        {"medianCpuMilliseconds",medianCpuMilliseconds},{"onePercentLowFps",onePercentLowFps},
        {"medianGpuMilliseconds",medianGpuMilliseconds},{"maximumHitchMilliseconds",maximumHitchMilliseconds},
        {"peakResidentBytes",peakResidentBytes},{"peakEstimatedVramBytes",peakEstimatedVramBytes},{"peakDrawCalls",peakDrawCalls},{"medianLoadMilliseconds",medianLoadMilliseconds}};
}

PerformanceSummary PerformanceBenchmark::Summarize() const
{
    PerformanceSummary result; result.scenario=m_Scenario; result.frames=m_Samples.size();
    std::vector<double> cpu,gpu,load; cpu.reserve(m_Samples.size());gpu.reserve(m_Samples.size());load.reserve(m_Samples.size());
    for(const auto& sample:m_Samples){cpu.push_back(sample.cpuFrameMilliseconds);gpu.push_back(sample.gpuFrameMilliseconds);load.push_back(sample.loadMilliseconds);
        result.maximumHitchMilliseconds=(std::max)(result.maximumHitchMilliseconds,sample.hitchMilliseconds);
        result.peakResidentBytes=(std::max)(result.peakResidentBytes,sample.residentBytes);
        result.peakEstimatedVramBytes=(std::max)(result.peakEstimatedVramBytes,sample.estimatedVramBytes);
        result.peakDrawCalls=(std::max)(result.peakDrawCalls,sample.drawCalls);}
    result.medianCpuMilliseconds=Percentile(cpu,0.5); result.medianGpuMilliseconds=Percentile(gpu,0.5); result.medianLoadMilliseconds=Percentile(load,0.5);
    const double p99Frame=Percentile(cpu,0.99); result.onePercentLowFps=p99Frame>0.0?1000.0/p99Frame:0.0;
    return result;
}

bool PerformanceBenchmark::Save(const std::filesystem::path& path, std::string& error) const
{
    std::error_code ec; std::filesystem::create_directories(path.parent_path(),ec);
    const auto temporary=path.string()+".tmp"; std::ofstream file(temporary,std::ios::trunc);
    if(!file){error="Could not write benchmark report";return false;} file<<Summarize().ToJson().dump(2)<<'\n';file.close();
    std::filesystem::rename(temporary,path,ec); if(ec){std::filesystem::remove(path,ec);ec.clear();std::filesystem::rename(temporary,path,ec);}
    if(ec){error="Could not publish benchmark report: "+ec.message();return false;}error.clear();return true;
}
