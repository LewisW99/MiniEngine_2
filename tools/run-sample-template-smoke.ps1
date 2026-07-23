param(
    [string]$ProjectPath,
    [string]$WorkRoot
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($ProjectPath)) {
    $ProjectPath = Join-Path $repo "Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj"
}
if ([string]::IsNullOrWhiteSpace($WorkRoot)) {
    $WorkRoot = Join-Path $repo "Build\Reports\sample-template-smoke"
}

New-Item -ItemType Directory -Path $WorkRoot -Force | Out-Null

& (Join-Path $PSScriptRoot "validate-project-templates.ps1")

$auditPath = Join-Path $WorkRoot "sample-beta-audit.json"
& (Join-Path $PSScriptRoot "audit-sample-beta.ps1") -ProjectPath $ProjectPath -ReportPath $auditPath

$audit = Get-Content -LiteralPath $auditPath -Raw | ConvertFrom-Json
if ($audit.format -ne "MiniEngineSampleBetaAudit") {
    throw "Unexpected sample beta audit format."
}
if (@($audit.errors).Count -gt 0) {
    throw "Sample beta audit reported errors."
}

$reportPath = Join-Path $WorkRoot "sample-template-smoke.json"
$report = [ordered]@{
    format = "MiniEngineSampleTemplateSmoke"
    version = 1
    generatedAtUtc = (Get-Date).ToUniversalTime().ToString("o")
    projectPath = (Resolve-Path -LiteralPath $ProjectPath).Path
    auditPath = $auditPath
    warningCount = @($audit.warnings).Count
    status = "passed"
}
$report | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath $reportPath -Encoding UTF8

Write-Host "Sample/template smoke passed: $reportPath"
