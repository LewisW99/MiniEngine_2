param(
    [string]$ProjectPath,
    [string]$ExternalEvidencePath,
    [string]$OutputRoot
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
$reportsRoot = Join-Path $repo "Build\Reports"
if ([string]::IsNullOrWhiteSpace($ProjectPath)) {
    $ProjectPath = Join-Path $repo "Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj"
}
if ([string]::IsNullOrWhiteSpace($ExternalEvidencePath)) {
    $ExternalEvidencePath = Join-Path $reportsRoot "external-beta-evidence.json"
}
if ([string]::IsNullOrWhiteSpace($OutputRoot)) {
    $OutputRoot = Join-Path $reportsRoot "beta-evidence-pack"
}

New-Item -ItemType Directory -Path $OutputRoot -Force | Out-Null

$candidatePath = Join-Path $OutputRoot "beta-release-candidate.json"
& (Join-Path $PSScriptRoot "beta-release-candidate.ps1") `
    -ProjectPath $ProjectPath `
    -ExternalEvidencePath $ExternalEvidencePath `
    -ReportPath $candidatePath | Out-Host

$copied = New-Object System.Collections.Generic.List[object]
foreach ($item in @(
    @{ path = $candidatePath; label = "beta release candidate" },
    @{ path = $ExternalEvidencePath; label = "external beta evidence" },
    @{ path = Join-Path $reportsRoot "performance-baseline.json"; label = "performance baseline" },
    @{ path = Join-Path $reportsRoot "runtime-metrics-summary.json"; label = "runtime metrics summary" },
    @{ path = Join-Path $reportsRoot "sample-template-smoke\sample-beta-audit.json"; label = "sample beta audit" },
    @{ path = Join-Path $reportsRoot "performance-beta-smoke\performance-regression-report.json"; label = "performance regression report" },
    @{ path = Join-Path $reportsRoot "diagnostics-smoke\diagnostics-smoke.json"; label = "diagnostics smoke" }
)) {
    if (Test-Path -LiteralPath $item.path -PathType Leaf) {
        $destination = Join-Path $OutputRoot ([System.IO.Path]::GetFileName($item.path))
        if ([System.IO.Path]::GetFullPath($item.path) -ne [System.IO.Path]::GetFullPath($destination)) {
            Copy-Item -LiteralPath $item.path -Destination $destination -Force
        }
        $copied.Add([ordered]@{
            label = $item.label
            source = $item.path
            copiedTo = $destination
        })
    }
}

$manifestPath = Join-Path $OutputRoot "beta-evidence-pack-manifest.json"
$manifest = [ordered]@{
    format = "MiniEngineBetaEvidencePack"
    version = 1
    generatedAtUtc = (Get-Date).ToUniversalTime().ToString("o")
    projectPath = $ProjectPath
    outputRoot = $OutputRoot
    copied = @($copied.ToArray())
}
$manifest | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $manifestPath -Encoding UTF8

Write-Host "Beta evidence pack written: $OutputRoot"
Write-Host "Manifest: $manifestPath"
