param(
    [string]$Configuration = "Debug"
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
$demoExe = Join-Path $repo "x64\$Configuration\Demo.exe"
if (-not (Test-Path -LiteralPath $demoExe -PathType Leaf)) {
    throw "Demo.exe is missing. Build x64\$Configuration before running migration checks: $demoExe"
}

$root = Join-Path $repo "_MigrationVerify"
$projectRoot = Join-Path $root "LegacyProject"
$projectFile = Join-Path $projectRoot "LegacyProject.meproj"
$sceneFile = Join-Path $projectRoot "Scenes\Main.scene"

$resolvedRoot = [System.IO.Path]::GetFullPath($root)
$resolvedRepo = [System.IO.Path]::GetFullPath($repo)
if (-not $resolvedRoot.StartsWith($resolvedRepo, [System.StringComparison]::OrdinalIgnoreCase)) {
    throw "Refusing to create migration test folder outside the repository: $resolvedRoot"
}

if (Test-Path -LiteralPath $resolvedRoot) {
    Remove-Item -LiteralPath $resolvedRoot -Recurse -Force
}

New-Item -ItemType Directory -Path (Join-Path $projectRoot "Assets") -Force | Out-Null
New-Item -ItemType Directory -Path (Join-Path $projectRoot "Scenes") -Force | Out-Null
New-Item -ItemType Directory -Path (Join-Path $projectRoot "Config") -Force | Out-Null

$legacyScene = @(
    [ordered]@{
        id = 1
        name = "Legacy Project Entity"
        transform = [ordered]@{
            position = @(0, 0, 0)
            rotation = @(0, 0, 0)
            scale = @(1, 1, 1)
        }
    }
)
$legacyScene | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $sceneFile -Encoding UTF8

$legacyProject = [ordered]@{
    name = "LegacyProject"
    engineVersion = "legacy"
    assetDir = "Assets"
    sceneDir = "Scenes"
    activeScene = "Scenes/Main.scene"
    startupScene = "Scenes/Main.scene"
    configDir = "Config"
    buildOutputDir = "PackagedBuild"
    scenes = @(
        [ordered]@{
            id = "scene_legacy"
            name = "Main"
            path = "Scenes/Main.scene"
        }
    )
}
$legacyProject | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $projectFile -Encoding UTF8

try {
    & $demoExe --validate-project $projectFile
    if ($LASTEXITCODE -ne 0) {
        exit $LASTEXITCODE
    }
} finally {
    if (Test-Path -LiteralPath $resolvedRoot) {
        Remove-Item -LiteralPath $resolvedRoot -Recurse -Force
    }
}

Write-Host "Migration smoke passed for legacy project metadata."
