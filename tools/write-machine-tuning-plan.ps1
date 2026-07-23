param(
    [switch]$SkipBuild,
    [ValidateSet("quick", "standard", "deep")]
    [string]$Mode = "standard",
    [string]$PlanPath,
    [string]$ConfigPath,
    [string]$ReportPath,
    [string]$ProgressPath
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
$reportRoot = Join-Path $repo "Build\Reports"
New-Item -ItemType Directory -Path $reportRoot -Force | Out-Null

if ([string]::IsNullOrWhiteSpace($PlanPath)) {
    $PlanPath = Join-Path $reportRoot "machine-tuning-plan.json"
}
if ([string]::IsNullOrWhiteSpace($ConfigPath)) {
    $ConfigPath = Join-Path $repo "engine.cfg"
}
if ([string]::IsNullOrWhiteSpace($ReportPath)) {
    $ReportPath = Join-Path $reportRoot "machine-tuning.json"
}
if ([string]::IsNullOrWhiteSpace($ProgressPath)) {
    $ProgressPath = Join-Path $reportRoot "machine-tuning-progress.json"
}

$msbuildCandidates = @(
    "C:\Program Files\Microsoft Visual Studio\18\Community\MSBuild\Current\Bin\amd64\MSBuild.exe",
    "C:\Program Files\Microsoft Visual Studio\18\Professional\MSBuild\Current\Bin\amd64\MSBuild.exe",
    "C:\Program Files\Microsoft Visual Studio\18\Enterprise\MSBuild\Current\Bin\amd64\MSBuild.exe"
)

$msbuild = $msbuildCandidates | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $msbuild) {
    throw "MSBuild for Visual Studio 2026 was not found."
}

if (-not $SkipBuild) {
    & $msbuild (Join-Path $repo "Tests\Tests.vcxproj") /t:Build /p:Configuration=Debug /p:Platform=x64 /m /nodeReuse:false /v:minimal
    if ($LASTEXITCODE -ne 0) {
        exit $LASTEXITCODE
    }
}

$testsExe = Join-Path $repo "x64\Debug\Tests.exe"
if (-not (Test-Path -LiteralPath $testsExe -PathType Leaf)) {
    throw "Tests.exe is missing: $testsExe"
}

if (Test-Path -LiteralPath $PlanPath -PathType Leaf) {
    Remove-Item -LiteralPath $PlanPath -Force
}

$arguments = @(
    "--machine-tune",
    "--dry-run",
    "--mode", $Mode,
    "--config", $ConfigPath,
    "--report", $ReportPath,
    "--progress", $ProgressPath,
    "--plan", $PlanPath
)

& $testsExe @arguments
if ($LASTEXITCODE -ne 0) {
    exit $LASTEXITCODE
}

if (-not (Test-Path -LiteralPath $PlanPath -PathType Leaf)) {
    throw "Machine tuning plan was not written: $PlanPath"
}

$plan = Get-Content -LiteralPath $PlanPath -Raw | ConvertFrom-Json
if ($plan.format -ne "MiniEngineMachineTuningPlan") {
    throw "Machine tuning plan has unexpected format."
}
if ([int]$plan.version -ne 1) {
    throw "Machine tuning plan has unexpected version."
}
if ($plan.mode -ne $Mode) {
    throw "Machine tuning plan recorded mode '$($plan.mode)' instead of '$Mode'."
}
if (-not $plan.dryRun -or $plan.willRunBenchmarks) {
    throw "Machine tuning plan must be dry-run only."
}
if (-not $plan.phases -or @($plan.phases).Count -lt 4) {
    throw "Machine tuning plan is missing phases."
}
if (-not $plan.outputs -or @($plan.outputs).Count -lt 3) {
    throw "Machine tuning plan is missing output descriptions."
}

Write-Host "Machine tuning plan written without running benchmarks."
Write-Host "Plan: $PlanPath"
