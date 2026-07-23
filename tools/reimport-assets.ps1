param(
    [string]$ProjectPath,
    [string]$AssetPath,
    [string]$ReportPath
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($ProjectPath)) {
    $ProjectPath = Join-Path $repo "Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj"
}
if ([string]::IsNullOrWhiteSpace($ReportPath)) {
    $ReportPath = Join-Path $repo "Build\Reports\asset-reimport.json"
}

$reimported = New-Object System.Collections.Generic.List[object]
$warnings = New-Object System.Collections.Generic.List[string]
$errors = New-Object System.Collections.Generic.List[string]

function Add-ReimportWarning {
    param([string]$Message)
    $warnings.Add($Message)
}

function Add-ReimportError {
    param([string]$Message)
    $errors.Add($Message)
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

function Set-PropertyValue {
    param($Object, [string]$Name, $Value)
    if (Has-Property $Object $Name) {
        $Object.PSObject.Properties[$Name].Value = $Value
    } else {
        $Object | Add-Member -NotePropertyName $Name -NotePropertyValue $Value
    }
}

function Read-JsonOptional {
    param([string]$Path)
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) {
        return $null
    }
    try {
        return Get-Content -LiteralPath $Path -Raw | ConvertFrom-Json
    } catch {
        Add-ReimportWarning "Invalid metadata JSON will be regenerated: $Path"
        return $null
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

function Get-RelativePath {
    param([string]$Root, [string]$Path)
    return [System.IO.Path]::GetRelativePath($Root, $Path).Replace("\", "/")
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
        ".prefab" { return "Prefab" }
        ".scene" { return "Scene" }
        default { return "Unknown" }
    }
}

function Get-FileHashString {
    param([string]$Path)
    return (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant()
}

function Invoke-ReimportAsset {
    param([string]$ProjectRoot, [string]$AbsolutePath)

    $assetType = Get-AssetType $AbsolutePath
    if ($assetType -eq "Unknown") {
        return
    }

    $relativePath = Get-RelativePath $ProjectRoot $AbsolutePath
    $metadataPath = "$AbsolutePath.meta"
    $metadata = Read-JsonOptional $metadataPath
    if ($null -eq $metadata) {
        $metadata = [pscustomobject]@{}
    }

    $guid = [string](Get-PropertyValue $metadata "guid" "")
    if ([string]::IsNullOrWhiteSpace($guid)) {
        $guid = [guid]::NewGuid().ToString()
    }

    $sourceHash = Get-FileHashString $AbsolutePath
    $cacheRelativePath = ".mini/cache/imports/$guid/$([System.IO.Path]::GetFileName($AbsolutePath))"
    $cachePath = Resolve-ProjectPath $ProjectRoot $cacheRelativePath
    $cacheDir = Split-Path -Parent $cachePath
    New-Item -ItemType Directory -Path $cacheDir -Force | Out-Null
    Copy-Item -LiteralPath $AbsolutePath -Destination $cachePath -Force

    $importWarnings = @()
    Set-PropertyValue $metadata "version" 1
    Set-PropertyValue $metadata "guid" $guid
    Set-PropertyValue $metadata "type" $assetType
    Set-PropertyValue $metadata "sourcePath" $relativePath
    Set-PropertyValue $metadata "importedPath" $relativePath
    Set-PropertyValue $metadata "sourceHash" $sourceHash
    Set-PropertyValue $metadata "importCachePath" $cacheRelativePath
    Set-PropertyValue $metadata "cacheVersion" 1
    Set-PropertyValue $metadata "lastWriteTime" (Get-Item -LiteralPath $AbsolutePath).LastWriteTimeUtc.Ticks
    Set-PropertyValue $metadata "importerVersion" 1
    if (-not (Has-Property $metadata "importSettings")) {
        Set-PropertyValue $metadata "importSettings" ([pscustomobject]@{})
    }
    if (-not (Has-Property $metadata "dependencies")) {
        Set-PropertyValue $metadata "dependencies" @()
    }
    Set-PropertyValue $metadata "lastImportWarnings" $importWarnings
    Write-JsonFile $metadataPath $metadata

    $manifest = [ordered]@{
        format = "MiniEngineImportCache"
        version = 1
        guid = $guid
        type = $assetType
        sourcePath = $relativePath
        sourceHash = $sourceHash
        artifactPath = $cacheRelativePath
        importerVersion = 1
        warnings = $importWarnings
    }
    Write-JsonFile (Join-Path $cacheDir "import_manifest.json") $manifest

    $reimported.Add([pscustomobject]@{
        path = $relativePath
        type = $assetType
        guid = $guid
        sourceHash = $sourceHash
        importCachePath = $cacheRelativePath
        metadataPath = Get-RelativePath $ProjectRoot $metadataPath
    })
}

if (-not (Test-Path -LiteralPath $ProjectPath -PathType Leaf)) {
    Add-ReimportError "Project file is missing: $ProjectPath"
} else {
    $projectFile = (Resolve-Path -LiteralPath $ProjectPath).Path
    $projectRoot = Split-Path -Parent $projectFile
    $project = Get-Content -LiteralPath $projectFile -Raw | ConvertFrom-Json
    $assetRoot = Resolve-ProjectPath $projectRoot ([string](Get-PropertyValue $project "assetDir" "Assets"))

    if (-not (Test-Path -LiteralPath $assetRoot -PathType Container)) {
        Add-ReimportError "Asset root is missing: $assetRoot"
    } elseif (-not [string]::IsNullOrWhiteSpace($AssetPath)) {
        $absoluteAssetPath = Resolve-ProjectPath $projectRoot $AssetPath
        if (-not (Test-Path -LiteralPath $absoluteAssetPath -PathType Leaf)) {
            Add-ReimportError "Asset is missing: $AssetPath"
        } else {
            Invoke-ReimportAsset $projectRoot $absoluteAssetPath
        }
    } else {
        $assetFiles = Get-ChildItem -LiteralPath $assetRoot -File -Recurse -ErrorAction SilentlyContinue |
            Where-Object {
                $_.Extension -ne ".meta" -and
                $_.Name -ne ".gitkeep" -and
                -not (Test-IsGeneratedProjectPath $projectRoot $_.FullName)
            }
        foreach ($assetFile in $assetFiles) {
            Invoke-ReimportAsset $projectRoot $assetFile.FullName
        }
    }
}

$report = [ordered]@{
    format = "MiniEngineAssetReimport"
    version = 1
    projectPath = $ProjectPath
    assetPath = $AssetPath
    reimportedCount = $reimported.Count
    reimported = @($reimported.ToArray())
    warnings = @($warnings.ToArray())
    errors = @($errors.ToArray())
    passed = $errors.Count -eq 0
}

$reportDirectory = Split-Path -Parent $ReportPath
if (-not [string]::IsNullOrWhiteSpace($reportDirectory)) {
    New-Item -ItemType Directory -Path $reportDirectory -Force | Out-Null
}
$report | ConvertTo-Json -Depth 16 | Set-Content -LiteralPath $ReportPath -Encoding UTF8

foreach ($warning in $warnings) {
    Write-Warning $warning
}
if ($errors.Count -gt 0) {
    foreach ($err in $errors) {
        Write-Error $err -ErrorAction Continue
    }
    Write-Host "Asset reimport failed: $($errors.Count) error(s), $($warnings.Count) warning(s)."
    exit 1
}

Write-Host "Asset reimported: $($reimported.Count) asset(s)."
Write-Host "Report: $ReportPath"
