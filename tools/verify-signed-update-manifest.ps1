param(
    [Parameter(Mandatory = $true)][string]$ManifestPath,
    [Parameter(Mandatory = $true)][string]$TrustedPublicKeyPath,
    [string]$PackageRoot
)

$ErrorActionPreference = "Stop"
if (-not (Test-Path -LiteralPath $ManifestPath -PathType Leaf)) { throw "Missing update manifest: $ManifestPath" }
if (-not (Test-Path -LiteralPath $TrustedPublicKeyPath -PathType Leaf)) { throw "Missing trusted public key: $TrustedPublicKeyPath" }
$document = Get-Content -LiteralPath $ManifestPath -Raw | ConvertFrom-Json
if ($document.payload.format -ne "MiniEngineSignedUpdateManifest" -or [int]$document.payload.version -ne 1) {
    throw "Unsupported signed update manifest."
}
if ($document.signature.algorithm -ne "RSA-PSS-SHA256") { throw "Unsupported update signature algorithm." }

$payloadJson = $document.payload | ConvertTo-Json -Depth 8 -Compress
$payloadBytes = [Text.Encoding]::UTF8.GetBytes($payloadJson)
$signature = [Convert]::FromBase64String([string]$document.signature.value)
$rsa = [Security.Cryptography.RSA]::Create()
try {
    $rsa.ImportFromPem((Get-Content -LiteralPath $TrustedPublicKeyPath -Raw))
    $publicKey = $rsa.ExportSubjectPublicKeyInfo()
    $keyId = ([Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($publicKey))).ToLowerInvariant()
    if ($keyId -ne [string]$document.signature.keyId) { throw "Update manifest signing key is not trusted." }
    if (-not $rsa.VerifyData(
        $payloadBytes,
        $signature,
        [Security.Cryptography.HashAlgorithmName]::SHA256,
        [Security.Cryptography.RSASignaturePadding]::Pss)) {
        throw "Update manifest signature is invalid."
    }
} finally {
    $rsa.Dispose()
}

if (-not [string]::IsNullOrWhiteSpace($PackageRoot)) {
    $packageManifestPath = Join-Path ([System.IO.Path]::GetFullPath($PackageRoot)) ([string]$document.payload.packageManifestPath)
    if (-not (Test-Path -LiteralPath $packageManifestPath -PathType Leaf)) { throw "Signed package manifest is missing." }
    $actual = (Get-FileHash -LiteralPath $packageManifestPath -Algorithm SHA256).Hash.ToLowerInvariant()
    if ($actual -ne [string]$document.payload.packageManifestSha256) { throw "Signed package manifest hash mismatch." }
}

Write-Host "Signed update manifest passed: $($document.payload.buildId)"
