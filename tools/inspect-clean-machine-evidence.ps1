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
    $ReportPath = Join-Path $repo "Build\Reports\clean-machine-evidence.json"
}

$requiredChecks = @(
    @{ id = "prototype_package"; description = "Playable project package was built." },
    @{ id = "packaged_runtime_launch"; description = "Packaged Game.exe launched outside the source tree." },
    @{ id = "runtime_logs_metrics"; description = "Runtime log and runtime_metrics.json were produced." },
    @{ id = "clean_machine_runtime"; description = "Package/runtime smoke ran on a clean Windows machine." }
)

$cleanMachineChecklistFields = @(
    "Windows version/build",
    "GPU name",
    "GPU driver version",
    "Visual C++ redistributable status"
)

$errors = New-Object System.Collections.Generic.List[string]
$warnings = New-Object System.Collections.Generic.List[string]
$passed = New-Object System.Collections.Generic.List[string]
$missing = New-Object System.Collections.Generic.List[string]
$notesMissing = New-Object System.Collections.Generic.List[string]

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

$manualEvidenceExists = Test-Path -LiteralPath $ManualReportPath -PathType Leaf
$checksById = @{}
if (-not $manualEvidenceExists) {
    Add-Warning "Manual alpha QA evidence is missing: $ManualReportPath"
} else {
    try {
        $evidence = Get-Content -LiteralPath $ManualReportPath -Raw | ConvertFrom-Json
        if ($evidence.format -ne "MiniEngineManualAlphaQA") {
            Add-Error "Manual alpha QA evidence has unexpected format '$($evidence.format)'."
        } elseif (-not (Has-Property $evidence "checks")) {
            Add-Error "Manual alpha QA evidence is missing the checks array."
        } else {
            foreach ($check in @($evidence.checks)) {
                $id = [string]$check.id
                if (-not [string]::IsNullOrWhiteSpace($id) -and -not $checksById.ContainsKey($id)) {
                    $checksById[$id] = $check
                }
            }
        }
    } catch {
        Add-Error "Manual alpha QA evidence is invalid JSON: $($_.Exception.Message)"
    }
}

foreach ($required in $requiredChecks) {
    if (-not $checksById.ContainsKey($required.id)) {
        $missing.Add($required.id)
        continue
    }

    $check = $checksById[$required.id]
    if ($check.passed -eq $true) {
        $passed.Add($required.id)
        if ([string]::IsNullOrWhiteSpace([string]$check.notes)) {
            $notesMissing.Add($required.id)
            Add-Warning "Clean-machine evidence check '$($required.id)' passed without notes."
        } elseif ($required.id -eq "clean_machine_runtime") {
            $notes = [string]$check.notes
            foreach ($field in $cleanMachineChecklistFields) {
                $pattern = switch ($field) {
                    "Windows version/build" { "Windows|OS|build" }
                    "GPU name" { "GPU|graphics|adapter" }
                    "GPU driver version" { "driver" }
                    "Visual C++ redistributable status" { "redistributable|vcredist|Visual C\+\+" }
                    default { [regex]::Escape($field) }
                }
                if ($notes -notmatch $pattern) {
                    Add-Warning "Clean-machine runtime notes should include: $field."
                }
            }
        }
    } else {
        $missing.Add($required.id)
    }
}

$complete = $errors.Count -eq 0 -and $missing.Count -eq 0 -and $notesMissing.Count -eq 0
$report = [ordered]@{
    format = "MiniEngineCleanMachineEvidence"
    version = 1
    generatedAt = (Get-Date).ToString("s")
    manualEvidencePath = $ManualReportPath
    manualEvidenceExists = $manualEvidenceExists
    complete = $complete
    passed = $passed.Count
    total = $requiredChecks.Count
    requiredCheckIds = @($requiredChecks | ForEach-Object { $_.id })
    cleanMachineChecklistFields = @($cleanMachineChecklistFields)
    missingCheckIds = @($missing)
    notesMissingCheckIds = @($notesMissing)
    warnings = @($warnings)
    errors = @($errors)
}

$reportRoot = Split-Path -Parent $ReportPath
if (-not [string]::IsNullOrWhiteSpace($reportRoot)) {
    New-Item -ItemType Directory -Path $reportRoot -Force | Out-Null
}
$report | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $ReportPath -Encoding UTF8

Write-Host "Clean-machine evidence complete: $complete"
Write-Host "Clean-machine evidence: $($passed.Count)/$($requiredChecks.Count) checks passed."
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
    Write-Error "Clean-machine evidence is incomplete." -ErrorAction Continue
    exit 1
}
