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

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($ReportPath)) {
    $ReportPath = Join-Path $repo "Build\Reports\asset-move-plan.json"
}

$errors = New-Object System.Collections.Generic.List[string]
$warnings = New-Object System.Collections.Generic.List[string]
$references = New-Object System.Collections.Generic.List[object]

function Add-PlanError {
    param([string]$Message)
    $errors.Add($Message)
}

function Add-PlanWarning {
    param([string]$Message)
    $warnings.Add($Message)
}

function Read-JsonFile {
    param([string]$Path)
    try {
        return Get-Content -LiteralPath $Path -Raw | ConvertFrom-Json
    } catch {
        Add-PlanError "Invalid JSON in '$Path': $($_.Exception.Message)"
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
    param([string]$ProjectRoot, [string]$StoredPath, [string]$AssetRoot)
    if ([string]::IsNullOrWhiteSpace($StoredPath)) {
        return $null
    }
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

function Add-ReferenceIfMatched {
    param(
        $Object,
        [string]$PathField,
        [string]$GuidField,
        [string]$OldPath,
        [string]$NewPath,
        [string]$Guid,
        [string]$DataFile,
        [string]$FieldLabel
    )

    if ($null -eq $Object) {
        return
    }

    $path = [string](Get-PropertyValue $Object $PathField "")
    $storedGuid = [string](Get-PropertyValue $Object $GuidField "")
    $matchedByGuid = -not [string]::IsNullOrWhiteSpace($Guid) -and $storedGuid -eq $Guid
    if ($path -eq $OldPath -or $matchedByGuid) {
        $references.Add([pscustomobject]@{
            file = $DataFile
            field = $FieldLabel
            oldPath = $path
            newPath = $NewPath
            guid = $storedGuid
            matchedBy = if ($path -eq $OldPath) { "path" } else { "guid" }
        })
    }
}

function Add-EntityAssetReferences {
    param($Entity, [string]$OldPath, [string]$NewPath, [string]$Guid, [string]$DataFile)

    if (Has-Property $Entity "mesh") {
        Add-ReferenceIfMatched (Get-PropertyValue $Entity "mesh") "path" "guid" $OldPath $NewPath $Guid $DataFile "mesh.path"
    }
    if (Has-Property $Entity "material") {
        Add-ReferenceIfMatched (Get-PropertyValue $Entity "material") "albedoTexture" "albedoTextureGuid" $OldPath $NewPath $Guid $DataFile "material.albedoTexture"
    }
    if (Has-Property $Entity "script") {
        Add-ReferenceIfMatched (Get-PropertyValue $Entity "script") "path" "guid" $OldPath $NewPath $Guid $DataFile "script.path"
    }
    if (Has-Property $Entity "audioSource") {
        Add-ReferenceIfMatched (Get-PropertyValue $Entity "audioSource") "path" "guid" $OldPath $NewPath $Guid $DataFile "audioSource.path"
    }
    if (Has-Property $Entity "animation") {
        $animation = Get-PropertyValue $Entity "animation"
        Add-ReferenceIfMatched $animation "animationAsset" "animationAssetGuid" $OldPath $NewPath $Guid $DataFile "animation.animationAsset"
        Add-ReferenceIfMatched $animation "asset" "animationAssetGuid" $OldPath $NewPath $Guid $DataFile "animation.asset"
    }
    if (Has-Property $Entity "runtimeUI") {
        Add-ReferenceIfMatched (Get-PropertyValue $Entity "runtimeUI") "texturePath" "textureGuid" $OldPath $NewPath $Guid $DataFile "runtimeUI.texturePath"
    }
}

if (-not (Test-Path -LiteralPath $ProjectPath -PathType Leaf)) {
    Add-PlanError "Project file is missing: $ProjectPath"
} else {
    $projectFile = (Resolve-Path -LiteralPath $ProjectPath).Path
    $projectRoot = Split-Path -Parent $projectFile
    $project = Read-JsonFile $projectFile
    if ($null -ne $project) {
        $assetRoot = Resolve-ProjectPath $projectRoot ([string](Get-PropertyValue $project "assetDir" "Assets")) $projectRoot
        $source = Resolve-ProjectPath $projectRoot $SourcePath $assetRoot
        $destination = Resolve-ProjectPath $projectRoot $DestinationPath $assetRoot
        $projectRootFull = [System.IO.Path]::GetFullPath($projectRoot)

        foreach ($candidate in @($source, $destination)) {
            if ($null -eq $candidate -or -not $candidate.StartsWith($projectRootFull, [System.StringComparison]::OrdinalIgnoreCase)) {
                Add-PlanError "Asset move path must stay inside the project root: $candidate"
            }
        }

        if ($null -ne $source -and -not (Test-Path -LiteralPath $source -PathType Leaf)) {
            Add-PlanError "Source asset is missing: $source"
        }
        if ($null -ne $destination -and (Test-Path -LiteralPath $destination)) {
            Add-PlanWarning "Destination already exists and would be overwritten by move-asset.ps1: $destination"
        }

        $oldStoredPath = if ($null -ne $source) { Get-RelativePath $projectRootFull $source } else { $SourcePath }
        $newStoredPath = if ($null -ne $destination) { Get-RelativePath $projectRootFull $destination } else { $DestinationPath }
        $metadataPath = if ($null -ne $source) { "$source.meta" } else { "" }
        $destinationMetadataPath = if ($null -ne $destination) { "$destination.meta" } else { "" }
        $guid = ""

        if (-not [string]::IsNullOrWhiteSpace($metadataPath) -and (Test-Path -LiteralPath $metadataPath -PathType Leaf)) {
            $metadata = Read-JsonFile $metadataPath
            if ($null -ne $metadata) {
                $guid = [string](Get-PropertyValue $metadata "guid" "")
            }
        }

        $dataFiles = Get-ChildItem -LiteralPath $projectRootFull -File -Recurse -ErrorAction SilentlyContinue |
            Where-Object {
                $_.Extension -in @(".scene", ".prefab") -and
                $_.FullName -notmatch "\\(PackagedBuild|Logs|RuntimeData|Saves)\\"
            }

        foreach ($file in $dataFiles) {
            $json = Read-JsonFile $file.FullName
            if ($null -eq $json) {
                continue
            }

            if ($file.Extension -eq ".scene" -and (Has-Property $json "entities")) {
                foreach ($entity in @($json.entities)) {
                    Add-EntityAssetReferences $entity $oldStoredPath $newStoredPath $guid $file.FullName
                }
            } elseif ($file.Extension -eq ".prefab" -and (Has-Property $json "entity")) {
                Add-EntityAssetReferences (Get-PropertyValue $json "entity") $oldStoredPath $newStoredPath $guid $file.FullName
            }
        }
    }
}

$report = [pscustomobject]@{
    format = "MiniEngineAssetMovePlan"
    projectPath = $ProjectPath
    sourcePath = $SourcePath
    destinationPath = $DestinationPath
    oldStoredPath = $oldStoredPath
    newStoredPath = $newStoredPath
    metadataPath = $metadataPath
    destinationMetadataPath = $destinationMetadataPath
    metadataWillMove = -not [string]::IsNullOrWhiteSpace($metadataPath) -and (Test-Path -LiteralPath $metadataPath -PathType Leaf)
    guid = $guid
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
    Write-Host "Asset move plan failed: $($errors.Count) error(s), $($warnings.Count) warning(s)."
    exit 1
}

Write-Host "Asset move plan written: $ReportPath"
Write-Host "References that would be updated: $($references.Count)"
