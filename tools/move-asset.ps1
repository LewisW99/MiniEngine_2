[CmdletBinding(SupportsShouldProcess = $true)]
param(
    [Parameter(Mandatory = $true)]
    [string]$ProjectPath,
    [Parameter(Mandatory = $true)]
    [string]$SourcePath,
    [Parameter(Mandatory = $true)]
    [string]$DestinationPath,
    [string]$ReportPath
)

$ErrorActionPreference = "Stop"

function Read-JsonFile {
    param([string]$Path)
    return Get-Content -LiteralPath $Path -Raw | ConvertFrom-Json
}

function Write-JsonFile {
    param([string]$Path, $Value)
    $Value | ConvertTo-Json -Depth 32 | Set-Content -LiteralPath $Path -Encoding UTF8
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

function Resolve-ProjectPath {
    param([string]$ProjectRoot, [string]$StoredPath, [string]$AssetRoot)
    if ([System.IO.Path]::IsPathRooted($StoredPath)) {
        return [System.IO.Path]::GetFullPath($StoredPath)
    }

    $normalized = $StoredPath.Replace("\", "/")
    if ($normalized.StartsWith("Assets/", [System.StringComparison]::OrdinalIgnoreCase)) {
        return [System.IO.Path]::GetFullPath((Join-Path $ProjectRoot $StoredPath))
    }

    $projectRelative = [System.IO.Path]::GetFullPath((Join-Path $ProjectRoot $StoredPath))
    if (Test-Path -LiteralPath $projectRelative) {
        return $projectRelative
    }

    return [System.IO.Path]::GetFullPath((Join-Path $AssetRoot $StoredPath))
}

function Get-RelativePath {
    param([string]$Root, [string]$Path)
    return [System.IO.Path]::GetRelativePath($Root, $Path).Replace("\", "/")
}

function Update-AssetReference {
    param($Object, [string]$PathField, [string]$GuidField, [string]$OldPath, [string]$NewPath, [string]$Guid)

    if ($null -eq $Object) {
        return $false
    }

    $path = [string](Get-PropertyValue $Object $PathField "")
    $storedGuid = [string](Get-PropertyValue $Object $GuidField "")
    if ($path -eq $OldPath -or (-not [string]::IsNullOrWhiteSpace($Guid) -and $storedGuid -eq $Guid)) {
        Set-PropertyValue $Object $PathField $NewPath
        if (-not [string]::IsNullOrWhiteSpace($Guid)) {
            Set-PropertyValue $Object $GuidField $Guid
        }
        return $true
    }

    return $false
}

function Update-EntityAssetReferences {
    param($Entity, [string]$OldPath, [string]$NewPath, [string]$Guid)

    $changed = $false
    if (Has-Property $Entity "mesh") {
        $changed = (Update-AssetReference (Get-PropertyValue $Entity "mesh") "path" "guid" $OldPath $NewPath $Guid) -or $changed
    }
    if (Has-Property $Entity "material") {
        $changed = (Update-AssetReference (Get-PropertyValue $Entity "material") "albedoTexture" "albedoTextureGuid" $OldPath $NewPath $Guid) -or $changed
    }
    if (Has-Property $Entity "script") {
        $changed = (Update-AssetReference (Get-PropertyValue $Entity "script") "path" "guid" $OldPath $NewPath $Guid) -or $changed
    }
    if (Has-Property $Entity "audioSource") {
        $changed = (Update-AssetReference (Get-PropertyValue $Entity "audioSource") "path" "guid" $OldPath $NewPath $Guid) -or $changed
    }
    if (Has-Property $Entity "animation") {
        $animation = Get-PropertyValue $Entity "animation"
        $changed = (Update-AssetReference $animation "animationAsset" "animationAssetGuid" $OldPath $NewPath $Guid) -or $changed
        $changed = (Update-AssetReference $animation "asset" "animationAssetGuid" $OldPath $NewPath $Guid) -or $changed
    }
    if (Has-Property $Entity "runtimeUI") {
        $changed = (Update-AssetReference (Get-PropertyValue $Entity "runtimeUI") "texturePath" "textureGuid" $OldPath $NewPath $Guid) -or $changed
    }

    return $changed
}

if (-not (Test-Path -LiteralPath $ProjectPath -PathType Leaf)) {
    throw "Project file is missing: $ProjectPath"
}

$projectFile = (Resolve-Path -LiteralPath $ProjectPath).Path
$projectRoot = Split-Path -Parent $projectFile
$project = Read-JsonFile $projectFile
$assetRoot = Resolve-ProjectPath $projectRoot ([string](Get-PropertyValue $project "assetDir" "Assets")) $projectRoot

$source = Resolve-ProjectPath $projectRoot $SourcePath $assetRoot
$destination = Resolve-ProjectPath $projectRoot $DestinationPath $assetRoot
if (-not (Test-Path -LiteralPath $source -PathType Leaf)) {
    throw "Source asset is missing: $source"
}

$projectRootFull = [System.IO.Path]::GetFullPath($projectRoot)
$sourceFull = [System.IO.Path]::GetFullPath($source)
$destinationFull = [System.IO.Path]::GetFullPath($destination)
foreach ($candidate in @($sourceFull, $destinationFull)) {
    if (-not $candidate.StartsWith($projectRootFull, [System.StringComparison]::OrdinalIgnoreCase)) {
        throw "Asset moves must stay inside the project root: $candidate"
    }
}

$oldStoredPath = Get-RelativePath $projectRootFull $sourceFull
$newStoredPath = Get-RelativePath $projectRootFull $destinationFull
$metadataPath = "$sourceFull.meta"
$destinationMetadataPath = "$destinationFull.meta"
$guid = ""

if (Test-Path -LiteralPath $metadataPath -PathType Leaf) {
    $metadata = Read-JsonFile $metadataPath
    $guid = [string](Get-PropertyValue $metadata "guid" "")
    Set-PropertyValue $metadata "sourcePath" $newStoredPath
    Set-PropertyValue $metadata "importedPath" $newStoredPath
} else {
    $metadata = $null
}

$changedFiles = New-Object System.Collections.Generic.List[string]
$assetMoved = $false
$metadataMoved = $false

if ($PSCmdlet.ShouldProcess($sourceFull, "Move asset to $destinationFull")) {
    New-Item -ItemType Directory -Path (Split-Path -Parent $destinationFull) -Force | Out-Null
    Move-Item -LiteralPath $sourceFull -Destination $destinationFull -Force
    $assetMoved = $true
    if ($null -ne $metadata) {
        Write-JsonFile $destinationMetadataPath $metadata
        $metadataMoved = $true
        if ($metadataPath -ne $destinationMetadataPath -and (Test-Path -LiteralPath $metadataPath -PathType Leaf)) {
            Remove-Item -LiteralPath $metadataPath -Force
        }
    }
}

$dataFiles = Get-ChildItem -LiteralPath $projectRootFull -File -Recurse -ErrorAction SilentlyContinue |
    Where-Object {
        $_.Extension -in @(".scene", ".prefab") -and
        $_.FullName -notmatch "\\(PackagedBuild|Logs|RuntimeData|Saves)\\"
    }

foreach ($file in $dataFiles) {
    $json = Read-JsonFile $file.FullName
    $changed = $false
    if ($file.Extension -eq ".scene" -and (Has-Property $json "entities")) {
        foreach ($entity in @($json.entities)) {
            $changed = (Update-EntityAssetReferences $entity $oldStoredPath $newStoredPath $guid) -or $changed
        }
    } elseif ($file.Extension -eq ".prefab" -and (Has-Property $json "entity")) {
        $changed = Update-EntityAssetReferences (Get-PropertyValue $json "entity") $oldStoredPath $newStoredPath $guid
    }

    if ($changed -and $PSCmdlet.ShouldProcess($file.FullName, "Update serialized asset path")) {
        Write-JsonFile $file.FullName $json
        $changedFiles.Add($file.FullName)
    }
}

Write-Host "Moved asset: $oldStoredPath -> $newStoredPath"
Write-Host "Updated serialized files: $($changedFiles.Count)"

if (-not [string]::IsNullOrWhiteSpace($ReportPath)) {
    $reportDirectory = Split-Path -Parent $ReportPath
    if (-not [string]::IsNullOrWhiteSpace($reportDirectory)) {
        New-Item -ItemType Directory -Path $reportDirectory -Force | Out-Null
    }

    [pscustomobject]@{
        format = "MiniEngineAssetMoveReport"
        projectPath = $ProjectPath
        sourcePath = $SourcePath
        destinationPath = $DestinationPath
        oldStoredPath = $oldStoredPath
        newStoredPath = $newStoredPath
        guid = $guid
        assetMoved = $assetMoved
        metadataMoved = $metadataMoved
        metadataPath = $metadataPath
        destinationMetadataPath = $destinationMetadataPath
        updatedFileCount = $changedFiles.Count
        updatedFiles = $changedFiles
    } | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $ReportPath -Encoding UTF8

    Write-Host "Move report written: $ReportPath"
}
