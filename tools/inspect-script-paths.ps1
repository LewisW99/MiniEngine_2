param(
    [string]$ProjectPath,
    [string]$PackageRoot,
    [string]$ReportPath,
    [switch]$AllowLegacyRootScripts
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($ProjectPath)) {
    $ProjectPath = Join-Path $repo "Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj"
}
if ([string]::IsNullOrWhiteSpace($ReportPath)) {
    $ReportPath = Join-Path $repo "Build\Reports\script-paths.json"
}

$errors = New-Object System.Collections.Generic.List[string]
$warnings = New-Object System.Collections.Generic.List[string]
$references = New-Object System.Collections.Generic.List[object]

function Add-ScriptPathError {
    param([string]$Message)
    $errors.Add($Message)
}

function Add-ScriptPathWarning {
    param([string]$Message)
    $warnings.Add($Message)
}

function Read-JsonFile {
    param([string]$Path)
    try {
        return Get-Content -LiteralPath $Path -Raw | ConvertFrom-Json
    } catch {
        Add-ScriptPathError "Invalid JSON in '$Path': $($_.Exception.Message)"
        return $null
    }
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

function Resolve-MiniEngineAssetPath {
    param([string]$ProjectRoot, [string]$AssetRoot, [string]$StoredPath)
    if ([string]::IsNullOrWhiteSpace($StoredPath)) {
        return $null
    }
    if ([System.IO.Path]::IsPathRooted($StoredPath)) {
        return $StoredPath
    }
    $normalized = $StoredPath.Replace("\", "/")
    if ($normalized.StartsWith("Assets/", [System.StringComparison]::OrdinalIgnoreCase)) {
        return Join-Path $ProjectRoot $normalized
    }
    return Join-Path $AssetRoot $normalized
}

function Resolve-PackageAssetPath {
    param([string]$PackageRoot, [string]$StoredPath)
    if ([string]::IsNullOrWhiteSpace($PackageRoot) -or [string]::IsNullOrWhiteSpace($StoredPath)) {
        return $null
    }
    if ([System.IO.Path]::IsPathRooted($StoredPath)) {
        return $StoredPath
    }
    $normalized = $StoredPath.Replace("\", "/")
    if ($normalized.StartsWith("Assets/", [System.StringComparison]::OrdinalIgnoreCase)) {
        return Join-Path $PackageRoot $normalized
    }
    return Join-Path (Join-Path $PackageRoot "Assets") $normalized
}

function Find-ScriptReferences {
    param($Node, [string]$SourcePath)

    if ($null -eq $Node) {
        return
    }

    if ($Node -is [System.Array]) {
        foreach ($item in $Node) {
            Find-ScriptReferences $item $SourcePath
        }
        return
    }

    if ($Node -is [System.Management.Automation.PSCustomObject]) {
        if ((Has-Property $Node "script") -and
            (Has-Property $Node.script "path") -and
            -not [string]::IsNullOrWhiteSpace([string]$Node.script.path)) {
            $references.Add([pscustomobject]@{
                source = $SourcePath
                path = [string]$Node.script.path
            })
        }

        foreach ($property in $Node.PSObject.Properties) {
            Find-ScriptReferences $property.Value $SourcePath
        }
    }
}

if (-not (Test-Path -LiteralPath $ProjectPath -PathType Leaf)) {
    Add-ScriptPathError "Project file is missing: $ProjectPath"
} else {
    $projectFile = (Resolve-Path -LiteralPath $ProjectPath).Path
    $projectRoot = Split-Path -Parent $projectFile
    $project = Read-JsonFile $projectFile
    if ($null -ne $project) {
        $assetDir = [string](Get-PropertyValue $project "assetDir" "Assets")
        $assetRoot = Join-Path $projectRoot $assetDir

        $scenePaths = New-Object System.Collections.Generic.List[string]
        if (Has-Property $project "scenes") {
            foreach ($scene in $project.scenes) {
                $scenePath = [string](Get-PropertyValue $scene "path" "")
                if (-not [string]::IsNullOrWhiteSpace($scenePath)) {
                    $scenePaths.Add((Join-Path $projectRoot $scenePath))
                }
            }
        }
        foreach ($field in @("activeScene", "startupScene")) {
            $storedPath = [string](Get-PropertyValue $project $field "")
            if (-not [string]::IsNullOrWhiteSpace($storedPath)) {
                $candidate = Join-Path $projectRoot $storedPath
                if (-not $scenePaths.Contains($candidate)) {
                    $scenePaths.Add($candidate)
                }
            }
        }

        foreach ($scenePath in $scenePaths) {
            if (-not (Test-Path -LiteralPath $scenePath -PathType Leaf)) {
                Add-ScriptPathError "Scene file is missing: $scenePath"
                continue
            }
            $sceneJson = Read-JsonFile $scenePath
            Find-ScriptReferences $sceneJson $scenePath
        }

        $legacyRootScripts = Join-Path $projectRoot "Scripts"
        if (Test-Path -LiteralPath $legacyRootScripts -PathType Container) {
            $legacyLua = Get-ChildItem -LiteralPath $legacyRootScripts -Filter "*.lua" -File -ErrorAction SilentlyContinue
            foreach ($script in $legacyLua) {
                Add-ScriptPathWarning "Legacy top-level script remains outside Assets/Scripts: $($script.FullName)"
            }
        }

        foreach ($reference in $references) {
            $storedPath = [string]$reference.path
            $normalized = $storedPath.Replace("\", "/")
            if ($normalized.StartsWith("Scripts/", [System.StringComparison]::OrdinalIgnoreCase) -and -not $AllowLegacyRootScripts) {
                Add-ScriptPathError "Legacy script reference '$storedPath' in '$($reference.source)'. Use Assets/Scripts/..."
            }

            $projectScriptPath = Resolve-MiniEngineAssetPath $projectRoot $assetRoot $storedPath
            if (-not (Test-Path -LiteralPath $projectScriptPath -PathType Leaf)) {
                Add-ScriptPathError "Script reference '$storedPath' in '$($reference.source)' does not resolve to a file: $projectScriptPath"
            }

            if (-not [string]::IsNullOrWhiteSpace($PackageRoot)) {
                $packageScriptPath = Resolve-PackageAssetPath $PackageRoot $storedPath
                if (-not (Test-Path -LiteralPath $packageScriptPath -PathType Leaf)) {
                    Add-ScriptPathError "Packaged script reference '$storedPath' is missing from package: $packageScriptPath"
                }
            }
        }
    }
}

$report = [pscustomobject]@{
    format = "MiniEngineScriptPathInspection"
    projectPath = $ProjectPath
    packageRoot = $PackageRoot
    referenceCount = $references.Count
    references = $references
    warnings = $warnings
    errors = $errors
    passed = ($errors.Count -eq 0)
}

$reportDirectory = Split-Path -Parent $ReportPath
if (-not [string]::IsNullOrWhiteSpace($reportDirectory)) {
    New-Item -ItemType Directory -Path $reportDirectory -Force | Out-Null
}
$report | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $ReportPath -Encoding UTF8

foreach ($warning in $warnings) {
    Write-Warning $warning
}

if ($errors.Count -gt 0) {
    foreach ($err in $errors) {
        Write-Error $err -ErrorAction Continue
    }
    Write-Host "Script path inspection failed: $($errors.Count) error(s), $($warnings.Count) warning(s)."
    exit 1
}

Write-Host "Script path inspection passed: $($references.Count) reference(s), $($warnings.Count) warning(s)."
