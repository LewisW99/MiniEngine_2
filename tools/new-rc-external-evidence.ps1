param(
    [Parameter(Mandatory = $true)][string]$PackageRoot,
    [Parameter(Mandatory = $true)][string]$OutputDirectory,
    [string]$PlanPath = "Config\rc-certification-plan.json"
)

$ErrorActionPreference = "Stop"
$repo = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
function Resolve-InputPath([string]$Path) {
    if ([IO.Path]::IsPathRooted($Path)) { return [IO.Path]::GetFullPath($Path) }
    return [IO.Path]::GetFullPath((Join-Path $repo $Path))
}

$package = (Resolve-Path -LiteralPath (Resolve-InputPath $PackageRoot)).Path
$manifestPath = Join-Path $package "Config\package_manifest.json"
if (-not (Test-Path -LiteralPath $manifestPath -PathType Leaf)) {
    throw "Package manifest not found: $manifestPath"
}
$manifest = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
if ($manifest.format -ne "MiniEnginePackageManifest" -or [string]::IsNullOrWhiteSpace([string]$manifest.buildId)) {
    throw "A valid package manifest with a build ID is required."
}
$plan = Get-Content -LiteralPath (Resolve-InputPath $PlanPath) -Raw | ConvertFrom-Json
if ($plan.format -ne "MiniEngineRcCertificationPlan") {
    throw "Invalid RC certification plan."
}

$output = Resolve-InputPath $OutputDirectory
New-Item -ItemType Directory -Path $output -Force | Out-Null
$records = @()
foreach ($requirement in $plan.requirements) {
    $records += [ordered]@{
        id = [string]$requirement.id
        status = "pending"
        completedAtUtc = ""
        operator = ""
        machine = [ordered]@{
            name = ""
            class = ""
            osBuild = ""
            cpu = ""
            gpuVendor = ""
            gpu = ""
            driver = ""
        }
        metrics = [ordered]@{
            durationHours = 0
            cycles = 0
        }
        metadata = [ordered]@{
            role = ""
            signatureVerified = $false
        }
        artifacts = @()
        notes = ""
    }
}
$document = [ordered]@{
    format = "MiniEngineRcExternalEvidenceBundle"
    version = 1
    createdAtUtc = (Get-Date).ToUniversalTime().ToString("o")
    buildId = [string]$manifest.buildId
    packageManifestSha256 = (Get-FileHash -LiteralPath $manifestPath -Algorithm SHA256).Hash.ToLowerInvariant()
    synthetic = $false
    records = $records
    instructions = "Keep artifacts inside this directory. A passed record requires real operator, machine, timestamp, and SHA-256-bound artifact evidence."
}
$evidencePath = Join-Path $output "evidence.json"
$document | ConvertTo-Json -Depth 12 | Set-Content -LiteralPath $evidencePath -Encoding utf8
Write-Host "External evidence workspace created: $evidencePath"
Write-Host "Build ID: $($manifest.buildId)"
Write-Host "All records remain pending until real external evidence is captured."
