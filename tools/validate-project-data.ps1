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
$invalidEntity = [uint64]4294967295
$currentProjectVersion = 1
$currentSceneVersion = 1
$currentPrefabVersion = 1

function Add-ValidationError {
    param([string]$Message)
    $errors.Add($Message)
}

function Add-ValidationWarning {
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

function Convert-ToArray {
    param($Value)
    if ($null -eq $Value) {
        return @()
    }
    if ($Value -is [System.Array]) {
        return $Value
    }
    return @($Value)
}

function Read-JsonFile {
    param([string]$Path)
    try {
        return Get-Content -LiteralPath $Path -Raw | ConvertFrom-Json
    } catch {
        Add-ValidationError "Invalid JSON in '$Path': $($_.Exception.Message)"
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

function Get-CurrentVersionForFormat {
    param([string]$ExpectedFormat)
    switch ($ExpectedFormat) {
        "MiniEngineProject" { return $script:currentProjectVersion }
        "MiniEngineScene" { return $script:currentSceneVersion }
        "MiniEnginePrefab" { return $script:currentPrefabVersion }
        default { return 1 }
    }
}

function Test-VersionedRoot {
    param($Json, [string]$Path, [string]$ExpectedFormat)

    $format = Get-PropertyValue $Json "format" ""
    if ($format -ne $ExpectedFormat) {
        Add-ValidationWarning "'$Path' has format '$format' instead of '$ExpectedFormat'. Legacy files may still load, but new saves should be versioned."
    }

    $version = Get-PropertyValue $Json "version" 0
    try {
        $numericVersion = [int]$version
        $currentVersion = Get-CurrentVersionForFormat $ExpectedFormat
        if ($numericVersion -lt 1) {
            Add-ValidationWarning "'$Path' is missing a current version field."
        }
        if ($numericVersion -gt $currentVersion) {
            Add-ValidationError "'$Path' version '$numericVersion' is newer than supported '$currentVersion'."
        }
    } catch {
        Add-ValidationError "'$Path' has a non-numeric version field."
    }
}

function Try-UInt64Value {
    param($Value, [ref]$OutValue)

    if ($null -eq $Value) {
        return $false
    }

    try {
        $decimalValue = [decimal]$Value
        if ($decimalValue -lt 0) {
            return $false
        }
        $OutValue.Value = [uint64]$decimalValue
        return $true
    } catch {
        return $false
    }
}

function Test-EntityReference {
    param($Value, [hashtable]$EntityIds, [string]$Path, [string]$Field)

    if ($null -eq $Value) {
        return
    }

    $id = [uint64]0
    if (-not (Try-UInt64Value $Value ([ref]$id))) {
        Add-ValidationError "'$Path' has non-numeric entity reference '$Field'."
        return
    }

    if ($id -eq $invalidEntity) {
        return
    }

    if (-not $EntityIds.ContainsKey($id)) {
        Add-ValidationWarning "'$Path' has missing entity reference '$Field' -> $id. Runtime migration should remap it to an invalid handle."
    }
}

function Test-EntityReferenceArray {
    param($Value, [hashtable]$EntityIds, [string]$Path, [string]$Field)

    foreach ($item in (Convert-ToArray $Value)) {
        Test-EntityReference $item $EntityIds $Path $Field
    }
}

function Test-ProjectAssetPath {
    param([string]$ProjectRoot, [string]$Path, [string]$StoredPath, [string]$Field)

    if ([string]::IsNullOrWhiteSpace($StoredPath) -or $StoredPath.StartsWith("builtin://")) {
        return $false
    }

    $resolved = Resolve-ProjectPath $ProjectRoot $StoredPath
    if ($null -ne $resolved -and -not (Test-Path -LiteralPath $resolved)) {
        Add-ValidationWarning "'$Path' references missing '$Field': $StoredPath"
        return $false
    }

    return $true
}

function Get-MetadataGuid {
    param([string]$AssetPath)

    if ([string]::IsNullOrWhiteSpace($AssetPath)) {
        return ""
    }

    $metadataPath = "$AssetPath.meta"
    if (-not (Test-Path -LiteralPath $metadataPath -PathType Leaf)) {
        return ""
    }

    $metadata = Read-JsonFile $metadataPath
    if ($null -eq $metadata) {
        return ""
    }

    return [string](Get-PropertyValue $metadata "guid" "")
}

function Find-AssetPathByGuid {
    param([string]$ProjectRoot, [string]$Guid)

    if ([string]::IsNullOrWhiteSpace($Guid)) {
        return $null
    }

    $metadataFiles = Get-ChildItem -LiteralPath $ProjectRoot -Filter "*.meta" -File -Recurse -ErrorAction SilentlyContinue |
        Where-Object { $_.FullName -notmatch "\\(PackagedBuild|Logs|RuntimeData|Saves)\\" }
    foreach ($metadataFile in $metadataFiles) {
        $metadata = Read-JsonFile $metadataFile.FullName
        if ($null -eq $metadata) {
            continue
        }

        if ([string](Get-PropertyValue $metadata "guid" "") -eq $Guid) {
            return [string](Get-PropertyValue $metadata "importedPath" (Get-PropertyValue $metadata "sourcePath" ""))
        }
    }

    return $null
}

function Test-ProjectAssetReference {
    param([string]$ProjectRoot, [string]$Path, [string]$StoredPath, [string]$Guid, [string]$Field)

    if ([string]::IsNullOrWhiteSpace($StoredPath) -or $StoredPath.StartsWith("builtin://")) {
        return
    }

    $resolved = Resolve-ProjectPath $ProjectRoot $StoredPath
    $exists = $null -ne $resolved -and (Test-Path -LiteralPath $resolved -PathType Leaf)
    if (-not $exists) {
        if (-not [string]::IsNullOrWhiteSpace($Guid)) {
            $resolvedByGuid = Find-AssetPathByGuid $ProjectRoot $Guid
            if (-not [string]::IsNullOrWhiteSpace($resolvedByGuid)) {
                Add-ValidationWarning "'$Path' references missing '$Field': $StoredPath, but GUID resolves to '$resolvedByGuid'."
                return
            }
        }

        Add-ValidationWarning "'$Path' references missing '$Field': $StoredPath"
        return
    }

    if (-not [string]::IsNullOrWhiteSpace($Guid)) {
        $metadataGuid = Get-MetadataGuid $resolved
        if ([string]::IsNullOrWhiteSpace($metadataGuid)) {
            Add-ValidationWarning "'$Path' stores GUID for '$Field', but '$StoredPath.meta' is missing or has no guid."
        } elseif ($metadataGuid -ne $Guid) {
            Add-ValidationError "'$Path' has GUID mismatch for '$Field': scene '$Guid', metadata '$metadataGuid'."
        }
    }
}

function Test-UnknownEntityFields {
    param($Entity, [string]$Path)

    if ($null -eq $Entity -or -not ($Entity -is [System.Management.Automation.PSCustomObject])) {
        return
    }

    $knownFields = @(
        "id", "generation", "name", "tag",
        "transform", "mesh", "material", "light", "physics", "collider",
        "script", "dialogue", "audioSource", "audioListener", "animation",
        "navWaypoint", "navAgent", "population", "runtimeUI",
        "playerController", "cameraFollow"
    )

    foreach ($property in $Entity.PSObject.Properties) {
        if ($property.Name -notin $knownFields) {
            Add-ValidationWarning "'$Path' contains unknown component payload '$($property.Name)'. It will be ignored unless a migration maps it."
        }
    }
}

function Test-SceneFile {
    param([string]$ProjectRoot, [string]$ScenePath)

    $scene = Read-JsonFile $ScenePath
    if ($null -eq $scene) {
        return
    }

    $sceneRoot = $scene
    if ($scene -is [System.Array]) {
        Add-ValidationWarning "'$ScenePath' uses legacy array-root scene format. Runtime migration should wrap it in MiniEngineScene version $currentSceneVersion."
        $sceneRoot = [pscustomobject]@{
            format = "MiniEngineScene"
            version = 0
            entities = $scene
        }
    }
    elseif ((Has-Property $scene "id") -and -not (Has-Property $scene "entities")) {
        Add-ValidationWarning "'$ScenePath' uses legacy single-entity scene root format. Runtime migration should wrap it in MiniEngineScene version $currentSceneVersion."
        $sceneRoot = [pscustomobject]@{
            format = "MiniEngineScene"
            version = 0
            entities = @($scene)
        }
    }

    Test-VersionedRoot $sceneRoot $ScenePath "MiniEngineScene"
    if (-not (Has-Property $sceneRoot "entities")) {
        Add-ValidationError "'$ScenePath' has no entities array."
        return
    }

    $entities = Convert-ToArray (Get-PropertyValue $sceneRoot "entities")
    $entityIds = @{}
    foreach ($entry in $entities) {
        if ($null -eq $entry -or -not (Has-Property $entry "id")) {
            Add-ValidationError "'$ScenePath' has an entity without an id."
            continue
        }

        $id = [uint64]0
        if (-not (Try-UInt64Value (Get-PropertyValue $entry "id") ([ref]$id))) {
            Add-ValidationError "'$ScenePath' has a non-numeric entity id."
            continue
        }

        if ($entityIds.ContainsKey($id)) {
            Add-ValidationError "'$ScenePath' has duplicate entity id $id."
        } else {
            $entityIds[$id] = $true
        }
    }

    foreach ($entry in $entities) {
        if ($null -eq $entry) {
            continue
        }

        Test-UnknownEntityFields $entry $ScenePath

        if (Has-Property $entry "mesh") {
            $mesh = Get-PropertyValue $entry "mesh"
            Test-ProjectAssetReference $ProjectRoot $ScenePath (Get-PropertyValue $mesh "path" "") (Get-PropertyValue $mesh "guid" "") "mesh.path"
        }
        if (Has-Property $entry "material") {
            $material = Get-PropertyValue $entry "material"
            Test-ProjectAssetReference $ProjectRoot $ScenePath (Get-PropertyValue $material "albedoTexture" "") (Get-PropertyValue $material "albedoTextureGuid" "") "material.albedoTexture"
        }
        if (Has-Property $entry "script") {
            $script = Get-PropertyValue $entry "script"
            Test-ProjectAssetReference $ProjectRoot $ScenePath (Get-PropertyValue $script "path" "") (Get-PropertyValue $script "guid" "") "script.path"
        }
        if (Has-Property $entry "audioSource") {
            $audioSource = Get-PropertyValue $entry "audioSource"
            Test-ProjectAssetReference $ProjectRoot $ScenePath (Get-PropertyValue $audioSource "path" "") (Get-PropertyValue $audioSource "guid" "") "audioSource.path"
        }
        if (Has-Property $entry "animation") {
            $animation = Get-PropertyValue $entry "animation"
            Test-ProjectAssetReference $ProjectRoot $ScenePath (Get-PropertyValue $animation "animationAsset" (Get-PropertyValue $animation "asset" "")) (Get-PropertyValue $animation "animationAssetGuid" "") "animation.animationAsset"
        }
        if (Has-Property $entry "runtimeUI") {
            $runtimeUI = Get-PropertyValue $entry "runtimeUI"
            Test-ProjectAssetReference $ProjectRoot $ScenePath (Get-PropertyValue $runtimeUI "texturePath" "") (Get-PropertyValue $runtimeUI "textureGuid" "") "runtimeUI.texturePath"
        }
        if (Has-Property $entry "navWaypoint") {
            Test-EntityReferenceArray (Get-PropertyValue (Get-PropertyValue $entry "navWaypoint") "links") $entityIds $ScenePath "navWaypoint.links"
        }
        if (Has-Property $entry "navAgent") {
            $nav = Get-PropertyValue $entry "navAgent"
            Test-EntityReferenceArray (Get-PropertyValue $nav "waypoints") $entityIds $ScenePath "navAgent.waypoints"
            Test-EntityReference (Get-PropertyValue $nav "target" $invalidEntity) $entityIds $ScenePath "navAgent.target"
        }
        if (Has-Property $entry "cameraFollow") {
            Test-EntityReference (Get-PropertyValue (Get-PropertyValue $entry "cameraFollow") "target" $invalidEntity) $entityIds $ScenePath "cameraFollow.target"
        }
    }
}

function Test-PrefabFile {
    param([string]$ProjectRoot, [string]$PrefabPath)

    $prefab = Read-JsonFile $PrefabPath
    if ($null -eq $prefab) {
        return
    }

    Test-VersionedRoot $prefab $PrefabPath "MiniEnginePrefab"
    if (-not (Has-Property $prefab "entity")) {
        Add-ValidationError "'$PrefabPath' has no entity object."
        return
    }

    $entry = Get-PropertyValue $prefab "entity"
    Test-UnknownEntityFields $entry $PrefabPath
    if (Has-Property $entry "mesh") {
        $mesh = Get-PropertyValue $entry "mesh"
        Test-ProjectAssetReference $ProjectRoot $PrefabPath (Get-PropertyValue $mesh "path" "") (Get-PropertyValue $mesh "guid" "") "mesh.path"
    }
    if (Has-Property $entry "material") {
        $material = Get-PropertyValue $entry "material"
        Test-ProjectAssetReference $ProjectRoot $PrefabPath (Get-PropertyValue $material "albedoTexture" "") (Get-PropertyValue $material "albedoTextureGuid" "") "material.albedoTexture"
    }
    if (Has-Property $entry "script") {
        $script = Get-PropertyValue $entry "script"
        Test-ProjectAssetReference $ProjectRoot $PrefabPath (Get-PropertyValue $script "path" "") (Get-PropertyValue $script "guid" "") "script.path"
    }
    if (Has-Property $entry "audioSource") {
        $audioSource = Get-PropertyValue $entry "audioSource"
        Test-ProjectAssetReference $ProjectRoot $PrefabPath (Get-PropertyValue $audioSource "path" "") (Get-PropertyValue $audioSource "guid" "") "audioSource.path"
    }
    if (Has-Property $entry "animation") {
        $animation = Get-PropertyValue $entry "animation"
        Test-ProjectAssetReference $ProjectRoot $PrefabPath (Get-PropertyValue $animation "animationAsset" (Get-PropertyValue $animation "asset" "")) (Get-PropertyValue $animation "animationAssetGuid" "") "animation.animationAsset"
    }
}

function Test-ProjectRoot {
    param([string]$Root)

    $resolvedRoot = Resolve-Path -LiteralPath $Root -ErrorAction SilentlyContinue
    if ($null -eq $resolvedRoot) {
        Add-ValidationError "Project root '$Root' does not exist."
        return
    }

    $projectFiles = @()
    if ([System.IO.Path]::GetExtension($resolvedRoot.Path) -eq ".meproj") {
        $projectFiles = @($resolvedRoot.Path)
    } else {
        $projectFiles = @(Get-ChildItem -LiteralPath $resolvedRoot.Path -Filter "*.meproj" -File -ErrorAction SilentlyContinue | ForEach-Object { $_.FullName })
    }

    if ($projectFiles.Count -eq 0) {
        Add-ValidationError "No .meproj file found in '$($resolvedRoot.Path)'."
        return
    }

    foreach ($projectFile in $projectFiles) {
        $projectRoot = Split-Path -Parent $projectFile
        $project = Read-JsonFile $projectFile
        if ($null -eq $project) {
            continue
        }

        Test-VersionedRoot $project $projectFile "MiniEngineProject"

        foreach ($dirField in @("assetDir", "sceneDir", "configDir")) {
            $stored = Get-PropertyValue $project $dirField ""
            $resolved = Resolve-ProjectPath $projectRoot $stored
            if ($null -eq $resolved -or -not (Test-Path -LiteralPath $resolved -PathType Container)) {
                Add-ValidationError "'$projectFile' has missing directory '$dirField': $stored"
            }
        }

        foreach ($fileField in @("activeScene", "startupScene")) {
            $stored = Get-PropertyValue $project $fileField ""
            $resolved = Resolve-ProjectPath $projectRoot $stored
            if ($null -eq $resolved -or -not (Test-Path -LiteralPath $resolved -PathType Leaf)) {
                Add-ValidationError "'$projectFile' has missing file '$fileField': $stored"
            }
        }

        $sceneFiles = Get-ChildItem -LiteralPath $projectRoot -Filter "*.scene" -File -Recurse -ErrorAction SilentlyContinue |
            Where-Object { -not (Test-IsGeneratedProjectPath $projectRoot $_.FullName) }
        foreach ($sceneFile in $sceneFiles) {
            Test-SceneFile $projectRoot $sceneFile.FullName
        }

        $prefabFiles = Get-ChildItem -LiteralPath $projectRoot -Filter "*.prefab" -File -Recurse -ErrorAction SilentlyContinue |
            Where-Object { -not (Test-IsGeneratedProjectPath $projectRoot $_.FullName) }
        foreach ($prefabFile in $prefabFiles) {
            Test-PrefabFile $projectRoot $prefabFile.FullName
        }
    }
}

foreach ($root in $ProjectRoots) {
    Test-ProjectRoot $root
}

foreach ($warning in $warnings) {
    Write-Warning $warning
}

if ($errors.Count -gt 0) {
    foreach ($err in $errors) {
        Write-Error $err -ErrorAction Continue
    }
    Write-Host "Project data validation failed: $($errors.Count) error(s), $($warnings.Count) warning(s)."
    exit 1
}

Write-Host "Project data validation passed: $($warnings.Count) warning(s)."
