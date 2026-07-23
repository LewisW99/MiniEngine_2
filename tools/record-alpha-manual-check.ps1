param(
    [Parameter(Mandatory = $true)]
    [string]$CheckId,
    [switch]$Passed,
    [switch]$Failed,
    [Parameter(Mandatory = $true)]
    [string]$Notes,
    [string]$Tester,
    [string]$Machine,
    [string]$Build,
    [string]$ManualReportPath,
    [string]$SessionPath,
    [string]$StatusReportPath,
    [string]$StatusMarkdownPath,
    [switch]$CreateIfMissing,
    [switch]$AllowEmptyNotes
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($ManualReportPath)) {
    $ManualReportPath = Join-Path $repo "Build\Reports\alpha-manual-qa.json"
}
if ([string]::IsNullOrWhiteSpace($SessionPath)) {
    $SessionPath = Join-Path $repo "Build\Reports\alpha-manual-qa-session.json"
}

if ($Passed -and $Failed) {
    throw "Use either -Passed or -Failed, not both."
}
if (-not $Passed -and -not $Failed) {
    throw "Specify -Passed or -Failed."
}
if (-not $AllowEmptyNotes -and [string]::IsNullOrWhiteSpace($Notes)) {
    throw "Manual QA records require useful notes. Pass -AllowEmptyNotes only for tooling smoke."
}

if (Test-Path -LiteralPath $SessionPath -PathType Leaf) {
    $session = Get-Content -LiteralPath $SessionPath -Raw | ConvertFrom-Json
    if ($session.format -eq "MiniEngineAlphaManualQASession") {
        if ([string]::IsNullOrWhiteSpace($Tester)) {
            $Tester = [string]$session.tester
        }
        if ([string]::IsNullOrWhiteSpace($Machine)) {
            $Machine = [string]$session.machine
        }
        if ([string]::IsNullOrWhiteSpace($Build)) {
            $Build = [string]$session.build
        }
        if (-not [string]::IsNullOrWhiteSpace([string]$session.manualEvidencePath) -and -not $PSBoundParameters.ContainsKey("ManualReportPath")) {
            $ManualReportPath = [string]$session.manualEvidencePath
        }
    }
}

$commandArgs = @{
    ManualReportPath = $ManualReportPath
    CheckId = $CheckId
    Notes = $Notes
}
if (-not [string]::IsNullOrWhiteSpace($Tester)) {
    $commandArgs["Tester"] = $Tester
}
if (-not [string]::IsNullOrWhiteSpace($Machine)) {
    $commandArgs["Machine"] = $Machine
}
if (-not [string]::IsNullOrWhiteSpace($Build)) {
    $commandArgs["Build"] = $Build
}
if ($CreateIfMissing) {
    $commandArgs["CreateIfMissing"] = $true
}
if ($Passed) {
    $commandArgs["Passed"] = $true
} else {
    $commandArgs["Failed"] = $true
}

& (Join-Path $PSScriptRoot "update-alpha-manual-qa.ps1") @commandArgs

$statusArgs = @{
    ManualReportPath = $ManualReportPath
}
if (-not [string]::IsNullOrWhiteSpace($StatusReportPath)) {
    $statusArgs["ReportPath"] = $StatusReportPath
}
if (-not [string]::IsNullOrWhiteSpace($StatusMarkdownPath)) {
    $statusArgs["MarkdownPath"] = $StatusMarkdownPath
}

& (Join-Path $PSScriptRoot "show-alpha-manual-qa-status.ps1") @statusArgs | Out-Host
