param(
    [string]$WorkRoot,
    [string]$ReportPath
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
$reportsRoot = Join-Path $repo "Build\Reports"
if ([string]::IsNullOrWhiteSpace($WorkRoot)) {
    $WorkRoot = Join-Path $reportsRoot "migration-fixtures"
}
if ([string]::IsNullOrWhiteSpace($ReportPath)) {
    $ReportPath = Join-Path $WorkRoot "migration-fixtures-report.json"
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
    ConvertTo-Json -InputObject $Value -Depth 32 | Set-Content -LiteralPath $Path -Encoding UTF8
}

function New-FixtureProject {
    param([string]$Name, $ProjectOverrides)

    $projectRoot = Join-Path $WorkRoot "Projects\$Name"
    New-Item -ItemType Directory -Path (Join-Path $projectRoot "Assets") -Force | Out-Null
    New-Item -ItemType Directory -Path (Join-Path $projectRoot "Assets\Models") -Force | Out-Null
    New-Item -ItemType Directory -Path (Join-Path $projectRoot "Assets\Scripts") -Force | Out-Null
    New-Item -ItemType Directory -Path (Join-Path $projectRoot "Scenes") -Force | Out-Null
    New-Item -ItemType Directory -Path (Join-Path $projectRoot "Prefabs") -Force | Out-Null
    New-Item -ItemType Directory -Path (Join-Path $projectRoot "Config") -Force | Out-Null

    $project = [ordered]@{
        format = "MiniEngineProject"
        version = 1
        name = $Name
        engineVersion = "0.1.0-alpha"
        runtimeId = $Name
        assetDir = "Assets"
        sceneDir = "Scenes"
        configDir = "Config"
        activeScene = "Scenes/Main.scene"
        startupScene = "Scenes/Main.scene"
        buildOutputDir = "PackagedBuild"
        scenes = @(
            [ordered]@{
                id = "main"
                name = "Main"
                path = "Scenes/Main.scene"
            }
        )
        build = [ordered]@{
            startupSceneId = "main"
            scenes = @(
                [ordered]@{
                    sceneId = "main"
                    buildIndex = 0
                    included = $true
                }
            )
        }
    }

    if ($null -ne $ProjectOverrides) {
        foreach ($property in $ProjectOverrides.GetEnumerator()) {
            if ($null -eq $property.Value) {
                $project.Remove($property.Key)
            } else {
                $project[$property.Key] = $property.Value
            }
        }
    }

    $projectPath = Join-Path $projectRoot "$Name.meproj"
    Write-JsonFile $projectPath $project
    return [pscustomobject]@{
        root = $projectRoot
        projectPath = $projectPath
    }
}

function New-BasicScene {
    param([string]$Name = "Entity", [int]$Id = 1)
    return [ordered]@{
        format = "MiniEngineScene"
        version = 1
        entities = @(
            [ordered]@{
                id = $Id
                generation = 1
                name = $Name
                transform = [ordered]@{
                    position = @(0, 0, 0)
                    rotation = @(0, 0, 0)
                    scale = @(1, 1, 1)
                }
            }
        )
    }
}

function Invoke-FixtureStep {
    param([string]$Name, [scriptblock]$Command)

    $global:LASTEXITCODE = 0
    $output = & $Command 2>&1
    $exitCode = if ($null -eq $LASTEXITCODE) { 0 } else { $LASTEXITCODE }
    return [pscustomobject]@{
        name = $Name
        exitCode = $exitCode
        passed = $exitCode -eq 0
        output = @($output | ForEach-Object { $_.ToString() })
    }
}

function Add-FixtureResult {
    param([System.Collections.Generic.List[object]]$Results, [string]$Name, [string]$Description, [string]$ProjectRoot, [scriptblock[]]$Steps)

    $stepResults = New-Object System.Collections.Generic.List[object]
    foreach ($step in $Steps) {
        $stepResults.Add((& $step))
    }

    $passed = $true
    foreach ($stepResult in $stepResults) {
        $passed = $passed -and [bool]$stepResult.passed
    }

    $Results.Add([pscustomobject]@{
        name = $Name
        description = $Description
        projectRoot = $ProjectRoot
        passed = $passed
        steps = @($stepResults.ToArray())
    })
}

Assert-PathInside $WorkRoot $reportsRoot
if (Test-Path -LiteralPath $WorkRoot) {
    Remove-Item -LiteralPath $WorkRoot -Recurse -Force
}
New-Item -ItemType Directory -Path $WorkRoot -Force | Out-Null

$fixtures = New-Object System.Collections.Generic.List[object]

$legacyArray = New-FixtureProject "LegacyArrayScene" $null
$legacyArrayScene = @(
    [ordered]@{
        id = 1
        name = "Legacy Array Entity"
        transform = [ordered]@{
            position = @(0, 0, 0)
            rotation = @(0, 0, 0)
            scale = @(1, 1, 1)
        }
    }
)
Write-JsonFile (Join-Path $legacyArray.root "Scenes\Main.scene") $legacyArrayScene
Add-FixtureResult $fixtures "legacy-array-scene" "Legacy array-root scene migrates to MiniEngineScene root." $legacyArray.root @(
    { Invoke-FixtureStep "project-data validation" { & (Join-Path $PSScriptRoot "validate-project-data.ps1") -ProjectRoots $legacyArray.root } }
)

$legacyObject = New-FixtureProject "LegacyObjectProject" ([ordered]@{ format = $null; version = $null })
$legacyObjectScene = [ordered]@{
    entities = @(
        [ordered]@{
            id = 7
            name = "Legacy Object Entity"
            transform = [ordered]@{
                position = @(1, 2, 3)
                rotation = @(0, 0, 0)
                scale = @(1, 1, 1)
            }
        }
    )
}
Write-JsonFile (Join-Path $legacyObject.root "Scenes\Main.scene") $legacyObjectScene
Add-FixtureResult $fixtures "legacy-project-and-scene-object" "Unversioned project and scene object warn but remain valid." $legacyObject.root @(
    { Invoke-FixtureStep "project-data validation" { & (Join-Path $PSScriptRoot "validate-project-data.ps1") -ProjectRoots $legacyObject.root } }
)

$legacyPrefab = New-FixtureProject "LegacyPrefabProject" $null
Write-JsonFile (Join-Path $legacyPrefab.root "Scenes\Main.scene") (New-BasicScene "Prefab Host" 2)
$prefab = [ordered]@{
    name = "Legacy Prefab"
    entity = [ordered]@{
        transform = [ordered]@{
            position = @(0, 0, 0)
            rotation = @(0, 0, 0)
            scale = @(1, 1, 1)
        }
        script = [ordered]@{
            path = "Assets/Scripts/LegacyPrefab.lua"
        }
    }
}
"function OnStart()`nend" | Set-Content -LiteralPath (Join-Path $legacyPrefab.root "Assets\Scripts\LegacyPrefab.lua") -Encoding UTF8
Write-JsonFile (Join-Path $legacyPrefab.root "Prefabs\Legacy.prefab") $prefab
Add-FixtureResult $fixtures "legacy-prefab" "Unversioned prefab warns but validates its entity payload." $legacyPrefab.root @(
    { Invoke-FixtureStep "project-data validation" { & (Join-Path $PSScriptRoot "validate-project-data.ps1") -ProjectRoots $legacyPrefab.root } }
)

$assetGuid = New-FixtureProject "AssetGuidFallbackProject" $null
$assetGuidValue = "11111111-2222-3333-4444-555555555555"
"# fixture model" | Set-Content -LiteralPath (Join-Path $assetGuid.root "Assets\Models\Resolved.obj") -Encoding UTF8
$assetMeta = [ordered]@{
    version = 1
    guid = $assetGuidValue
    type = "Model"
    sourcePath = "Assets/Models/Resolved.obj"
    importedPath = "Assets/Models/Resolved.obj"
    sourceHash = "fixture"
    importCachePath = ""
    cacheVersion = 1
    lastWriteTime = 1
    importerVersion = 1
    importSettings = [ordered]@{}
    dependencies = @()
    lastImportWarnings = @()
}
Write-JsonFile (Join-Path $assetGuid.root "Assets\Models\Resolved.obj.meta") $assetMeta
$assetGuidScene = New-BasicScene "Guid Fallback" 3
$assetGuidScene.entities[0]["mesh"] = [ordered]@{
    path = "Assets/Models/Missing.obj"
    guid = $assetGuidValue
}
Write-JsonFile (Join-Path $assetGuid.root "Scenes\Main.scene") $assetGuidScene
Add-FixtureResult $fixtures "asset-guid-fallback" "Missing asset path with matching GUID produces a repairable warning." $assetGuid.root @(
    { Invoke-FixtureStep "asset metadata validation" { & (Join-Path $PSScriptRoot "validate-assets.ps1") -ProjectRoots $assetGuid.root } },
    { Invoke-FixtureStep "project-data validation" { & (Join-Path $PSScriptRoot "validate-project-data.ps1") -ProjectRoots $assetGuid.root } }
)

$entityRefs = New-FixtureProject "EntityReferenceProject" $null
$entityRefScene = [ordered]@{
    format = "MiniEngineScene"
    version = 1
    entities = @(
        [ordered]@{
            id = 10
            generation = 1
            name = "Target"
            transform = [ordered]@{
                position = @(0, 0, 0)
                rotation = @(0, 0, 0)
                scale = @(1, 1, 1)
            }
            navWaypoint = [ordered]@{
                links = @(20)
            }
        },
        [ordered]@{
            id = 20
            generation = 1
            name = "Follower"
            transform = [ordered]@{
                position = @(1, 0, 0)
                rotation = @(0, 0, 0)
                scale = @(1, 1, 1)
            }
            cameraFollow = [ordered]@{
                target = 10
            }
            navAgent = [ordered]@{
                waypoints = @(10)
                target = 10
            }
        }
    )
}
Write-JsonFile (Join-Path $entityRefs.root "Scenes\Main.scene") $entityRefScene
Add-FixtureResult $fixtures "entity-reference-remap" "Serialized entity reference fields resolve against old IDs." $entityRefs.root @(
    { Invoke-FixtureStep "project-data validation" { & (Join-Path $PSScriptRoot "validate-project-data.ps1") -ProjectRoots $entityRefs.root } }
)

$missingRefs = New-FixtureProject "MissingReferenceProject" $null
$missingRefScene = New-BasicScene "Missing References" 30
$missingRefScene.entities[0]["cameraFollow"] = [ordered]@{ target = 999 }
$missingRefScene.entities[0]["navAgent"] = [ordered]@{ waypoints = @(999); target = 999 }
$missingRefScene.entities[0]["navWaypoint"] = [ordered]@{ links = @(999) }
Write-JsonFile (Join-Path $missingRefs.root "Scenes\Main.scene") $missingRefScene
Add-FixtureResult $fixtures "missing-entity-reference-warning" "Missing old entity references warn instead of blocking migration." $missingRefs.root @(
    { Invoke-FixtureStep "project-data validation" { & (Join-Path $PSScriptRoot "validate-project-data.ps1") -ProjectRoots $missingRefs.root } }
)

$unknownComponent = New-FixtureProject "UnknownComponentProject" $null
$unknownScene = New-BasicScene "Unknown Component" 40
$unknownScene.entities[0]["retiredComponent"] = [ordered]@{
    oldField = "old-value"
}
Write-JsonFile (Join-Path $unknownComponent.root "Scenes\Main.scene") $unknownScene
Add-FixtureResult $fixtures "unknown-component-warning" "Unknown component payloads warn with migration guidance." $unknownComponent.root @(
    { Invoke-FixtureStep "project-data validation" { & (Join-Path $PSScriptRoot "validate-project-data.ps1") -ProjectRoots $unknownComponent.root } }
)

$passed = $true
foreach ($fixture in $fixtures) {
    $passed = $passed -and [bool]$fixture.passed
}

$report = [ordered]@{
    format = "MiniEngineMigrationFixtureReport"
    version = 1
    schemaVersions = [ordered]@{
        project = 1
        scene = 1
        prefab = 1
        assetMetadata = 1
        runtimeManifest = 2
    }
    workRoot = $WorkRoot
    fixtureCount = $fixtures.Count
    fixtures = @($fixtures.ToArray())
    passed = $passed
}
Write-JsonFile $ReportPath $report

$markdownPath = [System.IO.Path]::ChangeExtension($ReportPath, ".md")
$lines = New-Object System.Collections.Generic.List[string]
$lines.Add("# MiniEngine Migration Fixture Report")
$lines.Add("")
$lines.Add("- Passed: $passed")
$lines.Add("- Fixtures: $($fixtures.Count)")
$lines.Add("")
foreach ($fixture in $fixtures) {
    $lines.Add("## $($fixture.name)")
    $lines.Add("")
    $lines.Add("- Passed: $($fixture.passed)")
    $lines.Add("- Description: $($fixture.description)")
    foreach ($step in $fixture.steps) {
        $lines.Add("- $($step.name): exit $($step.exitCode)")
    }
    $lines.Add("")
}
$lines | Set-Content -LiteralPath $markdownPath -Encoding UTF8

if (-not $passed) {
    Write-Error "Migration fixtures failed. Report: $ReportPath" -ErrorAction Continue
    exit 1
}

Write-Host "Migration fixtures passed: $($fixtures.Count) fixture(s)."
Write-Host "Report: $ReportPath"
Write-Host "Markdown: $markdownPath"
