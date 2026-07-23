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
    $WorkRoot = Join-Path $repo "Build\Reports\beta-release-ops-smoke"
}

New-Item -ItemType Directory -Path $WorkRoot -Force | Out-Null

$opsAuditPath = Join-Path $WorkRoot "beta-release-ops-audit.json"
& (Join-Path $PSScriptRoot "audit-beta-release-ops.ps1") -ReportPath $opsAuditPath

$candidatePath = Join-Path $WorkRoot "beta-release-candidate.json"
& (Join-Path $PSScriptRoot "beta-release-candidate.ps1") `
    -ProjectPath $ProjectPath `
    -ReportPath $candidatePath

$opsAudit = Get-Content -LiteralPath $opsAuditPath -Raw | ConvertFrom-Json
$candidate = Get-Content -LiteralPath $candidatePath -Raw | ConvertFrom-Json
if ($opsAudit.format -ne "MiniEngineBetaReleaseOpsAudit") {
    throw "Unexpected release ops audit format."
}
if ($candidate.format -ne "MiniEngineBetaReleaseCandidate") {
    throw "Unexpected beta release candidate format."
}
if (@($candidate.blockers).Count -gt 0) {
    throw "Beta release candidate smoke reported blockers."
}

$reportPath = Join-Path $WorkRoot "beta-release-ops-smoke.json"
$report = [ordered]@{
    format = "MiniEngineBetaReleaseOpsSmoke"
    version = 1
    generatedAtUtc = (Get-Date).ToUniversalTime().ToString("o")
    opsAuditPath = $opsAuditPath
    candidatePath = $candidatePath
    status = "passed"
}
$report | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath $reportPath -Encoding UTF8

Write-Host "Beta release ops smoke passed: $reportPath"
