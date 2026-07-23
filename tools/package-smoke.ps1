param(
    [string]$ProjectPath,
    [string]$Configuration = "Debug",
    [switch]$CleanPackage,
    [switch]$Launch,
    [int]$RunSeconds = 5
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($ProjectPath)) {
    $ProjectPath = Join-Path $repo "Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj"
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

if (-not (Test-Path -LiteralPath $ProjectPath -PathType Leaf)) {
    throw "Project file is missing: $ProjectPath"
}

$demoExe = Join-Path $repo "x64\$Configuration\Demo.exe"
if (-not (Test-Path -LiteralPath $demoExe -PathType Leaf)) {
    throw "Demo.exe is missing. Build x64\$Configuration before running package smoke: $demoExe"
}

$resolvedProjectPath = (Resolve-Path -LiteralPath $ProjectPath).Path
$projectRoot = Split-Path -Parent $resolvedProjectPath
$project = Read-JsonFile $resolvedProjectPath
$buildOutputDir = if ($project.PSObject.Properties["buildOutputDir"]) { [string]$project.buildOutputDir } else { "PackagedBuild" }
$packageRoot = Resolve-ProjectPath $projectRoot $buildOutputDir

if ($CleanPackage -and $null -ne $packageRoot) {
    $resolvedPackageRoot = [System.IO.Path]::GetFullPath($packageRoot)
    $resolvedProjectRoot = [System.IO.Path]::GetFullPath($projectRoot)
    if ($resolvedPackageRoot.StartsWith($resolvedProjectRoot, [System.StringComparison]::OrdinalIgnoreCase) -and
        (Test-Path -LiteralPath $resolvedPackageRoot)) {
        Remove-Item -LiteralPath $resolvedPackageRoot -Recurse -Force
    }
}

& $demoExe --build-project $resolvedProjectPath
if ($LASTEXITCODE -ne 0) {
    exit $LASTEXITCODE
}

& (Join-Path $PSScriptRoot "package-preflight.ps1") -ProjectPath $resolvedProjectPath -Configuration $Configuration
if ($LASTEXITCODE -ne 0) {
    exit $LASTEXITCODE
}

& (Join-Path $PSScriptRoot "package-clean-machine-audit.ps1") -ProjectPath $resolvedProjectPath -PackageRoot $packageRoot
if ($LASTEXITCODE -ne 0) {
    exit $LASTEXITCODE
}

& (Join-Path $PSScriptRoot "inspect-script-paths.ps1") -ProjectPath $resolvedProjectPath -PackageRoot $packageRoot
if ($LASTEXITCODE -ne 0) {
    exit $LASTEXITCODE
}

if ($Launch) {
    $gameExe = Join-Path $packageRoot "Game.exe"
    if (-not (Test-Path -LiteralPath $gameExe -PathType Leaf)) {
        throw "Packaged Game.exe is missing: $gameExe"
    }

    $process = Start-Process -FilePath $gameExe -WorkingDirectory $packageRoot -PassThru -WindowStyle Hidden
    Start-Sleep -Seconds ([Math]::Max(1, $RunSeconds))
    if ($process.HasExited) {
        if ($process.ExitCode -ne 0) {
            throw "Packaged Game.exe exited with code $($process.ExitCode)."
        }
    } else {
        Stop-Process -Id $process.Id -Force
    }
}

Write-Host "Package smoke passed: $packageRoot"
