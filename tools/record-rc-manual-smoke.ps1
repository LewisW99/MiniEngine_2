param(
    [Parameter(Mandatory = $true)]
    [string]$CheckId,
    [string]$EvidencePath,
    [string]$Notes,
    [string]$Evidence = "",
    [switch]$Passed,
    [switch]$Failed,
    [switch]$AllowEmptyNotes
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($EvidencePath)) {
    $EvidencePath = Join-Path $repo "Build\Reports\rc-manual-smoke-evidence.json"
}

if ($Passed -eq $Failed) {
    throw "Pass exactly one of -Passed or -Failed."
}
if (-not $AllowEmptyNotes -and [string]::IsNullOrWhiteSpace($Notes)) {
    throw "Manual RC smoke records require notes. Pass -AllowEmptyNotes only for tooling smoke."
}

if (-not (Test-Path -LiteralPath $EvidencePath -PathType Leaf)) {
    & (Join-Path $PSScriptRoot "write-rc-manual-smoke-evidence-template.ps1") -EvidencePath $EvidencePath | Out-Host
}

$record = Get-Content -LiteralPath $EvidencePath -Raw | ConvertFrom-Json
if ($record.format -ne "MiniEngineRcManualSmokeEvidence") {
    throw "Unexpected RC manual smoke evidence format: $($record.format)"
}

$matched = $false
foreach ($check in @($record.checks)) {
    if ([string]$check.id -eq $CheckId) {
        $check.passed = [bool]$Passed
        $check.notes = [string]$Notes
        $check.evidence = [string]$Evidence
        $check.checkedAtUtc = (Get-Date).ToUniversalTime().ToString("o")
        $matched = $true
        break
    }
}

if (-not $matched) {
    $known = (@($record.checks) | ForEach-Object { [string]$_.id }) -join ", "
    throw "Unknown RC manual smoke check '$CheckId'. Known checks: $known"
}

$allPassed = $true
foreach ($check in @($record.checks)) {
    if (-not [bool]$check.passed) {
        $allPassed = $false
        break
    }
}
$record.complete = $allPassed
$updatedAtUtc = (Get-Date).ToUniversalTime().ToString("o")
if ($record.PSObject.Properties["updatedAtUtc"]) {
    $record.updatedAtUtc = $updatedAtUtc
} else {
    $record | Add-Member -NotePropertyName "updatedAtUtc" -NotePropertyValue $updatedAtUtc
}

$record | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $EvidencePath -Encoding UTF8
Write-Host "RC manual smoke evidence updated: $CheckId -> $([bool]$Passed)"
Write-Host "Complete: $allPassed"
