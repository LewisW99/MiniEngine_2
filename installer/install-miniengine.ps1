[CmdletBinding(SupportsShouldProcess)]
param(
    [ValidateSet("Install", "Repair", "Uninstall")]
    [string]$Mode = "Install",
    [string]$PackageRoot = (Split-Path -Parent $PSScriptRoot),
    [string]$InstallRoot = (Join-Path $env:LOCALAPPDATA "Programs\MiniEngine"),
    [string]$UserDataRoot = (Join-Path ([Environment]::GetFolderPath("MyDocuments")) "MiniEngine"),
    [switch]$RegisterProjectAssociation
)

$ErrorActionPreference = "Stop"

function Resolve-SafeRoot {
    param([string]$Path, [string]$Label)
    if ([string]::IsNullOrWhiteSpace($Path)) { throw "$Label is empty." }
    $full = [System.IO.Path]::GetFullPath($Path)
    $root = [System.IO.Path]::GetPathRoot($full)
    if ($full -eq $root -or $full.Length -le $root.Length + 3) {
        throw "$Label is too broad for a transactional install: $full"
    }
    return $full.TrimEnd("\", "/")
}

function Resolve-ContainedFile {
    param([string]$Root, [string]$Relative)
    if ([string]::IsNullOrWhiteSpace($Relative) -or [System.IO.Path]::IsPathRooted($Relative)) {
        throw "Manifest path must be relative: $Relative"
    }
    $candidate = [System.IO.Path]::GetFullPath((Join-Path $Root $Relative))
    $prefix = $Root.TrimEnd("\") + "\"
    if (-not $candidate.StartsWith($prefix, [System.StringComparison]::OrdinalIgnoreCase)) {
        throw "Manifest path escapes package root: $Relative"
    }
    return $candidate
}

function Read-PackageManifest {
    param([string]$Root)
    $path = Join-Path $Root "Config\package_manifest.json"
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) { throw "Package manifest is missing: $path" }
    $manifest = Get-Content -LiteralPath $path -Raw | ConvertFrom-Json
    if ($manifest.format -ne "MiniEnginePackageManifest" -or [int]$manifest.version -ne 1) {
        throw "Unsupported package manifest."
    }
    if ([string]::IsNullOrWhiteSpace([string]$manifest.buildId) -or @($manifest.files).Count -eq 0) {
        throw "Package manifest has no build identity or files."
    }
    return $manifest
}

function Test-Package {
    param([string]$Root, $Manifest)
    foreach ($file in @($Manifest.files)) {
        $path = Resolve-ContainedFile $Root ([string]$file.path)
        if (-not (Test-Path -LiteralPath $path -PathType Leaf)) { throw "Package file is missing: $($file.path)" }
        if ([int64](Get-Item -LiteralPath $path).Length -ne [int64]$file.bytes) {
            throw "Package file size mismatch: $($file.path)"
        }
        $actual = (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash.ToLowerInvariant()
        if ($actual -ne ([string]$file.sha256).ToLowerInvariant()) {
            throw "Package file hash mismatch: $($file.path)"
        }
    }
}

$PackageRoot = Resolve-SafeRoot $PackageRoot "PackageRoot"
$InstallRoot = Resolve-SafeRoot $InstallRoot "InstallRoot"
$UserDataRoot = Resolve-SafeRoot $UserDataRoot "UserDataRoot"
$installParent = Split-Path -Parent $InstallRoot
$stagingRoot = "$InstallRoot.staging.$([guid]::NewGuid().ToString('N'))"
$rollbackRoot = "$InstallRoot.rollback"

if ($Mode -eq "Uninstall") {
    if (Test-Path -LiteralPath $InstallRoot) {
        if ($PSCmdlet.ShouldProcess($InstallRoot, "Remove MiniEngine installation; preserve $UserDataRoot")) {
            Remove-Item -LiteralPath $InstallRoot -Recurse -Force
        }
    }
    Write-Host "MiniEngine removed. User projects/settings preserved at: $UserDataRoot"
    exit 0
}

$manifest = Read-PackageManifest $PackageRoot
Test-Package $PackageRoot $manifest
New-Item -ItemType Directory -Path $installParent -Force | Out-Null
New-Item -ItemType Directory -Path $UserDataRoot -Force | Out-Null

try {
    Copy-Item -LiteralPath $PackageRoot -Destination $stagingRoot -Recurse -Force
    Test-Package $stagingRoot $manifest
    if (Test-Path -LiteralPath $rollbackRoot) { Remove-Item -LiteralPath $rollbackRoot -Recurse -Force }
    if (Test-Path -LiteralPath $InstallRoot) { Move-Item -LiteralPath $InstallRoot -Destination $rollbackRoot }
    Move-Item -LiteralPath $stagingRoot -Destination $InstallRoot

    $state = [ordered]@{
        format = "MiniEngineInstallState"
        version = 1
        buildId = [string]$manifest.buildId
        installedAtUtc = (Get-Date).ToUniversalTime().ToString("o")
        mode = $Mode
        installRoot = $InstallRoot
        userDataRoot = $UserDataRoot
    }
    $state | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $InstallRoot "Config\install_state.json") -Encoding UTF8

    if ($RegisterProjectAssociation) {
        $command = '"' + (Join-Path $InstallRoot "Demo.exe") + '" "%1"'
        New-Item -Path "HKCU:\Software\Classes\.meproj" -Force | Out-Null
        Set-ItemProperty -Path "HKCU:\Software\Classes\.meproj" -Name "(default)" -Value "MiniEngine.Project"
        New-Item -Path "HKCU:\Software\Classes\MiniEngine.Project\shell\open\command" -Force | Out-Null
        Set-ItemProperty -Path "HKCU:\Software\Classes\MiniEngine.Project\shell\open\command" -Name "(default)" -Value $command
    }
    if (Test-Path -LiteralPath $rollbackRoot) { Remove-Item -LiteralPath $rollbackRoot -Recurse -Force }
} catch {
    if (Test-Path -LiteralPath $stagingRoot) { Remove-Item -LiteralPath $stagingRoot -Recurse -Force }
    if (-not (Test-Path -LiteralPath $InstallRoot) -and (Test-Path -LiteralPath $rollbackRoot)) {
        Move-Item -LiteralPath $rollbackRoot -Destination $InstallRoot
    }
    throw
}

Write-Host "$Mode completed for build $($manifest.buildId): $InstallRoot"
Write-Host "User projects/settings: $UserDataRoot"
