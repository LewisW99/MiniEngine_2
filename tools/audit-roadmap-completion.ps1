param(
    [int]$ThroughMilestone = 120,
    [string]$ProjectPath,
    [string]$ReportPath,
    [switch]$RequireAlphaReady
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($ProjectPath)) {
    $ProjectPath = Join-Path $repo "Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj"
}
if ([string]::IsNullOrWhiteSpace($ReportPath)) {
    $ReportPath = Join-Path $repo "Build\Reports\roadmap-completion.json"
}

$errors = New-Object System.Collections.Generic.List[string]
$warnings = New-Object System.Collections.Generic.List[string]

$global:LASTEXITCODE = 0
try {
    & (Join-Path $PSScriptRoot "audit-roadmap-status.ps1") -ThroughMilestone $ThroughMilestone | Out-Host
} catch {
    $errors.Add("Roadmap/status audit failed: $($_.Exception.Message)")
}
if ($LASTEXITCODE -ne 0) {
    $errors.Add("Roadmap/status audit failed with exit code $LASTEXITCODE.")
}

$candidatePath = Join-Path $repo "Build\Reports\alpha-release-candidate.json"
$candidate = $null
if (Test-Path -LiteralPath $candidatePath -PathType Leaf) {
    try {
        $candidate = Get-Content -LiteralPath $candidatePath -Raw | ConvertFrom-Json
    } catch {
        $warnings.Add("Alpha release candidate report could not be read: $($_.Exception.Message)")
    }
} else {
    $warnings.Add("Alpha release candidate report is missing: $candidatePath")
}

$manualStatusPath = Join-Path $repo "Build\Reports\alpha-manual-qa-status.json"
$manualStatus = $null
if (Test-Path -LiteralPath $manualStatusPath -PathType Leaf) {
    try {
        $manualStatus = Get-Content -LiteralPath $manualStatusPath -Raw | ConvertFrom-Json
    } catch {
        $warnings.Add("Manual QA status report could not be read: $($_.Exception.Message)")
    }
}

$publicAlphaReady = $false
$manualPassed = 0
$manualTotal = 0
$candidateBlockers = @()
if ($null -ne $candidate) {
    $publicAlphaReady = [bool]$candidate.publicAlphaReady
    $manualPassed = [int]$candidate.manualPassed
    $manualTotal = [int]$candidate.manualTotal
    $candidateBlockers = @($candidate.blockers)
}

if ($RequireAlphaReady -and -not $publicAlphaReady) {
    $errors.Add("Public alpha is not certified by manual evidence.")
}

$manualRemaining = $manualTotal - $manualPassed
if ($null -ne $manualStatus) {
    $manualRemaining = [int]$manualStatus.remaining
}

$report = [ordered]@{
    format = "MiniEngineRoadmapCompletion"
    version = 1
    generatedAt = (Get-Date).ToString("s")
    throughMilestone = $ThroughMilestone
    roadmapAndStatusAudited = $errors.Count -eq 0
    projectPath = $ProjectPath
    publicAlphaReady = $publicAlphaReady
    manualPassed = $manualPassed
    manualTotal = $manualTotal
    manualStatusReport = $manualStatusPath
    manualRemaining = $manualRemaining
    candidateReport = $candidatePath
    candidateBlockers = $candidateBlockers
    warnings = @($warnings)
    errors = @($errors)
}

$reportRoot = Split-Path -Parent $ReportPath
if (-not [string]::IsNullOrWhiteSpace($reportRoot)) {
    New-Item -ItemType Directory -Path $reportRoot -Force | Out-Null
}
$report | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $ReportPath -Encoding UTF8

Write-Host "Roadmap completion audited through M$ThroughMilestone."
Write-Host "Public alpha ready: $publicAlphaReady"
Write-Host "Manual evidence: $manualPassed/$manualTotal"
Write-Host "Report: $ReportPath"

foreach ($warning in $warnings) {
    Write-Warning $warning
}
foreach ($errorMessage in $errors) {
    Write-Error $errorMessage -ErrorAction Continue
}
if ($errors.Count -gt 0) {
    exit 1
}
