param(
    [string]$ProjectPath
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($ProjectPath)) {
    $ProjectPath = Join-Path $repo "Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj"
}

$errors = New-Object System.Collections.Generic.List[string]
$warnings = New-Object System.Collections.Generic.List[string]

function Add-ReadinessError {
    param([string]$Message)
    $errors.Add($Message)
}

function Add-ReadinessWarning {
    param([string]$Message)
    $warnings.Add($Message)
}

function Test-File {
    param([string]$Path, [string]$Description)
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) {
        Add-ReadinessError "Missing ${Description}: $Path"
    }
}

function Read-JsonFile {
    param([string]$Path)
    try {
        return Get-Content -LiteralPath $Path -Raw | ConvertFrom-Json
    } catch {
        Add-ReadinessError "Invalid JSON in '$Path': $($_.Exception.Message)"
        return $null
    }
}

$versionPath = Join-Path $repo "VERSION"
$version = ""
if (Test-Path -LiteralPath $versionPath -PathType Leaf) {
    $version = (Get-Content -LiteralPath $versionPath -Raw).Trim()
} else {
    Add-ReadinessError "VERSION file is missing."
}

$versionHeaderPath = Join-Path $repo "Engine\Version.h"
if (Test-Path -LiteralPath $versionHeaderPath -PathType Leaf) {
    $versionHeader = Get-Content -LiteralPath $versionHeaderPath -Raw
    $match = [regex]::Match($versionHeader, 'Version\s*=\s*"([^"]+)"')
    if (-not $match.Success) {
        Add-ReadinessError "Engine\Version.h does not expose a Version string."
    } elseif ($version -ne "" -and $match.Groups[1].Value -ne $version) {
        Add-ReadinessError "VERSION '$version' does not match Engine\Version.h '$($match.Groups[1].Value)'."
    }
} else {
    Add-ReadinessError "Engine\Version.h is missing."
}

if (Test-Path -LiteralPath $ProjectPath -PathType Leaf) {
    $project = Read-JsonFile $ProjectPath
    if ($null -ne $project -and $version -ne "" -and $project.PSObject.Properties["engineVersion"].Value -ne $version) {
        Add-ReadinessError "Sample project engineVersion '$($project.engineVersion)' does not match VERSION '$version'."
    }
} else {
    Add-ReadinessError "Sample project is missing: $ProjectPath"
}

foreach ($doc in @(
    "README.md",
    "AGENTS.md",
    "CHANGELOG.md",
    "LICENSE",
    "MiniEngine.Editor.slnf",
    ".github\workflows\regression-suite.yml",
    "Roadmap.md",
    "docs\ALPHA_READINESS.md",
    "docs\BETA_ROADMAP.md",
    "docs\BUILDING.md",
    "docs\BETA_SCHEMA.md",
    "docs\BETA_ROADMAP_INPUT.md",
    "docs\BETA_TUTORIAL_INDEX.md",
    "docs\BUILD_FROM_SOURCE.md",
    "docs\DEPENDENCIES.md",
    "docs\RUN_BINARY_RELEASE.md",
    "docs\GETTING_STARTED.md",
    "docs\FIRST_GAME_TUTORIAL.md",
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
    "docs\INSTALL_AND_UPDATE_FLOW.md",
    "docs\BETA_TESTER_GUIDE.md",
    "docs\EXTERNAL_BETA_TESTING.md",
    "docs\KNOWN_LIMITATIONS.md",
    "docs\LUA_API_REFERENCE.md",
    "docs\LUA_BETA_UX.md",
    "docs\MANUAL_ALPHA_QA.md",
    "docs\MIGRATIONS.md",
    "docs\ONBOARDING_FLOW.md",
    "docs\QA.md",
    "docs\RELEASE_CHECKLIST.md",
    "docs\RC_MANUAL_QA.md",
    "docs\RC_ROADMAP.md",
    "docs\V1_SCOPE.md",
    "docs\PUBLIC_ROADMAP.md",
    "docs\PERFORMANCE_BASELINE.md",
    "docs\PERFORMANCE_BETA.md",
    "docs\SAMPLE_TEMPLATE_BETA.md",
    "docs\RENDERER_BETA.md",
    "docs\CRASH_REPORTING.md",
    "docs\MAINTENANCE.md",
    "docs\TESTING.md"
)) {
    Test-File (Join-Path $repo $doc) $doc
}

foreach ($source in @(
    "Demo\MachineTuning.cpp",
    "Demo\MachineTuning.h"
)) {
    Test-File (Join-Path $repo $source) $source
}

foreach ($script in @(
    "tools\alpha-readiness.ps1",
    "tools\alpha-release-candidate.ps1",
    "tools\audit-runtime-boundary.ps1",
    "tools\audit-roadmap-completion.ps1",
    "tools\audit-roadmap-status.ps1",
    "tools\audit-renderer-beta.ps1",
    "tools\audit-assets.ps1",
    "tools\audit-lua-beta-ux.ps1",
    "tools\build-editor-x64.ps1",
    "tools\inspect-alpha-manual-qa.ps1",
    "tools\inspect-clean-machine-evidence.ps1",
    "tools\inspect-script-paths.ps1",
    "tools\inspect-engine-config.ps1",
    "tools\list-alpha-manual-checks.ps1",
    "tools\move-asset.ps1",
    "tools\plan-asset-move.ps1",
    "tools\repair-asset-references.ps1",
    "tools\reimport-assets.ps1",
    "tools\package-clean-machine-audit.ps1",
    "tools\package-smoke.ps1",
    "tools\collect-diagnostics.ps1",
    "tools\freeze-alpha-evidence.ps1",
    "tools\generate-lua-api-reference.ps1",
    "tools\qa-release.ps1",
    "tools\record-alpha-manual-check.ps1",
    "tools\run-alpha-certification-smoke.ps1",
    "tools\run-alpha-manual-checklist-smoke.ps1",
    "tools\run-alpha-manual-qa-smoke.ps1",
    "tools\run-alpha-manual-session-smoke.ps1",
    "tools\run-asset-pipeline-smoke.ps1",
    "tools\run-asset-move-smoke.ps1",
    "tools\run-diagnostics-smoke.ps1",
    "tools\run-editor-history-smoke.ps1",
    "tools\run-machine-tuning-smoke.ps1",
    "tools\run-migration-fixtures.ps1",
    "tools\run-roadmap-closeout-smoke.ps1",
    "tools\run-regression-suite.ps1",
    "tools\run-runtime-boundary-smoke.ps1",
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
    "tools\write-onboarding-status.ps1",
    "tools\audit-beta-release-ops.ps1",
    "tools\beta-release-candidate.ps1",
    "tools\write-rc-smoke-plan.ps1",
    "tools\run-rc-build-project-smoke.ps1",
    "tools\write-rc-manual-smoke-evidence-template.ps1",
    "tools\record-rc-manual-smoke.ps1",
    "tools\rc10-candidate.ps1",
    "tools\write-rc-install-manifest.ps1",
    "tools\verify-rc-install-update.ps1",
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
    "tools\write-machine-tuning-plan.ps1",
    "tools\validate-project-templates.ps1"
)) {
    Test-File (Join-Path $repo $script) $script
}

$roadmapPath = Join-Path $repo "Roadmap.md"
if (Test-Path -LiteralPath $roadmapPath -PathType Leaf) {
    $roadmap = Get-Content -LiteralPath $roadmapPath -Raw
    foreach ($milestone in @("M21", "M22", "M23", "M24", "M25", "M26", "M27", "M28", "M29", "M30", "M31", "M32", "M33", "M34", "M35", "M36", "M37", "M38", "M39", "M40", "M41", "M42", "M43", "M44", "M45", "M46", "M47", "M48", "M49", "M50", "M51", "M52", "M53", "M54", "M55", "M56", "M57", "M58", "M59", "M60", "M61", "M62", "M63", "M64", "M65", "M66", "M67", "M68", "M69", "M70", "M71", "M72", "M73", "M74", "M75", "M76", "M77", "M78", "M79", "M80", "M81", "M82", "M83", "M84", "M85", "M86", "M87", "M88", "M89", "M90", "M91", "M92", "M93", "M94", "M95", "M96", "M97", "M98", "M99", "M100", "M101", "M102", "M103", "M104", "M105", "M106", "M107", "M108", "M109", "M110", "M111", "M112", "M113", "M114", "M115", "M116", "M117", "M118", "M119", "M120")) {
        if ($roadmap -notmatch "Milestone $milestone") {
            Add-ReadinessError "Roadmap.md does not include Milestone $milestone."
        }
    }
}

$roadmapAudit = Join-Path $repo "tools\audit-roadmap-status.ps1"
if (Test-Path -LiteralPath $roadmapAudit -PathType Leaf) {
    $global:LASTEXITCODE = 0
    try {
        & $roadmapAudit -ThroughMilestone 120
    } catch {
        Add-ReadinessError "Roadmap/status audit failed: $($_.Exception.Message)"
    }

    if ($LASTEXITCODE -ne 0) {
        Add-ReadinessError "Roadmap/status audit failed."
    }
}

$alphaReadiness = Join-Path $repo "tools\alpha-readiness.ps1"
if (Test-Path -LiteralPath $alphaReadiness -PathType Leaf) {
    $global:LASTEXITCODE = 0
    try {
        & $alphaReadiness | Out-Host
    } catch {
        Add-ReadinessError "Alpha readiness failed: $($_.Exception.Message)"
    }

    if ($LASTEXITCODE -ne 0) {
        Add-ReadinessError "Alpha readiness failed."
    }
}

$scriptPathInspector = Join-Path $repo "tools\inspect-script-paths.ps1"
if (Test-Path -LiteralPath $scriptPathInspector -PathType Leaf) {
    $global:LASTEXITCODE = 0
    try {
        & $scriptPathInspector -ProjectPath $ProjectPath | Out-Host
    } catch {
        Add-ReadinessError "Script path inspection failed: $($_.Exception.Message)"
    }

    if ($LASTEXITCODE -ne 0) {
        Add-ReadinessError "Script path inspection failed."
    }
}

$assetMoveSmoke = Join-Path $repo "tools\run-asset-move-smoke.ps1"
if (Test-Path -LiteralPath $assetMoveSmoke -PathType Leaf) {
    $global:LASTEXITCODE = 0
    try {
        & $assetMoveSmoke -ProjectPath $ProjectPath | Out-Host
    } catch {
        Add-ReadinessError "Asset move smoke failed: $($_.Exception.Message)"
    }

    if ($LASTEXITCODE -ne 0) {
        Add-ReadinessError "Asset move smoke failed."
    }
}

$migrationFixtures = Join-Path $repo "tools\run-migration-fixtures.ps1"
if (Test-Path -LiteralPath $migrationFixtures -PathType Leaf) {
    $global:LASTEXITCODE = 0
    try {
        & $migrationFixtures | Out-Host
    } catch {
        Add-ReadinessError "Migration fixture report failed: $($_.Exception.Message)"
    }

    if ($LASTEXITCODE -ne 0) {
        Add-ReadinessError "Migration fixture report failed."
    }
}

$runtimeBoundarySmoke = Join-Path $repo "tools\run-runtime-boundary-smoke.ps1"
if (Test-Path -LiteralPath $runtimeBoundarySmoke -PathType Leaf) {
    $global:LASTEXITCODE = 0
    try {
        & $runtimeBoundarySmoke | Out-Host
    } catch {
        Add-ReadinessError "Runtime boundary smoke failed: $($_.Exception.Message)"
    }

    if ($LASTEXITCODE -ne 0) {
        Add-ReadinessError "Runtime boundary smoke failed."
    }
}

$rendererBetaSmoke = Join-Path $repo "tools\run-renderer-beta-smoke.ps1"
if (Test-Path -LiteralPath $rendererBetaSmoke -PathType Leaf) {
    $global:LASTEXITCODE = 0
    try {
        & $rendererBetaSmoke -ProjectPath $ProjectPath | Out-Host
    } catch {
        Add-ReadinessError "Renderer beta smoke failed: $($_.Exception.Message)"
    }

    if ($LASTEXITCODE -ne 0) {
        Add-ReadinessError "Renderer beta smoke failed."
    }
}

$luaBetaSmoke = Join-Path $repo "tools\run-lua-beta-smoke.ps1"
if (Test-Path -LiteralPath $luaBetaSmoke -PathType Leaf) {
    $global:LASTEXITCODE = 0
    try {
        & $luaBetaSmoke | Out-Host
    } catch {
        Add-ReadinessError "Lua beta smoke failed: $($_.Exception.Message)"
    }

    if ($LASTEXITCODE -ne 0) {
        Add-ReadinessError "Lua beta smoke failed."
    }
}

$onboardingTemplateSmoke = Join-Path $repo "tools\run-onboarding-template-smoke.ps1"
if (Test-Path -LiteralPath $onboardingTemplateSmoke -PathType Leaf) {
    $global:LASTEXITCODE = 0
    try {
        & $onboardingTemplateSmoke | Out-Host
    } catch {
        Add-ReadinessError "Onboarding template smoke failed: $($_.Exception.Message)"
    }

    if ($LASTEXITCODE -ne 0) {
        Add-ReadinessError "Onboarding template smoke failed."
    }
}

$performanceBetaSmoke = Join-Path $repo "tools\run-performance-beta-smoke.ps1"
if (Test-Path -LiteralPath $performanceBetaSmoke -PathType Leaf) {
    $global:LASTEXITCODE = 0
    try {
        & $performanceBetaSmoke | Out-Host
    } catch {
        Add-ReadinessError "Performance beta smoke failed: $($_.Exception.Message)"
    }

    if ($LASTEXITCODE -ne 0) {
        Add-ReadinessError "Performance beta smoke failed."
    }
}

$sampleTemplateSmoke = Join-Path $repo "tools\run-sample-template-smoke.ps1"
if (Test-Path -LiteralPath $sampleTemplateSmoke -PathType Leaf) {
    $global:LASTEXITCODE = 0
    try {
        & $sampleTemplateSmoke -ProjectPath $ProjectPath | Out-Host
    } catch {
        Add-ReadinessError "Sample/template smoke failed: $($_.Exception.Message)"
    }

    if ($LASTEXITCODE -ne 0) {
        Add-ReadinessError "Sample/template smoke failed."
    }
}

$docsBetaSmoke = Join-Path $repo "tools\run-docs-beta-smoke.ps1"
if (Test-Path -LiteralPath $docsBetaSmoke -PathType Leaf) {
    $global:LASTEXITCODE = 0
    try {
        & $docsBetaSmoke | Out-Host
    } catch {
        Add-ReadinessError "Docs beta smoke failed: $($_.Exception.Message)"
    }

    if ($LASTEXITCODE -ne 0) {
        Add-ReadinessError "Docs beta smoke failed."
    }
}

$betaReleaseOpsSmoke = Join-Path $repo "tools\run-beta-release-ops-smoke.ps1"
if (Test-Path -LiteralPath $betaReleaseOpsSmoke -PathType Leaf) {
    $global:LASTEXITCODE = 0
    try {
        & $betaReleaseOpsSmoke -ProjectPath $ProjectPath | Out-Host
    } catch {
        Add-ReadinessError "Beta release ops smoke failed: $($_.Exception.Message)"
    }

    if ($LASTEXITCODE -ne 0) {
        Add-ReadinessError "Beta release ops smoke failed."
    }
}

$externalBetaSmoke = Join-Path $repo "tools\run-external-beta-smoke.ps1"
if (Test-Path -LiteralPath $externalBetaSmoke -PathType Leaf) {
    $global:LASTEXITCODE = 0
    try {
        & $externalBetaSmoke | Out-Host
    } catch {
        Add-ReadinessError "External beta smoke failed: $($_.Exception.Message)"
    }

    if ($LASTEXITCODE -ne 0) {
        Add-ReadinessError "External beta smoke failed."
    }
}

$manualQaSmoke = Join-Path $repo "tools\run-alpha-manual-qa-smoke.ps1"
if (Test-Path -LiteralPath $manualQaSmoke -PathType Leaf) {
    $global:LASTEXITCODE = 0
    try {
        & $manualQaSmoke | Out-Host
    } catch {
        Add-ReadinessError "Manual alpha QA tooling smoke failed: $($_.Exception.Message)"
    }

    if ($LASTEXITCODE -ne 0) {
        Add-ReadinessError "Manual alpha QA tooling smoke failed."
    }
}

$manualCheckList = Join-Path $repo "tools\list-alpha-manual-checks.ps1"
if (Test-Path -LiteralPath $manualCheckList -PathType Leaf) {
    $global:LASTEXITCODE = 0
    try {
        & $manualCheckList | Out-Host
    } catch {
        Add-ReadinessError "Manual alpha check listing failed: $($_.Exception.Message)"
    }

    if ($LASTEXITCODE -ne 0) {
        Add-ReadinessError "Manual alpha check listing failed."
    }
}

$manualChecklist = Join-Path $repo "tools\write-alpha-manual-checklist.ps1"
if (Test-Path -LiteralPath $manualChecklist -PathType Leaf) {
    $global:LASTEXITCODE = 0
    try {
        & $manualChecklist | Out-Host
    } catch {
        Add-ReadinessError "Manual alpha checklist generation failed: $($_.Exception.Message)"
    }

    if ($LASTEXITCODE -ne 0) {
        Add-ReadinessError "Manual alpha checklist generation failed."
    }
}

$manualChecklistSmoke = Join-Path $repo "tools\run-alpha-manual-checklist-smoke.ps1"
if (Test-Path -LiteralPath $manualChecklistSmoke -PathType Leaf) {
    $global:LASTEXITCODE = 0
    try {
        & $manualChecklistSmoke | Out-Host
    } catch {
        Add-ReadinessError "Manual alpha checklist smoke failed: $($_.Exception.Message)"
    }

    if ($LASTEXITCODE -ne 0) {
        Add-ReadinessError "Manual alpha checklist smoke failed."
    }
}

$manualQaStatus = Join-Path $repo "tools\show-alpha-manual-qa-status.ps1"
if (Test-Path -LiteralPath $manualQaStatus -PathType Leaf) {
    $global:LASTEXITCODE = 0
    try {
        & $manualQaStatus | Out-Host
    } catch {
        Add-ReadinessError "Manual alpha QA status failed: $($_.Exception.Message)"
    }

    if ($LASTEXITCODE -ne 0) {
        Add-ReadinessError "Manual alpha QA status failed."
    }
}

$manualSessionSmoke = Join-Path $repo "tools\run-alpha-manual-session-smoke.ps1"
if (Test-Path -LiteralPath $manualSessionSmoke -PathType Leaf) {
    $global:LASTEXITCODE = 0
    try {
        & $manualSessionSmoke | Out-Host
    } catch {
        Add-ReadinessError "Manual alpha session smoke failed: $($_.Exception.Message)"
    }

    if ($LASTEXITCODE -ne 0) {
        Add-ReadinessError "Manual alpha session smoke failed."
    }
}

$cleanMachineEvidence = Join-Path $repo "tools\inspect-clean-machine-evidence.ps1"
if (Test-Path -LiteralPath $cleanMachineEvidence -PathType Leaf) {
    $global:LASTEXITCODE = 0
    try {
        & $cleanMachineEvidence | Out-Host
    } catch {
        Add-ReadinessError "Clean-machine evidence inspection failed: $($_.Exception.Message)"
    }

    if ($LASTEXITCODE -ne 0) {
        Add-ReadinessError "Clean-machine evidence inspection failed."
    }
}

$alphaCertificationSmoke = Join-Path $repo "tools\run-alpha-certification-smoke.ps1"
if (Test-Path -LiteralPath $alphaCertificationSmoke -PathType Leaf) {
    $global:LASTEXITCODE = 0
    try {
        & $alphaCertificationSmoke -ProjectPath $ProjectPath | Out-Host
    } catch {
        Add-ReadinessError "Alpha certification smoke failed: $($_.Exception.Message)"
    }

    if ($LASTEXITCODE -ne 0) {
        Add-ReadinessError "Alpha certification smoke failed."
    }
}

$alphaCandidate = Join-Path $repo "tools\alpha-release-candidate.ps1"
if (Test-Path -LiteralPath $alphaCandidate -PathType Leaf) {
    $global:LASTEXITCODE = 0
    try {
        & $alphaCandidate -ProjectPath $ProjectPath | Out-Host
    } catch {
        Add-ReadinessError "Alpha release candidate report failed: $($_.Exception.Message)"
    }

    if ($LASTEXITCODE -ne 0) {
        Add-ReadinessError "Alpha release candidate report failed."
    }
}

$alphaQaRunbook = Join-Path $repo "tools\write-alpha-qa-runbook.ps1"
if (Test-Path -LiteralPath $alphaQaRunbook -PathType Leaf) {
    $global:LASTEXITCODE = 0
    try {
        & $alphaQaRunbook | Out-Host
    } catch {
        Add-ReadinessError "Alpha manual QA runbook generation failed: $($_.Exception.Message)"
    }

    if ($LASTEXITCODE -ne 0) {
        Add-ReadinessError "Alpha manual QA runbook generation failed."
    }
}

$betaRoadmapInput = Join-Path $repo "tools\write-beta-roadmap-input.ps1"
if (Test-Path -LiteralPath $betaRoadmapInput -PathType Leaf) {
    $global:LASTEXITCODE = 0
    try {
        & $betaRoadmapInput | Out-Host
    } catch {
        Add-ReadinessError "Beta roadmap input generation failed: $($_.Exception.Message)"
    }

    if ($LASTEXITCODE -ne 0) {
        Add-ReadinessError "Beta roadmap input generation failed."
    }
}

$roadmapCompletion = Join-Path $repo "tools\audit-roadmap-completion.ps1"
if (Test-Path -LiteralPath $roadmapCompletion -PathType Leaf) {
    $global:LASTEXITCODE = 0
    try {
        & $roadmapCompletion -ThroughMilestone 120 -ProjectPath $ProjectPath | Out-Host
    } catch {
        Add-ReadinessError "Roadmap completion audit failed: $($_.Exception.Message)"
    }

    if ($LASTEXITCODE -ne 0) {
        Add-ReadinessError "Roadmap completion audit failed."
    }
}

$roadmapCloseoutSmoke = Join-Path $repo "tools\run-roadmap-closeout-smoke.ps1"
if (Test-Path -LiteralPath $roadmapCloseoutSmoke -PathType Leaf) {
    $global:LASTEXITCODE = 0
    try {
        & $roadmapCloseoutSmoke | Out-Host
    } catch {
        Add-ReadinessError "Roadmap closeout smoke failed: $($_.Exception.Message)"
    }

    if ($LASTEXITCODE -ne 0) {
        Add-ReadinessError "Roadmap closeout smoke failed."
    }
}

$diagnosticsSmoke = Join-Path $repo "tools\run-diagnostics-smoke.ps1"
if (Test-Path -LiteralPath $diagnosticsSmoke -PathType Leaf) {
    $global:LASTEXITCODE = 0
    try {
        & $diagnosticsSmoke | Out-Host
    } catch {
        Add-ReadinessError "Diagnostic bundle smoke failed: $($_.Exception.Message)"
    }

    if ($LASTEXITCODE -ne 0) {
        Add-ReadinessError "Diagnostic bundle smoke failed."
    }
}

$alphaEvidencePack = Join-Path $repo "tools\write-alpha-evidence-pack.ps1"
if (Test-Path -LiteralPath $alphaEvidencePack -PathType Leaf) {
    $global:LASTEXITCODE = 0
    try {
        & $alphaEvidencePack -ProjectPath $ProjectPath | Out-Host
    } catch {
        Add-ReadinessError "Alpha evidence pack generation failed: $($_.Exception.Message)"
    }

    if ($LASTEXITCODE -ne 0) {
        Add-ReadinessError "Alpha evidence pack generation failed."
    }
}

$gitignorePath = Join-Path $repo ".gitignore"
if (Test-Path -LiteralPath $gitignorePath -PathType Leaf) {
    $gitignore = Get-Content -LiteralPath $gitignorePath -Raw
    foreach ($pattern in @("Build/Intermediate/", "Build/Reports/", "PackagedBuild/", "x64/")) {
        if ($gitignore -notmatch [regex]::Escape($pattern)) {
            Add-ReadinessWarning ".gitignore does not mention '$pattern'."
        }
    }
}

$projectSettingFiles = Get-ChildItem -LiteralPath $repo -Recurse -File -ErrorAction SilentlyContinue |
    Where-Object {
        $_.Extension -in @(".sln", ".vcxproj", ".props") -and
        $_.FullName -notmatch "\\(Build\\Intermediate|x64|PackagedBuild|\.vs|vcpkg_installed|External)\\"
    }
$localPathMatches = $projectSettingFiles | Select-String -Pattern "C:\\Users\\", "C:\\Libraries\\" -SimpleMatch
foreach ($match in $localPathMatches) {
    Add-ReadinessError "Hardcoded local path in '$($match.Path)' line $($match.LineNumber)."
}

foreach ($warning in $warnings) {
    Write-Warning $warning
}

if ($errors.Count -gt 0) {
    foreach ($err in $errors) {
        Write-Error $err -ErrorAction Continue
    }
    Write-Host "Release readiness failed: $($errors.Count) error(s), $($warnings.Count) warning(s)."
    exit 1
}

Write-Host "Release readiness passed for version '$version': $($warnings.Count) warning(s)."
