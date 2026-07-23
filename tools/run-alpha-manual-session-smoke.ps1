param(
    [string]$WorkRoot
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($WorkRoot)) {
    $WorkRoot = Join-Path $repo "Build\Reports\alpha-manual-session-smoke"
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
$sessionPath = Join-Path $WorkRoot "alpha-manual-qa-session.json"
$statusPath = Join-Path $WorkRoot "alpha-manual-qa-status.json"
$statusMarkdownPath = Join-Path $WorkRoot "alpha-manual-qa-status.md"
$smokePath = Join-Path $WorkRoot "alpha-manual-session-smoke.json"

& (Join-Path $PSScriptRoot "start-alpha-manual-qa-session.ps1") `
    -ManualReportPath $manualPath `
    -SessionPath $sessionPath `
    -Tester "manual-session-smoke" `
    -Machine "manual-session-smoke" `
    -Build "Smoke" `
    -SkipChecklist `
    -Force | Out-Host

& (Join-Path $PSScriptRoot "record-alpha-manual-check.ps1") `
    -ManualReportPath $manualPath `
    -SessionPath $sessionPath `
    -CheckId "editor_launch" `
    -Passed `
    -Notes "Manual session smoke pass; not release evidence." `
    -StatusReportPath $statusPath `
    -StatusMarkdownPath $statusMarkdownPath `
    -CreateIfMissing | Out-Host

& (Join-Path $PSScriptRoot "record-alpha-manual-check.ps1") `
    -ManualReportPath $manualPath `
    -SessionPath $sessionPath `
    -CheckId "fresh_project" `
    -Failed `
    -Notes "Manual session smoke failure marker; not release evidence." `
    -StatusReportPath $statusPath `
    -StatusMarkdownPath $statusMarkdownPath `
    -CreateIfMissing | Out-Host

& (Join-Path $PSScriptRoot "show-alpha-manual-qa-status.ps1") `
    -ManualReportPath $manualPath `
    -ReportPath $statusPath `
    -MarkdownPath $statusMarkdownPath | Out-Host

$status = Get-Content -LiteralPath $statusPath -Raw | ConvertFrom-Json
if ([int]$status.passed -ne 1) {
    throw "Manual session smoke expected 1 passed check, found $($status.passed)."
}
if ([int]$status.failed -ne 1) {
    throw "Manual session smoke expected 1 failed check, found $($status.failed)."
}
if ([int]$status.remaining -ne 7) {
    throw "Manual session smoke expected 7 remaining checks, found $($status.remaining)."
}

[pscustomobject]@{
    format = "MiniEngineAlphaManualSessionSmoke"
    version = 1
    generatedAt = (Get-Date).ToString("s")
    manualReportPath = $manualPath
    sessionPath = $sessionPath
    statusPath = $statusPath
    passedChecks = [int]$status.passed
    failedChecks = [int]$status.failed
    remainingChecks = [int]$status.remaining
    toolingOnly = $true
    passed = $true
} | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $smokePath -Encoding UTF8

Write-Host "Manual alpha session smoke passed: $smokePath"
