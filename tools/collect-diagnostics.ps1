param(
    [string]$ProjectPath,
    [string]$PackageRoot,
    [string]$EditorLogRoot,
    [string]$OutputRoot,
    [string]$BundleRoot,
    [string]$Label = "manual",
    [string]$Notes,
    [int]$LogTailLines = 160
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($ProjectPath)) {
    $ProjectPath = Join-Path $repo "Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj"
}
if ([string]::IsNullOrWhiteSpace($OutputRoot)) {
    $OutputRoot = Join-Path $repo "Build\Reports\diagnostics"
}
if ([string]::IsNullOrWhiteSpace($EditorLogRoot)) {
    $EditorLogRoot = Join-Path $repo "x64\Debug\Logs"
}
$OutputRoot = [System.IO.Path]::GetFullPath($OutputRoot)

function Assert-PathInside {
    param([string]$Path, [string]$Root)
    $pathFull = [System.IO.Path]::GetFullPath($Path)
    $rootFull = [System.IO.Path]::GetFullPath($Root)
    if (-not $pathFull.StartsWith($rootFull, [System.StringComparison]::OrdinalIgnoreCase)) {
        throw "Refusing to use path outside expected root. Path: $pathFull Root: $rootFull"
    }
}

$reportsRoot = Join-Path $repo "Build\Reports"
Assert-PathInside $OutputRoot $reportsRoot

if ([string]::IsNullOrWhiteSpace($BundleRoot)) {
    $safeLabel = if ([string]::IsNullOrWhiteSpace($Label)) { "manual" } else { $Label -replace '[^A-Za-z0-9_.-]', '_' }
    $BundleRoot = Join-Path $OutputRoot "$((Get-Date).ToString("yyyyMMdd-HHmmss"))-$safeLabel"
}
$BundleRoot = [System.IO.Path]::GetFullPath($BundleRoot)
Assert-PathInside $BundleRoot $reportsRoot

if (Test-Path -LiteralPath $BundleRoot) {
    Remove-Item -LiteralPath $BundleRoot -Recurse -Force
}
New-Item -ItemType Directory -Path $BundleRoot -Force | Out-Null

$copiedFiles = New-Object System.Collections.Generic.List[object]
$missingFiles = New-Object System.Collections.Generic.List[object]

function Copy-DiagnosticFile {
    param(
        [string]$SourcePath,
        [string]$DestinationRelativePath,
        [string]$Label,
        [switch]$Required
    )

    if ([string]::IsNullOrWhiteSpace($SourcePath)) {
        return
    }

    $exists = Test-Path -LiteralPath $SourcePath -PathType Leaf
    if (-not $exists) {
        if ($Required) {
            $missingFiles.Add([pscustomobject]@{
                label = $Label
                sourcePath = $SourcePath
            })
        }
        return
    }

    $destinationPath = Join-Path $BundleRoot $DestinationRelativePath
    $destinationParent = Split-Path -Parent $destinationPath
    if (-not [string]::IsNullOrWhiteSpace($destinationParent)) {
        New-Item -ItemType Directory -Path $destinationParent -Force | Out-Null
    }
    Copy-Item -LiteralPath $SourcePath -Destination $destinationPath -Force
    $copiedFiles.Add([pscustomobject]@{
        label = $Label
        sourcePath = $SourcePath
        bundlePath = $destinationPath
    })
}

function Write-DiagnosticText {
    param([string]$RelativePath, [string[]]$Lines)
    $path = Join-Path $BundleRoot $RelativePath
    $parent = Split-Path -Parent $path
    if (-not [string]::IsNullOrWhiteSpace($parent)) {
        New-Item -ItemType Directory -Path $parent -Force | Out-Null
    }
    $Lines | Set-Content -LiteralPath $path -Encoding UTF8
}

function Copy-CrashReports {
    param(
        [string]$SourceRoot,
        [string]$DestinationRelativeRoot,
        [string]$Label
    )

    if ([string]::IsNullOrWhiteSpace($SourceRoot) -or
        -not (Test-Path -LiteralPath $SourceRoot -PathType Container)) {
        return
    }

    $reports = Get-ChildItem -LiteralPath $SourceRoot -File -Filter "*.json" -ErrorAction SilentlyContinue |
        Sort-Object LastWriteTime -Descending |
        Select-Object -First 12

    foreach ($report in $reports) {
        Copy-DiagnosticFile `
            -SourcePath $report.FullName `
            -DestinationRelativePath (Join-Path $DestinationRelativeRoot $report.Name) `
            -Label "$Label crash report"
    }
}

function Read-JsonOptional {
    param([string]$Path)
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) {
        return $null
    }
    return Get-Content -LiteralPath $Path -Raw | ConvertFrom-Json
}

$versionPath = Join-Path $repo "VERSION"
$engineVersion = ""
if (Test-Path -LiteralPath $versionPath -PathType Leaf) {
    $engineVersion = (Get-Content -LiteralPath $versionPath -Raw).Trim()
}

$project = Read-JsonOptional $ProjectPath
$projectRoot = ""
$projectSummary = [ordered]@{}
if ($null -ne $project) {
    $projectRoot = Split-Path -Parent $ProjectPath
    $projectSummary = [ordered]@{
        name = [string]$project.name
        engineVersion = [string]$project.engineVersion
        activeScene = [string]$project.activeScene
        startupScene = [string]$project.startupScene
        runtimeId = [string]$project.runtimeId
        buildOutputDir = [string]$project.buildOutputDir
        buildProfile = $project.buildProfile
    }

    if ([string]::IsNullOrWhiteSpace($PackageRoot) -and -not [string]::IsNullOrWhiteSpace([string]$project.buildOutputDir)) {
        $PackageRoot = Join-Path $projectRoot ([string]$project.buildOutputDir)
    }
}

Copy-DiagnosticFile -SourcePath $versionPath -DestinationRelativePath "Repo\VERSION" -Label "version" -Required
Copy-DiagnosticFile -SourcePath (Join-Path $repo "engine.cfg") -DestinationRelativePath "Repo\engine.cfg" -Label "engine config"
Copy-DiagnosticFile -SourcePath $ProjectPath -DestinationRelativePath "Project\project.meproj" -Label "project file" -Required
if ($null -ne $project -and -not [string]::IsNullOrWhiteSpace([string]$project.activeScene)) {
    Copy-DiagnosticFile -SourcePath (Join-Path $projectRoot ([string]$project.activeScene)) -DestinationRelativePath "Project\active.scene" -Label "active scene"
}

if (-not [string]::IsNullOrWhiteSpace($EditorLogRoot) -and
    (Test-Path -LiteralPath $EditorLogRoot -PathType Container)) {
    Copy-DiagnosticFile -SourcePath (Join-Path $EditorLogRoot "fatal_error.json") -DestinationRelativePath "Editor\Logs\fatal_error.json" -Label "editor fatal error report"
    Copy-DiagnosticFile -SourcePath (Join-Path $EditorLogRoot "diagnostic_events.jsonl") -DestinationRelativePath "Editor\Logs\diagnostic_events.jsonl" -Label "editor diagnostic events"
    Copy-DiagnosticFile -SourcePath (Join-Path $EditorLogRoot "runtime.log") -DestinationRelativePath "Editor\Logs\runtime.log" -Label "editor/runtime log"
    Copy-CrashReports -SourceRoot (Join-Path $EditorLogRoot "CrashReports") -DestinationRelativeRoot "Editor\Logs\CrashReports" -Label "editor"
}

$reportFiles = @(
    @{ path = "alpha-release-candidate.json"; label = "alpha release candidate" },
    @{ path = "alpha-readiness.json"; label = "alpha readiness" },
    @{ path = "alpha-manual-qa-status.json"; label = "manual QA status" },
    @{ path = "alpha-manual-qa-inspection.json"; label = "manual QA inspection" },
    @{ path = "clean-machine-evidence.json"; label = "clean-machine evidence" },
    @{ path = "roadmap-completion.json"; label = "roadmap completion" },
    @{ path = "beta-roadmap-input.json"; label = "beta roadmap input" },
    @{ path = "script-paths.json"; label = "script paths" },
    @{ path = "performance-baseline.json"; label = "performance baseline" },
    @{ path = "machine-tuning-plan.json"; label = "machine tuning plan" },
    @{ path = "regression-suite.json"; label = "regression suite" },
    @{ path = "alpha-evidence-freeze.json"; label = "alpha evidence freeze" }
)
foreach ($entry in $reportFiles) {
    Copy-DiagnosticFile -SourcePath (Join-Path $reportsRoot $entry.path) -DestinationRelativePath ("Reports\" + $entry.path) -Label $entry.label
}

$packageSummary = [ordered]@{
    packageRoot = $PackageRoot
    exists = $false
}
if (-not [string]::IsNullOrWhiteSpace($PackageRoot) -and (Test-Path -LiteralPath $PackageRoot -PathType Container)) {
    $packageSummary.exists = $true
    Copy-DiagnosticFile -SourcePath (Join-Path $PackageRoot "Logs\runtime.log") -DestinationRelativePath "Package\Logs\runtime.log" -Label "runtime log"
    Copy-DiagnosticFile -SourcePath (Join-Path $PackageRoot "Logs\runtime_metrics.json") -DestinationRelativePath "Package\Logs\runtime_metrics.json" -Label "runtime metrics"
    Copy-DiagnosticFile -SourcePath (Join-Path $PackageRoot "Logs\diagnostic_events.jsonl") -DestinationRelativePath "Package\Logs\diagnostic_events.jsonl" -Label "diagnostic events"
    Copy-DiagnosticFile -SourcePath (Join-Path $PackageRoot "Logs\package_report.txt") -DestinationRelativePath "Package\Logs\package_report.txt" -Label "package report"
    Copy-DiagnosticFile -SourcePath (Join-Path $PackageRoot "Logs\package_summary.md") -DestinationRelativePath "Package\Logs\package_summary.md" -Label "package summary"
    Copy-DiagnosticFile -SourcePath (Join-Path $PackageRoot "Logs\fatal_error.json") -DestinationRelativePath "Package\Logs\fatal_error.json" -Label "fatal error report"
    Copy-CrashReports -SourceRoot (Join-Path $PackageRoot "Logs\CrashReports") -DestinationRelativeRoot "Package\Logs\CrashReports" -Label "package"
    Copy-DiagnosticFile -SourcePath (Join-Path $PackageRoot "Config\runtime_manifest.json") -DestinationRelativePath "Package\Config\runtime_manifest.json" -Label "runtime manifest"
    Copy-DiagnosticFile -SourcePath (Join-Path $PackageRoot "Config\runtime.cfg") -DestinationRelativePath "Package\Config\runtime.cfg" -Label "runtime config"
    Copy-DiagnosticFile -SourcePath (Join-Path $PackageRoot "Config\package_validation.json") -DestinationRelativePath "Package\Config\package_validation.json" -Label "package validation"

    $listing = Get-ChildItem -LiteralPath $PackageRoot -Recurse -File -ErrorAction SilentlyContinue |
        Select-Object FullName, Length, LastWriteTime |
        ForEach-Object { "$($_.Length) `t$($_.LastWriteTime.ToString("s")) `t$($_.FullName)" }
    Write-DiagnosticText -RelativePath "Package\file-list.txt" -Lines $listing

    foreach ($logName in @("runtime.log", "package_report.txt", "diagnostic_events.jsonl")) {
        $logPath = Join-Path $PackageRoot ("Logs\" + $logName)
        if (Test-Path -LiteralPath $logPath -PathType Leaf) {
            $tail = Get-Content -LiteralPath $logPath -Tail $LogTailLines
            Write-DiagnosticText -RelativePath ("Package\Logs\" + [System.IO.Path]::GetFileNameWithoutExtension($logName) + "-tail.txt") -Lines $tail
        }
    }
}

$machine = [ordered]@{
    computerName = $env:COMPUTERNAME
    userName = $env:USERNAME
    osVersion = [Environment]::OSVersion.VersionString
    processorCount = [Environment]::ProcessorCount
    is64BitOperatingSystem = [Environment]::Is64BitOperatingSystem
    powerShellVersion = $PSVersionTable.PSVersion.ToString()
}
try {
    $os = Get-CimInstance Win32_OperatingSystem -ErrorAction Stop
    $machine.osCaption = $os.Caption
    $machine.osBuildNumber = $os.BuildNumber
    $machine.totalVisibleMemoryKB = [int64]$os.TotalVisibleMemorySize
} catch {
}
try {
    $cpu = Get-CimInstance Win32_Processor -ErrorAction Stop | Select-Object -First 1
    $machine.cpuName = $cpu.Name
} catch {
}
try {
    $gpus = Get-CimInstance Win32_VideoController -ErrorAction Stop | ForEach-Object { $_.Name }
    $machine.gpus = @($gpus)
} catch {
}

try {
    $gitStatus = & git -C $repo status --short 2>$null
    Write-DiagnosticText -RelativePath "Repo\git-status.txt" -Lines @($gitStatus)
} catch {
    Write-DiagnosticText -RelativePath "Repo\git-status.txt" -Lines @("git status unavailable: $($_.Exception.Message)")
}

$readmeLines = @(
    "# MiniEngine Diagnostic Bundle",
    "",
    "Generated: $((Get-Date).ToString("s"))",
    "Label: $Label",
    "Project: $ProjectPath",
    "Package: $PackageRoot",
    "",
    "Send this entire folder when reporting a beta crash, package failure, or confusing editor/runtime behavior.",
    "",
    "Notes:",
    $Notes
)
Write-DiagnosticText -RelativePath "README.md" -Lines $readmeLines

$manifest = [ordered]@{
    format = "MiniEngineDiagnosticBundle"
    version = 1
    generatedAt = (Get-Date).ToString("s")
    label = $Label
    notes = $Notes
    engineVersion = $engineVersion
    repoRoot = $repo.ToString()
    editorLogRoot = $EditorLogRoot
    bundleRoot = $BundleRoot
    projectPath = $ProjectPath
    project = $projectSummary
    package = $packageSummary
    machine = $machine
    copiedFiles = @($copiedFiles.ToArray())
    missingExpectedFiles = @($missingFiles.ToArray())
}
$manifestPath = Join-Path $BundleRoot "diagnostic-bundle.json"
$manifest | ConvertTo-Json -Depth 10 | Set-Content -LiteralPath $manifestPath -Encoding UTF8

Write-Host "Diagnostic bundle written: $BundleRoot"
Write-Host "Manifest: $manifestPath"
