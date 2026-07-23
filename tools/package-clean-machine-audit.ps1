param(
    [string]$ProjectPath,
    [string]$PackageRoot
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($ProjectPath)) {
    $ProjectPath = Join-Path $repo "Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj"
}

$errors = New-Object System.Collections.Generic.List[string]
$warnings = New-Object System.Collections.Generic.List[string]

function Add-AuditError {
    param([string]$Message)
    $errors.Add($Message)
}

function Add-AuditWarning {
    param([string]$Message)
    $warnings.Add($Message)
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

function Test-File {
    param([string]$Path, [string]$Description)
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) {
        Add-AuditError "Missing ${Description}: $Path"
    }
}

function Test-AnyFileExists {
    param([string]$Root, [string[]]$Names, [string]$Description)
    foreach ($name in $Names) {
        if (Test-Path -LiteralPath (Join-Path $Root $name) -PathType Leaf) {
            return
        }
    }
    Add-AuditError "Missing $Description. Expected one of: $($Names -join ', ')"
}

function Test-DebugDllName {
    param([string]$Name)
    $lower = $Name.ToLowerInvariant()
    return $lower -eq "sdl2d.dll" -or
        $lower -eq "glew32d.dll" -or
        $lower -eq "zlibd1.dll" -or
        $lower.Contains("-mtd.dll")
}

if ([string]::IsNullOrWhiteSpace($PackageRoot)) {
    if (-not (Test-Path -LiteralPath $ProjectPath -PathType Leaf)) {
        Add-AuditError "Project file is missing: $ProjectPath"
    } else {
        $projectFile = (Resolve-Path -LiteralPath $ProjectPath).Path
        $projectRoot = Split-Path -Parent $projectFile
        $project = Read-JsonFile $projectFile
        if ($null -ne $project) {
            $buildOutputDir = [string](Get-PropertyValue $project "buildOutputDir" "PackagedBuild")
            $PackageRoot = Resolve-ProjectPath $projectRoot $buildOutputDir
        }
    }
}

if ([string]::IsNullOrWhiteSpace($PackageRoot) -or -not (Test-Path -LiteralPath $PackageRoot -PathType Container)) {
    Add-AuditError "Package root is missing: $PackageRoot"
} else {
    $packageRootFull = (Resolve-Path -LiteralPath $PackageRoot).Path
    Test-File (Join-Path $packageRootFull "Game.exe") "packaged executable"
    Test-File (Join-Path $packageRootFull "Config\runtime.cfg") "runtime config"
    Test-File (Join-Path $packageRootFull "Config\runtime_manifest.json") "runtime manifest"
    Test-File (Join-Path $packageRootFull "Config\package_validation.json") "package validation"
    Test-File (Join-Path $packageRootFull "Logs\package_report.txt") "package report"
    Test-File (Join-Path $packageRootFull "Logs\package_summary.md") "package summary"
    Test-AnyFileExists $packageRootFull @("SDL2.dll", "SDL2d.dll") "SDL2 runtime DLL"
    Test-AnyFileExists $packageRootFull @("glew32.dll", "glew32d.dll") "GLEW runtime DLL"

    $debugFiles = Get-ChildItem -LiteralPath $packageRootFull -File -Recurse -ErrorAction SilentlyContinue |
        Where-Object {
            $_.Extension -in @(".pdb", ".ilk", ".idb", ".tlog", ".recipe") -or
            ($_.Extension -eq ".obj" -and $_.FullName -notmatch "\\Assets\\")
        }
    foreach ($file in $debugFiles) {
        Add-AuditWarning "Package contains development artifact: $($file.FullName)"
    }
    $debugDlls = Get-ChildItem -LiteralPath $packageRootFull -File -Recurse -Filter "*.dll" -ErrorAction SilentlyContinue |
        Where-Object { Test-DebugDllName $_.Name }

    $textFiles = Get-ChildItem -LiteralPath $packageRootFull -File -Recurse -ErrorAction SilentlyContinue |
        Where-Object { $_.Extension -in @(".cfg", ".json", ".scene", ".prefab", ".txt", ".lua") }
    foreach ($file in $textFiles) {
        $text = Get-Content -LiteralPath $file.FullName -Raw -ErrorAction SilentlyContinue
        if ($text -match "C:\\Users\\" -or $text -match "C:\\Libraries\\") {
            Add-AuditError "Package file contains a machine-local path: $($file.FullName)"
        }
        if ($text -match [regex]::Escape($repo.Path)) {
            Add-AuditError "Package file contains the source repo path: $($file.FullName)"
        }
    }

    $manifestPath = Join-Path $packageRootFull "Config\runtime_manifest.json"
    if (Test-Path -LiteralPath $manifestPath -PathType Leaf) {
        $manifest = Read-JsonFile $manifestPath
        if ($null -ne $manifest) {
            foreach ($required in @("format", "version", "engineVersion", "runtimeIdentifier", "startupScene", "renderProfile", "packageProfile", "diagnostics")) {
                if (-not (Has-Property $manifest $required)) {
                    Add-AuditError "runtime_manifest.json is missing '$required'."
                }
            }
            if ((Get-PropertyValue $manifest "format" "") -ne "MiniEngineRuntimeManifest") {
                Add-AuditError "runtime_manifest.json has an unexpected format."
            }
        }
    }

    $validationPath = Join-Path $packageRootFull "Config\package_validation.json"
    if (Test-Path -LiteralPath $validationPath -PathType Leaf) {
        $validation = Read-JsonFile $validationPath
        if ($null -ne $validation) {
            foreach ($required in @("format", "version", "passed", "requiredFiles", "missingRequiredFiles", "pathLeakFiles")) {
                if (-not (Has-Property $validation $required)) {
                    Add-AuditError "package_validation.json is missing '$required'."
                }
            }
            $buildProfile = [string](Get-PropertyValue $validation "buildProfile" "")
            if ($buildProfile -ne "DebugGame") {
                foreach ($dll in @($debugDlls)) {
                    Add-AuditError "Development/Release package contains debug DLL: $($dll.Name)"
                }
                foreach ($dll in @(Get-PropertyValue $validation "debugDynamicLibraries" @())) {
                    Add-AuditError "package_validation.json reports debug DLL in non-debug package: $dll"
                }
            }
            if ((Get-PropertyValue $validation "format" "") -ne "MiniEnginePackageValidation") {
                Add-AuditError "package_validation.json has an unexpected format."
            }
            if ((Get-PropertyValue $validation "passed" $false) -ne $true) {
                Add-AuditError "package_validation.json reports package validation failed."
            }
            foreach ($missing in @(Get-PropertyValue $validation "missingRequiredFiles" @())) {
                Add-AuditError "package_validation.json reports missing required file: $missing"
            }
            foreach ($leaked in @(Get-PropertyValue $validation "pathLeakFiles" @())) {
                Add-AuditError "package_validation.json reports machine-local path leak: $leaked"
            }
        }
    }
}

foreach ($warning in $warnings) {
    Write-Warning $warning
}

if ($errors.Count -gt 0) {
    foreach ($err in $errors) {
        Write-Error $err -ErrorAction Continue
    }
    Write-Host "Clean-machine package audit failed: $($errors.Count) error(s), $($warnings.Count) warning(s)."
    exit 1
}

Write-Host "Clean-machine package audit passed: $($warnings.Count) warning(s)."
