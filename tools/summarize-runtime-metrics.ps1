param(
    [string]$RuntimeMetricsPath,
    [string]$OutputPath,
    [string]$MarkdownPath,
    [double]$LongRunSeconds = 300.0,
    [double]$TargetAverageFrameMilliseconds = 16.667,
    [double]$TargetMaxFrameMilliseconds = 50.0
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($RuntimeMetricsPath)) {
    $RuntimeMetricsPath = Join-Path $repo "Samples\RetroPSXVerticalSlice\PackagedBuild\Logs\runtime_metrics.json"
}
if ([string]::IsNullOrWhiteSpace($OutputPath)) {
    $OutputPath = Join-Path $repo "Build\Reports\runtime-metrics-summary.json"
}
if ([string]::IsNullOrWhiteSpace($MarkdownPath)) {
    $MarkdownPath = [System.IO.Path]::ChangeExtension($OutputPath, ".md")
}

$warnings = New-Object System.Collections.Generic.List[string]

function Add-SummaryWarning {
    param([string]$Message)
    $warnings.Add($Message)
}

function Get-JsonNumber {
    param($Object, [string]$Name, [double]$Fallback = 0.0)
    if ($null -eq $Object -or $null -eq $Object.PSObject.Properties[$Name]) {
        return $Fallback
    }

    try {
        return [double]$Object.PSObject.Properties[$Name].Value
    } catch {
        return $Fallback
    }
}

function Get-JsonString {
    param($Object, [string]$Name, [string]$Fallback = "")
    if ($null -eq $Object -or $null -eq $Object.PSObject.Properties[$Name]) {
        return $Fallback
    }

    return [string]$Object.PSObject.Properties[$Name].Value
}

function Format-ByteCount {
    param([double]$Bytes)
    if ($Bytes -ge 1GB) {
        return "{0:N2} GB" -f ($Bytes / 1GB)
    }
    if ($Bytes -ge 1MB) {
        return "{0:N2} MB" -f ($Bytes / 1MB)
    }
    if ($Bytes -ge 1KB) {
        return "{0:N2} KB" -f ($Bytes / 1KB)
    }
    return "{0:N0} B" -f $Bytes
}

if (-not (Test-Path -LiteralPath $RuntimeMetricsPath -PathType Leaf)) {
    throw "Runtime metrics file is missing: $RuntimeMetricsPath"
}

$resolvedRuntimeMetricsPath = (Resolve-Path -LiteralPath $RuntimeMetricsPath).Path
$metrics = Get-Content -LiteralPath $resolvedRuntimeMetricsPath -Raw | ConvertFrom-Json

$runtimeMilliseconds = Get-JsonNumber $metrics "runtimeMilliseconds"
$runtimeSeconds = [Math]::Round($runtimeMilliseconds / 1000.0, 3)
$frameCount = [UInt64](Get-JsonNumber $metrics "frameCount")
$averageFrameMilliseconds = Get-JsonNumber $metrics "averageFrameMilliseconds"
$maxFrameMilliseconds = Get-JsonNumber $metrics "maxFrameMilliseconds"
$averageFps = if ($averageFrameMilliseconds -gt 0.0) {
    [Math]::Round(1000.0 / $averageFrameMilliseconds, 2)
} else {
    0.0
}

if ($frameCount -eq 0) {
    Add-SummaryWarning "Runtime captured zero frames."
}
if ($runtimeSeconds -gt 0.0 -and $runtimeSeconds -lt $LongRunSeconds) {
    Add-SummaryWarning "Runtime capture lasted $runtimeSeconds second(s), below the recommended long-run capture of $LongRunSeconds second(s)."
}
if ($averageFrameMilliseconds -gt $TargetAverageFrameMilliseconds) {
    Add-SummaryWarning "Average frame time $averageFrameMilliseconds ms exceeds target $TargetAverageFrameMilliseconds ms."
}
if ($maxFrameMilliseconds -gt $TargetMaxFrameMilliseconds) {
    Add-SummaryWarning "Max frame time $maxFrameMilliseconds ms exceeds target $TargetMaxFrameMilliseconds ms."
}

$memory = [ordered]@{
    available = $false
    workingSetBytes = 0
    privateUsageBytes = 0
    peakWorkingSetBytes = 0
    peakPrivateUsageBytes = 0
}
if ($null -ne $metrics.PSObject.Properties["memory"]) {
    $memorySource = $metrics.memory
    $memory.available = [bool]$memorySource.available
    $memory.workingSetBytes = [UInt64](Get-JsonNumber $memorySource "workingSetBytes")
    $memory.privateUsageBytes = [UInt64](Get-JsonNumber $memorySource "privateUsageBytes")
    $memory.peakWorkingSetBytes = [UInt64](Get-JsonNumber $memorySource "peakWorkingSetBytes")
    $memory.peakPrivateUsageBytes = [UInt64](Get-JsonNumber $memorySource "peakPrivateUsageBytes")
} else {
    Add-SummaryWarning "Runtime metrics do not include memory counters. Rebuild runtime after B9 telemetry changes."
}

$summary = [ordered]@{
    format = "MiniEngineRuntimeMetricsSummary"
    version = 1
    generatedAtUtc = (Get-Date).ToUniversalTime().ToString("o")
    sourcePath = $resolvedRuntimeMetricsPath
    runtimeIdentifier = Get-JsonString $metrics "runtimeIdentifier"
    engineVersion = Get-JsonString $metrics "engineVersion"
    renderProfile = Get-JsonString $metrics "renderProfile"
    loadedScene = Get-JsonString $metrics "loadedScene"
    totalRuntimeSeconds = $runtimeSeconds
    projectLoadMilliseconds = Get-JsonNumber $metrics "projectLoadMilliseconds"
    sceneLoadMilliseconds = Get-JsonNumber $metrics "sceneLoadMilliseconds"
    frameCount = $frameCount
    averageFrameMilliseconds = $averageFrameMilliseconds
    averageFps = $averageFps
    maxFrameMilliseconds = $maxFrameMilliseconds
    memory = $memory
    targets = [ordered]@{
        longRunSeconds = $LongRunSeconds
        averageFrameMilliseconds = $TargetAverageFrameMilliseconds
        maxFrameMilliseconds = $TargetMaxFrameMilliseconds
    }
    warnings = @($warnings)
}

New-Item -ItemType Directory -Path (Split-Path -Parent $OutputPath) -Force | Out-Null
$summary | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $OutputPath -Encoding UTF8

$markdown = @(
    "# Runtime Metrics Summary",
    "",
    "- Source: $resolvedRuntimeMetricsPath",
    "- Runtime: $($summary.runtimeIdentifier)",
    "- Engine: $($summary.engineVersion)",
    "- Render profile: $($summary.renderProfile)",
    "- Loaded scene: $($summary.loadedScene)",
    "- Duration: $runtimeSeconds seconds",
    "- Frames: $frameCount",
    "- Average frame: $averageFrameMilliseconds ms ($averageFps FPS)",
    "- Max frame: $maxFrameMilliseconds ms",
    "- Project load: $($summary.projectLoadMilliseconds) ms",
    "- Scene load: $($summary.sceneLoadMilliseconds) ms",
    "- Memory available: $($memory.available)",
    "- Working set: $(Format-ByteCount $memory.workingSetBytes)",
    "- Private usage: $(Format-ByteCount $memory.privateUsageBytes)",
    "- Peak working set: $(Format-ByteCount $memory.peakWorkingSetBytes)",
    "- Peak private usage: $(Format-ByteCount $memory.peakPrivateUsageBytes)",
    "",
    "## Warnings"
)
if ($warnings.Count -eq 0) {
    $markdown += "- None"
} else {
    foreach ($warning in $warnings) {
        $markdown += "- $warning"
    }
}

New-Item -ItemType Directory -Path (Split-Path -Parent $MarkdownPath) -Force | Out-Null
$markdown | Set-Content -LiteralPath $MarkdownPath -Encoding UTF8

Write-Host "Runtime metrics summary written: $OutputPath"
