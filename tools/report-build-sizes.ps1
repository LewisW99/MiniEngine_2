param(
    [ValidateSet("Debug", "Release")]
    [string]$Configuration = "Debug"
)

$ErrorActionPreference = "Stop"
$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
$outputRoot = Join-Path $repo "x64\$Configuration"

if (-not (Test-Path -LiteralPath $outputRoot -PathType Container)) {
    throw "Build output folder does not exist: $outputRoot"
}

$files = @(Get-ChildItem -LiteralPath $outputRoot -Recurse -File -Force)
$bytes = ($files | Measure-Object -Property Length -Sum).Sum
if ($null -eq $bytes) { $bytes = 0 }

[pscustomobject]@{
    configuration = $Configuration
    path = $outputRoot
    bytes = [int64]$bytes
    megabytes = [math]::Round($bytes / 1MB, 2)
    fileCount = $files.Count
} | ConvertTo-Json -Depth 2
