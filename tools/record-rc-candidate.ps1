param(
    [Parameter(Mandatory = $true)][string]$CandidateName,
    [Parameter(Mandatory = $true)][string]$PackageRoot,
    [string]$DefectLedgerPath = "Config\rc-defects.json",
    [string]$ExternalEvidencePath = "Config\rc-external-evidence.json",
    [string]$ExternalValidationPath = "Build\Reports\rc-external-evidence-validation.json",
    [string]$OutputDirectory = "Build\Reports\rc-candidates"
)

$ErrorActionPreference = "Stop"
$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
function Resolve-RepoPath([string]$Path) {
    if ([IO.Path]::IsPathRooted($Path)) { return $Path }
    return Join-Path $repo $Path
}
function Read-Report([string]$Path) {
    $full = Resolve-RepoPath $Path
    if (-not (Test-Path -LiteralPath $full -PathType Leaf)) { return $null }
    try { return Get-Content -LiteralPath $full -Raw | ConvertFrom-Json } catch { return $null }
}
function Test-PassedReport([string]$Path) {
    $report = Read-Report $Path
    return $null -ne $report -and $report.PSObject.Properties["passed"] -and $report.passed -eq $true
}
function Get-GitValue([string[]]$Arguments) {
    $git = Join-Path $env:ProgramFiles "Git\cmd\git.exe"
    if (-not (Test-Path -LiteralPath $git)) { return "unavailable" }
    $start = [Diagnostics.ProcessStartInfo]::new($git)
    $start.UseShellExecute = $false
    $start.RedirectStandardOutput = $true
    foreach ($argument in @("-C", $repo.Path) + $Arguments) { [void]$start.ArgumentList.Add($argument) }
    $process = [Diagnostics.Process]::Start($start)
    $value = $process.StandardOutput.ReadToEnd().Trim()
    $process.WaitForExit()
    if ($process.ExitCode -eq 0) { return $value }
    return "unavailable"
}

$package = (Resolve-Path -LiteralPath $PackageRoot).Path
$manifest = Read-Report (Join-Path $package "Config\package_manifest.json")
if ($null -eq $manifest -or $manifest.format -ne "MiniEnginePackageManifest") { throw "Valid package manifest is required." }
$ledger = Read-Report $DefectLedgerPath
$external = Read-Report $ExternalEvidencePath
if ($null -eq $ledger -or $ledger.format -ne "MiniEngineRcDefectLedger") { throw "Valid RC defect ledger is required." }
if ($null -eq $external -or $external.format -ne "MiniEngineRcExternalEvidence") { throw "Valid external evidence document is required." }

$defectCounts = [ordered]@{ P0 = 0; P1 = 0; P2 = 0; P3 = 0 }
foreach ($defect in @($ledger.defects | Where-Object { $_.status -ne "closed" })) {
    $severity = [string]$defect.severity
    if ($defectCounts.Contains($severity)) { $defectCounts[$severity] = [int]$defectCounts[$severity] + 1 }
}
$automatedEvidence = [ordered]@{
    phase15ReleaseSmoke = Test-PassedReport "Build\Reports\phase15-release-smoke.json"
    debugTests = Test-PassedReport "Build\Reports\phase17-tests-debug.json"
    releaseTests = Test-PassedReport "Build\Reports\phase17-tests-release.json"
    renderRegression = Test-PassedReport "Build\Reports\render-regression.json"
    debugFuzz = Test-PassedReport "Build\Reports\malformed-input-fuzz.json"
    releaseFuzz = Test-PassedReport "Build\Reports\malformed-input-fuzz-release.json"
    sourceArchive = Test-PassedReport "Build\Reports\source-archive-audit.json"
    stressBounded = Test-PassedReport "Build\Reports\rc-stress.json"
}
$automatedPassed = @($automatedEvidence.GetEnumerator() | Where-Object { -not $_.Value }).Count -eq 0
$externalItems = [ordered]@{}
foreach ($property in $external.items.PSObject.Properties) { $externalItems[$property.Name] = [string]$property.Value }
$externalValidation = Read-Report $ExternalValidationPath
$externalValidationPassed = $null -ne $externalValidation -and
    $externalValidation.format -eq "MiniEngineRcExternalEvidenceValidation" -and
    $externalValidation.passed -eq $true -and
    $externalValidation.buildId -eq $manifest.buildId
$externalPassed = $external.buildId -eq $manifest.buildId -and
    @($externalItems.GetEnumerator() | Where-Object { $_.Value -ne "passed" }).Count -eq 0 -and
    $externalValidationPassed
$defectsPassed = $defectCounts.P0 -eq 0 -and $defectCounts.P1 -eq 0 -and $defectCounts.P2 -eq 0

$candidate = [ordered]@{
    format = "MiniEngineRcCandidate"
    version = 1
    candidateName = $CandidateName
    generatedAtUtc = (Get-Date).ToUniversalTime().ToString("o")
    buildId = [string]$manifest.buildId
    sourceRevision = Get-GitValue @("rev-parse", "HEAD")
    dirtyFingerprint = Get-GitValue @("status", "--porcelain=v1")
    packageRoot = $package
    packageConfiguration = [string]$manifest.configuration
    automatedEvidence = $automatedEvidence
    automatedPassed = $automatedPassed
    externalEvidence = $externalItems
    externalValidationPassed = $externalValidationPassed
    externalPassed = $externalPassed
    openDefects = $defectCounts
    defectsPassed = $defectsPassed
    gatePassed = $automatedPassed -and $externalPassed -and $defectsPassed
    note = if ($externalPassed) { "External evidence matches this build." } else { "External certification is incomplete or does not match this build ID." }
}
$directory = Resolve-RepoPath $OutputDirectory
New-Item -ItemType Directory -Path $directory -Force | Out-Null
$output = Join-Path $directory ($CandidateName + ".json")
$candidate | ConvertTo-Json -Depth 12 | Set-Content -LiteralPath $output -Encoding utf8
Write-Host "RC candidate recorded: $output"
Write-Host "Gate passed: $($candidate.gatePassed)"
