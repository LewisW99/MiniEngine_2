param(
    [string]$ProjectPath,
    [string]$ReportPath,
    [string]$ReadinessReportPath,
    [string]$ManualReportPath,
    [switch]$SuppressOptionalReportWarnings,
    [switch]$RequireManual
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($ProjectPath)) {
    $ProjectPath = Join-Path $repo "Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj"
}
if ([string]::IsNullOrWhiteSpace($ReportPath)) {
    $ReportPath = Join-Path $repo "Build\Reports\alpha-release-candidate.json"
}
if ([string]::IsNullOrWhiteSpace($ReadinessReportPath)) {
    $ReadinessReportPath = Join-Path $repo "Build\Reports\alpha-readiness.json"
}
if ([string]::IsNullOrWhiteSpace($ManualReportPath)) {
    $ManualReportPath = Join-Path $repo "Build\Reports\alpha-manual-qa.json"
}

function Read-JsonFile {
    param([string]$Path)
    return Get-Content -LiteralPath $Path -Raw | ConvertFrom-Json
}

function Test-ReportFile {
    param([string]$RelativePath)
    $path = Join-Path $repo $RelativePath
    return Test-Path -LiteralPath $path -PathType Leaf
}

& (Join-Path $PSScriptRoot "alpha-readiness.ps1") `
    -ReportPath $ReadinessReportPath `
    -ManualReportPath $ManualReportPath | Out-Host

$alpha = Read-JsonFile $ReadinessReportPath
$blockers = New-Object System.Collections.Generic.List[string]
$warnings = New-Object System.Collections.Generic.List[string]
$alphaErrors = @()

foreach ($errorMessage in @($alpha.errors)) {
    if (-not [string]::IsNullOrWhiteSpace([string]$errorMessage)) {
        $alphaErrors += [string]$errorMessage
        $blockers.Add([string]$errorMessage)
    }
}

$manualTotal = [int]$alpha.manualTotal
$manualPassed = [int]$alpha.manualPassed
$manualComplete = $manualTotal -gt 0 -and $manualPassed -eq $manualTotal
if (-not $manualComplete) {
    $blockers.Add("Manual alpha QA evidence is incomplete: $manualPassed/$manualTotal checks passed.")
}

$manualEvidenceExists = Test-Path -LiteralPath $ManualReportPath -PathType Leaf
if (-not $manualEvidenceExists) {
    $warnings.Add("Manual QA evidence file is missing: $ManualReportPath")
}

$optionalReports = @(
    @{ path = "Build\Reports\regression-suite.json"; label = "regression suite report" },
    @{ path = "Build\Reports\performance-baseline.json"; label = "performance baseline report" },
    @{ path = "Build\Reports\machine-tuning-plan.json"; label = "machine tuning plan" },
    @{ path = "Build\Reports\asset-move-smoke\asset-move-smoke.json"; label = "asset move smoke report" },
    @{ path = "Build\Reports\alpha-manual-qa-smoke\alpha-manual-qa-smoke.json"; label = "manual alpha QA tooling smoke report" },
    @{ path = "Build\Reports\alpha-manual-qa-smoke\alpha-manual-qa-inspection.json"; label = "manual alpha QA tooling inspection report" },
    @{ path = "Build\Reports\alpha-manual-checks.json"; label = "manual alpha check list report" },
    @{ path = "Build\Reports\alpha-manual-checklist.md"; label = "manual alpha checklist" },
    @{ path = "Build\Reports\alpha-manual-checklist-smoke\alpha-manual-checklist-smoke.json"; label = "manual alpha checklist smoke report" },
    @{ path = "Build\Reports\alpha-manual-qa-status.json"; label = "manual alpha QA status report" },
    @{ path = "Build\Reports\alpha-manual-session-smoke\alpha-manual-session-smoke.json"; label = "manual alpha session smoke report" },
    @{ path = "Build\Reports\clean-machine-evidence.json"; label = "clean-machine evidence inspection report" },
    @{ path = "Build\Reports\alpha-certification-smoke\alpha-certification-smoke.json"; label = "alpha certification smoke report" },
    @{ path = "Build\Reports\script-paths.json"; label = "script path inspection report" }
)

$reportStates = New-Object System.Collections.Generic.List[object]
foreach ($entry in $optionalReports) {
    $exists = Test-ReportFile $entry.path
    if (-not $exists -and -not $SuppressOptionalReportWarnings) {
        $warnings.Add("Recent $($entry.label) is missing: $($entry.path)")
    }
    $reportStates.Add([pscustomobject]@{
        label = $entry.label
        path = $entry.path
        exists = $exists
    })
}

$projectExists = Test-Path -LiteralPath $ProjectPath -PathType Leaf
if (-not $projectExists) {
    $blockers.Add("Sample project is missing: $ProjectPath")
}

$publicAlphaReady = $blockers.Count -eq 0
$report = [ordered]@{
    format = "MiniEngineAlphaReleaseCandidate"
    version = 1
    generatedAt = (Get-Date).ToString("s")
    projectPath = $ProjectPath
    alphaReadinessReport = $ReadinessReportPath
    manualEvidencePath = $ManualReportPath
    publicAlphaReady = $publicAlphaReady
    automatedPercent = [double]$alpha.automatedPercent
    manualEvidencePercent = [double]$alpha.manualEvidencePercent
    evidenceBackedPercent = [double]$alpha.evidenceBackedPercent
    publicAlphaEstimatePercent = [double]$alpha.publicAlphaEstimatePercent
    manualPassed = $manualPassed
    manualTotal = $manualTotal
    reports = $reportStates
    blockers = $blockers
    warnings = $warnings
}

$reportRoot = Split-Path -Parent $ReportPath
if (-not [string]::IsNullOrWhiteSpace($reportRoot)) {
    New-Item -ItemType Directory -Path $reportRoot -Force | Out-Null
}
$report | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $ReportPath -Encoding UTF8

Write-Host "Alpha release candidate ready: $publicAlphaReady"
Write-Host "Report: $ReportPath"
if ($blockers.Count -gt 0) {
    Write-Host "Blockers: $($blockers.Count)"
    foreach ($blocker in $blockers) {
        Write-Host " - $blocker"
    }
}
foreach ($warning in $warnings) {
    Write-Warning $warning
}

if ($RequireManual -and -not $publicAlphaReady) {
    exit 1
}

if ($alphaErrors.Count -gt 0) {
    exit 1
}
