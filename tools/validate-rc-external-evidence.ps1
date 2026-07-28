param(
    [Parameter(Mandatory = $true)][string]$EvidenceRoot,
    [Parameter(Mandatory = $true)][string]$PackageRoot,
    [string]$PlanPath = "Config\rc-certification-plan.json",
    [string]$ReportPath = "Build\Reports\rc-external-evidence-validation.json",
    [switch]$RequireComplete
)

$ErrorActionPreference = "Stop"
$repo = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
function Resolve-InputPath([string]$Path) {
    if ([IO.Path]::IsPathRooted($Path)) { return [IO.Path]::GetFullPath($Path) }
    return [IO.Path]::GetFullPath((Join-Path $repo $Path))
}
function Add-Issue([System.Collections.Generic.List[string]]$Issues, [string]$Text) {
    [void]$Issues.Add($Text)
}

$root = (Resolve-Path -LiteralPath (Resolve-InputPath $EvidenceRoot)).Path
$rootPrefix = $root.TrimEnd([IO.Path]::DirectorySeparatorChar, [IO.Path]::AltDirectorySeparatorChar) + [IO.Path]::DirectorySeparatorChar
$package = (Resolve-Path -LiteralPath (Resolve-InputPath $PackageRoot)).Path
$evidencePath = Join-Path $root "evidence.json"
$manifestPath = Join-Path $package "Config\package_manifest.json"
$plan = Get-Content -LiteralPath (Resolve-InputPath $PlanPath) -Raw | ConvertFrom-Json
$manifest = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
$evidence = Get-Content -LiteralPath $evidencePath -Raw | ConvertFrom-Json
$issues = [System.Collections.Generic.List[string]]::new()

if ($plan.format -ne "MiniEngineRcCertificationPlan") { Add-Issue $issues "Certification plan format is invalid." }
if ($manifest.format -ne "MiniEnginePackageManifest") { Add-Issue $issues "Package manifest format is invalid." }
if ($evidence.format -ne "MiniEngineRcExternalEvidenceBundle" -or $evidence.version -ne 1) {
    Add-Issue $issues "Evidence bundle format/version is invalid."
}
if ($evidence.synthetic -eq $true) { Add-Issue $issues "Synthetic evidence cannot certify an RC." }
if ([string]$evidence.buildId -ne [string]$manifest.buildId) {
    Add-Issue $issues "Evidence build ID does not match the package manifest."
}
$manifestHash = (Get-FileHash -LiteralPath $manifestPath -Algorithm SHA256).Hash.ToLowerInvariant()
if ([string]$evidence.packageManifestSha256 -ne $manifestHash) {
    Add-Issue $issues "Evidence package-manifest hash does not match the supplied package."
}

$recordsById = @{}
foreach ($record in @($evidence.records)) {
    $id = [string]$record.id
    if ([string]::IsNullOrWhiteSpace($id)) {
        Add-Issue $issues "Evidence contains a record without an ID."
    } elseif ($recordsById.ContainsKey($id)) {
        Add-Issue $issues "Duplicate evidence record: $id"
    } else {
        $recordsById[$id] = $record
    }
}

$pending = [System.Collections.Generic.List[string]]::new()
foreach ($requirement in $plan.requirements) {
    $id = [string]$requirement.id
    if (-not $recordsById.ContainsKey($id)) {
        Add-Issue $issues "Missing required evidence record: $id"
        [void]$pending.Add($id)
        continue
    }
    $record = $recordsById[$id]
    $status = [string]$record.status
    if (@($plan.policy.allowedStatuses) -notcontains $status) {
        Add-Issue $issues "$id has unsupported status '$status'."
        [void]$pending.Add($id)
        continue
    }
    if ($status -ne "passed") {
        [void]$pending.Add($id)
        continue
    }

    if ([string]::IsNullOrWhiteSpace([string]$record.completedAtUtc)) { Add-Issue $issues "$id is passed without completedAtUtc." }
    if ([string]::IsNullOrWhiteSpace([string]$record.operator)) { Add-Issue $issues "$id is passed without an operator." }
    if ([string]::IsNullOrWhiteSpace([string]$record.machine.name)) { Add-Issue $issues "$id is passed without a machine name." }
    if ([string]::IsNullOrWhiteSpace([string]$record.machine.osBuild)) { Add-Issue $issues "$id is passed without an OS build." }
    if (@($record.artifacts).Count -eq 0) { Add-Issue $issues "$id is passed without an artifact." }

    if ($requirement.PSObject.Properties["machineClass"] -and
        [string]$record.machine.class -ne [string]$requirement.machineClass) {
        Add-Issue $issues "$id requires machine class '$($requirement.machineClass)'."
    }
    if ($requirement.PSObject.Properties["gpuVendor"] -and
        ([string]$record.machine.gpuVendor).ToLowerInvariant() -ne ([string]$requirement.gpuVendor).ToLowerInvariant()) {
        Add-Issue $issues "$id requires GPU vendor '$($requirement.gpuVendor)'."
    }
    if ($requirement.PSObject.Properties["minimumDurationHours"] -and
        [double]$record.metrics.durationHours -lt [double]$requirement.minimumDurationHours) {
        Add-Issue $issues "$id requires at least $($requirement.minimumDurationHours) hours."
    }
    if ($requirement.PSObject.Properties["minimumCycles"] -and
        [int]$record.metrics.cycles -lt [int]$requirement.minimumCycles) {
        Add-Issue $issues "$id requires at least $($requirement.minimumCycles) cycles."
    }
    if ($requirement.PSObject.Properties["role"] -and
        [string]$record.metadata.role -ne [string]$requirement.role) {
        Add-Issue $issues "$id requires beta role '$($requirement.role)'."
    }
    if ($id -eq "productionSigning" -and $record.metadata.signatureVerified -ne $true) {
        Add-Issue $issues "productionSigning requires signatureVerified=true."
    }

    foreach ($artifact in @($record.artifacts)) {
        $relativePath = [string]$artifact.path
        if ([string]::IsNullOrWhiteSpace($relativePath) -or [IO.Path]::IsPathRooted($relativePath)) {
            Add-Issue $issues "$id has an empty or absolute artifact path."
            continue
        }
        $artifactPath = [IO.Path]::GetFullPath((Join-Path $root $relativePath))
        if (-not $artifactPath.StartsWith($rootPrefix, [StringComparison]::OrdinalIgnoreCase)) {
            Add-Issue $issues "$id artifact escapes the evidence root: $relativePath"
            continue
        }
        if (-not (Test-Path -LiteralPath $artifactPath -PathType Leaf)) {
            Add-Issue $issues "$id artifact is missing: $relativePath"
            continue
        }
        $expectedHash = ([string]$artifact.sha256).ToLowerInvariant()
        $actualHash = (Get-FileHash -LiteralPath $artifactPath -Algorithm SHA256).Hash.ToLowerInvariant()
        if ([string]::IsNullOrWhiteSpace($expectedHash) -or $expectedHash -ne $actualHash) {
            Add-Issue $issues "$id artifact hash mismatch: $relativePath"
        }
    }
}
foreach ($id in $recordsById.Keys) {
    if (@($plan.requirements.id) -notcontains $id) { Add-Issue $issues "Unknown evidence record: $id" }
}

$complete = $pending.Count -eq 0
$passed = $complete -and $issues.Count -eq 0
$report = [ordered]@{
    format = "MiniEngineRcExternalEvidenceValidation"
    version = 1
    generatedAtUtc = (Get-Date).ToUniversalTime().ToString("o")
    buildId = [string]$manifest.buildId
    evidenceRoot = $root
    complete = $complete
    passed = $passed
    pending = @($pending)
    issues = @($issues)
    certificationStatement = if ($passed) {
        "Every required external record is build-bound and structurally valid."
    } else {
        "External certification is incomplete or invalid; this report is not release evidence."
    }
}
$reportFile = Resolve-InputPath $ReportPath
New-Item -ItemType Directory -Path (Split-Path -Parent $reportFile) -Force | Out-Null
$report | ConvertTo-Json -Depth 10 | Set-Content -LiteralPath $reportFile -Encoding utf8
Write-Host "External evidence validation: $reportFile"
Write-Host "Complete: $complete"
Write-Host "Passed: $passed"
if ($RequireComplete -and -not $passed) { throw "External RC evidence is incomplete or invalid. See $reportFile" }
