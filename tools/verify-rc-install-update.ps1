param(
    [string]$PackageRoot,
    [string]$ManifestPath,
    [string]$UpdateFeedPath,
    [string]$ReportPath,
    [switch]$Strict
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($PackageRoot)) {
    $PackageRoot = Join-Path $repo "PackagedBuild"
}
$PackageRoot = [System.IO.Path]::GetFullPath($PackageRoot)

if ([string]::IsNullOrWhiteSpace($ManifestPath)) {
    $ManifestPath = Join-Path $PackageRoot "Config\install_manifest.json"
}
if ([string]::IsNullOrWhiteSpace($UpdateFeedPath)) {
    $UpdateFeedPath = Join-Path $repo "Build\Reports\rc-update-feed.json"
}
if ([string]::IsNullOrWhiteSpace($ReportPath)) {
    $ReportPath = Join-Path $repo "Build\Reports\rc-install-update-validation.json"
}

$errors = New-Object System.Collections.Generic.List[string]
$warnings = New-Object System.Collections.Generic.List[string]
$passed = New-Object System.Collections.Generic.List[string]

function Add-ErrorMessage {
    param([string]$Message)
    $errors.Add($Message)
}

function Add-WarningMessage {
    param([string]$Message)
    $warnings.Add($Message)
}

function Add-PassedMessage {
    param([string]$Message)
    $passed.Add($Message)
}

function Read-JsonRequired {
    param([string]$Path, [string]$Label)
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) {
        Add-ErrorMessage "Missing ${Label}: $Path"
        return $null
    }

    try {
        return Get-Content -LiteralPath $Path -Raw | ConvertFrom-Json
    } catch {
        Add-ErrorMessage "Invalid JSON in ${Label}: $($_.Exception.Message)"
        return $null
    }
}

function Get-PropertyValue {
    param($Object, [string]$Name, $Fallback = $null)
    if ($null -eq $Object -or $null -eq $Object.PSObject.Properties[$Name]) {
        return $Fallback
    }
    return $Object.PSObject.Properties[$Name].Value
}

$manifest = Read-JsonRequired $ManifestPath "install manifest"
$feed = Read-JsonRequired $UpdateFeedPath "update feed"

if ($null -ne $manifest) {
    if ([string](Get-PropertyValue $manifest "format") -eq "MiniEngineInstallManifest" -and [int](Get-PropertyValue $manifest "version" 0) -eq 1) {
        Add-PassedMessage "install manifest schema"
    } else {
        Add-ErrorMessage "Install manifest must use format MiniEngineInstallManifest version 1."
    }

    foreach ($field in @("packageId", "engineVersion", "channel", "platform", "payload", "install", "update")) {
        if ($null -ne (Get-PropertyValue $manifest $field)) {
            Add-PassedMessage "manifest field $field"
        } else {
            Add-ErrorMessage "Install manifest is missing '$field'."
        }
    }

    $payload = Get-PropertyValue $manifest "payload"
    $files = @()
    if ($null -ne $payload -and $null -ne $payload.PSObject.Properties["files"]) {
        $files = @($payload.files)
    }

    if ($files.Count -gt 0) {
        Add-PassedMessage "manifest includes payload files"
    } else {
        Add-ErrorMessage "Install manifest payload has no files."
    }

    $requiredRelativeFiles = @(
        "VERSION",
        "README.md",
        "LICENSE"
    )
    $manifestPaths = @($files | ForEach-Object { [string]$_.path })
    foreach ($required in $requiredRelativeFiles) {
        if ($manifestPaths -contains $required) {
            Add-PassedMessage "manifest includes $required"
        } else {
            Add-WarningMessage "Manifest does not include recommended release file '$required'."
        }
    }

    if (Test-Path -LiteralPath $PackageRoot -PathType Container) {
        $checked = 0
        foreach ($file in $files) {
            $relative = [string]$file.path
            $path = Join-Path $PackageRoot ($relative.Replace("/", "\"))
            if (-not (Test-Path -LiteralPath $path -PathType Leaf)) {
                Add-ErrorMessage "Manifest file is missing from package: $relative"
                continue
            }

            $expectedHash = [string]$file.sha256
            if ([string]::IsNullOrWhiteSpace($expectedHash)) {
                Add-ErrorMessage "Manifest file '$relative' is missing sha256."
                continue
            }

            $actualHash = (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash.ToLowerInvariant()
            if ($actualHash -ne $expectedHash.ToLowerInvariant()) {
                Add-ErrorMessage "Hash mismatch for '$relative'."
            } else {
                ++$checked
            }
        }
        Add-PassedMessage "verified $checked manifest file hash(es)"
    } elseif ($Strict) {
        Add-ErrorMessage "Package root is required in strict mode: $PackageRoot"
    } else {
        Add-WarningMessage "Package root not found, skipped package-file hash verification: $PackageRoot"
    }
}

if ($null -ne $feed) {
    if ([string](Get-PropertyValue $feed "format") -eq "MiniEngineUpdateFeed" -and [int](Get-PropertyValue $feed "version" 0) -eq 1) {
        Add-PassedMessage "update feed schema"
    } else {
        Add-ErrorMessage "Update feed must use format MiniEngineUpdateFeed version 1."
    }

    $latest = Get-PropertyValue $feed "latest"
    if ($null -eq $latest) {
        Add-ErrorMessage "Update feed is missing latest entry."
    } else {
        foreach ($field in @("engineVersion", "packageId", "platform", "manifestPath", "manifestSha256")) {
            if ($null -ne (Get-PropertyValue $latest $field)) {
                Add-PassedMessage "update latest field $field"
            } else {
                Add-ErrorMessage "Update feed latest is missing '$field'."
            }
        }

        if ($null -ne $manifest) {
            if ([string]$latest.engineVersion -eq [string]$manifest.engineVersion) {
                Add-PassedMessage "update feed version matches manifest"
            } else {
                Add-ErrorMessage "Update feed version '$($latest.engineVersion)' does not match manifest '$($manifest.engineVersion)'."
            }
            if ([string]$latest.packageId -eq [string]$manifest.packageId) {
                Add-PassedMessage "update feed package ID matches manifest"
            } else {
                Add-ErrorMessage "Update feed package ID '$($latest.packageId)' does not match manifest '$($manifest.packageId)'."
            }
        }
    }
}

$report = [ordered]@{
    format = "MiniEngineRcInstallUpdateValidation"
    version = 1
    generatedAtUtc = (Get-Date).ToUniversalTime().ToString("o")
    packageRoot = $PackageRoot
    manifestPath = $ManifestPath
    updateFeedPath = $UpdateFeedPath
    strict = [bool]$Strict
    ready = $errors.Count -eq 0
    passed = @($passed.ToArray())
    warnings = @($warnings.ToArray())
    errors = @($errors.ToArray())
}

New-Item -ItemType Directory -Path (Split-Path -Parent $ReportPath) -Force | Out-Null
$report | ConvertTo-Json -Depth 10 | Set-Content -LiteralPath $ReportPath -Encoding UTF8

foreach ($warning in $warnings) {
    Write-Warning $warning
}

if ($errors.Count -gt 0) {
    foreach ($error in $errors) {
        Write-Error $error -ErrorAction Continue
    }
    Write-Host "RC install/update validation failed: $($errors.Count) error(s), $($warnings.Count) warning(s)."
    exit 1
}

Write-Host "RC install/update validation passed: $ReportPath"
