param(
    [Parameter(Mandatory = $true)][string]$PackageRoot,
    [string]$EvidenceDirectory = "Build\ExternalEvidence\current"
)

$ErrorActionPreference = "Stop"
$repo = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$evidence = if ([IO.Path]::IsPathRooted($EvidenceDirectory)) {
    [IO.Path]::GetFullPath($EvidenceDirectory)
} else {
    [IO.Path]::GetFullPath((Join-Path $repo $EvidenceDirectory))
}

if (-not (Test-Path -LiteralPath (Join-Path $evidence "evidence.json") -PathType Leaf)) {
    & (Join-Path $PSScriptRoot "new-rc-external-evidence.ps1") -PackageRoot $PackageRoot -OutputDirectory $evidence
}
& (Join-Path $PSScriptRoot "validate-rc-external-evidence.ps1") `
    -EvidenceRoot $evidence `
    -PackageRoot $PackageRoot `
    -ReportPath "Build\Reports\rc-external-evidence-validation.json"

Write-Host ""
Write-Host "Phase 18 preflight is ready. External records remain pending until performed on the required machines."
Write-Host "Use -RequireComplete on validate-rc-external-evidence.ps1 only for the final certification gate."
