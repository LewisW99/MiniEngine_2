param(
    [Parameter(Mandatory = $true)]
    [string]$BaselinePath,
    [Parameter(Mandatory = $true)]
    [string]$CandidatePath,
    [string]$OutputPath,
    [string]$MarkdownPath,
    [double]$AllowedFrameRegressionPercent = 10.0,
    [double]$AllowedPackageSizeRegressionPercent = 15.0
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($OutputPath)) {
    $OutputPath = Join-Path $repo "Build\Reports\performance-regression-report.json"
}
if ([string]::IsNullOrWhiteSpace($MarkdownPath)) {
    $MarkdownPath = [System.IO.Path]::ChangeExtension($OutputPath, ".md")
}

$warnings = New-Object System.Collections.Generic.List[string]

function Read-JsonFile {
    param([string]$Path)
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) {
        throw "Performance capture is missing: $Path"
    }
    return Get-Content -LiteralPath $Path -Raw | ConvertFrom-Json
}

function Get-NestedValue {
    param($Object, [string]$Path)
    $cursor = $Object
    foreach ($segment in ($Path -split "\.")) {
        if ($null -eq $cursor) {
            return $null
        }
        $property = $cursor.PSObject.Properties[[string]$segment]
        if ($null -eq $property) {
            return $null
        }
        $cursor = $property.Value
    }
    return $cursor
}

function ConvertTo-MetricNumber {
    param($Value)
    if ($null -eq $Value) {
        return $null
    }
    try {
        return [double]$Value
    } catch {
        return $null
    }
}

function Get-CaptureMetric {
    param($Object, $Definition)
    foreach ($metricPath in @($Definition.paths)) {
        $value = ConvertTo-MetricNumber (Get-NestedValue $Object $metricPath)
        if ($null -ne $value) {
            return $value
        }
    }
    return $null
}

function Get-Status {
    param([double]$Delta, [string]$Direction)
    if ([Math]::Abs($Delta) -lt 0.0001) {
        return "unchanged"
    }
    if ($Direction -eq "lower") {
        return $(if ($Delta -lt 0.0) { "improved" } else { "regressed" })
    }
    if ($Direction -eq "higher") {
        return $(if ($Delta -gt 0.0) { "improved" } else { "regressed" })
    }
    return "changed"
}

$baseline = Read-JsonFile $BaselinePath
$candidate = Read-JsonFile $CandidatePath

$metricDefinitions = @(
    @{ id = "averageFrameMilliseconds"; label = "Average frame"; unit = "ms"; direction = "lower"; threshold = $AllowedFrameRegressionPercent; paths = @("averageFrameMilliseconds") },
    @{ id = "maxFrameMilliseconds"; label = "Max frame"; unit = "ms"; direction = "lower"; threshold = $AllowedFrameRegressionPercent; paths = @("maxFrameMilliseconds") },
    @{ id = "totalRuntimeSeconds"; label = "Runtime duration"; unit = "s"; direction = "neutral"; threshold = $null; paths = @("totalRuntimeSeconds") },
    @{ id = "frameCount"; label = "Frame count"; unit = "frames"; direction = "higher"; threshold = $null; paths = @("frameCount") },
    @{ id = "peakWorkingSetBytes"; label = "Peak working set"; unit = "bytes"; direction = "lower"; threshold = $AllowedPackageSizeRegressionPercent; paths = @("memory.peakWorkingSetBytes") },
    @{ id = "peakPrivateUsageBytes"; label = "Peak private usage"; unit = "bytes"; direction = "lower"; threshold = $AllowedPackageSizeRegressionPercent; paths = @("memory.peakPrivateUsageBytes") },
    @{ id = "packageBytes"; label = "Package size"; unit = "bytes"; direction = "lower"; threshold = $AllowedPackageSizeRegressionPercent; paths = @("package.bytes") },
    @{ id = "packageFileCount"; label = "Package files"; unit = "files"; direction = "neutral"; threshold = $null; paths = @("package.fileCount") },
    @{ id = "sceneEntityCount"; label = "Scene entities"; unit = "entities"; direction = "neutral"; threshold = $null; paths = @("staticSceneMetrics.entityCount") },
    @{ id = "sceneRenderableMeshEntityCount"; label = "Renderable mesh entities"; unit = "entities"; direction = "neutral"; threshold = $null; paths = @("staticSceneMetrics.renderableMeshEntityCount") },
    @{ id = "recognizedAssetCount"; label = "Recognized assets"; unit = "assets"; direction = "neutral"; threshold = $null; paths = @("staticSceneMetrics.recognizedAssetCount") }
)

$comparisons = New-Object System.Collections.Generic.List[object]
foreach ($definition in $metricDefinitions) {
    $baselineValue = Get-CaptureMetric $baseline $definition
    $candidateValue = Get-CaptureMetric $candidate $definition
    if ($null -eq $baselineValue -or $null -eq $candidateValue) {
        continue
    }

    $delta = $candidateValue - $baselineValue
    $percentDelta = if ([Math]::Abs($baselineValue) -gt 0.0001) {
        [Math]::Round(($delta / $baselineValue) * 100.0, 3)
    } else {
        $null
    }
    $status = Get-Status $delta $definition.direction

    if ($null -ne $definition.threshold -and $null -ne $percentDelta) {
        if ($definition.direction -eq "lower" -and $percentDelta -gt [double]$definition.threshold) {
            $warnings.Add("$($definition.label) regressed by $percentDelta%, above allowed $($definition.threshold)%.")
        }
        if ($definition.direction -eq "higher" -and $percentDelta -lt (-1.0 * [double]$definition.threshold)) {
            $warnings.Add("$($definition.label) regressed by $percentDelta%, above allowed $($definition.threshold)%.")
        }
    }

    $comparisons.Add([ordered]@{
        id = $definition.id
        label = $definition.label
        unit = $definition.unit
        direction = $definition.direction
        baseline = $baselineValue
        candidate = $candidateValue
        delta = [Math]::Round($delta, 3)
        percentDelta = $percentDelta
        status = $status
    })
}

if ($comparisons.Count -eq 0) {
    $warnings.Add("No comparable metrics were found between the two captures.")
}

$reportStatus = if ($warnings.Count -eq 0) { "ok" } else { "needs-review" }
$report = [ordered]@{
    format = "MiniEnginePerformanceRegressionReport"
    version = 1
    generatedAtUtc = (Get-Date).ToUniversalTime().ToString("o")
    baselinePath = (Resolve-Path -LiteralPath $BaselinePath).Path
    candidatePath = (Resolve-Path -LiteralPath $CandidatePath).Path
    thresholds = [ordered]@{
        allowedFrameRegressionPercent = $AllowedFrameRegressionPercent
        allowedPackageSizeRegressionPercent = $AllowedPackageSizeRegressionPercent
    }
    status = $reportStatus
    comparisons = @($comparisons.ToArray())
    warnings = @($warnings.ToArray())
}

New-Item -ItemType Directory -Path (Split-Path -Parent $OutputPath) -Force | Out-Null
$report | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $OutputPath -Encoding UTF8

$markdown = @(
    "# Performance Regression Report",
    "",
    "- Baseline: $($report.baselinePath)",
    "- Candidate: $($report.candidatePath)",
    "- Status: $($report.status)",
    "",
    "| Metric | Baseline | Candidate | Delta | Percent | Status |",
    "|---|---:|---:|---:|---:|---|"
)
foreach ($comparison in $comparisons) {
    $percentText = if ($null -eq $comparison.percentDelta) { "n/a" } else { "{0:N3}%" -f $comparison.percentDelta }
    $markdown += "| $($comparison.label) | $($comparison.baseline) | $($comparison.candidate) | $($comparison.delta) | $percentText | $($comparison.status) |"
}
$markdown += ""
$markdown += "## Warnings"
if ($warnings.Count -eq 0) {
    $markdown += "- None"
} else {
    foreach ($warning in $warnings) {
        $markdown += "- $warning"
    }
}

New-Item -ItemType Directory -Path (Split-Path -Parent $MarkdownPath) -Force | Out-Null
$markdown | Set-Content -LiteralPath $MarkdownPath -Encoding UTF8

Write-Host "Performance comparison written: $OutputPath"
