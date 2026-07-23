param(
    [string]$WorkRoot
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
$reportsRoot = Join-Path $repo "Build\Reports"
if ([string]::IsNullOrWhiteSpace($WorkRoot)) {
    $WorkRoot = Join-Path $reportsRoot "editor-history-smoke"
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
$historyRoot = Join-Path $projectRoot ".mini\cache\editor\undo"
$recoveryRoot = Join-Path $projectRoot ".mini\recovery"
New-Item -ItemType Directory -Path $historyRoot -Force | Out-Null
New-Item -ItemType Directory -Path $recoveryRoot -Force | Out-Null

$scene0 = [ordered]@{
    format = "MiniEngineScene"
    version = 1
    entities = @()
}
$scene1 = [ordered]@{
    format = "MiniEngineScene"
    version = 1
    entities = @(
        [ordered]@{
            id = 0
            generation = 1
            name = "Undo Entity"
            transform = [ordered]@{
                position = @(0, 0, 0)
                rotation = @(0, 0, 0)
                scale = @(1, 1, 1)
            }
        }
    )
}
$scene2 = [ordered]@{
    format = "MiniEngineScene"
    version = 1
    entities = @(
        [ordered]@{
            id = 0
            generation = 1
            name = "Moved Entity"
            transform = [ordered]@{
                position = @(4, 0, 0)
                rotation = @(0, 0, 0)
                scale = @(1, 1, 1)
            }
        }
    )
}

$snap0 = Join-Path $historyRoot "scene_1.scene"
$snap1 = Join-Path $historyRoot "scene_2.scene"
$snap2 = Join-Path $historyRoot "scene_3.scene"
Write-JsonFile $snap0 $scene0
Write-JsonFile $snap1 $scene1
Write-JsonFile $snap2 $scene2

$loadedUndo = Get-Content -LiteralPath $snap1 -Raw | ConvertFrom-Json
$loadedRedo = Get-Content -LiteralPath $snap2 -Raw | ConvertFrom-Json
if ($loadedUndo.entities.Count -ne 1) {
    throw "Undo snapshot did not deserialize one entity."
}
if ([double]$loadedRedo.entities[0].transform.position[0] -ne 4.0) {
    throw "Redo snapshot did not preserve transform edit."
}

$recoverySnapshot = Join-Path $recoveryRoot "Main-autosave.scene"
Copy-Item -LiteralPath $snap2 -Destination $recoverySnapshot -Force
$manifest = [ordered]@{
    format = "MiniEngineRecoverySnapshot"
    version = 1
    activeScene = "Scenes/Main.scene"
    snapshot = $recoverySnapshot
    reason = "smoke"
}
Write-JsonFile (Join-Path $recoveryRoot "recovery_manifest.json") $manifest

$summaryPath = Join-Path $WorkRoot "editor-history-smoke.json"
[ordered]@{
    format = "MiniEngineEditorHistorySmoke"
    version = 1
    historyRoot = $historyRoot
    recoveryRoot = $recoveryRoot
    snapshots = @($snap0, $snap1, $snap2)
    passed = $true
} | ConvertTo-Json -Depth 12 | Set-Content -LiteralPath $summaryPath -Encoding UTF8

Write-Host "Editor history smoke passed: $summaryPath"
