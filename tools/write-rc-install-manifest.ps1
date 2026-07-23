param(
    [string]$PackageRoot,
    [string]$ManifestPath,
    [string]$UpdateFeedPath,
    [string]$Channel = "rc",
    [string]$ReleaseUrl = "",
    [string]$UpdateFeedUrl = "",
    [string]$MinimumSupportedVersion = ""
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($PackageRoot)) {
    $PackageRoot = Join-Path $repo "PackagedBuild"
}
$PackageRoot = [System.IO.Path]::GetFullPath($PackageRoot)

if (-not (Test-Path -LiteralPath $PackageRoot -PathType Container)) {
    throw "Package root does not exist: $PackageRoot"
}

if ([string]::IsNullOrWhiteSpace($ManifestPath)) {
    $ManifestPath = Join-Path $PackageRoot "Config\install_manifest.json"
}
if ([string]::IsNullOrWhiteSpace($UpdateFeedPath)) {
    $UpdateFeedPath = Join-Path $repo "Build\Reports\rc-update-feed.json"
}

$versionPath = Join-Path $repo "VERSION"
$version = if (Test-Path -LiteralPath $versionPath -PathType Leaf) {
    (Get-Content -LiteralPath $versionPath -Raw).Trim()
} else {
    "0.0.0-local"
}

function Get-RelativePath {
    param([string]$Path, [string]$Root)
    $relative = [System.IO.Path]::GetRelativePath($Root, $Path)
    return $relative.Replace("\", "/")
}

function ConvertTo-ForwardSlash {
    param([string]$Path)
    if ([string]::IsNullOrWhiteSpace($Path)) {
        return ""
    }
    return $Path.Replace("\", "/")
}

$excludedRelativePrefixes = @(
    "Logs/",
    "RuntimeData/",
    "Saves/"
)

$files = New-Object System.Collections.Generic.List[object]
$totalBytes = [int64]0
Get-ChildItem -LiteralPath $PackageRoot -Recurse -File -ErrorAction Stop |
    Sort-Object FullName |
    ForEach-Object {
        $relative = Get-RelativePath $_.FullName $PackageRoot
        $skip = $false
        foreach ($prefix in $excludedRelativePrefixes) {
            if ($relative.StartsWith($prefix, [System.StringComparison]::OrdinalIgnoreCase)) {
                $skip = $true
                break
            }
        }
        if (-not $skip) {
            $hash = Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256
            $totalBytes += [int64]$_.Length
            $files.Add([pscustomobject]@{
                path = $relative
                bytes = [int64]$_.Length
                sha256 = $hash.Hash.ToLowerInvariant()
            })
        }
    }

$packageId = "MiniEngine-$version-windows-x64"
$generatedAt = (Get-Date).ToUniversalTime().ToString("o")
$manifest = [ordered]@{
    format = "MiniEngineInstallManifest"
    version = 1
    generatedAtUtc = $generatedAt
    packageId = $packageId
    engineVersion = $version
    channel = $Channel
    platform = "windows-x64"
    releaseUrl = $ReleaseUrl
    updateFeedUrl = $UpdateFeedUrl
    minimumSupportedVersion = $MinimumSupportedVersion
    install = [ordered]@{
        mode = "portable-first"
        recommendedFolderName = $packageId
        createsShortcuts = $false
        requiresAdmin = $false
        preserveUserPaths = @(
            "Config/engine.cfg",
            "Projects/",
            "Saves/",
            "Logs/"
        )
    }
    update = [ordered]@{
        strategy = "side-by-side-or-in-place"
        safeDefault = "install new folder, then copy user projects/config manually"
        compatibilityFloor = $MinimumSupportedVersion
        manifestPath = "Config/install_manifest.json"
    }
    payload = [ordered]@{
        fileCount = $files.Count
        totalBytes = $totalBytes
        files = @($files.ToArray())
    }
}

$manifestParent = Split-Path -Parent $ManifestPath
if (-not [string]::IsNullOrWhiteSpace($manifestParent)) {
    New-Item -ItemType Directory -Path $manifestParent -Force | Out-Null
}
$manifest | ConvertTo-Json -Depth 12 | Set-Content -LiteralPath $ManifestPath -Encoding UTF8

$manifestHash = Get-FileHash -LiteralPath $ManifestPath -Algorithm SHA256
$feed = [ordered]@{
    format = "MiniEngineUpdateFeed"
    version = 1
    generatedAtUtc = $generatedAt
    channel = $Channel
    latest = [ordered]@{
        engineVersion = $version
        packageId = $packageId
        platform = "windows-x64"
        releaseUrl = $ReleaseUrl
        manifestPath = ConvertTo-ForwardSlash $ManifestPath
        manifestSha256 = $manifestHash.Hash.ToLowerInvariant()
        minimumSupportedVersion = $MinimumSupportedVersion
        notes = "RC update feed is manifest-only. Use docs/INSTALL_AND_UPDATE_FLOW.md before replacing an install."
    }
    history = @(
        [ordered]@{
            engineVersion = $version
            packageId = $packageId
            releasedAtUtc = $generatedAt
            releaseUrl = $ReleaseUrl
        }
    )
}

$feedParent = Split-Path -Parent $UpdateFeedPath
if (-not [string]::IsNullOrWhiteSpace($feedParent)) {
    New-Item -ItemType Directory -Path $feedParent -Force | Out-Null
}
$feed | ConvertTo-Json -Depth 10 | Set-Content -LiteralPath $UpdateFeedPath -Encoding UTF8

Write-Host "Install manifest written: $ManifestPath"
Write-Host "Update feed written: $UpdateFeedPath"
Write-Host "Payload files: $($files.Count), bytes: $totalBytes"
