param(
    [string]$ReportPath,
    [string]$ManualReportPath,
    [switch]$Json,
    [switch]$FailOnManual
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($ReportPath)) {
    $ReportPath = Join-Path $repo "Build\Reports\alpha-readiness.json"
}
if ([string]::IsNullOrWhiteSpace($ManualReportPath)) {
    $ManualReportPath = Join-Path $repo "Build\Reports\alpha-manual-qa.json"
}

$errors = New-Object System.Collections.Generic.List[string]
$warnings = New-Object System.Collections.Generic.List[string]
$manual = New-Object System.Collections.Generic.List[string]
$manualPassed = New-Object System.Collections.Generic.List[string]
$passedChecks = New-Object System.Collections.Generic.List[string]

function Add-Passed {
    param([string]$Message)
    $passedChecks.Add($Message)
}

function Add-ReadinessError {
    param([string]$Message)
    $errors.Add($Message)
}

function Add-ReadinessWarning {
    param([string]$Message)
    $warnings.Add($Message)
}

function Add-Manual {
    param([string]$Message)
    $manual.Add($Message)
}

$manualChecks = @(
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

function Read-ManualEvidence {
    param([string]$Path)

    $passedIds = New-Object System.Collections.Generic.HashSet[string]
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) {
        Add-ReadinessWarning "Manual alpha QA evidence is missing: $Path"
        return ,$passedIds
    }

    try {
        $evidence = Get-Content -LiteralPath $Path -Raw | ConvertFrom-Json
        if ($evidence.format -ne "MiniEngineManualAlphaQA") {
            Add-ReadinessWarning "Manual alpha QA evidence has unexpected format."
            return ,$passedIds
        }

        foreach ($check in @($evidence.checks)) {
            if ($check.passed -eq $true -and -not [string]::IsNullOrWhiteSpace([string]$check.id)) {
                [void]$passedIds.Add([string]$check.id)
            }
        }
    } catch {
        Add-ReadinessWarning "Manual alpha QA evidence could not be read: $($_.Exception.Message)"
    }

    return ,$passedIds
}

function Test-RequiredFile {
    param([string]$RelativePath, [string]$Description)

    $path = Join-Path $repo $RelativePath
    if (Test-Path -LiteralPath $path -PathType Leaf) {
        Add-Passed $Description
        return
    }

    Add-ReadinessError "Missing ${Description}: $RelativePath"
}

function Test-OptionalReport {
    param([string]$RelativePath, [string]$Description)

    $path = Join-Path $repo $RelativePath
    if (Test-Path -LiteralPath $path -PathType Leaf) {
        Add-Passed $Description
    } else {
        Add-ReadinessWarning "Missing optional recent ${Description}: $RelativePath"
    }
}

foreach ($file in @(
    @{ path = "README.md"; description = "README" },
    @{ path = "LICENSE"; description = "license" },
    @{ path = "CHANGELOG.md"; description = "changelog" },
    @{ path = "VERSION"; description = "version file" },
    @{ path = "Roadmap.md"; description = "roadmap" },
    @{ path = "MiniEngine.Editor.slnf"; description = "editor solution filter" },
    @{ path = ".github\workflows\regression-suite.yml"; description = "regression CI workflow" },
    @{ path = "Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj"; description = "Retro PSX sample project" }
)) {
    Test-RequiredFile $file.path $file.description
}

foreach ($doc in @(
    "docs\ALPHA_READINESS.md",
    "docs\BETA_ROADMAP.md",
    "docs\BETA_ROADMAP_INPUT.md",
    "docs\KNOWN_LIMITATIONS.md",
    "docs\BUILDING.md",
    "docs\BUILD_FROM_SOURCE.md",
    "docs\DEPENDENCIES.md",
    "docs\RUN_BINARY_RELEASE.md",
    "docs\GETTING_STARTED.md",
    "docs\FIRST_GAME_TUTORIAL.md",
    "docs\BETA_TUTORIAL_INDEX.md",
    "docs\TUTORIAL_CREATE_PROJECT.md",
    "docs\TUTORIAL_IMPORT_ASSETS.md",
    "docs\TUTORIAL_LUA_INTERACTABLE.md",
    "docs\TUTORIAL_PACKAGE_DEVELOPMENT.md",
    "docs\TUTORIAL_PACKAGE_RELEASE.md",
    "docs\REACTIVE_ONBOARDING.md",
    "docs\TEMPLATE_AUTHORING.md",
    "docs\TROUBLESHOOTING.md",
    "docs\TROUBLESHOOTING_SCRIPT_ERRORS.md",
    "docs\TROUBLESHOOTING_MISSING_SCRIPTS.md",
    "docs\TROUBLESHOOTING_MISSING_ASSETS.md",
    "docs\TROUBLESHOOTING_PACKAGE_STARTUP.md",
    "docs\TROUBLESHOOTING_MACHINE_TUNING.md",
    "docs\BETA_RELEASE_NOTES_TEMPLATE.md",
    "docs\BETA_RELEASE_OPERATIONS.md",
    "docs\BETA_RELEASE_ARCHIVE.md",
    "docs\BETA_TESTER_GUIDE.md",
    "docs\EXTERNAL_BETA_TESTING.md",
    "docs\MANUAL_ALPHA_QA.md",
    "docs\PACKAGING.md",
    "docs\SCRIPTING_API.md",
    "docs\LUA_API_REFERENCE.md",
    "docs\LUA_BETA_UX.md",
    "docs\COMPONENT_REFERENCE.md",
    "docs\RETRO_PSX_TUTORIAL.md",
    "docs\RENDERER_BETA.md",
    "docs\PERFORMANCE_BETA.md",
    "docs\SAMPLE_TEMPLATE_BETA.md",
    "docs\QA.md",
    "docs\TESTING.md",
    "docs\PERFORMANCE_BASELINE.md",
    "docs\RELEASE_CHECKLIST.md",
    "docs\PUBLIC_ROADMAP.md",
    "docs\MILESTONE_STATUS.md",
    "docs\CRASH_REPORTING.md",
    "docs\MAINTENANCE.md"
)) {
    Test-RequiredFile $doc $doc
}

foreach ($tool in @(
    "tools\build-editor-x64.ps1",
    "tools\verify-debug-x64.ps1",
    "tools\run-regression-suite.ps1",
    "tools\qa-release.ps1",
    "tools\release-readiness.ps1",
    "tools\package-preflight.ps1",
    "tools\package-smoke.ps1",
    "tools\package-clean-machine-audit.ps1",
    "tools\collect-diagnostics.ps1",
    "tools\freeze-alpha-evidence.ps1",
    "tools\validate-project-data.ps1",
    "tools\validate-assets.ps1",
    "tools\validate-project-templates.ps1",
    "tools\write-onboarding-status.ps1",
    "tools\audit-roadmap-completion.ps1",
    "tools\audit-roadmap-status.ps1",
    "tools\audit-renderer-beta.ps1",
    "tools\audit-lua-beta-ux.ps1",
    "tools\alpha-release-candidate.ps1",
    "tools\generate-lua-api-reference.ps1",
    "tools\inspect-alpha-manual-qa.ps1",
    "tools\inspect-clean-machine-evidence.ps1",
    "tools\inspect-engine-config.ps1",
    "tools\inspect-script-paths.ps1",
    "tools\list-alpha-manual-checks.ps1",
    "tools\plan-asset-move.ps1",
    "tools\record-alpha-manual-check.ps1",
    "tools\run-alpha-certification-smoke.ps1",
    "tools\run-alpha-manual-checklist-smoke.ps1",
    "tools\run-alpha-manual-qa-smoke.ps1",
    "tools\run-alpha-manual-session-smoke.ps1",
    "tools\run-diagnostics-smoke.ps1",
    "tools\run-roadmap-closeout-smoke.ps1",
    "tools\run-asset-move-smoke.ps1",
    "tools\run-renderer-beta-smoke.ps1",
    "tools\run-lua-beta-smoke.ps1",
    "tools\run-onboarding-template-smoke.ps1",
    "tools\summarize-runtime-metrics.ps1",
    "tools\compare-performance-captures.ps1",
    "tools\run-performance-beta-smoke.ps1",
    "tools\audit-sample-beta.ps1",
    "tools\run-sample-template-smoke.ps1",
    "tools\audit-docs-beta.ps1",
    "tools\run-docs-beta-smoke.ps1",
    "tools\audit-beta-release-ops.ps1",
    "tools\beta-release-candidate.ps1",
    "tools\write-rc-smoke-plan.ps1",
    "tools\run-rc-build-project-smoke.ps1",
    "tools\write-rc-manual-smoke-evidence-template.ps1",
    "tools\record-rc-manual-smoke.ps1",
    "tools\rc10-candidate.ps1",
    "tools\run-beta-release-ops-smoke.ps1",
    "tools\write-external-beta-evidence-template.ps1",
    "tools\inspect-external-beta-evidence.ps1",
    "tools\write-beta-evidence-pack.ps1",
    "tools\run-external-beta-smoke.ps1",
    "tools\show-alpha-manual-qa-status.ps1",
    "tools\start-alpha-manual-qa-session.ps1",
    "tools\summarize-alpha-evidence.ps1",
    "tools\update-alpha-manual-qa.ps1",
    "tools\write-alpha-evidence-pack.ps1",
    "tools\write-alpha-manual-checklist.ps1",
    "tools\write-alpha-manual-qa-template.ps1",
    "tools\write-alpha-qa-runbook.ps1",
    "tools\write-beta-roadmap-input.ps1",
    "tools\write-machine-tuning-plan.ps1"
)) {
    Test-RequiredFile $tool $tool
}

$gitignorePath = Join-Path $repo ".gitignore"
if (Test-Path -LiteralPath $gitignorePath -PathType Leaf) {
    $gitignore = Get-Content -LiteralPath $gitignorePath -Raw
    foreach ($pattern in @("Build/Reports/", "Build/Intermediate/", "PackagedBuild/", "engine.cfg", "x64/")) {
        if ($gitignore -match [regex]::Escape($pattern)) {
            Add-Passed ".gitignore covers $pattern"
        } else {
            Add-ReadinessError ".gitignore does not cover $pattern"
        }
    }
} else {
    Add-ReadinessError ".gitignore is missing."
}

Test-OptionalReport "Build\Reports\regression-suite.json" "regression report"
Test-OptionalReport "Build\Reports\performance-baseline.json" "performance baseline"
Test-OptionalReport "Build\Reports\machine-tuning-plan.json" "machine tuning dry-run plan"

$manualEvidence = Read-ManualEvidence $ManualReportPath
foreach ($manualCheck in $manualChecks) {
    if ($manualEvidence.Contains($manualCheck.id)) {
        $manualPassed.Add($manualCheck.description)
    } else {
        Add-Manual $manualCheck.description
    }
}

$automatedTotal = $passedChecks.Count + $errors.Count
$automatedPercent = if ($automatedTotal -gt 0) {
    [Math]::Round(($passedChecks.Count / $automatedTotal) * 100.0, 1)
} else {
    0.0
}

$manualPercent = if ($manualChecks.Count -gt 0) {
    [Math]::Round(($manualPassed.Count / $manualChecks.Count) * 100.0, 1)
} else {
    100.0
}
$evidenceBackedPercent = [Math]::Round(($automatedPercent * 0.70) + ($manualPercent * 0.30), 1)
$publicAlphaEstimatePercent = if ($errors.Count -gt 0) {
    [Math]::Min(60.0, $evidenceBackedPercent)
} else {
    [Math]::Min(95.0, [Math]::Round(75.0 + ($manualPercent * 0.20), 1))
}

$report = [ordered]@{
    format = "MiniEngineAlphaReadiness"
    version = 2
    generatedAt = (Get-Date).ToString("s")
    publicAlphaEstimatePercent = $publicAlphaEstimatePercent
    evidenceBackedPercent = $evidenceBackedPercent
    overallPercent = $publicAlphaEstimatePercent
    automatedPercent = $automatedPercent
    manualEvidencePercent = $manualPercent
    automatedPassed = $passedChecks.Count
    automatedErrors = $errors.Count
    manualEvidencePath = $ManualReportPath
    manualPassed = $manualPassed.Count
    manualTotal = $manualChecks.Count
    warnings = @($warnings)
    errors = @($errors)
    manualRequired = @($manual)
    manualPassedChecks = @($manualPassed)
    passedChecks = @($passedChecks)
}

$reportRoot = Split-Path -Parent $ReportPath
if (-not [string]::IsNullOrWhiteSpace($reportRoot)) {
    New-Item -ItemType Directory -Path $reportRoot -Force | Out-Null
}
$report | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $ReportPath -Encoding UTF8

if ($Json) {
    $report | ConvertTo-Json -Depth 8
} else {
    Write-Host "Alpha readiness estimate: $publicAlphaEstimatePercent%."
    Write-Host "Evidence-backed gate: $evidenceBackedPercent% ($automatedPercent% automated, $manualPercent% manual evidence)."
    Write-Host "Report: $ReportPath"
    foreach ($warning in $warnings) {
        Write-Warning $warning
    }
    foreach ($errorMessage in $errors) {
        Write-Error $errorMessage -ErrorAction Continue
    }
    if ($manual.Count -gt 0) {
        Write-Host "Manual checks still required: $($manual.Count)"
    }
}

if ($errors.Count -gt 0) {
    exit 1
}

if ($FailOnManual -and $manual.Count -gt 0) {
    Write-Error "Manual alpha checks are still required." -ErrorAction Continue
    exit 1
}
