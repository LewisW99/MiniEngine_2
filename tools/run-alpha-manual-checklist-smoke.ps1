param(
    [string]$WorkRoot
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($WorkRoot)) {
    $WorkRoot = Join-Path $repo "Build\Reports\alpha-manual-checklist-smoke"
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
$listPath = Join-Path $WorkRoot "alpha-manual-checks.json"
$checklistPath = Join-Path $WorkRoot "alpha-manual-checklist.md"
$smokePath = Join-Path $WorkRoot "alpha-manual-checklist-smoke.json"

& (Join-Path $PSScriptRoot "write-alpha-manual-qa-template.ps1") -OutputPath $manualPath -Force

& (Join-Path $PSScriptRoot "list-alpha-manual-checks.ps1") `
    -ManualReportPath $manualPath `
    -ReportPath $listPath | Out-Host

& (Join-Path $PSScriptRoot "write-alpha-manual-checklist.ps1") `
    -ManualReportPath $manualPath `
    -ReportPath $listPath `
    -OutputPath $checklistPath | Out-Host

$list = Get-Content -LiteralPath $listPath -Raw | ConvertFrom-Json
if ([int]$list.total -ne 9) {
    throw "Manual checklist smoke expected 9 manual checks, found $($list.total)."
}

$checklistText = Get-Content -LiteralPath $checklistPath -Raw
foreach ($expected in @("editor_launch", "clean_machine_runtime", "alpha-release-candidate.ps1 -RequireManual", "record-alpha-manual-check.ps1")) {
    if ($checklistText -notmatch [regex]::Escape($expected)) {
        throw "Manual checklist smoke output is missing '$expected'."
    }
}

& (Join-Path $PSScriptRoot "update-alpha-manual-qa.ps1") `
    -ManualReportPath $manualPath `
    -CheckId "editor_launch" `
    -Passed `
    -Notes "Manual checklist smoke only; not release evidence." `
    -Tester "manual-checklist-smoke" `
    -Machine "manual-checklist-smoke" `
    -Build "Smoke"

& (Join-Path $PSScriptRoot "list-alpha-manual-checks.ps1") `
    -ManualReportPath $manualPath `
    -ReportPath $listPath | Out-Host

$updatedList = Get-Content -LiteralPath $listPath -Raw | ConvertFrom-Json
if ([int]$updatedList.passed -ne 1) {
    throw "Manual checklist smoke expected 1 passed check after update, found $($updatedList.passed)."
}

[pscustomobject]@{
    format = "MiniEngineAlphaManualChecklistSmoke"
    version = 1
    generatedAt = (Get-Date).ToString("s")
    manualReportPath = $manualPath
    listReportPath = $listPath
    checklistPath = $checklistPath
    checksListed = [int]$updatedList.total
    checksPassedAfterUpdate = [int]$updatedList.passed
    toolingOnly = $true
    passed = $true
} | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $smokePath -Encoding UTF8

Write-Host "Manual alpha checklist smoke passed: $smokePath"
