param(
    [string]$ProjectPath,
    [string]$ManualReportPath,
    [string]$ReportPath,
    [switch]$ManualPassConfirmed,
    [string]$Tester = "user-confirmed-alpha-pass",
    [string]$Machine,
    [string]$Build = "0.1.0-alpha",
    [string]$Notes = "User confirmed all nine manual alpha QA checks passed before beta planning.",
    [switch]$SkipDiagnosticBundle
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($ProjectPath)) {
    $ProjectPath = Join-Path $repo "Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj"
}
if ([string]::IsNullOrWhiteSpace($ManualReportPath)) {
    $ManualReportPath = Join-Path $repo "Build\Reports\alpha-manual-qa.json"
}
if ([string]::IsNullOrWhiteSpace($ReportPath)) {
    $ReportPath = Join-Path $repo "Build\Reports\alpha-evidence-freeze.json"
}
if ([string]::IsNullOrWhiteSpace($Machine)) {
    $Machine = if ([string]::IsNullOrWhiteSpace($env:COMPUTERNAME)) { "manual-alpha-machine" } else { $env:COMPUTERNAME }
}

$checkIds = @(
    "editor_launch",
    "fresh_project",
    "sample_open",
    "play_mode",
    "prototype_package",
    "packaged_runtime_launch",
    "runtime_logs_metrics",
    "clean_machine_runtime",
    "release_notes_review"
)

if ($ManualPassConfirmed) {
    foreach ($id in $checkIds) {
        & (Join-Path $PSScriptRoot "record-alpha-manual-check.ps1") `
            -ManualReportPath $ManualReportPath `
            -CheckId $id `
            -Passed `
            -Notes "$Notes Check: $id." `
            -Tester $Tester `
            -Machine $Machine `
            -Build $Build `
            -CreateIfMissing | Out-Host
    }
}

$statusPath = Join-Path $repo "Build\Reports\alpha-manual-qa-status.json"
$statusMarkdownPath = Join-Path $repo "Build\Reports\alpha-manual-qa-status.md"
$inspectionPath = Join-Path $repo "Build\Reports\alpha-manual-qa-inspection.json"
$cleanMachinePath = Join-Path $repo "Build\Reports\clean-machine-evidence.json"
$candidatePath = Join-Path $repo "Build\Reports\alpha-release-candidate.json"
$readinessPath = Join-Path $repo "Build\Reports\alpha-readiness.json"
$roadmapCompletionPath = Join-Path $repo "Build\Reports\roadmap-completion.json"
$diagnosticsRoot = Join-Path $repo "Build\Reports\diagnostics\alpha-freeze"

& (Join-Path $PSScriptRoot "show-alpha-manual-qa-status.ps1") `
    -ManualReportPath $ManualReportPath `
    -ReportPath $statusPath `
    -MarkdownPath $statusMarkdownPath | Out-Host

& (Join-Path $PSScriptRoot "inspect-alpha-manual-qa.ps1") `
    -ManualReportPath $ManualReportPath `
    -ReportPath $inspectionPath `
    -RequireComplete | Out-Host

& (Join-Path $PSScriptRoot "inspect-clean-machine-evidence.ps1") `
    -ManualReportPath $ManualReportPath `
    -ReportPath $cleanMachinePath `
    -RequireComplete | Out-Host

& (Join-Path $PSScriptRoot "alpha-release-candidate.ps1") `
    -ProjectPath $ProjectPath `
    -ManualReportPath $ManualReportPath `
    -ReportPath $candidatePath `
    -ReadinessReportPath $readinessPath `
    -RequireManual | Out-Host

& (Join-Path $PSScriptRoot "audit-roadmap-completion.ps1") `
    -ThroughMilestone 120 `
    -ProjectPath $ProjectPath `
    -ReportPath $roadmapCompletionPath `
    -RequireAlphaReady | Out-Host

& (Join-Path $PSScriptRoot "write-beta-roadmap-input.ps1") | Out-Host
& (Join-Path $PSScriptRoot "write-alpha-evidence-pack.ps1") -ProjectPath $ProjectPath -ManualReportPath $ManualReportPath | Out-Host

$diagnosticManifest = ""
if (-not $SkipDiagnosticBundle) {
    & (Join-Path $PSScriptRoot "collect-diagnostics.ps1") `
        -ProjectPath $ProjectPath `
        -BundleRoot $diagnosticsRoot `
        -Label "alpha-freeze" `
        -Notes "Alpha evidence freeze diagnostic bundle." | Out-Host
    $diagnosticManifest = Join-Path $diagnosticsRoot "diagnostic-bundle.json"
}

$candidate = Get-Content -LiteralPath $candidatePath -Raw | ConvertFrom-Json
$status = Get-Content -LiteralPath $statusPath -Raw | ConvertFrom-Json
$report = [ordered]@{
    format = "MiniEngineAlphaEvidenceFreeze"
    version = 1
    generatedAt = (Get-Date).ToString("s")
    projectPath = $ProjectPath
    manualReportPath = $ManualReportPath
    manualPassConfirmed = [bool]$ManualPassConfirmed
    tester = $Tester
    machine = $Machine
    build = $Build
    manualPassed = [int]$status.passed
    manualTotal = [int]$status.total
    publicAlphaReady = [bool]$candidate.publicAlphaReady
    statusReport = $statusPath
    candidateReport = $candidatePath
    evidencePackManifest = Join-Path $repo "Build\Reports\alpha-evidence-pack\alpha-evidence-pack-manifest.json"
    betaRoadmapInput = Join-Path $repo "Build\Reports\beta-roadmap-input.json"
    roadmapCompletionReport = $roadmapCompletionPath
    diagnosticBundleManifest = $diagnosticManifest
}

$reportRoot = Split-Path -Parent $ReportPath
if (-not [string]::IsNullOrWhiteSpace($reportRoot)) {
    New-Item -ItemType Directory -Path $reportRoot -Force | Out-Null
}
$report | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $ReportPath -Encoding UTF8

Write-Host "Alpha evidence freeze written: $ReportPath"
Write-Host "Public alpha ready: $($report.publicAlphaReady)"
