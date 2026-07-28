param(
    [Parameter(Mandatory = $true)][string]$PackageRoot,
    [Parameter(Mandatory = $true)][string]$PrivateKeyPath,
    [string]$OutputPath,
    [string]$Channel = "rc",
    [string]$DownloadUrl = "",
    [string]$MinimumSupportedVersion = ""
)

$ErrorActionPreference = "Stop"
$PackageRoot = [System.IO.Path]::GetFullPath($PackageRoot)
$packageManifestPath = Join-Path $PackageRoot "Config\package_manifest.json"
if (-not (Test-Path -LiteralPath $packageManifestPath -PathType Leaf)) { throw "Missing package manifest: $packageManifestPath" }
if (-not (Test-Path -LiteralPath $PrivateKeyPath -PathType Leaf)) { throw "Missing private signing key: $PrivateKeyPath" }
if ([string]::IsNullOrWhiteSpace($OutputPath)) { $OutputPath = Join-Path $PackageRoot "Config\update_manifest.json" }

$package = Get-Content -LiteralPath $packageManifestPath -Raw | ConvertFrom-Json
if ($package.format -ne "MiniEnginePackageManifest" -or [int]$package.version -ne 1) { throw "Unsupported package manifest." }

$payload = [ordered]@{
    format = "MiniEngineSignedUpdateManifest"
    version = 1
    channel = $Channel
    engineVersion = [string]$package.engineVersion
    buildId = [string]$package.buildId
    platform = [string]$package.platform
    distribution = [string]$package.distribution
    packageManifestPath = "Config/package_manifest.json"
    packageManifestSha256 = (Get-FileHash -LiteralPath $packageManifestPath -Algorithm SHA256).Hash.ToLowerInvariant()
    downloadUrl = $DownloadUrl
    minimumSupportedVersion = $MinimumSupportedVersion
}
$payloadJson = $payload | ConvertTo-Json -Depth 8 -Compress
$payloadBytes = [Text.Encoding]::UTF8.GetBytes($payloadJson)
$rsa = [Security.Cryptography.RSA]::Create()
try {
    $rsa.ImportFromPem((Get-Content -LiteralPath $PrivateKeyPath -Raw))
    $signature = $rsa.SignData(
        $payloadBytes,
        [Security.Cryptography.HashAlgorithmName]::SHA256,
        [Security.Cryptography.RSASignaturePadding]::Pss)
    $publicKey = $rsa.ExportSubjectPublicKeyInfo()
    $keyId = ([Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($publicKey))).ToLowerInvariant()
} finally {
    $rsa.Dispose()
}

$document = [ordered]@{
    payload = $payload
    signature = [ordered]@{
        algorithm = "RSA-PSS-SHA256"
        keyId = $keyId
        value = [Convert]::ToBase64String($signature)
    }
}
New-Item -ItemType Directory -Path (Split-Path -Parent $OutputPath) -Force | Out-Null
$document | ConvertTo-Json -Depth 10 | Set-Content -LiteralPath $OutputPath -Encoding UTF8
Write-Host "Signed update manifest: $OutputPath"
Write-Host "Signing key ID: $keyId"
