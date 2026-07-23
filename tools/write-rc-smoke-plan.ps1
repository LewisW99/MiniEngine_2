param(
    [string]$ReportPath,
    [string]$MarkdownPath
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($ReportPath)) {
    $ReportPath = Join-Path $repo "Build\Reports\rc-smoke-plan.json"
}
if ([string]::IsNullOrWhiteSpace($MarkdownPath)) {
    $MarkdownPath = Join-Path $repo "Build\Reports\rc-smoke-plan.md"
}

$checks = @(
    [ordered]@{
        id = "rc9_build_project_cli"
        phase = "RC9"
        title = "Build project from CLI"
        command = ".\tools\run-rc-build-project-smoke.ps1"
        evidence = "Build/Reports/rc-build-project-smoke.json"
        manual = $false
    },
    [ordered]@{
        id = "rc9_editor_launch"
        phase = "RC9"
        title = "Editor launches to startup/project screen"
        command = "Launch Demo.exe manually"
        evidence = "Screenshot plus diagnostics if it fails"
        manual = $true
    },
    [ordered]@{
        id = "rc9_fresh_project"
        phase = "RC9"
        title = "Fresh project create/save/reopen"
        command = "Create blank project, save, close, reopen"
        evidence = "Manual QA notes"
        manual = $true
    },
    [ordered]@{
        id = "rc9_guided_template"
        phase = "RC9"
        title = "Guided template and onboarding"
        command = "Create guided first-game template and follow first onboarding step"
        evidence = "Manual QA notes"
        manual = $true
    },
    [ordered]@{
        id = "rc9_packaged_runtime"
        phase = "RC9"
        title = "Packaged runtime launches"
        command = "Launch packaged Game.exe"
        evidence = "Logs/runtime.log, runtime_metrics.json, diagnostic_events.jsonl"
        manual = $true
    },
    [ordered]@{
        id = "rc9_clean_machine"
        phase = "RC9"
        title = "Clean-machine run"
        command = "Run release archive on a machine without source tree assumptions"
        evidence = "Clean-machine notes and diagnostics if needed"
        manual = $true
    },
    [ordered]@{
        id = "rc10_signoff"
        phase = "RC10"
        title = "RC10 signoff report"
        command = ".\tools\rc10-candidate.ps1"
        evidence = "Build/Reports/rc10-candidate.json"
        manual = $false
    }
)

$report = [ordered]@{
    format = "MiniEngineRcSmokePlan"
    version = 1
    generatedAtUtc = (Get-Date).ToUniversalTime().ToString("o")
    checks = $checks
}

New-Item -ItemType Directory -Path (Split-Path -Parent $ReportPath) -Force | Out-Null
$report | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $ReportPath -Encoding UTF8

$lines = New-Object System.Collections.Generic.List[string]
$lines.Add("# RC Smoke Plan")
$lines.Add("")
$lines.Add("Generated: $($report.generatedAtUtc)")
$lines.Add("")
foreach ($check in $checks) {
    $lines.Add("## $($check.id): $($check.title)")
    $lines.Add("")
    $lines.Add("- Phase: $($check.phase)")
    $lines.Add(("- Command: ``{0}``" -f $check.command))
    $lines.Add(("- Evidence: {0}" -f $check.evidence))
    $lines.Add(("- Manual: {0}" -f $check.manual))
    $lines.Add("")
}

New-Item -ItemType Directory -Path (Split-Path -Parent $MarkdownPath) -Force | Out-Null
$lines | Set-Content -LiteralPath $MarkdownPath -Encoding UTF8

Write-Host "RC smoke plan written: $ReportPath"
Write-Host "RC smoke checklist written: $MarkdownPath"
