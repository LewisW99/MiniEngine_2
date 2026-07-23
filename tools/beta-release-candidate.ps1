param(
    [string]$ProjectPath,
    [string]$ReportPath,
    [string]$ExternalEvidencePath,
    [switch]$RequireExternal
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($ProjectPath)) {
    $ProjectPath = Join-Path $repo "Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj"
}
if ([string]::IsNullOrWhiteSpace($ReportPath)) {
    $ReportPath = Join-Path $repo "Build\Reports\beta-release-candidate.json"
}
if ([string]::IsNullOrWhiteSpace($ExternalEvidencePath)) {
    $ExternalEvidencePath = Join-Path $repo "Build\Reports\external-beta-evidence.json"
}

$blockers = New-Object System.Collections.Generic.List[string]
$warnings = New-Object System.Collections.Generic.List[string]
$passed = New-Object System.Collections.Generic.List[string]

function Add-CandidateBlocker {
    param([string]$Message)
    $blockers.Add($Message)
}

function Add-CandidateWarning {
    param([string]$Message)
    $warnings.Add($Message)
}

function Add-CandidatePassed {
    param([string]$Message)
    $passed.Add($Message)
}

function Test-RequiredFile {
    param([string]$RelativePath, [string]$Description)
    $path = Join-Path $repo $RelativePath
    if (Test-Path -LiteralPath $path -PathType Leaf) {
        Add-CandidatePassed $Description
    } else {
        Add-CandidateBlocker "Missing ${Description}: $RelativePath"
    }
}

$versionPath = Join-Path $repo "VERSION"
$version = ""
if (Test-Path -LiteralPath $versionPath -PathType Leaf) {
    $version = (Get-Content -LiteralPath $versionPath -Raw).Trim()
    Add-CandidatePassed "VERSION file"
} else {
    Add-CandidateBlocker "VERSION file is missing."
}

$versionHeaderPath = Join-Path $repo "Engine\Version.h"
if (Test-Path -LiteralPath $versionHeaderPath -PathType Leaf) {
    $versionHeader = Get-Content -LiteralPath $versionHeaderPath -Raw
    $match = [regex]::Match($versionHeader, 'Version\s*=\s*"([^"]+)"')
    if ($match.Success -and $match.Groups[1].Value -eq $version) {
        Add-CandidatePassed "Engine version header matches VERSION"
    } else {
        Add-CandidateBlocker "Engine\Version.h does not match VERSION '$version'."
    }
} else {
    Add-CandidateBlocker "Engine\Version.h is missing."
}

if (Test-Path -LiteralPath $ProjectPath -PathType Leaf) {
    $project = Get-Content -LiteralPath $ProjectPath -Raw | ConvertFrom-Json
    if ([string]$project.engineVersion -eq $version) {
        Add-CandidatePassed "sample project engineVersion matches VERSION"
    } else {
        Add-CandidateBlocker "Sample project engineVersion '$($project.engineVersion)' does not match VERSION '$version'."
    }
} else {
    Add-CandidateBlocker "Sample project is missing: $ProjectPath"
}

$changelogPath = Join-Path $repo "CHANGELOG.md"
if (Test-Path -LiteralPath $changelogPath -PathType Leaf) {
    $changelog = Get-Content -LiteralPath $changelogPath -Raw
    if ($version -ne "" -and $changelog -match [regex]::Escape($version)) {
        Add-CandidatePassed "CHANGELOG mentions current version"
    } else {
        Add-CandidateWarning "CHANGELOG.md does not mention VERSION '$version'."
    }
} else {
    Add-CandidateBlocker "CHANGELOG.md is missing."
}

foreach ($file in @(
    @{ path = "docs\BETA_TUTORIAL_INDEX.md"; description = "beta tutorial index" },
    @{ path = "docs\BETA_RELEASE_OPERATIONS.md"; description = "beta release operations doc" },
    @{ path = "docs\BETA_RELEASE_ARCHIVE.md"; description = "beta release archive doc" },
    @{ path = "docs\INSTALL_AND_UPDATE_FLOW.md"; description = "install and update flow doc" },
    @{ path = "docs\RC_ROADMAP.md"; description = "RC roadmap doc" },
    @{ path = "docs\RC_MANUAL_QA.md"; description = "RC manual QA doc" },
    @{ path = "docs\BETA_TESTER_GUIDE.md"; description = "beta tester guide" },
    @{ path = "docs\EXTERNAL_BETA_TESTING.md"; description = "external beta testing doc" },
    @{ path = "docs\BETA_RELEASE_NOTES_TEMPLATE.md"; description = "beta release notes template" },
    @{ path = "tools\audit-docs-beta.ps1"; description = "beta docs audit" },
    @{ path = "tools\audit-beta-release-ops.ps1"; description = "beta release ops audit" },
    @{ path = "tools\inspect-external-beta-evidence.ps1"; description = "external beta evidence inspector" },
    @{ path = "tools\write-rc-smoke-plan.ps1"; description = "RC smoke plan writer" },
    @{ path = "tools\run-rc-build-project-smoke.ps1"; description = "RC build-project smoke command" },
    @{ path = "tools\write-rc-manual-smoke-evidence-template.ps1"; description = "RC manual smoke evidence template writer" },
    @{ path = "tools\record-rc-manual-smoke.ps1"; description = "RC manual smoke evidence recorder" },
    @{ path = "tools\rc10-candidate.ps1"; description = "RC10 candidate command" },
    @{ path = "tools\write-rc-install-manifest.ps1"; description = "RC install manifest writer" },
    @{ path = "tools\verify-rc-install-update.ps1"; description = "RC install/update verifier" }
)) {
    Test-RequiredFile $file.path $file.description
}

$opsAuditPath = Join-Path (Split-Path -Parent $ReportPath) "beta-release-ops-audit.json"
try {
    & (Join-Path $PSScriptRoot "audit-beta-release-ops.ps1") -ReportPath $opsAuditPath | Out-Host
    Add-CandidatePassed "beta release operations audit"
} catch {
    Add-CandidateBlocker "Beta release operations audit failed: $($_.Exception.Message)"
}

$externalEvidenceComplete = $false
if (Test-Path -LiteralPath $ExternalEvidencePath -PathType Leaf) {
    $externalReportPath = Join-Path (Split-Path -Parent $ReportPath) "external-beta-evidence-inspection.json"
    $global:LASTEXITCODE = 0
    try {
        & (Join-Path $PSScriptRoot "inspect-external-beta-evidence.ps1") `
            -EvidencePath $ExternalEvidencePath `
            -ReportPath $externalReportPath `
            -RequireComplete:$RequireExternal | Out-Host
        $externalReport = Get-Content -LiteralPath $externalReportPath -Raw | ConvertFrom-Json
        $externalEvidenceComplete = [bool]$externalReport.complete
        if ($externalEvidenceComplete) {
            Add-CandidatePassed "external beta evidence complete"
        } else {
            Add-CandidateWarning "External beta evidence exists but is incomplete."
        }
    } catch {
        Add-CandidateBlocker "External beta evidence inspection failed: $($_.Exception.Message)"
    }
} elseif ($RequireExternal) {
    Add-CandidateBlocker "External beta evidence is required but missing: $ExternalEvidencePath"
} else {
    Add-CandidateWarning "External beta evidence is not present yet: $ExternalEvidencePath"
}

$betaReady = $blockers.Count -eq 0 -and (-not $RequireExternal -or $externalEvidenceComplete)
$report = [ordered]@{
    format = "MiniEngineBetaReleaseCandidate"
    version = 1
    generatedAtUtc = (Get-Date).ToUniversalTime().ToString("o")
    candidateVersion = $version
    betaReady = $betaReady
    requireExternal = [bool]$RequireExternal
    externalEvidenceComplete = $externalEvidenceComplete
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
        Write-Error $blocker
    }
    exit 1
}

Write-Host "Beta release candidate ready: $betaReady"
Write-Host "Report: $ReportPath"
