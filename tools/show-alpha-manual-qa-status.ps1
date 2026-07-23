param(
    [string]$ManualReportPath,
    [string]$ReportPath,
    [string]$MarkdownPath
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($ManualReportPath)) {
    $ManualReportPath = Join-Path $repo "Build\Reports\alpha-manual-qa.json"
}
if ([string]::IsNullOrWhiteSpace($ReportPath)) {
    $ReportPath = Join-Path $repo "Build\Reports\alpha-manual-qa-status.json"
}
if ([string]::IsNullOrWhiteSpace($MarkdownPath)) {
    $MarkdownPath = Join-Path $repo "Build\Reports\alpha-manual-qa-status.md"
}

function Add-Line {
    param([System.Collections.Generic.List[string]]$Lines, [string]$Line)
    $Lines.Add($Line)
}

$listPath = Join-Path (Split-Path -Parent $ReportPath) "alpha-manual-checks.json"
& (Join-Path $PSScriptRoot "list-alpha-manual-checks.ps1") `
    -ManualReportPath $ManualReportPath `
    -ReportPath $listPath | Out-Host

$checkList = Get-Content -LiteralPath $listPath -Raw | ConvertFrom-Json
$passedChecks = @()
$failedChecks = @()
$remainingChecks = @()

foreach ($check in @($checkList.checks)) {
    $hasRecord = -not [string]::IsNullOrWhiteSpace([string]$check.checkedAt) -or -not [string]::IsNullOrWhiteSpace([string]$check.notes)
    if ([bool]$check.passed) {
        $passedChecks += $check
    } elseif ($hasRecord) {
        $failedChecks += $check
    } else {
        $remainingChecks += $check
    }
}

$nextCheckId = ""
if ($remainingChecks.Count -gt 0) {
    $nextCheckId = [string]$remainingChecks[0].id
}

$complete = $passedChecks.Count -eq [int]$checkList.total
$hasFailures = $failedChecks.Count -gt 0
$status = [ordered]@{
    format = "MiniEngineAlphaManualQAStatus"
    version = 1
    generatedAt = (Get-Date).ToString("s")
    manualEvidencePath = $ManualReportPath
    complete = $complete
    hasFailures = $hasFailures
    passed = $passedChecks.Count
    failed = $failedChecks.Count
    remaining = $remainingChecks.Count
    total = [int]$checkList.total
    nextCheckId = $nextCheckId
    passedCheckIds = @($passedChecks | ForEach-Object { $_.id })
    failedCheckIds = @($failedChecks | ForEach-Object { $_.id })
    remainingCheckIds = @($remainingChecks | ForEach-Object { $_.id })
}

$reportRoot = Split-Path -Parent $ReportPath
if (-not [string]::IsNullOrWhiteSpace($reportRoot)) {
    New-Item -ItemType Directory -Path $reportRoot -Force | Out-Null
}
$status | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $ReportPath -Encoding UTF8

$lines = New-Object System.Collections.Generic.List[string]
Add-Line $lines "# MiniEngine Manual Alpha QA Status"
Add-Line $lines ""
Add-Line $lines "Generated: $($status.generatedAt)"
Add-Line $lines ""
Add-Line $lines "- Passed: $($status.passed)/$($status.total)"
Add-Line $lines "- Failed: $($status.failed)"
Add-Line $lines "- Remaining: $($status.remaining)"
Add-Line $lines "- Next check: $($status.nextCheckId)"
Add-Line $lines ""
Add-Line $lines "## Remaining"
if ($remainingChecks.Count -eq 0) {
    Add-Line $lines "- None."
} else {
    foreach ($check in $remainingChecks) {
        Add-Line $lines "- $($check.id): $($check.description)"
    }
}
Add-Line $lines ""
Add-Line $lines "## Failed"
if ($failedChecks.Count -eq 0) {
    Add-Line $lines "- None."
} else {
    foreach ($check in $failedChecks) {
        Add-Line $lines "- $($check.id): $($check.notes)"
    }
}

$markdownRoot = Split-Path -Parent $MarkdownPath
if (-not [string]::IsNullOrWhiteSpace($markdownRoot)) {
    New-Item -ItemType Directory -Path $markdownRoot -Force | Out-Null
}
$lines | Set-Content -LiteralPath $MarkdownPath -Encoding UTF8

Write-Host "Manual alpha QA status: $($status.passed)/$($status.total) passed, $($status.failed) failed, $($status.remaining) remaining."
if (-not [string]::IsNullOrWhiteSpace($nextCheckId)) {
    Write-Host "Next manual check: $nextCheckId"
}
Write-Host "Report: $ReportPath"
Write-Host "Markdown: $MarkdownPath"
