param(
    [string]$ProjectPath,
    [string]$ManualReportPath,
    [string]$OutputRoot
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($ProjectPath)) {
    $ProjectPath = Join-Path $repo "Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj"
}
if ([string]::IsNullOrWhiteSpace($ManualReportPath)) {
    $ManualReportPath = Join-Path $repo "Build\Reports\alpha-manual-qa.json"
}
if ([string]::IsNullOrWhiteSpace($OutputRoot)) {
    $OutputRoot = Join-Path $repo "Build\Reports\alpha-evidence-pack"
}

function Assert-PathInside {
    param([string]$Path, [string]$Root)
    $pathFull = [System.IO.Path]::GetFullPath($Path)
    $rootFull = [System.IO.Path]::GetFullPath($Root)
    if (-not $pathFull.StartsWith($rootFull, [System.StringComparison]::OrdinalIgnoreCase)) {
        throw "Refusing to use path outside expected root. Path: $pathFull Root: $rootFull"
    }
}

function Copy-ReportIfPresent {
    param(
        [string]$SourcePath,
        [string]$Label,
        [string]$DestinationRoot
    )

    $exists = Test-Path -LiteralPath $SourcePath -PathType Leaf
    $destinationPath = ""
    if ($exists) {
        $safeName = ($Label -replace '[^A-Za-z0-9_.-]', '_')
        $extension = [System.IO.Path]::GetExtension($SourcePath)
        if ([string]::IsNullOrWhiteSpace($extension)) {
            $extension = ".txt"
        }
        $destinationPath = Join-Path $DestinationRoot "$safeName$extension"
        Copy-Item -LiteralPath $SourcePath -Destination $destinationPath -Force
    }

    return [pscustomobject]@{
        label = $Label
        sourcePath = $SourcePath
        archivedPath = $destinationPath
        exists = $exists
    }
}

$reportsRoot = Join-Path $repo "Build\Reports"
Assert-PathInside $OutputRoot $reportsRoot

New-Item -ItemType Directory -Path $OutputRoot -Force | Out-Null
$archiveRoot = Join-Path $OutputRoot "Reports"
New-Item -ItemType Directory -Path $archiveRoot -Force | Out-Null

$manualInspectionPath = Join-Path $reportsRoot "alpha-manual-qa-inspection.json"
if (Test-Path -LiteralPath $ManualReportPath -PathType Leaf) {
    & (Join-Path $PSScriptRoot "inspect-alpha-manual-qa.ps1") `
        -ManualReportPath $ManualReportPath `
        -ReportPath $manualInspectionPath | Out-Host
}

$summaryJson = Join-Path $OutputRoot "alpha-evidence-summary.json"
$summaryMarkdown = Join-Path $OutputRoot "alpha-evidence-summary.md"
& (Join-Path $PSScriptRoot "summarize-alpha-evidence.ps1") `
    -ProjectPath $ProjectPath `
    -ManualReportPath $ManualReportPath `
    -ReportPath $summaryJson `
    -MarkdownPath $summaryMarkdown | Out-Host

$candidateReport = Join-Path $reportsRoot "alpha-release-candidate.json"
$sourceReports = @(
    @{ path = Join-Path $reportsRoot "alpha-readiness.json"; label = "alpha-readiness" },
    @{ path = $candidateReport; label = "alpha-release-candidate" },
    @{ path = $summaryJson; label = "alpha-evidence-summary" },
    @{ path = $summaryMarkdown; label = "alpha-evidence-summary-markdown" },
    @{ path = $ManualReportPath; label = "alpha-manual-qa" },
    @{ path = $manualInspectionPath; label = "alpha-manual-qa-inspection" },
    @{ path = Join-Path $reportsRoot "alpha-manual-checks.json"; label = "alpha-manual-checks" },
    @{ path = Join-Path $reportsRoot "alpha-manual-checklist.md"; label = "alpha-manual-checklist" },
    @{ path = Join-Path $reportsRoot "alpha-manual-checklist-smoke\alpha-manual-checklist-smoke.json"; label = "alpha-manual-checklist-smoke" },
    @{ path = Join-Path $reportsRoot "alpha-manual-qa-session.json"; label = "alpha-manual-qa-session" },
    @{ path = Join-Path $reportsRoot "alpha-manual-qa-status.json"; label = "alpha-manual-qa-status" },
    @{ path = Join-Path $reportsRoot "alpha-manual-qa-status.md"; label = "alpha-manual-qa-status-markdown" },
    @{ path = Join-Path $reportsRoot "alpha-manual-qa-runbook.md"; label = "alpha-manual-qa-runbook" },
    @{ path = Join-Path $reportsRoot "alpha-manual-session-smoke\alpha-manual-session-smoke.json"; label = "alpha-manual-session-smoke" },
    @{ path = Join-Path $reportsRoot "roadmap-completion.json"; label = "roadmap-completion" },
    @{ path = Join-Path $reportsRoot "beta-roadmap-input.json"; label = "beta-roadmap-input" },
    @{ path = Join-Path $reportsRoot "beta-roadmap-input.md"; label = "beta-roadmap-input-markdown" },
    @{ path = Join-Path $reportsRoot "roadmap-closeout-smoke\roadmap-closeout-smoke.json"; label = "roadmap-closeout-smoke" },
    @{ path = Join-Path $reportsRoot "alpha-evidence-freeze.json"; label = "alpha-evidence-freeze" },
    @{ path = Join-Path $reportsRoot "diagnostics\alpha-freeze\diagnostic-bundle.json"; label = "alpha-freeze-diagnostic-bundle" },
    @{ path = Join-Path $reportsRoot "diagnostics-smoke\diagnostics-smoke.json"; label = "diagnostics-smoke" },
    @{ path = Join-Path $reportsRoot "clean-machine-evidence.json"; label = "clean-machine-evidence" },
    @{ path = Join-Path $reportsRoot "regression-suite.json"; label = "regression-suite" },
    @{ path = Join-Path $reportsRoot "performance-baseline.json"; label = "performance-baseline" },
    @{ path = Join-Path $reportsRoot "machine-tuning-plan.json"; label = "machine-tuning-plan" },
    @{ path = Join-Path $reportsRoot "script-paths.json"; label = "script-paths" },
    @{ path = Join-Path $reportsRoot "asset-move-smoke\asset-move-smoke.json"; label = "asset-move-smoke" },
    @{ path = Join-Path $reportsRoot "alpha-manual-qa-smoke\alpha-manual-qa-smoke.json"; label = "alpha-manual-qa-smoke" },
    @{ path = Join-Path $reportsRoot "alpha-certification-smoke\alpha-certification-smoke.json"; label = "alpha-certification-smoke" }
)

$archivedReports = New-Object System.Collections.Generic.List[object]
foreach ($report in $sourceReports) {
    $archivedReports.Add((Copy-ReportIfPresent -SourcePath $report.path -Label $report.label -DestinationRoot $archiveRoot))
}

$candidate = $null
if (Test-Path -LiteralPath $candidateReport -PathType Leaf) {
    $candidate = Get-Content -LiteralPath $candidateReport -Raw | ConvertFrom-Json
}
$publicAlphaReady = $false
if ($null -ne $candidate) {
    $publicAlphaReady = [bool]$candidate.publicAlphaReady
}

$manifestPath = Join-Path $OutputRoot "alpha-evidence-pack-manifest.json"
$manifest = [ordered]@{
    format = "MiniEngineAlphaEvidencePack"
    version = 1
    generatedAt = (Get-Date).ToString("s")
    projectPath = $ProjectPath
    outputRoot = $OutputRoot
    publicAlphaReady = $publicAlphaReady
    manualEvidencePath = $ManualReportPath
    archivedReports = @($archivedReports.ToArray())
}
$manifest | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $manifestPath -Encoding UTF8

Write-Host "Alpha evidence pack written: $OutputRoot"
Write-Host "Alpha evidence pack manifest: $manifestPath"
