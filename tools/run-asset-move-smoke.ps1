param(
    [string]$ProjectPath,
    [string]$WorkRoot
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($ProjectPath)) {
    $ProjectPath = Join-Path $repo "Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj"
}
if ([string]::IsNullOrWhiteSpace($WorkRoot)) {
    $WorkRoot = Join-Path $repo "Build\Reports\asset-move-smoke"
}

function Read-JsonFile {
    param([string]$Path)
    return Get-Content -LiteralPath $Path -Raw | ConvertFrom-Json
}

function Assert-PathInside {
    param([string]$Path, [string]$Root)
    $pathFull = [System.IO.Path]::GetFullPath($Path)
    $rootFull = [System.IO.Path]::GetFullPath($Root)
    if (-not $pathFull.StartsWith($rootFull, [System.StringComparison]::OrdinalIgnoreCase)) {
        throw "Refusing to use path outside expected root. Path: $pathFull Root: $rootFull"
    }
}

if (-not (Test-Path -LiteralPath $ProjectPath -PathType Leaf)) {
    throw "Project file is missing: $ProjectPath"
}

$reportsRoot = Join-Path $repo "Build\Reports"
Assert-PathInside $WorkRoot $reportsRoot

if (Test-Path -LiteralPath $WorkRoot) {
    Remove-Item -LiteralPath $WorkRoot -Recurse -Force
}
New-Item -ItemType Directory -Path $WorkRoot -Force | Out-Null

$sourceProjectFile = (Resolve-Path -LiteralPath $ProjectPath).Path
$sourceProjectRoot = Split-Path -Parent $sourceProjectFile
$copyRoot = Join-Path $WorkRoot "Project"
New-Item -ItemType Directory -Path $copyRoot -Force | Out-Null

foreach ($folder in @("Assets", "Scenes", "Config")) {
    $sourceFolder = Join-Path $sourceProjectRoot $folder
    if (Test-Path -LiteralPath $sourceFolder -PathType Container) {
        Copy-Item -LiteralPath $sourceFolder -Destination $copyRoot -Recurse -Force
    }
}

$projectFileName = Split-Path -Leaf $sourceProjectFile
$copiedProjectPath = Join-Path $copyRoot $projectFileName
Copy-Item -LiteralPath $sourceProjectFile -Destination $copiedProjectPath -Force

$sourceAsset = "Assets/Scripts/SpinAndSave.lua"
$destinationAsset = "Assets/Scripts/Gameplay/SpinAndSaveMoved.lua"
$planPath = Join-Path $WorkRoot "asset-move-plan.json"
$moveReportPath = Join-Path $WorkRoot "asset-move-report.json"
$reimportReportPath = Join-Path $WorkRoot "asset-reimport.json"
$summaryPath = Join-Path $WorkRoot "asset-move-smoke.json"

& (Join-Path $PSScriptRoot "reimport-assets.ps1") `
    -ProjectPath $copiedProjectPath `
    -AssetPath $sourceAsset `
    -ReportPath $reimportReportPath

& (Join-Path $PSScriptRoot "plan-asset-move.ps1") `
    -ProjectPath $copiedProjectPath `
    -SourcePath $sourceAsset `
    -DestinationPath $destinationAsset `
    -ReportPath $planPath

$plan = Read-JsonFile $planPath
if ([int]$plan.referenceCount -lt 1) {
    throw "Asset move plan did not find any serialized references to update."
}

& (Join-Path $PSScriptRoot "move-asset.ps1") `
    -ProjectPath $copiedProjectPath `
    -SourcePath $sourceAsset `
    -DestinationPath $destinationAsset `
    -ReportPath $moveReportPath

$moveReport = Read-JsonFile $moveReportPath
if (-not [bool]$moveReport.assetMoved) {
    throw "Move report did not record assetMoved=true."
}
if ([int]$moveReport.updatedFileCount -lt 1) {
    throw "Move report did not record any serialized file updates."
}

$destinationFull = Join-Path $copyRoot $destinationAsset
if (-not (Test-Path -LiteralPath $destinationFull -PathType Leaf)) {
    throw "Moved asset is missing: $destinationFull"
}
if (-not (Test-Path -LiteralPath "$destinationFull.meta" -PathType Leaf)) {
    throw "Moved asset metadata is missing: $destinationFull.meta"
}

$scenePath = Join-Path $copyRoot "Scenes\Main.scene"
$sceneText = Get-Content -LiteralPath $scenePath -Raw
if ($sceneText -notmatch [regex]::Escape($destinationAsset)) {
    throw "Scene did not update script path to '$destinationAsset'."
}

& (Join-Path $PSScriptRoot "inspect-script-paths.ps1") -ProjectPath $copiedProjectPath

& (Join-Path $PSScriptRoot "validate-project-data.ps1") -ProjectRoots $copyRoot

& (Join-Path $PSScriptRoot "validate-assets.ps1") -ProjectRoots $copyRoot

[pscustomobject]@{
    format = "MiniEngineAssetMoveSmoke"
    projectPath = $copiedProjectPath
    sourcePath = $sourceAsset
    destinationPath = $destinationAsset
    plannedReferences = [int]$plan.referenceCount
    updatedFileCount = [int]$moveReport.updatedFileCount
    reportPath = $moveReportPath
    passed = $true
} | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $summaryPath -Encoding UTF8

Write-Host "Asset move smoke passed: $summaryPath"
