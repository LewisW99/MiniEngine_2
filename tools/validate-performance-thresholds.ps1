param(
    [Parameter(Mandatory = $true)][string]$CapturePath,
    [ValidateSet("potato", "balanced", "high")][string]$Profile = "balanced",
    [string]$ThresholdPath = "Config\rc-performance-thresholds.json",
    [string]$ReportPath = "Build\Reports\performance-threshold-validation.json"
)

$ErrorActionPreference = "Stop"
$repo = Resolve-Path (Join-Path $PSScriptRoot "..")

function Resolve-RepoPath([string]$Path) {
    if ([IO.Path]::IsPathRooted($Path)) { return $Path }
    return Join-Path $repo $Path
}

$captureFile = Resolve-RepoPath $CapturePath
$thresholdFile = Resolve-RepoPath $ThresholdPath
$reportFile = Resolve-RepoPath $ReportPath
if (-not (Test-Path -LiteralPath $captureFile -PathType Leaf)) { throw "Performance capture is missing: $captureFile" }
if (-not (Test-Path -LiteralPath $thresholdFile -PathType Leaf)) { throw "Performance thresholds are missing: $thresholdFile" }

$capture = Get-Content -LiteralPath $captureFile -Raw | ConvertFrom-Json
$thresholds = Get-Content -LiteralPath $thresholdFile -Raw | ConvertFrom-Json
$limit = $thresholds.$Profile
if ($thresholds.format -ne "MiniEnginePerformanceThresholds" -or $null -eq $limit) {
    throw "Unsupported performance-threshold document."
}

$metricNames = @(
    "startupMilliseconds", "projectLoadMilliseconds", "packageBuildMilliseconds",
    "assetImportMilliseconds", "cpuFrameMilliseconds", "gpuFrameMilliseconds",
    "maximumHitchMilliseconds", "memoryHighWaterBytes", "drawCalls", "resourceCount"
)
$results = foreach ($name in $metricNames) {
    $property = $capture.PSObject.Properties[$name]
    if ($null -eq $property) {
        [pscustomobject]@{ metric = $name; passed = $false; measured = $null; maximum = [double]$limit.$name; reason = "missing" }
        continue
    }
    $measured = [double]$property.Value
    $maximum = [double]$limit.$name
    [pscustomobject]@{
        metric = $name
        passed = $measured -le $maximum
        measured = $measured
        maximum = $maximum
        reason = if ($measured -le $maximum) { "within-threshold" } else { "regression" }
    }
}

$passed = @($results | Where-Object { -not $_.passed }).Count -eq 0
$report = [ordered]@{
    format = "MiniEnginePerformanceThresholdResult"
    version = 1
    generatedAtUtc = (Get-Date).ToUniversalTime().ToString("o")
    profile = $Profile
    passed = $passed
    capture = $captureFile
    thresholds = $thresholdFile
    metrics = @($results)
    certification = "Measurements are machine-specific; release evidence must identify hardware, driver, resolution, and capture procedure."
}
New-Item -ItemType Directory -Path (Split-Path -Parent $reportFile) -Force | Out-Null
$report | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $reportFile -Encoding utf8
if (-not $passed) { throw "Performance threshold validation failed. See $reportFile" }
Write-Host "Performance thresholds passed for '$Profile': $reportFile"
