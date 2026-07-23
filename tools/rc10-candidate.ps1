param(
    [string]$ProjectPath,
    [string]$ReportPath,
    [switch]$RequireManualSmoke
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($ProjectPath)) {
    $ProjectPath = Join-Path $repo "Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj"
}
if ([string]::IsNullOrWhiteSpace($ReportPath)) {
    $ReportPath = Join-Path $repo "Build\Reports\rc10-candidate.json"
}

$blockers = New-Object System.Collections.Generic.List[string]
$warnings = New-Object System.Collections.Generic.List[string]
$passed = New-Object System.Collections.Generic.List[string]

function Add-Blocker {
    param([string]$Message)
    $blockers.Add($Message)
}

function Add-Warning {
    param([string]$Message)
    $warnings.Add($Message)
}

function Add-Passed {
    param([string]$Message)
    $passed.Add($Message)
}

function Read-JsonOptional {
    param([string]$Path)
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) {
        return $null
    }
    return Get-Content -LiteralPath $Path -Raw | ConvertFrom-Json
}

function Add-RequiredReport {
    param([string]$Path, [string]$Description)
    $report = Read-JsonOptional $Path
    if ($null -eq $report) {
        Add-Blocker "Missing ${Description}: $Path"
        return $null
    }
    Add-Passed $Description
    return $report
}

$smokePlanPath = Join-Path $repo "Build\Reports\rc-smoke-plan.json"
try {
    & (Join-Path $PSScriptRoot "write-rc-smoke-plan.ps1") -ReportPath $smokePlanPath | Out-Host
    Add-Passed "RC smoke plan generated"
} catch {
    Add-Blocker "RC smoke plan generation failed: $($_.Exception.Message)"
}

$betaCandidatePath = Join-Path $repo "Build\Reports\beta-release-candidate-rc10.json"
try {
    & (Join-Path $PSScriptRoot "beta-release-candidate.ps1") `
        -ProjectPath $ProjectPath `
        -ReportPath $betaCandidatePath | Out-Host
    Add-Passed "beta release candidate gate"
} catch {
    Add-Blocker "Beta release candidate gate failed: $($_.Exception.Message)"
}

$buildProjectSmoke = Add-RequiredReport (Join-Path $repo "Build\Reports\rc-build-project-smoke.json") "RC9 build-project smoke"
if ($null -ne $buildProjectSmoke -and -not [bool]$buildProjectSmoke.passed) {
    Add-Blocker "RC9 build-project smoke did not pass."
}

$installValidation = Add-RequiredReport (Join-Path $repo "Build\Reports\rc-install-update-validation.json") "RC install/update validation"
if ($null -ne $installValidation -and -not [bool]$installValidation.ready) {
    Add-Blocker "RC install/update validation is not ready."
}

$manualSmokePath = Join-Path $repo "Build\Reports\rc-manual-smoke-evidence.json"
$manualSmoke = Read-JsonOptional $manualSmokePath
$manualSmokeComplete = $false
if ($null -ne $manualSmoke) {
    if ($manualSmoke.format -ne "MiniEngineRcManualSmokeEvidence") {
        Add-Blocker "Manual RC smoke evidence has unexpected format: $($manualSmoke.format)"
    }

    $expectedManualIds = @()
    $smokePlan = Read-JsonOptional $smokePlanPath
    if ($null -ne $smokePlan) {
        $expectedManualIds = @($smokePlan.checks | Where-Object { [bool]$_.manual } | ForEach-Object { [string]$_.id })
    }

    $recordedChecks = @($manualSmoke.checks)
    $recordedIds = @($recordedChecks | ForEach-Object { [string]$_.id })
    foreach ($expectedId in $expectedManualIds) {
        if ($recordedIds -notcontains $expectedId) {
            Add-Blocker "Manual RC smoke evidence is missing check '$expectedId'."
        }
    }

    $manualSmokeComplete = [bool]$manualSmoke.complete
    Add-Passed "manual RC smoke evidence present"
    if ($manualSmokeComplete) {
        foreach ($check in $recordedChecks) {
            if ($expectedManualIds -contains [string]$check.id -and -not [bool]$check.passed) {
                Add-Blocker "Manual RC smoke evidence is marked complete but '$($check.id)' is not passed."
            }
        }
    }
    if (-not $manualSmokeComplete) {
        Add-Warning "Manual RC smoke evidence exists but is not complete: $manualSmokePath"
    }
} else {
    Add-Warning "Manual RC smoke evidence is not recorded yet: $manualSmokePath"
}

if ($RequireManualSmoke -and -not $manualSmokeComplete) {
    Add-Blocker "Manual RC smoke evidence is required but incomplete."
}

$rcReady = $blockers.Count -eq 0 -and (-not $RequireManualSmoke -or $manualSmokeComplete)
$report = [ordered]@{
    format = "MiniEngineRc10Candidate"
    version = 1
    generatedAtUtc = (Get-Date).ToUniversalTime().ToString("o")
    projectPath = $ProjectPath
    rcReady = $rcReady
    requireManualSmoke = [bool]$RequireManualSmoke
    manualSmokeComplete = $manualSmokeComplete
    blockers = @($blockers.ToArray())
    warnings = @($warnings.ToArray())
    passed = @($passed.ToArray())
}

New-Item -ItemType Directory -Path (Split-Path -Parent $ReportPath) -Force | Out-Null
$report | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $ReportPath -Encoding UTF8

foreach ($warning in $warnings) {
    Write-Warning $warning
}

if ($blockers.Count -gt 0) {
    foreach ($blocker in $blockers) {
        Write-Error $blocker -ErrorAction Continue
    }
    exit 1
}

Write-Host "RC10 candidate ready: $rcReady"
Write-Host "Report: $ReportPath"
