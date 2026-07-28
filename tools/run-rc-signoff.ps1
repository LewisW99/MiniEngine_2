param(
    [switch]$AllowBlocked,
    [string]$ReportPath = "Build\Reports\rc-signoff.json"
)

$ErrorActionPreference = "Stop"
$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
function Read-Json([string]$Path) {
    $full = if ([IO.Path]::IsPathRooted($Path)) { $Path } else { Join-Path $repo $Path }
    if (-not (Test-Path -LiteralPath $full -PathType Leaf)) { return $null }
    try { return Get-Content -LiteralPath $full -Raw | ConvertFrom-Json } catch { return $null }
}
$gates = [ordered]@{
    phase15Release = (Read-Json "Build\Reports\phase15-release-smoke.json").passed -eq $true
    debugTests = (Read-Json "Build\Reports\phase17-tests-debug.json").passed -eq $true
    releaseTests = (Read-Json "Build\Reports\phase17-tests-release.json").passed -eq $true
    renderRegression = (Read-Json "Build\Reports\render-regression.json").passed -eq $true
    fuzzDebug = (Read-Json "Build\Reports\malformed-input-fuzz.json").passed -eq $true
    fuzzRelease = (Read-Json "Build\Reports\malformed-input-fuzz-release.json").passed -eq $true
    sourceArchive = (Read-Json "Build\Reports\source-archive-audit.json").passed -eq $true
    boundedStress = (Read-Json "Build\Reports\rc-stress.json").passed -eq $true
    twoCandidates = (Read-Json "Build\Reports\two-candidate-rule.json").passed -eq $true
}
$external = Read-Json "Config\rc-external-evidence.json"
$externalValidation = Read-Json "Build\Reports\rc-external-evidence-validation.json"
$externalPending = @($external.items.PSObject.Properties | Where-Object { $_.Value -ne "passed" } | ForEach-Object { $_.Name })
$externalValidationPassed = $null -ne $externalValidation -and
    $externalValidation.format -eq "MiniEngineRcExternalEvidenceValidation" -and
    $externalValidation.passed -eq $true
$automatedPassed = @($gates.GetEnumerator() | Where-Object { -not $_.Value }).Count -eq 0
$passed = $automatedPassed -and $externalPending.Count -eq 0 -and $externalValidationPassed
$reportFile = if ([IO.Path]::IsPathRooted($ReportPath)) { $ReportPath } else { Join-Path $repo $ReportPath }
$report = [ordered]@{
    format = "MiniEngineRcSignoff"
    version = 1
    generatedAtUtc = (Get-Date).ToUniversalTime().ToString("o")
    passed = $passed
    automatedPassed = $automatedPassed
    gates = $gates
    externalValidationPassed = $externalValidationPassed
    externalPending = $externalPending
    certificationStatement = if ($passed) { "All recorded automated and external gates passed." } else { "Not release-certified; blocked gates are listed." }
}
New-Item -ItemType Directory -Path (Split-Path -Parent $reportFile) -Force | Out-Null
$report | ConvertTo-Json -Depth 10 | Set-Content -LiteralPath $reportFile -Encoding utf8
if (-not $passed -and -not $AllowBlocked) { throw "RC sign-off is blocked. See $reportFile" }
Write-Host "RC sign-off passed: $passed"
