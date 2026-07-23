param(
    [string[]]$ProjectRoots
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if (-not $ProjectRoots -or $ProjectRoots.Count -eq 0) {
    $ProjectRoots = @(Join-Path $repo "Samples\RetroPSXVerticalSlice")
}

$errors = New-Object System.Collections.Generic.List[string]
$warnings = New-Object System.Collections.Generic.List[string]
$guidOwners = @{}
$recognizedAssetCount = 0

function Add-AssetError {
    param([string]$Message)
    $errors.Add($Message)
}

function Add-AssetWarning {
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
        Add-AssetError "Invalid JSON in '$Path': $($_.Exception.Message)"
        return $null
    }
}

function Get-AssetType {
    param([string]$Path)

    switch ([System.IO.Path]::GetExtension($Path).ToLowerInvariant()) {
        ".fbx" { return "Model" }
        ".obj" { return "Model" }
        ".gltf" { return "Model" }
        ".glb" { return "Model" }
        ".dae" { return "Model" }
        ".3ds" { return "Model" }
        ".blend" { return "Model" }
        ".ply" { return "Model" }
        ".stl" { return "Model" }
        ".png" { return "Texture" }
        ".jpg" { return "Texture" }
        ".jpeg" { return "Texture" }
        ".tga" { return "Texture" }
        ".bmp" { return "Texture" }
        ".hdr" { return "Texture" }
        ".psd" { return "Texture" }
        ".wav" { return "Audio" }
        ".mp3" { return "Audio" }
        ".ogg" { return "Audio" }
        ".flac" { return "Audio" }
        ".lua" { return "Script" }
        ".cs" { return "Script" }
        ".cpp" { return "Script" }
        ".h" { return "Script" }
        ".prefab" { return "Prefab" }
        ".scene" { return "Scene" }
        ".json" { return "Scene" }
        default { return "Unknown" }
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

function Test-IsGeneratedProjectPath {
    param([string]$ProjectRoot, [string]$Path)
    $relative = [System.IO.Path]::GetRelativePath($ProjectRoot, $Path).Replace("\", "/")
    foreach ($segment in $relative.Split("/", [System.StringSplitOptions]::RemoveEmptyEntries)) {
        if ($segment -in @(".mini", "Build", "PackagedBuild", "Logs", "RuntimeData", "Saves")) {
            return $true
        }
    }
    return $false
}

function Test-AssetMetadata {
    param([string]$ProjectRoot, [string]$AssetPath)

    $assetType = Get-AssetType $AssetPath
    if ($assetType -eq "Unknown") {
        return
    }

    $script:recognizedAssetCount += 1
    $metadataPath = "$AssetPath.meta"
    if (-not (Test-Path -LiteralPath $metadataPath -PathType Leaf)) {
        Add-AssetError "Missing metadata sidecar for '$AssetPath'."
        return
    }

    $metadata = Read-JsonFile $metadataPath
    if ($null -eq $metadata) {
        return
    }

    foreach ($requiredField in @("version", "guid", "type", "sourcePath", "importedPath", "lastWriteTime", "importerVersion", "importSettings", "dependencies")) {
        if (-not (Has-Property $metadata $requiredField)) {
            Add-AssetError "'$metadataPath' is missing '$requiredField'."
        }
    }
    foreach ($betaField in @("sourceHash", "importCachePath", "cacheVersion", "lastImportWarnings")) {
        if (-not (Has-Property $metadata $betaField)) {
            Add-AssetWarning "'$metadataPath' is missing beta import-cache field '$betaField'. Run tools/reimport-assets.ps1 or rescan in the editor."
        }
    }

    $metadataVersion = Get-PropertyValue $metadata "version" ""
    if ([int](Get-PropertyValue $metadata "version" 0) -ne 1) {
        Add-AssetError "'$metadataPath' has unsupported metadata version '$metadataVersion'."
    }

    $importerVersion = Get-PropertyValue $metadata "importerVersion" ""
    if ([int](Get-PropertyValue $metadata "importerVersion" 0) -ne 1) {
        Add-AssetWarning "'$metadataPath' has importerVersion '$importerVersion'. Current importer version is 1."
    }

    $guid = [string](Get-PropertyValue $metadata "guid" "")
    if ([string]::IsNullOrWhiteSpace($guid)) {
        Add-AssetError "'$metadataPath' has an empty GUID."
    } elseif ($guidOwners.ContainsKey($guid)) {
        Add-AssetError "Duplicate asset GUID '$guid' in '$metadataPath' and '$($guidOwners[$guid])'."
    } else {
        $guidOwners[$guid] = $metadataPath
    }

    $type = [string](Get-PropertyValue $metadata "type" "")
    if ($type -ne $assetType) {
        Add-AssetWarning "'$metadataPath' says type '$type', expected '$assetType'."
    }

    $sourcePath = [string](Get-PropertyValue $metadata "sourcePath" "")
    $resolvedSource = Resolve-ProjectPath $ProjectRoot $sourcePath
    if ($null -eq $resolvedSource -or -not (Test-Path -LiteralPath $resolvedSource -PathType Leaf)) {
        Add-AssetError "'$metadataPath' sourcePath does not exist: '$sourcePath'."
    }

    $importCachePath = [string](Get-PropertyValue $metadata "importCachePath" "")
    if (-not [string]::IsNullOrWhiteSpace($importCachePath)) {
        $resolvedCache = Resolve-ProjectPath $ProjectRoot $importCachePath
        if ($null -eq $resolvedCache -or -not (Test-Path -LiteralPath $resolvedCache -PathType Leaf)) {
            Add-AssetWarning "'$metadataPath' importCachePath does not exist yet: '$importCachePath'. Run tools/reimport-assets.ps1 or rescan in the editor."
        }
        $manifestPath = Join-Path (Split-Path -Parent $resolvedCache) "import_manifest.json"
        if (-not (Test-Path -LiteralPath $manifestPath -PathType Leaf)) {
            Add-AssetWarning "'$metadataPath' import cache manifest is missing: '$manifestPath'."
        }
    }
}

function Test-ProjectAssets {
    param([string]$Root)

    $resolvedRoot = Resolve-Path -LiteralPath $Root -ErrorAction SilentlyContinue
    if ($null -eq $resolvedRoot) {
        Add-AssetError "Project root '$Root' does not exist."
        return
    }

    $projectFiles = @()
    if ([System.IO.Path]::GetExtension($resolvedRoot.Path) -eq ".meproj") {
        $projectFiles = @($resolvedRoot.Path)
    } else {
        $projectFiles = @(Get-ChildItem -LiteralPath $resolvedRoot.Path -Filter "*.meproj" -File -ErrorAction SilentlyContinue | ForEach-Object { $_.FullName })
    }

    foreach ($projectFile in $projectFiles) {
        $projectRoot = Split-Path -Parent $projectFile
        $project = Read-JsonFile $projectFile
        if ($null -eq $project) {
            continue
        }

        $assetDir = [string](Get-PropertyValue $project "assetDir" "Assets")
        $assetRoot = Resolve-ProjectPath $projectRoot $assetDir
        if ($null -eq $assetRoot -or -not (Test-Path -LiteralPath $assetRoot -PathType Container)) {
            Add-AssetError "'$projectFile' has missing assetDir '$assetDir'."
            continue
        }

        $assetFiles = Get-ChildItem -LiteralPath $assetRoot -File -Recurse -ErrorAction SilentlyContinue |
            Where-Object {
                $_.Extension -ne ".meta" -and
                $_.Name -ne ".gitkeep" -and
                -not (Test-IsGeneratedProjectPath $projectRoot $_.FullName)
            }
        foreach ($assetFile in $assetFiles) {
            Test-AssetMetadata $projectRoot $assetFile.FullName
        }
    }
}

foreach ($root in $ProjectRoots) {
    Test-ProjectAssets $root
}

if ($recognizedAssetCount -eq 0) {
    Add-AssetWarning "No recognized imported assets found. Built-in-only sample projects are valid, but asset metadata is not exercised."
}

foreach ($warning in $warnings) {
    Write-Warning $warning
}

if ($errors.Count -gt 0) {
    foreach ($err in $errors) {
        Write-Error $err -ErrorAction Continue
    }
    Write-Host "Asset validation failed: $($errors.Count) error(s), $($warnings.Count) warning(s)."
    exit 1
}

Write-Host "Asset validation passed: $($recognizedAssetCount) recognized asset(s), $($warnings.Count) warning(s)."
