param(
    [Parameter(Mandatory = $true)][string]$PackageRoot,
    [string]$ReportPath
)

$ErrorActionPreference = "Stop"
$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($ReportPath)) {
    $ReportPath = Join-Path $repo "Build\Reports\phase15-release-smoke.json"
}
$scratch = Join-Path $repo "Build\Reports\phase15-smoke-Ω space"
if (Test-Path -LiteralPath $scratch) { Remove-Item -LiteralPath $scratch -Recurse -Force }
New-Item -ItemType Directory -Path $scratch -Force | Out-Null

$packageCopy = Join-Path $scratch "Package Ω"
$installRoot = Join-Path $scratch "Installed Editor"
$userRoot = Join-Path $scratch "User Projects"
Copy-Item -LiteralPath ([System.IO.Path]::GetFullPath($PackageRoot)) -Destination $packageCopy -Recurse

$rsa = [Security.Cryptography.RSA]::Create(3072)
try {
    $privatePem = $rsa.ExportPkcs8PrivateKeyPem()
    $publicPem = $rsa.ExportSubjectPublicKeyInfoPem()
} finally { $rsa.Dispose() }
$privatePath = Join-Path $scratch "test-private.pem"
$publicPath = Join-Path $scratch "test-public.pem"
$privatePem | Set-Content -LiteralPath $privatePath -Encoding ascii
$publicPem | Set-Content -LiteralPath $publicPath -Encoding ascii
$updatePath = Join-Path $scratch "update.json"

& (Join-Path $PSScriptRoot "write-signed-update-manifest.ps1") `
    -PackageRoot $packageCopy -PrivateKeyPath $privatePath -OutputPath $updatePath -Channel "test"
& (Join-Path $PSScriptRoot "verify-signed-update-manifest.ps1") `
    -ManifestPath $updatePath -TrustedPublicKeyPath $publicPath -PackageRoot $packageCopy
& (Join-Path $PSScriptRoot "validate-crash-report-privacy.ps1") `
    -PackageRoot $packageCopy -ReportPath (Join-Path $scratch "crash-report-privacy.json")

& (Join-Path $repo "installer\install-miniengine.ps1") `
    -Mode Install -PackageRoot $packageCopy -InstallRoot $installRoot -UserDataRoot $userRoot
$userMarker = Join-Path $userRoot "keep-project.txt"
"preserve" | Set-Content -LiteralPath $userMarker
& (Join-Path $repo "installer\install-miniengine.ps1") `
    -Mode Repair -PackageRoot $packageCopy -InstallRoot $installRoot -UserDataRoot $userRoot

$manifest = Get-Content -LiteralPath (Join-Path $packageCopy "Config\package_manifest.json") -Raw | ConvertFrom-Json
$corruptRelative = [string]$manifest.files[0].path
$corruptPath = Join-Path $packageCopy $corruptRelative
$original = [IO.File]::ReadAllBytes($corruptPath)
[IO.File]::WriteAllText($corruptPath, "corrupt")
$corruptRejected = $false
try {
    & (Join-Path $repo "installer\install-miniengine.ps1") `
        -Mode Repair -PackageRoot $packageCopy -InstallRoot $installRoot -UserDataRoot $userRoot
} catch {
    $corruptRejected = $true
}
[IO.File]::WriteAllBytes($corruptPath, $original)
if (-not $corruptRejected) { throw "Installer accepted a corrupt package." }
if (-not (Test-Path -LiteralPath (Join-Path $installRoot "Config\install_state.json"))) {
    throw "Failed repair damaged the existing installation."
}

& (Join-Path $repo "installer\install-miniengine.ps1") `
    -Mode Uninstall -PackageRoot $packageCopy -InstallRoot $installRoot -UserDataRoot $userRoot
if (Test-Path -LiteralPath $installRoot) { throw "Uninstall left the installation behind." }
if (-not (Test-Path -LiteralPath $userMarker)) { throw "Uninstall removed user project data." }

$report = [ordered]@{
    format = "MiniEnginePhase15ReleaseSmoke"
    version = 1
    generatedAtUtc = (Get-Date).ToUniversalTime().ToString("o")
    passed = $true
    packagePathWithSpacesAndUnicode = $packageCopy
    signedUpdateVerified = $true
    crashReportPrivacyValidated = $true
    installPassed = $true
    repairPassed = $true
    corruptUpdateRejected = $corruptRejected
    failedUpdatePreservedInstall = $true
    uninstallPassed = $true
    userProjectsPreserved = (Test-Path -LiteralPath $userMarker)
    cleanVmEvidence = "external-required"
    productionSigningEvidence = "external-required"
}
New-Item -ItemType Directory -Path (Split-Path -Parent $ReportPath) -Force | Out-Null
$report | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $ReportPath -Encoding UTF8
Write-Host "Phase 15 release smoke passed: $ReportPath"
