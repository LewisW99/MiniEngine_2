param(
    [string]$ManualReportPath,
    [string]$ReportPath,
    [switch]$RequireComplete
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($ManualReportPath)) {
    $ManualReportPath = Join-Path $repo "Build\Reports\alpha-manual-qa.json"
}
if ([string]::IsNullOrWhiteSpace($ReportPath)) {
    $ReportPath = Join-Path $repo "Build\Reports\alpha-manual-qa-inspection.json"
}

$expectedChecks = @(
    @{ id = "editor_launch"; description = "Launch x64/Debug/Demo.exe and reach the editor shell." },
    @{ id = "fresh_project"; description = "Create a fresh project from the startup workflow." },
    @{ id = "sample_open"; description = "Open Samples/RetroPSXVerticalSlice." },
    @{ id = "play_mode"; description = "Enter play mode and verify player, camera, Lua, audio, UI, and Retro PSX profile basics." },
    @{ id = "prototype_package"; description = "Build a playable project package from the editor or package script." },
    @{ id = "packaged_runtime_launch"; description = "Launch packaged Game.exe outside the source tree." },
    @{ id = "runtime_logs_metrics"; description = "Confirm runtime log and runtime_metrics.json are generated." },
    @{ id = "clean_machine_runtime"; description = "Run package/runtime smoke on a clean Windows machine." },
    @{ id = "release_notes_review"; description = "Review known limitations and changelog before tagging." }
)

$errors = New-Object System.Collections.Generic.List[string]
$warnings = New-Object System.Collections.Generic.List[string]
$passed = New-Object System.Collections.Generic.List[string]
$missing = New-Object System.Collections.Generic.List[string]

function Add-Error {
    param([string]$Message)
    $errors.Add($Message)
}

function Add-Warning {
    param([string]$Message)
    $warnings.Add($Message)
}

function Has-Property {
    param($Object, [string]$Name)
    return $null -ne $Object -and $null -ne $Object.PSObject.Properties[$Name]
}

if (-not (Test-Path -LiteralPath $ManualReportPath -PathType Leaf)) {
    Add-Error "Manual alpha QA evidence is missing: $ManualReportPath"
    $evidence = $null
} else {
    try {
        $evidence = Get-Content -LiteralPath $ManualReportPath -Raw | ConvertFrom-Json
    } catch {
        Add-Error "Manual alpha QA evidence is invalid JSON: $($_.Exception.Message)"
        $evidence = $null
    }
}

if ($null -ne $evidence) {
    if ($evidence.format -ne "MiniEngineManualAlphaQA") {
        Add-Error "Manual alpha QA evidence has unexpected format '$($evidence.format)'."
    }
    if (-not (Has-Property $evidence "checks")) {
        Add-Error "Manual alpha QA evidence is missing the checks array."
    }

    $seen = @{}
    foreach ($check in @($evidence.checks)) {
        $id = [string]$check.id
        if ([string]::IsNullOrWhiteSpace($id)) {
            Add-Error "Manual alpha QA evidence contains a check with no id."
            continue
        }
        if ($seen.ContainsKey($id)) {
            Add-Error "Manual alpha QA evidence contains duplicate check id '$id'."
            continue
        }
        $seen[$id] = $true

        if (-not (Has-Property $check "passed")) {
            Add-Error "Manual alpha QA check '$id' is missing a passed field."
        } elseif ($check.passed -isnot [bool]) {
            Add-Error "Manual alpha QA check '$id' has non-boolean passed value."
        } elseif ($check.passed -eq $true) {
            $passed.Add($id)
            if ([string]::IsNullOrWhiteSpace([string]$check.notes)) {
                Add-Warning "Manual alpha QA check '$id' passed without notes."
            }
        }
    }

    foreach ($expected in $expectedChecks) {
        if (-not $seen.ContainsKey($expected.id)) {
            Add-Error "Manual alpha QA evidence is missing check '$($expected.id)'."
        } elseif (-not $passed.Contains($expected.id)) {
            $missing.Add($expected.id)
        }
    }

    foreach ($id in $seen.Keys) {
        $known = $false
        foreach ($expected in $expectedChecks) {
            if ($expected.id -eq $id) {
                $known = $true
                break
            }
        }
        if (-not $known) {
            Add-Warning "Manual alpha QA evidence contains unknown check id '$id'."
        }
    }
}

$manualPercent = if ($expectedChecks.Count -gt 0) {
    [Math]::Round(($passed.Count / $expectedChecks.Count) * 100.0, 1)
} else {
    100.0
}
$complete = $errors.Count -eq 0 -and $missing.Count -eq 0

$report = [ordered]@{
    format = "MiniEngineManualAlphaQAInspection"
    version = 1
    generatedAt = (Get-Date).ToString("s")
    manualReportPath = $ManualReportPath
    complete = $complete
    manualPercent = $manualPercent
    passed = $passed.Count
    total = $expectedChecks.Count
    missingCheckIds = @($missing)
    warnings = @($warnings)
    errors = @($errors)
}

$reportRoot = Split-Path -Parent $ReportPath
if (-not [string]::IsNullOrWhiteSpace($reportRoot)) {
    New-Item -ItemType Directory -Path $reportRoot -Force | Out-Null
}
$report | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $ReportPath -Encoding UTF8

Write-Host "Manual QA evidence complete: $complete"
Write-Host "Manual QA evidence: $($passed.Count)/$($expectedChecks.Count) checks passed."
Write-Host "Report: $ReportPath"
foreach ($warning in $warnings) {
    Write-Warning $warning
}
foreach ($errorMessage in $errors) {
    Write-Error $errorMessage -ErrorAction Continue
}

if ($errors.Count -gt 0) {
    exit 1
}
if ($RequireComplete -and -not $complete) {
    Write-Error "Manual alpha QA evidence is incomplete." -ErrorAction Continue
    exit 1
}
