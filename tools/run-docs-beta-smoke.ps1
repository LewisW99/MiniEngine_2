param(
    [string]$WorkRoot
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($WorkRoot)) {
    $WorkRoot = Join-Path $repo "Build\Reports\docs-beta-smoke"
}

New-Item -ItemType Directory -Path $WorkRoot -Force | Out-Null

$auditPath = Join-Path $WorkRoot "beta-docs-audit.json"
& (Join-Path $PSScriptRoot "audit-docs-beta.ps1") -ReportPath $auditPath

$audit = Get-Content -LiteralPath $auditPath -Raw | ConvertFrom-Json
if ($audit.format -ne "MiniEngineBetaDocsAudit") {
    throw "Unexpected beta docs audit format."
}
if (@($audit.errors).Count -gt 0) {
    throw "Beta docs audit reported errors."
}

$reportPath = Join-Path $WorkRoot "docs-beta-smoke.json"
$report = [ordered]@{
    format = "MiniEngineDocsBetaSmoke"
    version = 1
    generatedAtUtc = (Get-Date).ToUniversalTime().ToString("o")
    auditPath = $auditPath
    warningCount = @($audit.warnings).Count
    status = "passed"
}
$report | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath $reportPath -Encoding UTF8

Write-Host "Docs beta smoke passed: $reportPath"
