param(
    [string]$ProjectPath,
    [string]$ReportPath
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($ProjectPath)) {
    $ProjectPath = Join-Path $repo "Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj"
}
if ([string]::IsNullOrWhiteSpace($ReportPath)) {
    $ReportPath = Join-Path $repo "Build\Reports\sample-beta-audit.json"
}

$errors = New-Object System.Collections.Generic.List[string]
$warnings = New-Object System.Collections.Generic.List[string]
$passed = New-Object System.Collections.Generic.List[string]

function Add-AuditError {
    param([string]$Message)
    $errors.Add($Message)
}

function Add-AuditWarning {
    param([string]$Message)
    $warnings.Add($Message)
}

function Add-AuditPassed {
    param([string]$Message)
    $passed.Add($Message)
}

function Has-Property {
    param($Object, [string]$Name)
    return $null -ne $Object -and $null -ne $Object.PSObject.Properties[$Name]
}

function Read-JsonFile {
    param([string]$Path)
    try {
        return Get-Content -LiteralPath $Path -Raw | ConvertFrom-Json
    } catch {
        Add-AuditError "Invalid JSON in '$Path': $($_.Exception.Message)"
        return $null
    }
}

function Test-RequiredFile {
    param([string]$Path, [string]$Description)
    if (Test-Path -LiteralPath $Path -PathType Leaf) {
        Add-AuditPassed $Description
    } else {
        Add-AuditError "Missing ${Description}: $Path"
    }
}

function Test-AssetSidecars {
    param([System.IO.FileInfo[]]$Files)
    foreach ($file in @($Files)) {
        $sidecar = "$($file.FullName).meta"
        if (Test-Path -LiteralPath $sidecar -PathType Leaf) {
            Add-AuditPassed "Metadata sidecar for $($file.Name)"
        } else {
            Add-AuditError "Missing metadata sidecar for sample asset '$($file.FullName)'."
        }
    }
}

if (-not (Test-Path -LiteralPath $ProjectPath -PathType Leaf)) {
    throw "Sample project is missing: $ProjectPath"
}

$resolvedProjectPath = (Resolve-Path -LiteralPath $ProjectPath).Path
$projectRoot = Split-Path -Parent $resolvedProjectPath
$project = Read-JsonFile $resolvedProjectPath

Test-RequiredFile (Join-Path $projectRoot "README.md") "sample README"
Test-RequiredFile (Join-Path $projectRoot "CAPTURES.md") "sample capture notes"
Test-RequiredFile (Join-Path $projectRoot "Config\package_profiles.json") "sample package profile contract"

$scenePath = Join-Path $projectRoot ([string]$project.startupScene)
Test-RequiredFile $scenePath "startup scene"
$scriptPath = Join-Path $projectRoot "Assets\Scripts\SpinAndSave.lua"
Test-RequiredFile $scriptPath "sample Lua objective script"

if (Has-Property $project "buildProfile") {
    if ([string]$project.buildProfile.renderProfile -eq "RetroPSX" -or
        ([string]$project.buildProfile.renderProfile).StartsWith("psx-", [System.StringComparison]::OrdinalIgnoreCase)) {
        Add-AuditPassed "Retro PSX build profile"
    } else {
        Add-AuditError "Sample buildProfile.renderProfile must select a Retro PSX profile."
    }
    if ([string]$project.buildProfile.profile -eq "Development") {
        Add-AuditPassed "Development sample build profile"
    } else {
        Add-AuditWarning "Sample default build profile is '$($project.buildProfile.profile)', expected Development for tutorial use."
    }
} else {
    Add-AuditError "Sample project is missing buildProfile."
}

$assetRoot = Join-Path $projectRoot "Assets"
$modelAssets = @(Get-ChildItem -LiteralPath $assetRoot -File -Recurse -Include *.obj, *.fbx, *.gltf, *.glb -ErrorAction SilentlyContinue)
$textureAssets = @(Get-ChildItem -LiteralPath $assetRoot -File -Recurse -Include *.png, *.jpg, *.jpeg, *.tga, *.bmp -ErrorAction SilentlyContinue)
$audioAssets = @(Get-ChildItem -LiteralPath $assetRoot -File -Recurse -Include *.wav, *.mp3, *.ogg, *.flac -ErrorAction SilentlyContinue)
if ($modelAssets.Count -gt 0) { Add-AuditPassed "imported model asset coverage" } else { Add-AuditError "Sample has no imported model asset." }
if ($textureAssets.Count -gt 0) { Add-AuditPassed "imported texture asset coverage" } else { Add-AuditError "Sample has no imported texture asset." }
if ($audioAssets.Count -gt 0) { Add-AuditPassed "imported audio asset coverage" } else { Add-AuditError "Sample has no imported audio asset." }
Test-AssetSidecars $modelAssets
Test-AssetSidecars $textureAssets
Test-AssetSidecars $audioAssets

if (Test-Path -LiteralPath $scenePath -PathType Leaf) {
    $scene = Read-JsonFile $scenePath
    $entities = @($scene.entities)
    if (@($entities | Where-Object { Has-Property $_ "script" }).Count -gt 0) {
        Add-AuditPassed "scene has Lua gameplay"
    } else {
        Add-AuditError "Scene has no scripted objective entity."
    }
    if (@($entities | Where-Object { Has-Property $_ "runtimeUI" }).Count -gt 0) {
        Add-AuditPassed "scene has runtime UI prompt"
    } else {
        Add-AuditError "Scene has no runtime UI prompt."
    }
    if (@($entities | Where-Object { Has-Property $_ "audioSource" }).Count -gt 0) {
        Add-AuditPassed "scene has audio feedback source"
    } else {
        Add-AuditError "Scene has no AudioSourceComponent."
    }
    if (@($entities | Where-Object {
        Has-Property $_ "mesh" -and
        [string]$_.mesh.path -notlike "builtin://*"
    }).Count -gt 0) {
        Add-AuditPassed "scene references imported mesh"
    } else {
        Add-AuditError "Scene does not reference an imported mesh asset."
    }
    if (@($entities | Where-Object {
        Has-Property $_ "material" -and
        [string]$_.material.albedoTexture -ne ""
    }).Count -gt 0) {
        Add-AuditPassed "scene references imported texture"
    } else {
        Add-AuditError "Scene does not reference an imported texture asset."
    }
}

if (Test-Path -LiteralPath $scriptPath -PathType Leaf) {
    $script = Get-Content -LiteralPath $scriptPath -Raw
    foreach ($token in @("Input.Pressed", "Save.GetBool", "Save.SetBool", "Save.WriteSlot", "Audio.Play")) {
        if ($script -match [regex]::Escape($token)) {
            Add-AuditPassed "script uses $token"
        } else {
            Add-AuditError "Sample objective script does not use $token."
        }
    }
}

$packageProfilesPath = Join-Path $projectRoot "Config\package_profiles.json"
if (Test-Path -LiteralPath $packageProfilesPath -PathType Leaf) {
    $profiles = Read-JsonFile $packageProfilesPath
    $profileNames = @($profiles.profiles | ForEach-Object { [string]$_.name })
    foreach ($name in @("Development", "Release")) {
        if ($profileNames -contains $name) {
            Add-AuditPassed "$name sample package profile"
        } else {
            Add-AuditError "Sample package profile contract is missing '$name'."
        }
    }
}

foreach ($templatePath in @(
    "Samples\Templates\GuidedFirstGame\template.json",
    "Samples\Templates\Blank3D\template.json",
    "Samples\Templates\LuaGameplay\template.json",
    "Samples\Templates\README.md"
)) {
    Test-RequiredFile (Join-Path $repo $templatePath) $templatePath
}

$packageRoot = Join-Path $projectRoot ([string]$project.buildOutputDir)
if (Test-Path -LiteralPath $packageRoot -PathType Container) {
    foreach ($packageFile in @(
        "Config\runtime_manifest.json",
        "Logs\runtime_metrics.json"
    )) {
        if (Test-Path -LiteralPath (Join-Path $packageRoot $packageFile) -PathType Leaf) {
            Add-AuditPassed "existing package has $packageFile"
        } else {
            Add-AuditWarning "Existing sample package is missing $packageFile. Repackage the sample before beta evidence capture."
        }
    }
} else {
    Add-AuditWarning "Sample package output is not present yet. Build Development and Release packages during manual beta QA."
}

$report = [ordered]@{
    format = "MiniEngineSampleBetaAudit"
    version = 1
    generatedAtUtc = (Get-Date).ToUniversalTime().ToString("o")
    projectPath = $resolvedProjectPath
    passed = @($passed)
    warnings = @($warnings)
    errors = @($errors)
}

New-Item -ItemType Directory -Path (Split-Path -Parent $ReportPath) -Force | Out-Null
$report | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $ReportPath -Encoding UTF8

foreach ($warning in $warnings) {
    Write-Warning $warning
}

if ($errors.Count -gt 0) {
    foreach ($error in $errors) {
        Write-Error $error
    }
    exit 1
}

Write-Host "Sample beta audit passed: $ReportPath"
