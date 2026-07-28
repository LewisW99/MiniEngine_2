param(
    [ValidateSet("Debug", "Release")][string]$Configuration = "Release",
    [Parameter(Mandatory = $true)][string]$BuildId,
    [string]$OutputRoot
)

$ErrorActionPreference = "Stop"
$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
$buildRoot = Join-Path $repo "x64\$Configuration"
if ([string]::IsNullOrWhiteSpace($OutputRoot)) { $OutputRoot = Join-Path $repo "Build\Symbols" }
$destination = Join-Path $OutputRoot $BuildId
New-Item -ItemType Directory -Path $destination -Force | Out-Null
$symbols = @(Get-ChildItem -LiteralPath $buildRoot -Recurse -File -Filter *.pdb)
if ($symbols.Count -eq 0) { throw "No PDB files found in $buildRoot" }
foreach ($symbol in $symbols) {
    Copy-Item -LiteralPath $symbol.FullName -Destination (Join-Path $destination $symbol.Name) -Force
}
$index = [ordered]@{
    format = "MiniEngineSymbolArchive"
    version = 1
    buildId = $BuildId
    configuration = $Configuration
    files = @($symbols | Sort-Object Name | ForEach-Object {
        [ordered]@{ name = $_.Name; bytes = [int64]$_.Length; sha256 = (Get-FileHash $_.FullName -Algorithm SHA256).Hash.ToLowerInvariant() }
    })
}
$index | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path $destination "symbols.json") -Encoding UTF8
Write-Host "Symbol archive: $destination"
