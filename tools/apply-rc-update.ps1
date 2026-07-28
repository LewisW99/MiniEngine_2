param(
    [Parameter(Mandatory = $true)][string]$PackageRoot,
    [Parameter(Mandatory = $true)][string]$UpdateManifestPath,
    [Parameter(Mandatory = $true)][string]$TrustedPublicKeyPath,
    [string]$InstallParent = (Join-Path $env:LOCALAPPDATA "Programs\MiniEngine"),
    [switch]$ReplaceCurrent,
    [switch]$ForceClose
)

$ErrorActionPreference = "Stop"
$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
& (Join-Path $PSScriptRoot "verify-signed-update-manifest.ps1") `
    -ManifestPath $UpdateManifestPath `
    -TrustedPublicKeyPath $TrustedPublicKeyPath `
    -PackageRoot $PackageRoot

$document = Get-Content -LiteralPath $UpdateManifestPath -Raw | ConvertFrom-Json
$buildId = [string]$document.payload.buildId
if ([string]::IsNullOrWhiteSpace($buildId)) { throw "Signed update has no build ID." }
$InstallParent = [System.IO.Path]::GetFullPath($InstallParent)
$target = if ($ReplaceCurrent) { Join-Path $InstallParent "Current" } else { Join-Path $InstallParent $buildId }

$running = @(Get-Process -ErrorAction SilentlyContinue | Where-Object {
    try {
        $path = $_.MainModule.FileName
        -not [string]::IsNullOrWhiteSpace($path) -and
            [System.IO.Path]::GetFullPath($path).StartsWith($InstallParent, [System.StringComparison]::OrdinalIgnoreCase)
    } catch { $false }
})
if ($running.Count -gt 0 -and -not $ForceClose) {
    throw "MiniEngine processes are still running from the install root. Close them or pass -ForceClose."
}
foreach ($process in $running) {
    $process.CloseMainWindow() | Out-Null
    if (-not $process.WaitForExit(5000)) { Stop-Process -Id $process.Id -Force }
}

& (Join-Path $repo "installer\install-miniengine.ps1") `
    -Mode $(if (Test-Path -LiteralPath $target) { "Repair" } else { "Install" }) `
    -PackageRoot $PackageRoot `
    -InstallRoot $target

$pointer = [ordered]@{
    format = "MiniEngineCurrentInstall"
    version = 1
    buildId = $buildId
    installRoot = $target
    activatedAtUtc = (Get-Date).ToUniversalTime().ToString("o")
}
New-Item -ItemType Directory -Path $InstallParent -Force | Out-Null
$pointer | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $InstallParent "current.json") -Encoding UTF8
Write-Host "Update activated: $buildId"
Write-Host "Previous side-by-side versions remain available under: $InstallParent"
