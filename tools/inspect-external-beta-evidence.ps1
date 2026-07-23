param(
    [string]$EvidencePath,
    [string]$ReportPath,
    [switch]$RequireComplete
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($EvidencePath)) {
    $EvidencePath = Join-Path $repo "Build\Reports\external-beta-evidence.json"
}
if ([string]::IsNullOrWhiteSpace($ReportPath)) {
    $ReportPath = Join-Path $repo "Build\Reports\external-beta-evidence-inspection.json"
}

$errors = New-Object System.Collections.Generic.List[string]
$warnings = New-Object System.Collections.Generic.List[string]
$passed = New-Object System.Collections.Generic.List[string]

function Add-EvidenceError {
    param([string]$Message)
    $errors.Add($Message)
}

function Add-EvidenceWarning {
    param([string]$Message)
    $warnings.Add($Message)
}

function Add-EvidencePassed {
    param([string]$Message)
    $passed.Add($Message)
}

function Has-Text {
    param($Object, [string]$Name)
    return $null -ne $Object.PSObject.Properties[$Name] -and
        -not [string]::IsNullOrWhiteSpace([string]$Object.PSObject.Properties[$Name].Value)
}

if (-not (Test-Path -LiteralPath $EvidencePath -PathType Leaf)) {
    if ($RequireComplete) {
        Add-EvidenceError "External beta evidence is missing: $EvidencePath"
    } else {
        Add-EvidenceWarning "External beta evidence is missing: $EvidencePath"
    }
    $evidence = $null
} else {
    $evidence = Get-Content -LiteralPath $EvidencePath -Raw | ConvertFrom-Json
}

$completeTesterCount = 0
$testerCount = 0
if ($null -ne $evidence) {
    if ($evidence.format -ne "MiniEngineExternalBetaEvidence") {
        Add-EvidenceError "Unexpected evidence format '$($evidence.format)'."
    } else {
        Add-EvidencePassed "evidence format"
    }

    $minimumTesterCount = if ($null -ne $evidence.PSObject.Properties["minimumTesterCount"]) {
        [int]$evidence.minimumTesterCount
    } else {
        3
    }

    foreach ($tester in @($evidence.testers)) {
        $testerCount += 1
        $label = if (Has-Text $tester "id") { [string]$tester.id } else { "tester_$testerCount" }
        foreach ($field in @("tester", "machine", "windowsVersion", "gpu", "gpuDriver", "visualCppRedistributable")) {
            if (-not (Has-Text $tester $field)) {
                Add-EvidenceWarning "$label is missing '$field'."
            }
        }

        $checks = $tester.checks
        $requiredChecks = @("editorLaunch", "samplePlay", "developmentPackage", "packagedRuntimeLaunch", "runtimeLogsMetrics", "noBlockingIssues")
        $allChecksPassed = $true
        foreach ($check in $requiredChecks) {
            if ($null -eq $checks -or $null -eq $checks.PSObject.Properties[$check] -or [bool]$checks.PSObject.Properties[$check].Value -ne $true) {
                $allChecksPassed = $false
                Add-EvidenceWarning "$label has not passed '$check'."
            }
        }

        $blockers = @($tester.blockers)
        if ($blockers.Count -gt 0) {
            $allChecksPassed = $false
            Add-EvidenceWarning "$label has blocker(s): $($blockers -join '; ')"
        }

        if ($allChecksPassed) {
            $completeTesterCount += 1
            Add-EvidencePassed "$label complete"
        }
    }

    if ($testerCount -lt $minimumTesterCount) {
        Add-EvidenceWarning "Only $testerCount tester record(s) present; target is $minimumTesterCount."
    }
}

$complete = $null -ne $evidence -and $completeTesterCount -ge 3 -and $errors.Count -eq 0
if ($RequireComplete -and -not $complete) {
    Add-EvidenceError "External beta evidence is not complete."
}

$report = [ordered]@{
    format = "MiniEngineExternalBetaEvidenceInspection"
    version = 1
    generatedAtUtc = (Get-Date).ToUniversalTime().ToString("o")
    evidencePath = $EvidencePath
    complete = $complete
    testerCount = $testerCount
    completeTesterCount = $completeTesterCount
    warnings = @($warnings.ToArray())
    errors = @($errors.ToArray())
    passed = @($passed.ToArray())
}

New-Item -ItemType Directory -Path (Split-Path -Parent $ReportPath) -Force | Out-Null
$report | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $ReportPath -Encoding UTF8

foreach ($warning in $warnings) {
    Write-Warning $warning
}

if ($errors.Count -gt 0) {
    foreach ($error in $errors) {
        Write-Error $error
    }
    exit 1
}

Write-Host "External beta evidence complete: $complete"
Write-Host "External beta evidence: $completeTesterCount/$testerCount complete tester record(s)."
Write-Host "Report: $ReportPath"
