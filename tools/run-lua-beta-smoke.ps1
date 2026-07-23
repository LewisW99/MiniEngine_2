param(
    [string]$WorkRoot
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
$reportsRoot = Join-Path $repo "Build\Reports"
if ([string]::IsNullOrWhiteSpace($WorkRoot)) {
    $WorkRoot = Join-Path $reportsRoot "lua-beta-smoke"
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

$referencePath = Join-Path $WorkRoot "LUA_API_REFERENCE.md"
& (Join-Path $PSScriptRoot "generate-lua-api-reference.ps1") -OutputPath $referencePath

$reference = Get-Content -LiteralPath $referencePath -Raw
foreach ($expected in @("Transform.GetPosition", "Input.Pressed", "Save.WriteSlot", "Scene.LoadByBuildIndex")) {
    if ($reference -notmatch [regex]::Escape($expected)) {
        throw "Generated Lua API reference is missing '$expected'."
    }
}

$auditReport = Join-Path $WorkRoot "lua-beta-ux-audit.json"
& (Join-Path $PSScriptRoot "audit-lua-beta-ux.ps1") -ReportPath $auditReport

[ordered]@{
    format = "MiniEngineLuaBetaSmoke"
    version = 1
    generatedReference = $referencePath
    auditReport = $auditReport
    passed = $true
} | ConvertTo-Json -Depth 12 | Set-Content -LiteralPath (Join-Path $WorkRoot "lua-beta-smoke.json") -Encoding UTF8

Write-Host "Lua beta smoke passed: $WorkRoot"
