param(
    [string]$WorkRoot,
    [string]$ProjectPath
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($WorkRoot)) {
    $WorkRoot = Join-Path $repo "Build\Reports\alpha-certification-smoke"
}
if ([string]::IsNullOrWhiteSpace($ProjectPath)) {
    $ProjectPath = Join-Path $repo "Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj"
}

function Assert-PathInside {
    param([string]$Path, [string]$Root)
    $pathFull = [System.IO.Path]::GetFullPath($Path)
    $rootFull = [System.IO.Path]::GetFullPath($Root)
    if (-not $pathFull.StartsWith($rootFull, [System.StringComparison]::OrdinalIgnoreCase)) {
        throw "Refusing to use path outside expected root. Path: $pathFull Root: $rootFull"
    }
}

$reportsRoot = Join-Path $repo "Build\Reports"
Assert-PathInside $WorkRoot $reportsRoot

if (Test-Path -LiteralPath $WorkRoot) {
    Remove-Item -LiteralPath $WorkRoot -Recurse -Force
}
New-Item -ItemType Directory -Path $WorkRoot -Force | Out-Null

$manualPath = Join-Path $WorkRoot "alpha-manual-qa.json"
$manualInspectionPath = Join-Path $WorkRoot "alpha-manual-qa-inspection.json"
$cleanMachinePath = Join-Path $WorkRoot "clean-machine-evidence.json"
$candidatePath = Join-Path $WorkRoot "alpha-release-candidate.json"
$readinessPath = Join-Path $WorkRoot "alpha-readiness.json"
$summaryPath = Join-Path $WorkRoot "alpha-evidence-summary.json"
$summaryMarkdownPath = Join-Path $WorkRoot "alpha-evidence-summary.md"
$smokePath = Join-Path $WorkRoot "alpha-certification-smoke.json"

& (Join-Path $PSScriptRoot "write-alpha-manual-qa-template.ps1") -OutputPath $manualPath -Force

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

foreach ($id in $checkIds) {
    & (Join-Path $PSScriptRoot "update-alpha-manual-qa.ps1") `
        -ManualReportPath $manualPath `
        -CheckId $id `
        -Passed `
        -Notes "Alpha certification smoke only; not release evidence." `
        -Tester "certification-smoke" `
        -Machine "certification-smoke" `
        -Build "Smoke"
}

& (Join-Path $PSScriptRoot "inspect-alpha-manual-qa.ps1") `
    -ManualReportPath $manualPath `
    -ReportPath $manualInspectionPath `
    -RequireComplete

& (Join-Path $PSScriptRoot "inspect-clean-machine-evidence.ps1") `
    -ManualReportPath $manualPath `
    -ReportPath $cleanMachinePath `
    -RequireComplete

& (Join-Path $PSScriptRoot "alpha-release-candidate.ps1") `
    -ProjectPath $ProjectPath `
    -ManualReportPath $manualPath `
    -ReportPath $candidatePath `
    -ReadinessReportPath $readinessPath `
    -SuppressOptionalReportWarnings `
    -RequireManual

$candidate = Get-Content -LiteralPath $candidatePath -Raw | ConvertFrom-Json
if (-not [bool]$candidate.publicAlphaReady) {
    throw "Certification smoke candidate did not become publicAlphaReady with complete disposable evidence."
}

& (Join-Path $PSScriptRoot "summarize-alpha-evidence.ps1") `
    -ProjectPath $ProjectPath `
    -ManualReportPath $manualPath `
    -CandidateReportPath $candidatePath `
    -ReportPath $summaryPath `
    -MarkdownPath $summaryMarkdownPath | Out-Host

[pscustomobject]@{
    format = "MiniEngineAlphaCertificationSmoke"
    version = 1
    generatedAt = (Get-Date).ToString("s")
    workRoot = $WorkRoot
    manualReportPath = $manualPath
    manualInspectionPath = $manualInspectionPath
    cleanMachineEvidencePath = $cleanMachinePath
    candidateReportPath = $candidatePath
    summaryPath = $summaryPath
    checksUpdated = $checkIds.Count
    toolingOnly = $true
    publicAlphaReadyWithDisposableEvidence = [bool]$candidate.publicAlphaReady
    passed = $true
} | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $smokePath -Encoding UTF8

Write-Host "Alpha certification smoke passed: $smokePath"
