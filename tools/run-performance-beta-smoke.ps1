param(
    [string]$WorkRoot
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($WorkRoot)) {
    $WorkRoot = Join-Path $repo "Build\Reports\performance-beta-smoke"
}

New-Item -ItemType Directory -Path $WorkRoot -Force | Out-Null

$runtimeMetricsPath = Join-Path $WorkRoot "runtime_metrics.json"
$runtimeMetrics = [ordered]@{
    engineVersion = "smoke"
    runtimeIdentifier = "PerformanceSmoke"
    renderProfile = "RetroPSX"
    loadedScene = "Scenes/Main.scene"
    runtimeMilliseconds = 305000.0
    projectLoadMilliseconds = 42.5
    sceneLoadMilliseconds = 11.25
    frameCount = 18000
    averageFrameMilliseconds = 16.2
    maxFrameMilliseconds = 33.4
    memory = [ordered]@{
        available = $true
        workingSetBytes = 73400320
        privateUsageBytes = 94371840
        peakWorkingSetBytes = 83886080
        peakPrivateUsageBytes = 104857600
    }
}
$runtimeMetrics | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath $runtimeMetricsPath -Encoding UTF8

$summaryPath = Join-Path $WorkRoot "runtime-metrics-summary.json"
& (Join-Path $PSScriptRoot "summarize-runtime-metrics.ps1") `
    -RuntimeMetricsPath $runtimeMetricsPath `
    -OutputPath $summaryPath `
    -LongRunSeconds 300.0

$baselinePath = Join-Path $WorkRoot "baseline.json"
$candidatePath = Join-Path $WorkRoot "candidate.json"
$baseline = [ordered]@{
    format = "MiniEngineRuntimeMetricsSummary"
    averageFrameMilliseconds = 16.2
    maxFrameMilliseconds = 33.4
    totalRuntimeSeconds = 305.0
    frameCount = 18000
    memory = [ordered]@{
        peakWorkingSetBytes = 83886080
        peakPrivateUsageBytes = 104857600
    }
    package = [ordered]@{
        fileCount = 24
        bytes = 100000
    }
    staticSceneMetrics = [ordered]@{
        entityCount = 6
        renderableMeshEntityCount = 4
        recognizedAssetCount = 6
    }
}
$candidate = [ordered]@{
    format = "MiniEngineRuntimeMetricsSummary"
    averageFrameMilliseconds = 17.0
    maxFrameMilliseconds = 35.0
    totalRuntimeSeconds = 305.0
    frameCount = 17880
    memory = [ordered]@{
        peakWorkingSetBytes = 88080384
        peakPrivateUsageBytes = 109051904
    }
    package = [ordered]@{
        fileCount = 25
        bytes = 110000
    }
    staticSceneMetrics = [ordered]@{
        entityCount = 7
        renderableMeshEntityCount = 5
        recognizedAssetCount = 7
    }
}
$baseline | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $baselinePath -Encoding UTF8
$candidate | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $candidatePath -Encoding UTF8

$comparisonPath = Join-Path $WorkRoot "performance-regression-report.json"
& (Join-Path $PSScriptRoot "compare-performance-captures.ps1") `
    -BaselinePath $baselinePath `
    -CandidatePath $candidatePath `
    -OutputPath $comparisonPath `
    -AllowedFrameRegressionPercent 10.0 `
    -AllowedPackageSizeRegressionPercent 15.0

$summary = Get-Content -LiteralPath $summaryPath -Raw | ConvertFrom-Json
$comparison = Get-Content -LiteralPath $comparisonPath -Raw | ConvertFrom-Json
if ($summary.format -ne "MiniEngineRuntimeMetricsSummary") {
    throw "Unexpected runtime summary format."
}
if (@($comparison.comparisons).Count -lt 5) {
    throw "Performance comparison did not include enough comparable metrics."
}

$reportPath = Join-Path $WorkRoot "performance-beta-smoke.json"
$report = [ordered]@{
    format = "MiniEnginePerformanceBetaSmoke"
    version = 1
    generatedAtUtc = (Get-Date).ToUniversalTime().ToString("o")
    runtimeMetricsPath = $runtimeMetricsPath
    runtimeSummaryPath = $summaryPath
    comparisonPath = $comparisonPath
    status = "passed"
}
$report | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath $reportPath -Encoding UTF8

Write-Host "Performance beta smoke passed: $reportPath"
