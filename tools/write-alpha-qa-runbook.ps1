param(
    [string]$ManualReportPath,
    [string]$ReportPath,
    [string]$OutputPath
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($ManualReportPath)) {
    $ManualReportPath = Join-Path $repo "Build\Reports\alpha-manual-qa.json"
}
if ([string]::IsNullOrWhiteSpace($ReportPath)) {
    $ReportPath = Join-Path $repo "Build\Reports\alpha-manual-checks.json"
}
if ([string]::IsNullOrWhiteSpace($OutputPath)) {
    $OutputPath = Join-Path $repo "Build\Reports\alpha-manual-qa-runbook.md"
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

Add-Line $lines "# MiniEngine Alpha Manual QA Runbook"
Add-Line $lines ""
Add-Line $lines "Generated: $generatedAt"
Add-Line $lines ""
Add-Line $lines "Use this order for a real public-alpha manual pass. Record honest pass/fail notes after each step."
Add-Line $lines ""
Add-Line $lines "## Setup"
Add-Line $lines ""
Add-Line $lines '```powershell'
Add-Line $lines ".\tools\start-alpha-manual-qa-session.ps1 -Tester 'Your name' -Machine 'Windows PC or VM name' -Build '0.1.0-alpha Debug x64'"
Add-Line $lines ".\tools\write-alpha-manual-checklist.ps1"
Add-Line $lines ".\tools\show-alpha-manual-qa-status.ps1"
Add-Line $lines '```'
Add-Line $lines ""

$index = 1
foreach ($check in @($report.checks)) {
    Add-Line $lines "## $index. $($check.id)"
    Add-Line $lines ""
    Add-Line $lines "$($check.description)"
    Add-Line $lines ""
    Add-Line $lines "How to check: $($check.howTo)"
    Add-Line $lines ""
    Add-Line $lines "Record pass:"
    Add-Line $lines ""
    Add-Line $lines '```powershell'
    Add-Line $lines (".\tools\record-alpha-manual-check.ps1 -CheckId {0} -Passed -Notes 'Describe what you verified.' -CreateIfMissing" -f $check.id)
    Add-Line $lines '```'
    Add-Line $lines ""
    Add-Line $lines "Record fail:"
    Add-Line $lines ""
    Add-Line $lines '```powershell'
    Add-Line $lines (".\tools\record-alpha-manual-check.ps1 -CheckId {0} -Failed -Notes 'Describe the blocker.' -CreateIfMissing" -f $check.id)
    Add-Line $lines '```'
    Add-Line $lines ""
    $index++
}

Add-Line $lines "## Certification"
Add-Line $lines ""
Add-Line $lines "After all checks are recorded:"
Add-Line $lines ""
Add-Line $lines '```powershell'
Add-Line $lines ".\tools\show-alpha-manual-qa-status.ps1"
Add-Line $lines ".\tools\inspect-alpha-manual-qa.ps1 -RequireComplete"
Add-Line $lines ".\tools\inspect-clean-machine-evidence.ps1 -RequireComplete"
Add-Line $lines ".\tools\alpha-release-candidate.ps1 -RequireManual"
Add-Line $lines ".\tools\write-alpha-evidence-pack.ps1"
Add-Line $lines ".\tools\write-beta-roadmap-input.ps1"
Add-Line $lines '```'

$outputRoot = Split-Path -Parent $OutputPath
if (-not [string]::IsNullOrWhiteSpace($outputRoot)) {
    New-Item -ItemType Directory -Path $outputRoot -Force | Out-Null
}
$lines | Set-Content -LiteralPath $OutputPath -Encoding UTF8

Write-Host "Alpha manual QA runbook written: $OutputPath"
