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
    $ReportPath = Join-Path $repo "Build\Reports\asset-repair-report.json"
}

$repairs = New-Object System.Collections.Generic.List[object]
$warnings = New-Object System.Collections.Generic.List[string]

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

function Read-JsonFile {
    param([string]$Path)
    return Get-Content -LiteralPath $Path -Raw | ConvertFrom-Json
}

function Write-JsonFile {
    param([string]$Path, $Value)
    $Value | ConvertTo-Json -Depth 32 | Set-Content -LiteralPath $Path -Encoding UTF8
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

function Get-RelativePath {
    param([string]$Root, [string]$Path)
    return [System.IO.Path]::GetRelativePath($Root, $Path).Replace("\", "/")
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

function Build-GuidIndex {
    param([string]$ProjectRoot)

    $index = @{}
    $metadataFiles = Get-ChildItem -LiteralPath $ProjectRoot -Filter "*.meta" -File -Recurse -ErrorAction SilentlyContinue |
        Where-Object { -not (Test-IsGeneratedProjectPath $ProjectRoot $_.FullName) }
    foreach ($metadataFile in $metadataFiles) {
        try {
            $metadata = Read-JsonFile $metadataFile.FullName
            $guid = [string](Get-PropertyValue $metadata "guid" "")
            $sourcePath = [string](Get-PropertyValue $metadata "sourcePath" "")
            if (-not [string]::IsNullOrWhiteSpace($guid) -and -not [string]::IsNullOrWhiteSpace($sourcePath)) {
                $resolved = Resolve-ProjectPath $ProjectRoot $sourcePath
                if ($null -ne $resolved -and (Test-Path -LiteralPath $resolved -PathType Leaf)) {
                    $index[$guid] = Get-RelativePath $ProjectRoot $resolved
                }
            }
        } catch {
            $warnings.Add("Skipping invalid metadata: $($metadataFile.FullName)")
        }
    }
    return $index
}

function Repair-AssetReference {
    param($Object, [string]$PathField, [string]$GuidField, [hashtable]$GuidIndex, [string]$ProjectRoot, [string]$DataFile, [string]$Label)

    if ($null -eq $Object) {
        return $false
    }

    $storedPath = [string](Get-PropertyValue $Object $PathField "")
    $guid = [string](Get-PropertyValue $Object $GuidField "")
    if ([string]::IsNullOrWhiteSpace($storedPath) -or $storedPath.StartsWith("builtin://") -or [string]::IsNullOrWhiteSpace($guid)) {
        return $false
    }

    $resolved = Resolve-ProjectPath $ProjectRoot $storedPath
    if ($null -ne $resolved -and (Test-Path -LiteralPath $resolved -PathType Leaf)) {
        return $false
    }
    if (-not $GuidIndex.ContainsKey($guid)) {
        return $false
    }

    $newPath = [string]$GuidIndex[$guid]
    Set-PropertyValue $Object $PathField $newPath
    $repairs.Add([pscustomobject]@{
        file = $DataFile
        field = $Label
        oldPath = $storedPath
        newPath = $newPath
        guid = $guid
    })
    return $true
}

function Repair-EntityAssetReferences {
    param($Entity, [hashtable]$GuidIndex, [string]$ProjectRoot, [string]$DataFile)

    $changed = $false
    if (Has-Property $Entity "mesh") {
        $changed = (Repair-AssetReference (Get-PropertyValue $Entity "mesh") "path" "guid" $GuidIndex $ProjectRoot $DataFile "mesh.path") -or $changed
    }
    if (Has-Property $Entity "material") {
        $changed = (Repair-AssetReference (Get-PropertyValue $Entity "material") "albedoTexture" "albedoTextureGuid" $GuidIndex $ProjectRoot $DataFile "material.albedoTexture") -or $changed
    }
    if (Has-Property $Entity "script") {
        $changed = (Repair-AssetReference (Get-PropertyValue $Entity "script") "path" "guid" $GuidIndex $ProjectRoot $DataFile "script.path") -or $changed
    }
    if (Has-Property $Entity "audioSource") {
        $changed = (Repair-AssetReference (Get-PropertyValue $Entity "audioSource") "path" "guid" $GuidIndex $ProjectRoot $DataFile "audioSource.path") -or $changed
    }
    if (Has-Property $Entity "animation") {
        $animation = Get-PropertyValue $Entity "animation"
        $changed = (Repair-AssetReference $animation "animationAsset" "animationAssetGuid" $GuidIndex $ProjectRoot $DataFile "animation.animationAsset") -or $changed
        $changed = (Repair-AssetReference $animation "asset" "animationAssetGuid" $GuidIndex $ProjectRoot $DataFile "animation.asset") -or $changed
    }
    if (Has-Property $Entity "runtimeUI") {
        $changed = (Repair-AssetReference (Get-PropertyValue $Entity "runtimeUI") "texturePath" "textureGuid" $GuidIndex $ProjectRoot $DataFile "runtimeUI.texturePath") -or $changed
    }
    return $changed
}

if (-not (Test-Path -LiteralPath $ProjectPath -PathType Leaf)) {
    throw "Project file is missing: $ProjectPath"
}

$projectFile = (Resolve-Path -LiteralPath $ProjectPath).Path
$projectRoot = Split-Path -Parent $projectFile
$guidIndex = Build-GuidIndex $projectRoot

$dataFiles = Get-ChildItem -LiteralPath $projectRoot -File -Recurse -ErrorAction SilentlyContinue |
    Where-Object {
        $_.Extension -in @(".scene", ".prefab") -and
        -not (Test-IsGeneratedProjectPath $projectRoot $_.FullName)
    }

foreach ($file in $dataFiles) {
    $json = Read-JsonFile $file.FullName
    $changed = $false
    if ($file.Extension -eq ".scene" -and (Has-Property $json "entities")) {
        foreach ($entity in @($json.entities)) {
            $changed = (Repair-EntityAssetReferences $entity $guidIndex $projectRoot $file.FullName) -or $changed
        }
    } elseif ($file.Extension -eq ".prefab" -and (Has-Property $json "entity")) {
        $changed = Repair-EntityAssetReferences (Get-PropertyValue $json "entity") $guidIndex $projectRoot $file.FullName
    }

    if ($changed) {
        Write-JsonFile $file.FullName $json
    }
}

$report = [ordered]@{
    format = "MiniEngineAssetRepairReport"
    version = 1
    projectPath = $projectFile
    repairedCount = $repairs.Count
    repairs = @($repairs.ToArray())
    warnings = @($warnings.ToArray())
    passed = $true
}

$reportDirectory = Split-Path -Parent $ReportPath
if (-not [string]::IsNullOrWhiteSpace($reportDirectory)) {
    New-Item -ItemType Directory -Path $reportDirectory -Force | Out-Null
}
$report | ConvertTo-Json -Depth 16 | Set-Content -LiteralPath $ReportPath -Encoding UTF8

foreach ($warning in $warnings) {
    Write-Warning $warning
}
Write-Host "Asset references repaired: $($repairs.Count)."
Write-Host "Report: $ReportPath"
