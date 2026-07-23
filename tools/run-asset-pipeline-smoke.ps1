param(
    [string]$WorkRoot
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
$reportsRoot = Join-Path $repo "Build\Reports"
if ([string]::IsNullOrWhiteSpace($WorkRoot)) {
    $WorkRoot = Join-Path $reportsRoot "asset-pipeline-smoke"
}

function Assert-PathInside {
    param([string]$Path, [string]$Root)
    $pathFull = [System.IO.Path]::GetFullPath($Path)
    $rootFull = [System.IO.Path]::GetFullPath($Root)
    if (-not $pathFull.StartsWith($rootFull, [System.StringComparison]::OrdinalIgnoreCase)) {
        throw "Refusing to use path outside expected root. Path: $pathFull Root: $rootFull"
    }
}

function Write-JsonFile {
    param([string]$Path, $Value)
    $parent = Split-Path -Parent $Path
    if (-not [string]::IsNullOrWhiteSpace($parent)) {
        New-Item -ItemType Directory -Path $parent -Force | Out-Null
    }
    $Value | ConvertTo-Json -Depth 16 | Set-Content -LiteralPath $Path -Encoding UTF8
}

Assert-PathInside $WorkRoot $reportsRoot
if (Test-Path -LiteralPath $WorkRoot) {
    Remove-Item -LiteralPath $WorkRoot -Recurse -Force
}

$projectRoot = Join-Path $WorkRoot "Project"
New-Item -ItemType Directory -Path (Join-Path $projectRoot "Assets\Models") -Force | Out-Null
New-Item -ItemType Directory -Path (Join-Path $projectRoot "Assets\Textures") -Force | Out-Null
New-Item -ItemType Directory -Path (Join-Path $projectRoot "Assets\Audio") -Force | Out-Null
New-Item -ItemType Directory -Path (Join-Path $projectRoot "Assets\Scripts") -Force | Out-Null
New-Item -ItemType Directory -Path (Join-Path $projectRoot "Scenes") -Force | Out-Null
New-Item -ItemType Directory -Path (Join-Path $projectRoot "Config") -Force | Out-Null

"# smoke model" | Set-Content -LiteralPath (Join-Path $projectRoot "Assets\Models\SmokeModel.obj") -Encoding UTF8
"smoke texture placeholder" | Set-Content -LiteralPath (Join-Path $projectRoot "Assets\Textures\SmokeTexture.png") -Encoding UTF8
"smoke audio placeholder" | Set-Content -LiteralPath (Join-Path $projectRoot "Assets\Audio\SmokeAudio.wav") -Encoding UTF8
"function OnStart()`nend" | Set-Content -LiteralPath (Join-Path $projectRoot "Assets\Scripts\SmokeScript.lua") -Encoding UTF8

$projectPath = Join-Path $projectRoot "AssetSmoke.meproj"
$project = [ordered]@{
    format = "MiniEngineProject"
    version = 1
    name = "AssetSmoke"
    engineVersion = "0.1.0-alpha"
    runtimeId = "AssetSmoke"
    assetDir = "Assets"
    sceneDir = "Scenes"
    configDir = "Config"
    activeScene = "Scenes/Main.scene"
    startupScene = "Scenes/Main.scene"
    buildOutputDir = "PackagedBuild"
    buildProfile = [ordered]@{
        profile = "Development"
        windowWidth = 1280
        windowHeight = 720
        fullscreen = $false
        renderProfile = "Modern"
        copyAssets = $true
        copyScripts = $true
        includeDebugConsole = $true
    }
    scenes = @(
        [ordered]@{ id = "main"; name = "Main"; path = "Scenes/Main.scene" }
    )
    build = [ordered]@{
        startupSceneId = "main"
        scenes = @(
            [ordered]@{ sceneId = "main"; buildIndex = 0; included = $true }
        )
    }
}
Write-JsonFile $projectPath $project

& (Join-Path $PSScriptRoot "reimport-assets.ps1") `
    -ProjectPath $projectPath `
    -ReportPath (Join-Path $WorkRoot "asset-reimport.json")

$modelMeta = Get-Content -LiteralPath (Join-Path $projectRoot "Assets\Models\SmokeModel.obj.meta") -Raw | ConvertFrom-Json
$textureMeta = Get-Content -LiteralPath (Join-Path $projectRoot "Assets\Textures\SmokeTexture.png.meta") -Raw | ConvertFrom-Json
$audioMeta = Get-Content -LiteralPath (Join-Path $projectRoot "Assets\Audio\SmokeAudio.wav.meta") -Raw | ConvertFrom-Json
$scriptMeta = Get-Content -LiteralPath (Join-Path $projectRoot "Assets\Scripts\SmokeScript.lua.meta") -Raw | ConvertFrom-Json

$scene = [ordered]@{
    format = "MiniEngineScene"
    version = 1
    entities = @(
        [ordered]@{
            id = 0
            generation = 1
            name = "Asset Smoke Entity"
            transform = [ordered]@{
                position = @(0, 0, 0)
                rotation = @(0, 0, 0)
                scale = @(1, 1, 1)
            }
            mesh = [ordered]@{
                path = "Assets/Models/MissingSmokeModel.obj"
                guid = [string]$modelMeta.guid
            }
            material = [ordered]@{
                albedo = @(1, 1, 1)
                specular = 0.1
                shininess = 16
                albedoTexture = "Assets/Textures/SmokeTexture.png"
                albedoTextureGuid = [string]$textureMeta.guid
                useTexture = $true
            }
            script = [ordered]@{
                path = "Assets/Scripts/SmokeScript.lua"
                guid = [string]$scriptMeta.guid
            }
            audioSource = [ordered]@{
                path = "Assets/Audio/SmokeAudio.wav"
                guid = [string]$audioMeta.guid
                loop = $false
                playOnStart = $false
                volume = 1.0
                pitch = 1.0
                spatial = $false
                enabled = $true
            }
        }
    )
}
Write-JsonFile (Join-Path $projectRoot "Scenes\Main.scene") $scene

& (Join-Path $PSScriptRoot "repair-asset-references.ps1") `
    -ProjectPath $projectPath `
    -ReportPath (Join-Path $WorkRoot "asset-repair-report.json")

$repairedScene = Get-Content -LiteralPath (Join-Path $projectRoot "Scenes\Main.scene") -Raw | ConvertFrom-Json
if ([string]$repairedScene.entities[0].mesh.path -ne "Assets/Models/SmokeModel.obj") {
    throw "Asset repair did not restore the mesh path from GUID metadata."
}

& (Join-Path $PSScriptRoot "audit-assets.ps1") `
    -ProjectPath $projectPath `
    -ReportPath (Join-Path $WorkRoot "asset-audit.json")

$summaryPath = Join-Path $WorkRoot "asset-pipeline-smoke.json"
[ordered]@{
    format = "MiniEngineAssetPipelineSmoke"
    version = 1
    projectPath = $projectPath
    modelGuid = [string]$modelMeta.guid
    textureGuid = [string]$textureMeta.guid
    audioGuid = [string]$audioMeta.guid
    scriptGuid = [string]$scriptMeta.guid
    passed = $true
} | ConvertTo-Json -Depth 12 | Set-Content -LiteralPath $summaryPath -Encoding UTF8

Write-Host "Asset pipeline smoke passed: $summaryPath"
