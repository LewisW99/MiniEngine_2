param(
    [string]$ManualStatusPath,
    [string]$CandidateReportPath,
    [string]$EvidencePackManifestPath,
    [string]$ReportPath,
    [string]$MarkdownPath
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($ManualStatusPath)) {
    $ManualStatusPath = Join-Path $repo "Build\Reports\alpha-manual-qa-status.json"
}
if ([string]::IsNullOrWhiteSpace($CandidateReportPath)) {
    $CandidateReportPath = Join-Path $repo "Build\Reports\alpha-release-candidate.json"
}
if ([string]::IsNullOrWhiteSpace($EvidencePackManifestPath)) {
    $EvidencePackManifestPath = Join-Path $repo "Build\Reports\alpha-evidence-pack\alpha-evidence-pack-manifest.json"
}
if ([string]::IsNullOrWhiteSpace($ReportPath)) {
    $ReportPath = Join-Path $repo "Build\Reports\beta-roadmap-input.json"
}
if ([string]::IsNullOrWhiteSpace($MarkdownPath)) {
    $MarkdownPath = Join-Path $repo "Build\Reports\beta-roadmap-input.md"
}

function Read-JsonOptional {
    param([string]$Path)
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) {
        return $null
    }
    return Get-Content -LiteralPath $Path -Raw | ConvertFrom-Json
}

function Add-Line {
    param([System.Collections.Generic.List[string]]$Lines, [string]$Line)
    $Lines.Add($Line)
}

$manualStatus = Read-JsonOptional $ManualStatusPath
$candidate = Read-JsonOptional $CandidateReportPath
$packManifest = Read-JsonOptional $EvidencePackManifestPath

$publicAlphaReady = $false
if ($null -ne $candidate) {
    $publicAlphaReady = [bool]$candidate.publicAlphaReady
}

$manualRemaining = 0
$manualFailed = 0
$manualPassed = 0
$manualTotal = 0
if ($null -ne $manualStatus) {
    $manualRemaining = [int]$manualStatus.remaining
    $manualFailed = [int]$manualStatus.failed
    $manualPassed = [int]$manualStatus.passed
    $manualTotal = [int]$manualStatus.total
} elseif ($null -ne $candidate) {
    $manualPassed = [int]$candidate.manualPassed
    $manualTotal = [int]$candidate.manualTotal
    $manualRemaining = $manualTotal - $manualPassed
}

$betaInputsNeeded = @(
    "Final alpha candidate JSON after manual QA",
    "Alpha evidence freeze report",
    "Alpha evidence pack manifest",
    "Diagnostic bundle manifest for the alpha freeze",
    "Manual QA status report with passed/failed/remaining counts",
    "Failed-check notes and reproduction steps",
    "Clean-machine OS/GPU/CPU/RAM notes",
    "Runtime logs and runtime_metrics.json from packaged run",
    "Performance/FPS observations from low-end and mid-range PCs",
    "Top 5 workflow pain points from manual QA",
    "Any crash logs or startup errors",
    "Known limitations to move from alpha notes into beta scope"
)

$suggestedBetaThemes = @(
    "Clean-machine CI and package validation",
    "Crash reporting and diagnostics",
    "Undo/redo and editor workflow safety",
    "Renderer/resource stability",
    "Scene/prefab migration hardening",
    "Lua scripting error UX and hot reload",
    "Asset move/rename editor UI",
    "Performance baselines on representative hardware"
)

$report = [ordered]@{
    format = "MiniEngineBetaRoadmapInput"
    version = 1
    generatedAt = (Get-Date).ToString("s")
    publicAlphaReady = $publicAlphaReady
    manualPassed = $manualPassed
    manualFailed = $manualFailed
    manualRemaining = $manualRemaining
    manualTotal = $manualTotal
    candidateReportPath = $CandidateReportPath
    manualStatusPath = $ManualStatusPath
    evidencePackManifestPath = $EvidencePackManifestPath
    evidencePackExists = $null -ne $packManifest
    betaInputsNeeded = $betaInputsNeeded
    suggestedBetaThemes = $suggestedBetaThemes
}

$reportRoot = Split-Path -Parent $ReportPath
if (-not [string]::IsNullOrWhiteSpace($reportRoot)) {
    New-Item -ItemType Directory -Path $reportRoot -Force | Out-Null
}
$report | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $ReportPath -Encoding UTF8

$lines = New-Object System.Collections.Generic.List[string]
Add-Line $lines "# Beta Roadmap Input"
Add-Line $lines ""
Add-Line $lines "Generated: $($report.generatedAt)"
Add-Line $lines ""
Add-Line $lines "Public alpha ready: $publicAlphaReady"
Add-Line $lines ""
Add-Line $lines "Manual QA: $manualPassed/$manualTotal passed, $manualFailed failed, $manualRemaining remaining."
Add-Line $lines ""
Add-Line $lines "## Bring Back Before Beta Planning"
foreach ($item in $betaInputsNeeded) {
    Add-Line $lines "- $item"
}
Add-Line $lines ""
Add-Line $lines "## Likely Beta Themes"
foreach ($theme in $suggestedBetaThemes) {
    Add-Line $lines "- $theme"
}
Add-Line $lines ""
Add-Line $lines "## Beta Planning Prompt"
Add-Line $lines ""
Add-Line $lines "After manual QA, bring the alpha evidence pack, failed-check notes, clean-machine notes, runtime logs, metrics, and hardware observations. Use those facts to prioritize beta by risk and user pain, not by wish-list size."

$markdownRoot = Split-Path -Parent $MarkdownPath
if (-not [string]::IsNullOrWhiteSpace($markdownRoot)) {
    New-Item -ItemType Directory -Path $markdownRoot -Force | Out-Null
}
$lines | Set-Content -LiteralPath $MarkdownPath -Encoding UTF8

Write-Host "Beta roadmap input report written: $ReportPath"
Write-Host "Beta roadmap input markdown written: $MarkdownPath"
