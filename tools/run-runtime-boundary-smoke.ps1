param(
    [string]$WorkRoot
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
$reportsRoot = Join-Path $repo "Build\Reports"
if ([string]::IsNullOrWhiteSpace($WorkRoot)) {
    $WorkRoot = Join-Path $reportsRoot "runtime-boundary-smoke"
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
    ConvertTo-Json -InputObject $Value -Depth 16 | Set-Content -LiteralPath $Path -Encoding UTF8
}

Assert-PathInside $WorkRoot $reportsRoot
if (Test-Path -LiteralPath $WorkRoot) {
    Remove-Item -LiteralPath $WorkRoot -Recurse -Force
}

$packageRoot = Join-Path $WorkRoot "Package"
New-Item -ItemType Directory -Path (Join-Path $packageRoot "Assets\Scripts") -Force | Out-Null
New-Item -ItemType Directory -Path (Join-Path $packageRoot "Scenes") -Force | Out-Null
New-Item -ItemType Directory -Path (Join-Path $packageRoot "Config") -Force | Out-Null
New-Item -ItemType Directory -Path (Join-Path $packageRoot "Logs") -Force | Out-Null
New-Item -ItemType Directory -Path (Join-Path $packageRoot "RuntimeData") -Force | Out-Null

New-Item -ItemType File -Path (Join-Path $packageRoot "Game.exe") -Force | Out-Null
"function OnStart()`nend" | Set-Content -LiteralPath (Join-Path $packageRoot "Assets\Scripts\Smoke.lua") -Encoding UTF8

$scene = [ordered]@{
    format = "MiniEngineScene"
    version = 1
    entities = @(
        [ordered]@{
            id = 1
            generation = 1
            name = "Runtime Boundary Smoke"
            transform = [ordered]@{
                position = @(0, 0, 0)
                rotation = @(0, 0, 0)
                scale = @(1, 1, 1)
            }
            script = [ordered]@{
                path = "Assets/Scripts/Smoke.lua"
            }
        }
    )
}
Write-JsonFile (Join-Path $packageRoot "Scenes\Main.scene") $scene

@"
game_id = RuntimeBoundarySmoke
build_profile = Release
startup_scene = Scenes/Main.scene
asset_dir = Assets
scene_dir = Scenes
config_dir = Config
window_width = 1280
window_height = 720
fullscreen = false
render_profile = Modern
include_debug_console = false
"@ | Set-Content -LiteralPath (Join-Path $packageRoot "Config\runtime.cfg") -Encoding UTF8

$manifest = [ordered]@{
    format = "MiniEngineRuntimeManifest"
    version = 2
    engineVersion = "0.1.0-alpha"
    runtimeId = "RuntimeBoundarySmoke"
    runtimeIdentifier = "RuntimeBoundarySmoke"
    buildProfile = "Release"
    packageProfile = [ordered]@{
        name = "Release"
        kind = "Release"
        copyAssets = $true
        copyScripts = $true
        includeDebugConsole = $false
        renderProfile = "Modern"
    }
    startupScene = "Scenes/Main.scene"
    renderProfile = "Modern"
    includeDebugConsole = $false
    buildScenes = @(
        [ordered]@{
            id = "main"
            name = "Main"
            path = "Scenes/Main.scene"
            buildIndex = 0
        }
    )
    executables = @("Game.exe")
    dynamicLibraries = @()
    assets = @("Assets/Scripts/Smoke.lua")
    scripts = @("Assets/Scripts/Smoke.lua")
    scenes = @("Scenes/Main.scene")
    config = @("Config/runtime.cfg", "Config/runtime_manifest.json")
    logs = @()
    runtimeData = @()
    diagnostics = [ordered]@{
        runtimeLog = "Logs/runtime.log"
        runtimeMetrics = "Logs/runtime_metrics.json"
        fatalErrorReport = "Logs/fatal_error.json"
        diagnosticEvents = "Logs/diagnostic_events.jsonl"
        packageReport = "Logs/package_report.txt"
        packageSummary = "Logs/package_summary.md"
        packageValidation = "Config/package_validation.json"
    }
}
Write-JsonFile (Join-Path $packageRoot "Config\runtime_manifest.json") $manifest

[ordered]@{
    format = "MiniEnginePackageValidation"
    version = 2
    dependencyPolicy = "release-only"
    packageBytes = 0
    dynamicLibraryBytes = 0
    copiedDllCount = 0
    skippedDebugDllCount = 0
    passed = $true
    requiredFiles = @("Game.exe", "Config/runtime.cfg", "Config/runtime_manifest.json", "Scenes/Main.scene")
    missingRequiredFiles = @()
    pathLeakFiles = @()
    debugDynamicLibraries = @()
} | ConvertTo-Json -Depth 12 | Set-Content -LiteralPath (Join-Path $packageRoot "Config\package_validation.json") -Encoding UTF8

"MiniEngine package report" | Set-Content -LiteralPath (Join-Path $packageRoot "Logs\package_report.txt") -Encoding UTF8
"# MiniEngine Package Summary" | Set-Content -LiteralPath (Join-Path $packageRoot "Logs\package_summary.md") -Encoding UTF8

$auditReport = Join-Path $WorkRoot "runtime-boundary-audit.json"
& (Join-Path $PSScriptRoot "audit-runtime-boundary.ps1") `
    -PackageRoot $packageRoot `
    -ReportPath $auditReport `
    -RequireReleaseStripped

$summaryPath = Join-Path $WorkRoot "runtime-boundary-smoke.json"
[ordered]@{
    format = "MiniEngineRuntimeBoundarySmoke"
    version = 1
    packageRoot = $packageRoot
    auditReport = $auditReport
    passed = $true
} | ConvertTo-Json -Depth 12 | Set-Content -LiteralPath $summaryPath -Encoding UTF8

Write-Host "Runtime boundary smoke passed: $summaryPath"
