param(
    [string]$ProjectPath,
    [string]$PackageRoot,
    [string]$ReportPath,
    [switch]$RequireReleaseStripped
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($ProjectPath)) {
    $ProjectPath = Join-Path $repo "Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj"
}
if ([string]::IsNullOrWhiteSpace($ReportPath)) {
    $ReportPath = Join-Path $repo "Build\Reports\runtime-boundary-audit.json"
}

$errors = New-Object System.Collections.Generic.List[string]
$warnings = New-Object System.Collections.Generic.List[string]
$checks = New-Object System.Collections.Generic.List[object]

function Add-BoundaryError {
    param([string]$Message)
    $errors.Add($Message)
}

function Add-BoundaryWarning {
    param([string]$Message)
    $warnings.Add($Message)
}

function Add-Check {
    param([string]$Name, [bool]$Passed, [string]$Detail)
    $checks.Add([pscustomobject]@{
        name = $Name
        passed = $Passed
        detail = $Detail
    })
}

function Has-Property {
    param($Object, [string]$Name)
    return $null -ne $Object -and $null -ne $Object.PSObject.Properties[$Name]
}

function Get-PropertyValue {
    param($Object, [string]$Name, $Fallback = $null)
    if (Has-Property $Object $Name) {
        return $Object.PSObject.Properties[$Name].Value
    }
    return $Fallback
}

function Read-JsonFile {
    param([string]$Path)
    try {
        return Get-Content -LiteralPath $Path -Raw | ConvertFrom-Json
    } catch {
        Add-BoundaryError "Invalid JSON in '$Path': $($_.Exception.Message)"
        return $null
    }
}

function Read-KeyValueFile {
    param([string]$Path)
    $values = @{}
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) {
        return $values
    }
    foreach ($line in Get-Content -LiteralPath $Path) {
        $trimmed = $line.Trim()
        if ([string]::IsNullOrWhiteSpace($trimmed) -or $trimmed.StartsWith("#")) {
            continue
        }
        $index = $trimmed.IndexOf("=")
        if ($index -lt 0) {
            continue
        }
        $key = $trimmed.Substring(0, $index).Trim()
        $value = $trimmed.Substring($index + 1).Trim()
        $values[$key] = $value
    }
    return $values
}

function Resolve-ProjectPath {
    param([string]$ProjectRoot, [string]$StoredPath)
    if ([string]::IsNullOrWhiteSpace($StoredPath)) {
        return $null
    }
    if ([System.IO.Path]::IsPathRooted($StoredPath)) {
        return [System.IO.Path]::GetFullPath($StoredPath)
    }
    return [System.IO.Path]::GetFullPath((Join-Path $ProjectRoot $StoredPath))
}

function Test-NoTextNeedles {
    param([string]$Root, [string[]]$Needles, [string]$Label)

    if (-not (Test-Path -LiteralPath $Root -PathType Container)) {
        return
    }

    $textFiles = Get-ChildItem -LiteralPath $Root -File -Recurse -ErrorAction SilentlyContinue |
        Where-Object { $_.Extension -in @(".cfg", ".json", ".scene", ".prefab", ".txt", ".lua", ".md") }
    foreach ($file in $textFiles) {
        $text = Get-Content -LiteralPath $file.FullName -Raw -ErrorAction SilentlyContinue
        foreach ($needle in $Needles) {
            if (-not [string]::IsNullOrWhiteSpace($needle) -and $text -like "*$needle*") {
                Add-BoundaryError "$Label leak '$needle' in package file: $($file.FullName)"
            }
        }
    }
}

function Test-DebugDllName {
    param([string]$Name)
    $lower = $Name.ToLowerInvariant()
    return $lower -eq "sdl2d.dll" -or
        $lower -eq "glew32d.dll" -or
        $lower -eq "zlibd1.dll" -or
        $lower.Contains("-mtd.dll")
}

$engineSources = Get-ChildItem -LiteralPath (Join-Path $repo "Engine") -File -Recurse -ErrorAction SilentlyContinue |
    Where-Object {
        $_.Extension -in @(".h", ".hpp", ".cpp", ".inl") -and
        $_.FullName -notmatch "\\(ThirdParty|x64|Build)\\"
    }
$engineDemoIncludes = $engineSources | Select-String -Pattern 'Demo/', 'Demo\\', 'Editor/Managers/ProjectManager', 'Editor\\Managers\\ProjectManager' -SimpleMatch
foreach ($match in $engineDemoIncludes) {
    Add-BoundaryError "Engine source depends on editor/demo path '$($match.Pattern)' in $($match.Path):$($match.LineNumber)."
}
Add-Check "engine-has-no-demo-includes" ($engineDemoIncludes.Count -eq 0) "$($engineDemoIncludes.Count) editor/demo include reference(s)"

if ([string]::IsNullOrWhiteSpace($PackageRoot)) {
    if (Test-Path -LiteralPath $ProjectPath -PathType Leaf) {
        $projectFile = (Resolve-Path -LiteralPath $ProjectPath).Path
        $projectRoot = Split-Path -Parent $projectFile
        $project = Read-JsonFile $projectFile
        if ($null -ne $project) {
            $PackageRoot = Resolve-ProjectPath $projectRoot ([string](Get-PropertyValue $project "buildOutputDir" "PackagedBuild"))
        }
    }
}

if ([string]::IsNullOrWhiteSpace($PackageRoot) -or -not (Test-Path -LiteralPath $PackageRoot -PathType Container)) {
    Add-BoundaryWarning "Package root is not available; source boundary audit only. PackageRoot: $PackageRoot"
} else {
    $packageRootFull = (Resolve-Path -LiteralPath $PackageRoot).Path
    $runtimeConfigPath = Join-Path $packageRootFull "Config\runtime.cfg"
    $manifestPath = Join-Path $packageRootFull "Config\runtime_manifest.json"

    foreach ($requiredFile in @("Game.exe", "Config\runtime.cfg", "Config\runtime_manifest.json")) {
        $exists = Test-Path -LiteralPath (Join-Path $packageRootFull $requiredFile) -PathType Leaf
        Add-Check "package-has-$requiredFile" $exists $requiredFile
        if (-not $exists) {
            Add-BoundaryError "Package is missing runtime boundary file: $requiredFile"
        }
    }

    $runtimeConfig = Read-KeyValueFile $runtimeConfigPath
    foreach ($requiredKey in @("game_id", "startup_scene", "asset_dir", "scene_dir", "config_dir", "render_profile")) {
        if (-not $runtimeConfig.ContainsKey($requiredKey)) {
            Add-BoundaryError "runtime.cfg is missing '$requiredKey'."
        }
    }
    Add-Check "runtime-config-has-runtime-layout" ($errors.Count -eq 0 -or $runtimeConfig.Count -gt 0) "$($runtimeConfig.Count) key(s)"

    if ($runtimeConfig.ContainsKey("startup_scene")) {
        $startupScene = Join-Path $packageRootFull $runtimeConfig["startup_scene"]
        if (-not (Test-Path -LiteralPath $startupScene -PathType Leaf)) {
            Add-BoundaryError "runtime.cfg startup_scene does not exist in package: $($runtimeConfig["startup_scene"])"
        }
    }
    if ($runtimeConfig.ContainsKey("asset_dir")) {
        $assetRoot = Join-Path $packageRootFull $runtimeConfig["asset_dir"]
        if (-not (Test-Path -LiteralPath $assetRoot -PathType Container)) {
            Add-BoundaryError "runtime.cfg asset_dir does not exist in package: $($runtimeConfig["asset_dir"])"
        }
    }

    if (Test-Path -LiteralPath $manifestPath -PathType Leaf) {
        $manifest = Read-JsonFile $manifestPath
        if ($null -ne $manifest) {
            if ((Get-PropertyValue $manifest "format" "") -ne "MiniEngineRuntimeManifest") {
                Add-BoundaryError "runtime_manifest.json has unexpected format."
            }
            if ([int](Get-PropertyValue $manifest "version" 0) -lt 2) {
                Add-BoundaryError "runtime_manifest.json must be version 2 or newer for beta runtime boundary checks."
            }
            foreach ($requiredField in @("startupScene", "renderProfile", "packageProfile", "diagnostics", "assets", "scripts", "scenes", "config")) {
                if (-not (Has-Property $manifest $requiredField)) {
                    Add-BoundaryError "runtime_manifest.json is missing '$requiredField'."
                }
            }

            $profile = Get-PropertyValue $manifest "packageProfile" $null
            $profileKind = [string](Get-PropertyValue $profile "kind" "")
            $includeDebugConsole = [bool](Get-PropertyValue $profile "includeDebugConsole" $false)
            if ($RequireReleaseStripped -and $profileKind -ne "Release") {
                Add-BoundaryError "Release-stripped audit expected packageProfile.kind='Release', got '$profileKind'."
            }
            if ($RequireReleaseStripped -and $includeDebugConsole) {
                Add-BoundaryError "Release-stripped package has includeDebugConsole=true."
            }
        }
    }

    $editorOnlyNames = @(
        "recent_projects.txt",
        "imgui.ini",
        "MiniEngine.sln",
        "MiniEngine.Editor.slnf"
    )
    foreach ($name in $editorOnlyNames) {
        if (Test-Path -LiteralPath (Join-Path $packageRootFull $name)) {
            Add-BoundaryError "Package contains editor-only file: $name"
        }
    }

    $editorOnlyFiles = Get-ChildItem -LiteralPath $packageRootFull -File -Recurse -ErrorAction SilentlyContinue |
        Where-Object { $_.Extension -in @(".sln", ".slnf", ".vcxproj", ".filters", ".user") }
    foreach ($file in $editorOnlyFiles) {
        Add-BoundaryError "Package contains editor/build-system file: $($file.FullName)"
    }

    if ($RequireReleaseStripped) {
        $debugArtifacts = Get-ChildItem -LiteralPath $packageRootFull -File -Recurse -ErrorAction SilentlyContinue |
            Where-Object {
                $_.Extension -in @(".pdb", ".ilk", ".idb", ".tlog", ".recipe") -or
                ($_.Extension -eq ".obj" -and $_.FullName -notmatch "\\Assets\\")
            }
        foreach ($file in $debugArtifacts) {
            Add-BoundaryError "Release-stripped package contains development artifact: $($file.FullName)"
        }

        $debugDlls = Get-ChildItem -LiteralPath $packageRootFull -File -Recurse -Filter "*.dll" -ErrorAction SilentlyContinue |
            Where-Object { Test-DebugDllName $_.Name }
        foreach ($file in $debugDlls) {
            Add-BoundaryError "Release-stripped package contains debug DLL: $($file.Name)"
        }
    }

    Test-NoTextNeedles $packageRootFull @(
        "ProjectManager",
        "StartupScreen",
        "Editor/Managers",
        "Editor\\Managers",
        "C:\Users\",
        "C:\Libraries\",
        $repo.Path
    ) "Runtime boundary"
}

$passed = $errors.Count -eq 0
$reportDirectory = Split-Path -Parent $ReportPath
if (-not [string]::IsNullOrWhiteSpace($reportDirectory)) {
    New-Item -ItemType Directory -Path $reportDirectory -Force | Out-Null
}
[ordered]@{
    format = "MiniEngineRuntimeBoundaryAudit"
    version = 1
    projectPath = $ProjectPath
    packageRoot = $PackageRoot
    requireReleaseStripped = [bool]$RequireReleaseStripped
    checks = @($checks.ToArray())
    warnings = @($warnings.ToArray())
    errors = @($errors.ToArray())
    passed = $passed
} | ConvertTo-Json -Depth 16 | Set-Content -LiteralPath $ReportPath -Encoding UTF8

foreach ($warning in $warnings) {
    Write-Warning $warning
}
if (-not $passed) {
    foreach ($err in $errors) {
        Write-Error $err -ErrorAction Continue
    }
    Write-Host "Runtime boundary audit failed: $($errors.Count) error(s), $($warnings.Count) warning(s)."
    exit 1
}

Write-Host "Runtime boundary audit passed: $($warnings.Count) warning(s)."
Write-Host "Report: $ReportPath"
