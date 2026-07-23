param(
    [string]$ProjectPath,
    [string]$ReportPath,
    [string]$Configuration = "Debug",
    [switch]$SkipBuildProject
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($ProjectPath)) {
    $ProjectPath = Join-Path $repo "Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj"
}
if ([string]::IsNullOrWhiteSpace($ReportPath)) {
    $ReportPath = Join-Path $repo "Build\Reports\rc-build-project-smoke.json"
}

function Read-JsonFile {
    param([string]$Path)
    return Get-Content -LiteralPath $Path -Raw | ConvertFrom-Json
}

function Resolve-ProjectPath {
    param([string]$ProjectRoot, [string]$StoredPath)
    if ([string]::IsNullOrWhiteSpace($StoredPath)) {
        return $null
    }
    if ([System.IO.Path]::IsPathRooted($StoredPath)) {
        return $StoredPath
    }
    return Join-Path $ProjectRoot $StoredPath
}

function Add-Step {
    param(
        [System.Collections.Generic.List[object]]$Steps,
        [string]$Name,
        [bool]$Passed,
        [string]$Detail
    )
    $Steps.Add([pscustomobject]@{
        name = $Name
        passed = $Passed
        detail = $Detail
    })
}

if (-not (Test-Path -LiteralPath $ProjectPath -PathType Leaf)) {
    throw "Project file is missing: $ProjectPath"
}

$started = Get-Date
$resolvedProjectPath = (Resolve-Path -LiteralPath $ProjectPath).Path
$projectRoot = Split-Path -Parent $resolvedProjectPath
$project = Read-JsonFile $resolvedProjectPath
$buildOutputDir = if ($project.PSObject.Properties["buildOutputDir"]) { [string]$project.buildOutputDir } else { "PackagedBuild" }
$packageRoot = Resolve-ProjectPath $projectRoot $buildOutputDir
$steps = New-Object System.Collections.Generic.List[object]

if (-not $SkipBuildProject) {
    & (Join-Path $PSScriptRoot "package-smoke.ps1") `
        -ProjectPath $resolvedProjectPath `
        -Configuration $Configuration `
        -CleanPackage
    Add-Step $steps "build-project-package" $true $packageRoot
} else {
    Add-Step $steps "build-project-package" $true "Skipped by flag."
}

& (Join-Path $PSScriptRoot "write-rc-install-manifest.ps1") -PackageRoot $packageRoot
Add-Step $steps "write-install-manifest" $true (Join-Path $packageRoot "Config\install_manifest.json")

& (Join-Path $PSScriptRoot "verify-rc-install-update.ps1") -PackageRoot $packageRoot -Strict
Add-Step $steps "verify-install-update" $true (Join-Path $repo "Build\Reports\rc-install-update-validation.json")

$report = [ordered]@{
    format = "MiniEngineRcBuildProjectSmoke"
    version = 1
    generatedAtUtc = (Get-Date).ToUniversalTime().ToString("o")
    projectPath = $resolvedProjectPath
    packageRoot = $packageRoot
    configuration = $Configuration
    durationSeconds = [math]::Round(((Get-Date) - $started).TotalSeconds, 2)
    passed = $true
    steps = @($steps.ToArray())
}

New-Item -ItemType Directory -Path (Split-Path -Parent $ReportPath) -Force | Out-Null
$report | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $ReportPath -Encoding UTF8

Write-Host "RC build-project smoke passed: $ReportPath"
