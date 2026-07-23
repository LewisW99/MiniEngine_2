param(
    [string]$ProjectPath,
    [string]$ManualReportPath,
    [string]$CandidateReportPath,
    [string]$ReportPath,
    [string]$MarkdownPath
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($ProjectPath)) {
    $ProjectPath = Join-Path $repo "Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj"
}
if ([string]::IsNullOrWhiteSpace($ManualReportPath)) {
    $ManualReportPath = Join-Path $repo "Build\Reports\alpha-manual-qa.json"
}
if ([string]::IsNullOrWhiteSpace($CandidateReportPath)) {
    $CandidateReportPath = Join-Path $repo "Build\Reports\alpha-release-candidate.json"
}
if ([string]::IsNullOrWhiteSpace($ReportPath)) {
    $ReportPath = Join-Path $repo "Build\Reports\alpha-evidence-summary.json"
}
if ([string]::IsNullOrWhiteSpace($MarkdownPath)) {
    $MarkdownPath = Join-Path $repo "Build\Reports\alpha-evidence-summary.md"
}

function Read-JsonFile {
    param([string]$Path)
    return Get-Content -LiteralPath $Path -Raw | ConvertFrom-Json
}

function Add-Line {
    param([System.Collections.Generic.List[string]]$Lines, [string]$Line)
    $Lines.Add($Line)
}

if (-not (Test-Path -LiteralPath $CandidateReportPath -PathType Leaf)) {
    & (Join-Path $PSScriptRoot "alpha-release-candidate.ps1") `
        -ProjectPath $ProjectPath `
        -ReportPath $CandidateReportPath `
        -ManualReportPath $ManualReportPath | Out-Host
}

$candidate = Read-JsonFile $CandidateReportPath
$manualChecks = @()
$manualEvidenceExists = Test-Path -LiteralPath $ManualReportPath -PathType Leaf
if ($manualEvidenceExists) {
    try {
        $manualEvidence = Read-JsonFile $ManualReportPath
        foreach ($check in @($manualEvidence.checks)) {
            $manualChecks += [pscustomobject]@{
                id = [string]$check.id
                passed = [bool]$check.passed
                notes = [string]$check.notes
                checkedAt = [string]$check.checkedAt
            }
        }
    } catch {
        $manualChecks += [pscustomobject]@{
            id = "manual_evidence_read_error"
            passed = $false
            notes = $_.Exception.Message
            checkedAt = ""
        }
    }
}

$blockers = @($candidate.blockers)
$nextActions = New-Object System.Collections.Generic.List[string]
if (-not [bool]$candidate.publicAlphaReady) {
    if ($blockers.Count -gt 0) {
        foreach ($blocker in $blockers) {
            $nextActions.Add([string]$blocker)
        }
    } else {
        $nextActions.Add("Run strict alpha certification with tools/alpha-release-candidate.ps1 -RequireManual.")
    }
}
if (-not $manualEvidenceExists) {
    $nextActions.Add("Create and record real manual evidence with tools/update-alpha-manual-qa.ps1.")
}

$summary = [ordered]@{
    format = "MiniEngineAlphaEvidenceSummary"
    version = 1
    generatedAt = (Get-Date).ToString("s")
    projectPath = $ProjectPath
    candidateReportPath = $CandidateReportPath
    manualEvidencePath = $ManualReportPath
    manualEvidenceExists = $manualEvidenceExists
    publicAlphaReady = [bool]$candidate.publicAlphaReady
    automatedPercent = [double]$candidate.automatedPercent
    manualEvidencePercent = [double]$candidate.manualEvidencePercent
    evidenceBackedPercent = [double]$candidate.evidenceBackedPercent
    publicAlphaEstimatePercent = [double]$candidate.publicAlphaEstimatePercent
    manualPassed = [int]$candidate.manualPassed
    manualTotal = [int]$candidate.manualTotal
    blockers = @($candidate.blockers)
    warnings = @($candidate.warnings)
    nextActions = @($nextActions)
    manualChecks = @($manualChecks)
}

$reportRoot = Split-Path -Parent $ReportPath
if (-not [string]::IsNullOrWhiteSpace($reportRoot)) {
    New-Item -ItemType Directory -Path $reportRoot -Force | Out-Null
}
$summary | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $ReportPath -Encoding UTF8

$markdownRoot = Split-Path -Parent $MarkdownPath
if (-not [string]::IsNullOrWhiteSpace($markdownRoot)) {
    New-Item -ItemType Directory -Path $markdownRoot -Force | Out-Null
}

$lines = New-Object System.Collections.Generic.List[string]
Add-Line $lines "# MiniEngine Alpha Evidence Summary"
Add-Line $lines ""
Add-Line $lines "- Generated: $($summary.generatedAt)"
Add-Line $lines "- Public alpha ready: $($summary.publicAlphaReady)"
Add-Line $lines "- Automated readiness: $($summary.automatedPercent)%"
Add-Line $lines "- Manual evidence: $($summary.manualPassed)/$($summary.manualTotal) checks ($($summary.manualEvidencePercent)%)"
Add-Line $lines "- Evidence-backed coverage: $($summary.evidenceBackedPercent)%"
Add-Line $lines "- Practical estimate: $($summary.publicAlphaEstimatePercent)%"
Add-Line $lines ""
Add-Line $lines "## Blockers"
if ($blockers.Count -eq 0) {
    Add-Line $lines "- None."
} else {
    foreach ($blocker in $blockers) {
        Add-Line $lines "- $blocker"
    }
}
Add-Line $lines ""
Add-Line $lines "## Next Actions"
if ($nextActions.Count -eq 0) {
    Add-Line $lines "- Ready for release-manager review."
} else {
    foreach ($action in $nextActions) {
        Add-Line $lines "- $action"
    }
}

$lines | Set-Content -LiteralPath $MarkdownPath -Encoding UTF8

Write-Host "Alpha evidence summary written: $ReportPath"
Write-Host "Alpha evidence summary markdown written: $MarkdownPath"
