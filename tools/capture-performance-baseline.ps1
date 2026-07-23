param(
    [string]$ProjectPath,
    [string]$Configuration = "Debug",
    [string]$OutputPath
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($ProjectPath)) {
    $ProjectPath = Join-Path $repo "Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj"
}
if ([string]::IsNullOrWhiteSpace($OutputPath)) {
    $OutputPath = Join-Path $repo "Build\Reports\performance-baseline.json"
}

function Read-JsonFile {
    param([string]$Path)
    return Get-Content -LiteralPath $Path -Raw | ConvertFrom-Json
}

function Resolve-ProjectPath {
    param([string]$ProjectRoot, [string]$StoredPath)
    if ([string]::IsNullOrWhiteSpace($StoredPath)) {
        return $null
    }
    if ([System.IO.Path]::IsPathRooted($StoredPath)) {
        return $StoredPath
    }
    return Join-Path $ProjectRoot $StoredPath
}

function Get-FileInfoRecord {
    param([string]$Path)
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) {
        return $null
    }

    $item = Get-Item -LiteralPath $Path
    return [ordered]@{
        path = $Path
        bytes = $item.Length
        lastWriteTimeUtc = $item.LastWriteTimeUtc.ToString("o")
    }
}

if (-not (Test-Path -LiteralPath $ProjectPath -PathType Leaf)) {
    throw "Project file is missing: $ProjectPath"
}

$resolvedProjectPath = (Resolve-Path -LiteralPath $ProjectPath).Path
$projectRoot = Split-Path -Parent $resolvedProjectPath
$project = Read-JsonFile $resolvedProjectPath
$startupScene = Resolve-ProjectPath $projectRoot ([string]$project.startupScene)
$sceneEntityCount = 0
$sceneRenderableCount = 0
if ($null -ne $startupScene -and (Test-Path -LiteralPath $startupScene -PathType Leaf)) {
    $scene = Read-JsonFile $startupScene
    $entities = @($scene.entities)
    $sceneEntityCount = $entities.Count
    $sceneRenderableCount = @($entities | Where-Object { $null -ne $_.mesh }).Count
}

$assetRoot = Resolve-ProjectPath $projectRoot ([string]$project.assetDir)
$recognizedAssetExtensions = @(".fbx", ".obj", ".gltf", ".glb", ".dae", ".3ds", ".blend", ".ply", ".stl", ".png", ".jpg", ".jpeg", ".tga", ".bmp", ".hdr", ".psd", ".wav", ".mp3", ".ogg", ".flac", ".lua", ".prefab", ".scene")
$assetCount = 0
if ($null -ne $assetRoot -and (Test-Path -LiteralPath $assetRoot -PathType Container)) {
    $assetCount = @(Get-ChildItem -LiteralPath $assetRoot -File -Recurse -ErrorAction SilentlyContinue |
        Where-Object { $recognizedAssetExtensions -contains $_.Extension.ToLowerInvariant() }).Count
}

$buildRoot = Join-Path $repo "x64\$Configuration"
$buildOutputDir = if ($project.PSObject.Properties["buildOutputDir"]) { [string]$project.buildOutputDir } else { "PackagedBuild" }
$packageRoot = Resolve-ProjectPath $projectRoot $buildOutputDir
$packageFileCount = 0
$packageBytes = 0
if ($null -ne $packageRoot -and (Test-Path -LiteralPath $packageRoot -PathType Container)) {
    $packageFiles = @(Get-ChildItem -LiteralPath $packageRoot -File -Recurse -ErrorAction SilentlyContinue)
    $packageFileCount = $packageFiles.Count
    $packageBytes = ($packageFiles | Measure-Object -Property Length -Sum).Sum
}

$baseline = [ordered]@{
    capturedAtUtc = (Get-Date).ToUniversalTime().ToString("o")
    configuration = $Configuration
    project = [ordered]@{
        path = $resolvedProjectPath
        engineVersion = [string]$project.engineVersion
        renderProfile = [string]$project.buildProfile.renderProfile
        startupScene = [string]$project.startupScene
    }
    buildOutputs = [ordered]@{
        demo = Get-FileInfoRecord (Join-Path $buildRoot "Demo.exe")
        tests = Get-FileInfoRecord (Join-Path $buildRoot "Tests.exe")
        engine = Get-FileInfoRecord (Join-Path $buildRoot "Engine.lib")
    }
    staticSceneMetrics = [ordered]@{
        entityCount = $sceneEntityCount
        renderableMeshEntityCount = $sceneRenderableCount
        recognizedAssetCount = $assetCount
    }
    package = [ordered]@{
        path = $packageRoot
        fileCount = $packageFileCount
        bytes = [int64]$packageBytes
        game = if ($null -ne $packageRoot) { Get-FileInfoRecord (Join-Path $packageRoot "Game.exe") } else { $null }
        manifest = if ($null -ne $packageRoot) { Get-FileInfoRecord (Join-Path $packageRoot "Config\runtime_manifest.json") } else { $null }
    }
}

New-Item -ItemType Directory -Path (Split-Path -Parent $OutputPath) -Force | Out-Null
$baseline | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $OutputPath -Encoding UTF8

Write-Host "Performance baseline captured: $OutputPath"
