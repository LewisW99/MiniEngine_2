param(
    [string]$WorkRoot,
    [string]$ProjectPath
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
$reportsRoot = Join-Path $repo "Build\Reports"
if ([string]::IsNullOrWhiteSpace($WorkRoot)) {
    $WorkRoot = Join-Path $reportsRoot "renderer-beta-smoke"
}
if ([string]::IsNullOrWhiteSpace($ProjectPath)) {
    $ProjectPath = Join-Path $repo "Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj"
}

function Assert-PathInside {
    param([string]$Path, [string]$Root)
    $pathFull = [System.IO.Path]::GetFullPath($Path)
    $rootFull = [System.IO.Path]::GetFullPath($Root)
    if (-not $pathFull.StartsWith($rootFull, [System.StringComparison]::OrdinalIgnoreCase)) {
        throw "Refusing to use path outside expected root. Path: $pathFull Root: $rootFull"
    }
}

Assert-PathInside $WorkRoot $reportsRoot
if (Test-Path -LiteralPath $WorkRoot) {
    Remove-Item -LiteralPath $WorkRoot -Recurse -Force
}
New-Item -ItemType Directory -Path $WorkRoot -Force | Out-Null

$auditReport = Join-Path $WorkRoot "renderer-beta-audit.json"
& (Join-Path $PSScriptRoot "audit-renderer-beta.ps1") -ProjectPath $ProjectPath -ReportPath $auditReport

$audit = Get-Content -LiteralPath $auditReport -Raw | ConvertFrom-Json
if (-not [bool]$audit.passed) {
    throw "Renderer beta audit did not pass."
}

[ordered]@{
    format = "MiniEngineRendererBetaSmoke"
    version = 1
    projectPath = $ProjectPath
    auditReport = $auditReport
    passed = $true
} | ConvertTo-Json -Depth 12 | Set-Content -LiteralPath (Join-Path $WorkRoot "renderer-beta-smoke.json") -Encoding UTF8

Write-Host "Renderer beta smoke passed: $WorkRoot"
