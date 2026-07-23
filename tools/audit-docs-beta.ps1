param(
    [string]$ReportPath
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($ReportPath)) {
    $ReportPath = Join-Path $repo "Build\Reports\beta-docs-audit.json"
}

$errors = New-Object System.Collections.Generic.List[string]
$warnings = New-Object System.Collections.Generic.List[string]
$passed = New-Object System.Collections.Generic.List[string]

function Add-DocsError {
    param([string]$Message)
    $errors.Add($Message)
}

function Add-DocsWarning {
    param([string]$Message)
    $warnings.Add($Message)
}

function Add-DocsPassed {
    param([string]$Message)
    $passed.Add($Message)
}

function Test-Doc {
    param([string]$RelativePath, [string[]]$RequiredText)

    $path = Join-Path $repo $RelativePath
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) {
        Add-DocsError "Missing beta documentation page: $RelativePath"
        return
    }

    $content = Get-Content -LiteralPath $path -Raw
    foreach ($token in $RequiredText) {
        if ($content -notmatch [regex]::Escape($token)) {
            Add-DocsError "$RelativePath is missing required text '$token'."
        }
    }

    if ($content.Length -lt 300) {
        Add-DocsWarning "$RelativePath is very short; tutorial depth may be thin."
    }

    Add-DocsPassed $RelativePath
}

$requiredDocs = @(
    @{ path = "docs\BETA_TUTORIAL_INDEX.md"; tokens = @("Start Here", "Troubleshooting", "Evidence") },
    @{ path = "docs\BUILD_FROM_SOURCE.md"; tokens = @("Visual Studio 2026", "vcpkg install", "first launch") },
    @{ path = "docs\RUN_BINARY_RELEASE.md"; tokens = @("release archive", "collect-diagnostics.ps1", "runtime_metrics.json") },
    @{ path = "docs\INSTALL_AND_UPDATE_FLOW.md"; tokens = @("install_manifest.json", "verify-rc-install-update.ps1", "side-by-side") },
    @{ path = "docs\TUTORIAL_CREATE_PROJECT.md"; tokens = @("Create", "validate-project-data.ps1", "inspect-script-paths.ps1") },
    @{ path = "docs\TUTORIAL_IMPORT_ASSETS.md"; tokens = @("Assets/Models", "Assets/Scripts", "audit-assets.ps1") },
    @{ path = "docs\TUTORIAL_LUA_INTERACTABLE.md"; tokens = @("Input.Pressed", "Save.WriteSlot", "Audio.Play") },
    @{ path = "docs\TUTORIAL_PACKAGE_DEVELOPMENT.md"; tokens = @("Development", "runtime_metrics.json", "package-clean-machine-audit.ps1") },
    @{ path = "docs\TUTORIAL_PACKAGE_RELEASE.md"; tokens = @("Release", "RequireReleaseStripped", "Evidence") },
    @{ path = "docs\TROUBLESHOOTING.md"; tokens = @("Symptoms", "Quick fix", "write-onboarding-status.ps1") },
    @{ path = "docs\TROUBLESHOOTING_SCRIPT_ERRORS.md"; tokens = @("Script Errors", "inspect-script-paths.ps1", "generate-lua-api-reference.ps1") },
    @{ path = "docs\TROUBLESHOOTING_MISSING_SCRIPTS.md"; tokens = @("Script not found", "Assets/Scripts", "inspect-script-paths.ps1") },
    @{ path = "docs\TROUBLESHOOTING_MISSING_ASSETS.md"; tokens = @("reimport-assets.ps1", "repair-asset-references.ps1", "audit-assets.ps1") },
    @{ path = "docs\TROUBLESHOOTING_PACKAGE_STARTUP.md"; tokens = @("runtime_manifest.json", "diagnostic_events.jsonl", "collect-diagnostics.ps1") },
    @{ path = "docs\TROUBLESHOOTING_MACHINE_TUNING.md"; tokens = @("engine.cfg", "write-machine-tuning-plan.ps1", "inspect-engine-config.ps1") },
    @{ path = "docs\REACTIVE_ONBOARDING.md"; tokens = @("write-onboarding-status.ps1", "Config/onboarding.json", "Build/Reports/onboarding-status.json") },
    @{ path = "docs\TEMPLATE_AUTHORING.md"; tokens = @("template.json", "targetPath", "validate-project-templates.ps1") },
    @{ path = "docs\BETA_RELEASE_NOTES_TEMPLATE.md"; tokens = @("Known Limitations", "Required Tester Checks", "Reports To Attach") }
)

foreach ($doc in $requiredDocs) {
    Test-Doc $doc.path $doc.tokens
}

$report = [ordered]@{
    format = "MiniEngineBetaDocsAudit"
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

Write-Host "Beta docs audit passed: $ReportPath"
