param(
    [string]$ManualReportPath,
    [string]$OutputPath,
    [string]$ReportPath
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($ManualReportPath)) {
    $ManualReportPath = Join-Path $repo "Build\Reports\alpha-manual-qa.json"
}
if ([string]::IsNullOrWhiteSpace($OutputPath)) {
    $OutputPath = Join-Path $repo "Build\Reports\alpha-manual-checklist.md"
}
if ([string]::IsNullOrWhiteSpace($ReportPath)) {
    $ReportPath = Join-Path $repo "Build\Reports\alpha-manual-checks.json"
}

function Add-Line {
    param([System.Collections.Generic.List[string]]$Lines, [string]$Line)
    $Lines.Add($Line)
}

& (Join-Path $PSScriptRoot "list-alpha-manual-checks.ps1") `
    -ManualReportPath $ManualReportPath `
    -ReportPath $ReportPath | Out-Host

$report = Get-Content -LiteralPath $ReportPath -Raw | ConvertFrom-Json
$lines = New-Object System.Collections.Generic.List[string]
$generatedAt = (Get-Date).ToString("s")

Add-Line $lines "# MiniEngine Manual Alpha QA Checklist"
Add-Line $lines ""
Add-Line $lines "Generated: $generatedAt"
Add-Line $lines ""
Add-Line $lines ("Evidence file: ``{0}``" -f $ManualReportPath)
Add-Line $lines ""
Add-Line $lines "Before starting, create or refresh the manual QA session:"
Add-Line $lines ""
Add-Line $lines '```powershell'
Add-Line $lines ".\tools\start-alpha-manual-qa-session.ps1 -Tester 'Your name' -Machine 'Windows PC or VM name' -Build '0.1.0-alpha Debug x64'"
Add-Line $lines '```'
Add-Line $lines ""
Add-Line $lines 'For each check, do the action, then record the result with `tools/record-alpha-manual-check.ps1`. Use `-Failed` instead of `-Passed` if the check exposes a blocker.'
Add-Line $lines ""

foreach ($check in @($report.checks)) {
    $state = if ($check.passed) { "x" } else { " " }
    Add-Line $lines "## $($check.id)"
    Add-Line $lines ""
    Add-Line $lines "- [$state] $($check.description)"
    Add-Line $lines "- How to check: $($check.howTo)"
    if (-not [string]::IsNullOrWhiteSpace([string]$check.notes)) {
        Add-Line $lines "- Current notes: $($check.notes)"
    }
    if (-not [string]::IsNullOrWhiteSpace([string]$check.checkedAt)) {
        Add-Line $lines "- Checked at: $($check.checkedAt)"
    }
    Add-Line $lines ""
    Add-Line $lines "Record pass:"
    Add-Line $lines ""
    Add-Line $lines '```powershell'
    $passCommand = ".\tools\record-alpha-manual-check.ps1 -CheckId {0} -Passed -Notes 'Describe what you verified.' -CreateIfMissing" -f $check.id
    Add-Line $lines $passCommand
    Add-Line $lines '```'
    Add-Line $lines ""
    Add-Line $lines "Record fail:"
    Add-Line $lines ""
    Add-Line $lines '```powershell'
    $failCommand = ".\tools\record-alpha-manual-check.ps1 -CheckId {0} -Failed -Notes 'Describe the blocker.' -CreateIfMissing" -f $check.id
    Add-Line $lines $failCommand
    Add-Line $lines '```'
    Add-Line $lines ""
}

Add-Line $lines "## Final Certification"
Add-Line $lines ""
Add-Line $lines "After all checks are recorded:"
Add-Line $lines ""
Add-Line $lines '```powershell'
Add-Line $lines ".\tools\inspect-alpha-manual-qa.ps1 -RequireComplete"
Add-Line $lines ".\tools\inspect-clean-machine-evidence.ps1 -RequireComplete"
Add-Line $lines ".\tools\alpha-release-candidate.ps1 -RequireManual"
Add-Line $lines ".\tools\write-alpha-evidence-pack.ps1"
Add-Line $lines '```'

$outputRoot = Split-Path -Parent $OutputPath
if (-not [string]::IsNullOrWhiteSpace($outputRoot)) {
    New-Item -ItemType Directory -Path $outputRoot -Force | Out-Null
}
$lines | Set-Content -LiteralPath $OutputPath -Encoding UTF8

Write-Host "Manual alpha checklist written: $OutputPath"
