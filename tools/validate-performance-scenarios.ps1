param(
    [string]$SuitePath = "Samples\PerformanceBenchmarks\suite.json",
    [string]$OutputPath = "Build\Reports\performance-scenario-validation.json"
)
$ErrorActionPreference = "Stop"
$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
$suiteFile = Join-Path $repo $SuitePath
if (-not (Test-Path -LiteralPath $suiteFile -PathType Leaf)) { throw "Benchmark suite not found: $suiteFile" }
$suite = Get-Content -LiteralPath $suiteFile -Raw | ConvertFrom-Json
if ($suite.format -ne "MiniEngineBenchmarkSuite" -or $suite.version -ne 1) { throw "Unsupported benchmark suite format" }
$requiredMetrics = @("medianCpuMilliseconds","onePercentLowFps","medianGpuMilliseconds","peakResidentBytes","peakEstimatedVramBytes","medianLoadMilliseconds","maximumHitchMilliseconds")
$missingMetrics = @($requiredMetrics | Where-Object { $_ -notin @($suite.requiredMetrics) })
if ($missingMetrics.Count -gt 0) { throw "Suite is missing required metrics: $($missingMetrics -join ', ')" }
$requiredClasses = @("low-end","mainstream","high-end")
$missingClasses = @($requiredClasses | Where-Object { $_ -notin @($suite.referenceClasses) })
if ($missingClasses.Count -gt 0) { throw "Suite is missing reference hardware classes: $($missingClasses -join ', ')" }
$suiteRoot = Split-Path -Parent $suiteFile
$rows = @()
foreach ($relativePath in @($suite.scenarios)) {
    $path = Join-Path $suiteRoot $relativePath
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) { throw "Scenario not found: $path" }
    $scenario = Get-Content -LiteralPath $path -Raw | ConvertFrom-Json
    if ($scenario.format -ne "MiniEngineBenchmarkScenario" -or $scenario.version -ne 1) { throw "Unsupported scenario format: $path" }
    if ([string]::IsNullOrWhiteSpace($scenario.id) -or $scenario.seed -le 0 -or $scenario.sampleFrames -le 0 -or $scenario.warmupFrames -lt 0) { throw "Invalid scenario bounds: $path" }
    foreach ($property in @("entities","materials","lights","particles","streamingMegabytes","physicsBodies","scriptInstances")) {
        if ($scenario.workload.$property -lt 0) { throw "Negative workload '$property' in $path" }
    }
    $rows += [pscustomobject]@{ id=$scenario.id; path=$relativePath; seed=$scenario.seed; warmupFrames=$scenario.warmupFrames; sampleFrames=$scenario.sampleFrames }
}
if ($rows.Count -ne 8) { throw "Phase 14 requires exactly eight core benchmark scenarios; found $($rows.Count)" }
$target = Join-Path $repo $OutputPath
New-Item -ItemType Directory -Path (Split-Path -Parent $target) -Force | Out-Null
[pscustomobject]@{
    format="MiniEngineBenchmarkScenarioValidation"; version=1; generatedUtc=(Get-Date).ToUniversalTime().ToString("o")
    suite=$SuitePath; scenarioCount=$rows.Count; scenarios=$rows; requiredMetrics=$requiredMetrics; referenceClasses=$requiredClasses
    note="This validates deterministic workload definitions. Real results must be captured on each reference hardware class and compared separately."
} | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath $target -Encoding utf8
Write-Host "Validated $($rows.Count) benchmark scenarios. Report: $target"
