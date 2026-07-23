param(
    [string]$EvidencePath,
    [string]$SmokePlanPath
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($EvidencePath)) {
    $EvidencePath = Join-Path $repo "Build\Reports\rc-manual-smoke-evidence.json"
}
if ([string]::IsNullOrWhiteSpace($SmokePlanPath)) {
    $SmokePlanPath = Join-Path $repo "Build\Reports\rc-smoke-plan.json"
}

if (-not (Test-Path -LiteralPath $SmokePlanPath -PathType Leaf)) {
    & (Join-Path $PSScriptRoot "write-rc-smoke-plan.ps1") | Out-Host
}

$plan = Get-Content -LiteralPath $SmokePlanPath -Raw | ConvertFrom-Json
$checks = New-Object System.Collections.Generic.List[object]
foreach ($check in @($plan.checks)) {
    if ([bool]$check.manual) {
        $checks.Add([ordered]@{
            id = [string]$check.id
            phase = [string]$check.phase
            title = [string]$check.title
            command = [string]$check.command
            passed = $false
            notes = ""
            evidence = ""
            checkedAtUtc = ""
        })
    }
}

$evidence = [ordered]@{
    format = "MiniEngineRcManualSmokeEvidence"
    version = 1
    generatedAtUtc = (Get-Date).ToUniversalTime().ToString("o")
    complete = $false
    sourcePlan = $SmokePlanPath
    checks = @($checks.ToArray())
}

New-Item -ItemType Directory -Path (Split-Path -Parent $EvidencePath) -Force | Out-Null
$evidence | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $EvidencePath -Encoding UTF8

Write-Host "RC manual smoke evidence template written: $EvidencePath"
