param(
    [string]$WorkRoot
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($WorkRoot)) {
    $WorkRoot = Join-Path $repo "Build\Reports\alpha-manual-qa-smoke"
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
$inspectionPath = Join-Path $WorkRoot "alpha-manual-qa-inspection.json"
$summaryPath = Join-Path $WorkRoot "alpha-manual-qa-smoke.json"

& (Join-Path $PSScriptRoot "write-alpha-manual-qa-template.ps1") -OutputPath $manualPath -Force

& (Join-Path $PSScriptRoot "inspect-alpha-manual-qa.ps1") `
    -ManualReportPath $manualPath `
    -ReportPath $inspectionPath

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
        -Notes "Manual QA tooling smoke only; not release evidence." `
        -Tester "tool-smoke" `
        -Machine "tool-smoke" `
        -Build "Smoke"
}

& (Join-Path $PSScriptRoot "inspect-alpha-manual-qa.ps1") `
    -ManualReportPath $manualPath `
    -ReportPath $inspectionPath `
    -RequireComplete

$inspection = Get-Content -LiteralPath $inspectionPath -Raw | ConvertFrom-Json
if (-not [bool]$inspection.complete) {
    throw "Manual QA smoke inspection did not complete."
}

[pscustomobject]@{
    format = "MiniEngineManualAlphaQASmoke"
    version = 1
    generatedAt = (Get-Date).ToString("s")
    manualReportPath = $manualPath
    inspectionPath = $inspectionPath
    checksUpdated = $checkIds.Count
    toolingOnly = $true
    passed = $true
} | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $summaryPath -Encoding UTF8

Write-Host "Manual alpha QA tooling smoke passed: $summaryPath"
