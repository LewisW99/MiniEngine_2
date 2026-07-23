param(
    [string]$Tester,
    [string]$Machine,
    [string]$Build,
    [string]$ManualReportPath,
    [string]$SessionPath,
    [switch]$Force,
    [switch]$SkipChecklist
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($ManualReportPath)) {
    $ManualReportPath = Join-Path $repo "Build\Reports\alpha-manual-qa.json"
}
if ([string]::IsNullOrWhiteSpace($SessionPath)) {
    $SessionPath = Join-Path $repo "Build\Reports\alpha-manual-qa-session.json"
}
if ([string]::IsNullOrWhiteSpace($Tester)) {
    $Tester = if ([string]::IsNullOrWhiteSpace($env:USERNAME)) { "manual-tester" } else { $env:USERNAME }
}
if ([string]::IsNullOrWhiteSpace($Machine)) {
    $Machine = if ([string]::IsNullOrWhiteSpace($env:COMPUTERNAME)) { "manual-machine" } else { $env:COMPUTERNAME }
}
if ([string]::IsNullOrWhiteSpace($Build)) {
    $versionPath = Join-Path $repo "VERSION"
    $version = if (Test-Path -LiteralPath $versionPath -PathType Leaf) {
        (Get-Content -LiteralPath $versionPath -Raw).Trim()
    } else {
        "0.1.0-alpha"
    }
    $Build = "$version Debug x64"
}

if ((Test-Path -LiteralPath $SessionPath -PathType Leaf) -and -not $Force) {
    throw "Manual QA session already exists: $SessionPath. Use -Force to replace it."
}

if (-not (Test-Path -LiteralPath $ManualReportPath -PathType Leaf)) {
    & (Join-Path $PSScriptRoot "write-alpha-manual-qa-template.ps1") -OutputPath $ManualReportPath
}

$sessionRoot = Split-Path -Parent $SessionPath
if (-not [string]::IsNullOrWhiteSpace($sessionRoot)) {
    New-Item -ItemType Directory -Path $sessionRoot -Force | Out-Null
}

$session = [ordered]@{
    format = "MiniEngineAlphaManualQASession"
    version = 1
    generatedAt = (Get-Date).ToString("s")
    tester = $Tester
    machine = $Machine
    build = $Build
    manualEvidencePath = $ManualReportPath
    checklistPath = Join-Path $repo "Build\Reports\alpha-manual-checklist.md"
}
$session | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $SessionPath -Encoding UTF8

if (-not $SkipChecklist) {
    & (Join-Path $PSScriptRoot "write-alpha-manual-checklist.ps1") `
        -ManualReportPath $ManualReportPath | Out-Host
}

Write-Host "Manual alpha QA session written: $SessionPath"
Write-Host "Tester: $Tester"
Write-Host "Machine: $Machine"
Write-Host "Build: $Build"
