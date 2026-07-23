param(
    [string]$ProjectPath,
    [string]$Configuration = "Debug"
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($ProjectPath)) {
    $ProjectPath = Join-Path $repo "Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj"
}

$errors = New-Object System.Collections.Generic.List[string]
$warnings = New-Object System.Collections.Generic.List[string]

function Add-PreflightError {
    param([string]$Message)
    $errors.Add($Message)
}

function Add-PreflightWarning {
    param([string]$Message)
    $warnings.Add($Message)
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
        Add-PreflightError "Invalid JSON in '$Path': $($_.Exception.Message)"
        return $null
    }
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

function Test-AnyFileExists {
    param([string]$Root, [string[]]$Names, [string]$Description)

    foreach ($name in $Names) {
        $candidate = Join-Path $Root $name
        if (Test-Path -LiteralPath $candidate -PathType Leaf) {
            return
        }
    }

    Add-PreflightError "Missing $Description. Expected one of: $($Names -join ', ')"
}

$outputRoot = Join-Path $repo "x64\$Configuration"
if (-not (Test-Path -LiteralPath $outputRoot -PathType Container)) {
    Add-PreflightError "Build output folder is missing: $outputRoot"
} else {
    Test-AnyFileExists $outputRoot @("Demo.exe") "editor/runtime executable"
    Test-AnyFileExists $outputRoot @("Engine.lib") "Engine.lib"
    Test-AnyFileExists $outputRoot @("lua.lib") "Lua static library"
    Test-AnyFileExists $outputRoot @("SDL2d.dll", "SDL2.dll") "SDL2 runtime DLL"
    Test-AnyFileExists $outputRoot @("glew32d.dll", "glew32.dll") "GLEW runtime DLL"
    Test-AnyFileExists $outputRoot @("assimp-vc145-mtd.dll", "assimp-vc145-mt.dll") "Assimp runtime DLL"
}

if (-not (Test-Path -LiteralPath $ProjectPath -PathType Leaf)) {
    Add-PreflightError "Project file is missing: $ProjectPath"
} else {
    $projectRoot = Split-Path -Parent (Resolve-Path -LiteralPath $ProjectPath)
    $project = Read-JsonFile $ProjectPath
    if ($null -ne $project) {
        foreach ($required in @("name", "engineVersion", "assetDir", "sceneDir", "startupScene", "buildProfile")) {
            if (-not (Has-Property $project $required)) {
                Add-PreflightError "'$ProjectPath' is missing '$required'."
            }
        }

        $buildProfile = Get-PropertyValue $project "buildProfile" $null
        $profileName = [string](Get-PropertyValue $buildProfile "profile" "Development")
        if ($profileName -ne "DebugGame") {
            $releaseBin = Join-Path $repo "vcpkg_installed\x64-windows\bin"
            Test-AnyFileExists $releaseBin @("SDL2.dll") "release SDL2 DLL for Development/Release packaging"
            Test-AnyFileExists $releaseBin @("glew32.dll") "release GLEW DLL for Development/Release packaging"
            Test-AnyFileExists $releaseBin @("assimp-vc145-mt.dll", "assimp-vc143-mt.dll") "release Assimp DLL for Development/Release packaging"
        }

        $startupScene = Resolve-ProjectPath $projectRoot ([string](Get-PropertyValue $project "startupScene" ""))
        if ($null -eq $startupScene -or -not (Test-Path -LiteralPath $startupScene -PathType Leaf)) {
            Add-PreflightError "'$ProjectPath' startupScene is missing."
        }

        $buildOutputDir = [string](Get-PropertyValue $project "buildOutputDir" "PackagedBuild")
        $packageRoot = Resolve-ProjectPath $projectRoot $buildOutputDir
        if ($null -eq $packageRoot -or -not (Test-Path -LiteralPath $packageRoot -PathType Container)) {
            Add-PreflightWarning "Package output folder does not exist yet: $buildOutputDir"
        } else {
            foreach ($requiredPackageFile in @(
                "Game.exe",
                "Config\runtime.cfg",
                "Config\runtime_manifest.json",
                "Config\package_validation.json",
                "Logs\package_report.txt",
                "Logs\package_summary.md"
            )) {
                $packageFile = Join-Path $packageRoot $requiredPackageFile
                if (-not (Test-Path -LiteralPath $packageFile -PathType Leaf)) {
                    Add-PreflightWarning "Existing package is missing '$requiredPackageFile'. Rebuild the project package before release QA."
                }
            }

            $validationPath = Join-Path $packageRoot "Config\package_validation.json"
            if (Test-Path -LiteralPath $validationPath -PathType Leaf) {
                $validation = Read-JsonFile $validationPath
                if ($null -ne $validation) {
                    if ((Get-PropertyValue $validation "format" "") -ne "MiniEnginePackageValidation") {
                        Add-PreflightWarning "Existing package validation has an unexpected format."
                    }
                    if ((Get-PropertyValue $validation "passed" $false) -ne $true) {
                        Add-PreflightWarning "Existing package validation did not pass. Rebuild the project package before release QA."
                    }
                    if (@(Get-PropertyValue $validation "missingRequiredFiles" @()).Count -gt 0) {
                        Add-PreflightWarning "Existing package validation reports missing required files."
                    }
                }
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
    Write-Host "Packaging preflight failed: $($errors.Count) error(s), $($warnings.Count) warning(s)."
    exit 1
}

Write-Host "Packaging preflight passed: $($warnings.Count) warning(s)."
