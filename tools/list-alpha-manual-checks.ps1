param(
    [string]$ManualReportPath,
    [string]$ReportPath,
    [switch]$Json
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($ManualReportPath)) {
    $ManualReportPath = Join-Path $repo "Build\Reports\alpha-manual-qa.json"
}
if ([string]::IsNullOrWhiteSpace($ReportPath)) {
    $ReportPath = Join-Path $repo "Build\Reports\alpha-manual-checks.json"
}

$checkTemplates = @(
    @{
        id = "editor_launch"
        description = "Launch x64/Debug/Demo.exe and reach the editor shell."
        howTo = "Build or use the existing Debug x64 editor, launch Demo.exe, and confirm the editor shell appears without startup errors."
    },
    @{
        id = "fresh_project"
        description = "Create a fresh project from the startup workflow."
        howTo = "Use the startup screen to create a new project in a temporary folder and confirm the project file, Config, and Scenes folders are created."
    },
    @{
        id = "sample_open"
        description = "Open Samples/RetroPSXVerticalSlice."
        howTo = "Open Samples/RetroPSXVerticalSlice/RetroPSXVerticalSlice.meproj from the startup screen and confirm the main scene loads."
    },
    @{
        id = "play_mode"
        description = "Enter play mode and verify player, camera, Lua, audio, UI, and Retro PSX profile basics."
        howTo = "Press play in the sample, move/look around, confirm Lua-driven behavior, audio/UI basics, and Retro PSX visual profile are not broken."
    },
    @{
        id = "prototype_package"
        description = "Build a playable project package from the editor or package script."
        howTo = "Use Build Project or the packaging command for the sample and confirm a PackagedBuild folder is produced."
    },
    @{
        id = "packaged_runtime_launch"
        description = "Launch packaged Game.exe outside the source tree."
        howTo = "Copy or use the package outside the source checkout, launch Game.exe, and confirm it reaches the runtime scene."
    },
    @{
        id = "runtime_logs_metrics"
        description = "Confirm runtime log and runtime_metrics.json are generated."
        howTo = "After launching the packaged runtime, confirm Logs/runtime.log and Logs/runtime_metrics.json exist and contain current-run data."
    },
    @{
        id = "clean_machine_runtime"
        description = "Run package/runtime smoke on a clean Windows machine."
        howTo = "Run the packaged build on a Windows PC or VM without developer DLLs on PATH and confirm it launches using packaged dependencies."
    },
    @{
        id = "release_notes_review"
        description = "Review known limitations and changelog before tagging."
        howTo = "Read CHANGELOG.md, docs/KNOWN_LIMITATIONS.md, and docs/RELEASE_CHECKLIST.md, then record any release-blocking mismatch."
    }
)

$checksById = @{}
$manualEvidenceExists = Test-Path -LiteralPath $ManualReportPath -PathType Leaf
$warnings = New-Object System.Collections.Generic.List[string]
$errors = New-Object System.Collections.Generic.List[string]

if ($manualEvidenceExists) {
    try {
        $evidence = Get-Content -LiteralPath $ManualReportPath -Raw | ConvertFrom-Json
        if ($evidence.format -ne "MiniEngineManualAlphaQA") {
            $errors.Add("Manual alpha QA evidence has unexpected format '$($evidence.format)'.")
        } else {
            foreach ($check in @($evidence.checks)) {
                $id = [string]$check.id
                if (-not [string]::IsNullOrWhiteSpace($id) -and -not $checksById.ContainsKey($id)) {
                    $checksById[$id] = $check
                }
            }
        }
    } catch {
        $errors.Add("Manual alpha QA evidence is invalid JSON: $($_.Exception.Message)")
    }
} else {
    $warnings.Add("Manual alpha QA evidence is missing: $ManualReportPath")
}

$checks = @()
foreach ($template in $checkTemplates) {
    $existing = $null
    if ($checksById.ContainsKey($template.id)) {
        $existing = $checksById[$template.id]
    }

    $passed = $false
    $notes = ""
    $checkedAt = ""
    if ($null -ne $existing) {
        $passed = [bool]$existing.passed
        $notes = [string]$existing.notes
        $checkedAt = [string]$existing.checkedAt
    }

    $checks += [pscustomobject]@{
        id = $template.id
        description = $template.description
        howTo = $template.howTo
        passed = $passed
        notes = $notes
        checkedAt = $checkedAt
    }
}

$passedCount = @($checks | Where-Object { $_.passed }).Count
$report = [ordered]@{
    format = "MiniEngineAlphaManualChecks"
    version = 1
    generatedAt = (Get-Date).ToString("s")
    manualEvidencePath = $ManualReportPath
    manualEvidenceExists = $manualEvidenceExists
    passed = $passedCount
    total = $checks.Count
    checks = @($checks)
    warnings = @($warnings)
    errors = @($errors)
}

$reportRoot = Split-Path -Parent $ReportPath
if (-not [string]::IsNullOrWhiteSpace($reportRoot)) {
    New-Item -ItemType Directory -Path $reportRoot -Force | Out-Null
}
$report | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $ReportPath -Encoding UTF8

if ($Json) {
    $report | ConvertTo-Json -Depth 8
} else {
    Write-Host "Manual alpha checks: $passedCount/$($checks.Count) passed."
    foreach ($check in $checks) {
        $state = if ($check.passed) { "PASS" } else { "TODO" }
        Write-Host "[$state] $($check.id): $($check.description)"
    }
    Write-Host "Report: $ReportPath"
    foreach ($warning in $warnings) {
        Write-Warning $warning
    }
    foreach ($errorMessage in $errors) {
        Write-Error $errorMessage -ErrorAction Continue
    }
}

if ($errors.Count -gt 0) {
    exit 1
}
