param(
    [Parameter(Mandatory = $true)][string]$PackageRoot,
    [string]$ReportPath = "Build\Reports\crash-report-privacy.json"
)

$ErrorActionPreference = "Stop"
$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
function Resolve-RepoPath([string]$Path) {
    if ([IO.Path]::IsPathRooted($Path)) { return $Path }
    return Join-Path $repo $Path
}

$package = (Resolve-Path -LiteralPath $PackageRoot).Path
$game = Join-Path $package "Game.exe"
if (-not (Test-Path -LiteralPath $game -PathType Leaf)) {
    throw "Packaged Game.exe is missing: $game"
}

$process = Start-Process -FilePath $game -ArgumentList "--simulate-crash-report" `
    -WorkingDirectory $repo.Path -Wait -PassThru -NoNewWindow
if ($process.ExitCode -ne 0) {
    throw "Crash-report simulation failed with exit code $($process.ExitCode)."
}

$fatalPath = Join-Path $package "Logs\fatal_error.json"
if (-not (Test-Path -LiteralPath $fatalPath -PathType Leaf)) {
    throw "Crash-report simulation did not create Logs\fatal_error.json."
}
$raw = Get-Content -LiteralPath $fatalPath -Raw
$report = $raw | ConvertFrom-Json
if ($report.format -ne "MiniEngineFatalError" -or [int]$report.version -lt 3) {
    throw "Crash report does not use the privacy-safe schema."
}
foreach ($field in @("buildId", "packageProfile", "scene")) {
    if ([string]::IsNullOrWhiteSpace([string]$report.$field)) {
        throw "Crash report is missing '$field'."
    }
}
if ([IO.Path]::IsPathRooted([string]$report.executablePath) -or
    [IO.Path]::IsPathRooted([string]$report.timestampedReportPath)) {
    throw "Crash report contains a rooted report or executable path."
}

$forbidden = @($package, $repo.Path, $env:USERPROFILE) |
    Where-Object { -not [string]::IsNullOrWhiteSpace($_) } |
    Select-Object -Unique
foreach ($path in $forbidden) {
    if ($raw.Contains($path, [StringComparison]::OrdinalIgnoreCase) -or
        $raw.Contains(($path -replace "\\", "/"), [StringComparison]::OrdinalIgnoreCase)) {
        throw "Crash report leaked an absolute personal/package path: $path"
    }
}

$output = Resolve-RepoPath $ReportPath
New-Item -ItemType Directory -Path (Split-Path -Parent $output) -Force | Out-Null
[ordered]@{
    format = "MiniEngineCrashReportPrivacyValidation"
    version = 1
    generatedAtUtc = (Get-Date).ToUniversalTime().ToString("o")
    passed = $true
    buildId = [string]$report.buildId
    packageProfile = [string]$report.packageProfile
    scene = [string]$report.scene
    checkedForbiddenRootCount = $forbidden.Count
} | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath $output -Encoding utf8
Write-Host "Crash-report privacy validation passed: $output"
