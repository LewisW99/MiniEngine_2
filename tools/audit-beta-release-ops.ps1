param(
    [string]$ReportPath
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($ReportPath)) {
    $ReportPath = Join-Path $repo "Build\Reports\beta-release-ops-audit.json"
}

$errors = New-Object System.Collections.Generic.List[string]
$warnings = New-Object System.Collections.Generic.List[string]
$passed = New-Object System.Collections.Generic.List[string]

function Add-OpsError {
    param([string]$Message)
    $errors.Add($Message)
}

function Add-OpsWarning {
    param([string]$Message)
    $warnings.Add($Message)
}

function Add-OpsPassed {
    param([string]$Message)
    $passed.Add($Message)
}

function Test-File {
    param([string]$RelativePath, [string]$Description)
    $path = Join-Path $repo $RelativePath
    if (Test-Path -LiteralPath $path -PathType Leaf) {
        Add-OpsPassed $Description
        return $path
    }

    Add-OpsError "Missing ${Description}: $RelativePath"
    return $null
}

$qaWorkflowPath = Test-File ".github\workflows\qa-release.yml" "release QA workflow"
$regressionWorkflowPath = Test-File ".github\workflows\regression-suite.yml" "regression workflow"
Test-File "docs\BETA_RELEASE_OPERATIONS.md" "beta release operations doc" | Out-Null
Test-File "docs\BETA_RELEASE_ARCHIVE.md" "beta release archive doc" | Out-Null
Test-File "docs\INSTALL_AND_UPDATE_FLOW.md" "install and update flow doc" | Out-Null
Test-File "tools\beta-release-candidate.ps1" "beta release candidate command" | Out-Null
Test-File "tools\write-rc-smoke-plan.ps1" "RC smoke plan writer" | Out-Null
Test-File "tools\run-rc-build-project-smoke.ps1" "RC build-project smoke command" | Out-Null
Test-File "tools\write-rc-manual-smoke-evidence-template.ps1" "RC manual smoke evidence template writer" | Out-Null
Test-File "tools\record-rc-manual-smoke.ps1" "RC manual smoke evidence recorder" | Out-Null
Test-File "tools\rc10-candidate.ps1" "RC10 candidate command" | Out-Null
Test-File "tools\write-rc-install-manifest.ps1" "RC install manifest writer" | Out-Null
Test-File "tools\verify-rc-install-update.ps1" "RC install/update verifier" | Out-Null

if ($null -ne $qaWorkflowPath) {
    $qaWorkflow = Get-Content -LiteralPath $qaWorkflowPath -Raw
    foreach ($token in @("windows-latest", "actions/cache", "vcpkg", "qa-release.ps1", "actions/upload-artifact", "Build/Reports")) {
        if ($qaWorkflow -match [regex]::Escape($token)) {
            Add-OpsPassed "release QA workflow contains $token"
        } else {
            Add-OpsError "Release QA workflow is missing '$token'."
        }
    }
}

if ($null -ne $regressionWorkflowPath) {
    $regressionWorkflow = Get-Content -LiteralPath $regressionWorkflowPath -Raw
    if ($regressionWorkflow -match [regex]::Escape("actions/upload-artifact")) {
        Add-OpsPassed "regression workflow uploads reports"
    } else {
        Add-OpsError "Regression workflow does not upload reports."
    }
}

$qaReleasePath = Join-Path $repo "tools\qa-release.ps1"
if (Test-Path -LiteralPath $qaReleasePath -PathType Leaf) {
    $qaRelease = Get-Content -LiteralPath $qaReleasePath -Raw
    foreach ($token in @("package-preflight.ps1", "release-readiness.ps1", "run-docs-beta-smoke.ps1", "run-beta-release-ops-smoke.ps1", "run-external-beta-smoke.ps1")) {
        if ($qaRelease -match [regex]::Escape($token)) {
            Add-OpsPassed "qa-release includes $token"
        } else {
            Add-OpsError "qa-release.ps1 is missing '$token'."
        }
    }
} else {
    Add-OpsError "tools\qa-release.ps1 is missing."
}

if ($warnings.Count -eq 0 -and $errors.Count -eq 0) {
    Add-OpsPassed "beta release operations audit has no warnings"
}

$report = [ordered]@{
    format = "MiniEngineBetaReleaseOpsAudit"
    version = 1
    generatedAtUtc = (Get-Date).ToUniversalTime().ToString("o")
    passed = @($passed.ToArray())
    warnings = @($warnings.ToArray())
    errors = @($errors.ToArray())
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

Write-Host "Beta release ops audit passed: $ReportPath"
