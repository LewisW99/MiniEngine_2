param(
    [switch]$SkipBuild,
    [switch]$Clean,
    [switch]$SkipPackageBuild,
    [switch]$SkipBaselineCapture,
    [string]$ProjectPath,
    [string]$Configuration = "Debug"
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($ProjectPath)) {
    $ProjectPath = Join-Path $repo "Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj"
}

$projectRoot = Split-Path -Parent $ProjectPath

function Invoke-QAStep {
    param([string]$Name, [scriptblock]$Command)

    Write-Host "== $Name =="
    $global:LASTEXITCODE = 0
    & $Command
    $exitCode = if ($null -eq $LASTEXITCODE) { 0 } else { $LASTEXITCODE }
    if ($exitCode -ne 0) {
        throw "$Name failed with exit code $exitCode."
    }
}

if (-not $SkipBuild) {
    if ($Clean) {
        Invoke-QAStep "Build Demo plus Engine" { & (Join-Path $PSScriptRoot "verify-debug-x64.ps1") -DemoOnly -Clean }
    } else {
        Invoke-QAStep "Build Demo plus Engine" { & (Join-Path $PSScriptRoot "verify-debug-x64.ps1") -DemoOnly }
    }
    Invoke-QAStep "Migration smoke" { & (Join-Path $PSScriptRoot "test-migrations.ps1") -Configuration $Configuration }
    if (-not $SkipPackageBuild) {
        Invoke-QAStep "Package smoke" { & (Join-Path $PSScriptRoot "package-smoke.ps1") -ProjectPath $ProjectPath -Configuration $Configuration -CleanPackage }
    }
} elseif (-not $SkipPackageBuild) {
    Write-Host "Skipping package smoke because -SkipBuild was supplied."
}

Invoke-QAStep "Validate project data" { & (Join-Path $PSScriptRoot "validate-project-data.ps1") -ProjectRoots $projectRoot }
Invoke-QAStep "Validate asset metadata" { & (Join-Path $PSScriptRoot "validate-assets.ps1") -ProjectRoots $projectRoot }
Invoke-QAStep "Inspect script paths" { & (Join-Path $PSScriptRoot "inspect-script-paths.ps1") -ProjectPath $ProjectPath }
Invoke-QAStep "Asset move smoke" { & (Join-Path $PSScriptRoot "run-asset-move-smoke.ps1") -ProjectPath $ProjectPath }
Invoke-QAStep "Migration fixtures" { & (Join-Path $PSScriptRoot "run-migration-fixtures.ps1") }
Invoke-QAStep "Runtime boundary smoke" { & (Join-Path $PSScriptRoot "run-runtime-boundary-smoke.ps1") }
Invoke-QAStep "Renderer beta smoke" { & (Join-Path $PSScriptRoot "run-renderer-beta-smoke.ps1") -ProjectPath $ProjectPath }
Invoke-QAStep "Lua beta smoke" { & (Join-Path $PSScriptRoot "run-lua-beta-smoke.ps1") }
Invoke-QAStep "Onboarding template smoke" { & (Join-Path $PSScriptRoot "run-onboarding-template-smoke.ps1") }
Invoke-QAStep "Performance beta smoke" { & (Join-Path $PSScriptRoot "run-performance-beta-smoke.ps1") }
Invoke-QAStep "Sample/template smoke" { & (Join-Path $PSScriptRoot "run-sample-template-smoke.ps1") -ProjectPath $ProjectPath }
Invoke-QAStep "Docs beta smoke" { & (Join-Path $PSScriptRoot "run-docs-beta-smoke.ps1") }
Invoke-QAStep "Beta release ops smoke" { & (Join-Path $PSScriptRoot "run-beta-release-ops-smoke.ps1") -ProjectPath $ProjectPath }
Invoke-QAStep "External beta smoke" { & (Join-Path $PSScriptRoot "run-external-beta-smoke.ps1") }
Invoke-QAStep "Manual QA tooling smoke" { & (Join-Path $PSScriptRoot "run-alpha-manual-qa-smoke.ps1") }
Invoke-QAStep "List manual alpha checks" { & (Join-Path $PSScriptRoot "list-alpha-manual-checks.ps1") }
Invoke-QAStep "Write manual alpha checklist" { & (Join-Path $PSScriptRoot "write-alpha-manual-checklist.ps1") }
Invoke-QAStep "Manual alpha checklist smoke" { & (Join-Path $PSScriptRoot "run-alpha-manual-checklist-smoke.ps1") }
Invoke-QAStep "Manual alpha QA status" { & (Join-Path $PSScriptRoot "show-alpha-manual-qa-status.ps1") }
Invoke-QAStep "Manual alpha session smoke" { & (Join-Path $PSScriptRoot "run-alpha-manual-session-smoke.ps1") }
Invoke-QAStep "Clean-machine evidence inspection" { & (Join-Path $PSScriptRoot "inspect-clean-machine-evidence.ps1") }
Invoke-QAStep "Alpha certification smoke" { & (Join-Path $PSScriptRoot "run-alpha-certification-smoke.ps1") -ProjectPath $ProjectPath }
Invoke-QAStep "Packaging preflight" { & (Join-Path $PSScriptRoot "package-preflight.ps1") -ProjectPath $ProjectPath -Configuration $Configuration }
Invoke-QAStep "Release readiness" { & (Join-Path $PSScriptRoot "release-readiness.ps1") -ProjectPath $ProjectPath }
Invoke-QAStep "Alpha manual QA runbook" { & (Join-Path $PSScriptRoot "write-alpha-qa-runbook.ps1") }
Invoke-QAStep "Beta roadmap input" { & (Join-Path $PSScriptRoot "write-beta-roadmap-input.ps1") }
Invoke-QAStep "Roadmap completion audit" { & (Join-Path $PSScriptRoot "audit-roadmap-completion.ps1") -ThroughMilestone 120 -ProjectPath $ProjectPath }
Invoke-QAStep "Roadmap closeout smoke" { & (Join-Path $PSScriptRoot "run-roadmap-closeout-smoke.ps1") }
Invoke-QAStep "Diagnostic bundle smoke" { & (Join-Path $PSScriptRoot "run-diagnostics-smoke.ps1") }
Invoke-QAStep "Alpha evidence pack" { & (Join-Path $PSScriptRoot "write-alpha-evidence-pack.ps1") -ProjectPath $ProjectPath }
if (-not $SkipBaselineCapture) {
    Invoke-QAStep "Capture performance baseline" { & (Join-Path $PSScriptRoot "capture-performance-baseline.ps1") -ProjectPath $ProjectPath -Configuration $Configuration }
}

Write-Host "QA release pass completed."
