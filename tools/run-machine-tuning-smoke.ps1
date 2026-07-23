param(
    [switch]$SkipBuild,
    [int]$TimeoutSeconds = 45,
    [string]$ReportPath,
    [string]$ConfigPath,
    [string]$ProgressPath
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
$reportRoot = Join-Path $repo "Build\Reports"
New-Item -ItemType Directory -Path $reportRoot -Force | Out-Null

if ([string]::IsNullOrWhiteSpace($ReportPath)) {
    $ReportPath = Join-Path $reportRoot "machine-tuning-smoke.json"
}
if ([string]::IsNullOrWhiteSpace($ConfigPath)) {
    $ConfigPath = Join-Path $reportRoot "machine-tuning-smoke.engine.cfg"
}
if ([string]::IsNullOrWhiteSpace($ProgressPath)) {
    $ProgressPath = Join-Path $reportRoot "machine-tuning-smoke-progress.json"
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

foreach ($path in @($ReportPath, $ConfigPath, $ProgressPath)) {
    if (Test-Path -LiteralPath $path -PathType Leaf) {
        Remove-Item -LiteralPath $path -Force
    }
}

$stdout = Join-Path $reportRoot "machine-tuning-smoke.out.txt"
$stderr = Join-Path $reportRoot "machine-tuning-smoke.err.txt"
$arguments = @(
    "--machine-tune",
    "--mode", "quick",
    "--config", $ConfigPath,
    "--report", $ReportPath,
    "--progress", $ProgressPath,
    "--force"
)

$process = Start-Process -FilePath $testsExe `
    -ArgumentList $arguments `
    -WorkingDirectory (Split-Path -Parent $testsExe) `
    -NoNewWindow `
    -RedirectStandardOutput $stdout `
    -RedirectStandardError $stderr `
    -PassThru

if (-not $process.WaitForExit([Math]::Max(5, $TimeoutSeconds) * 1000)) {
    Stop-Process -Id $process.Id -Force
    throw "Machine tuning smoke timed out after $TimeoutSeconds second(s)."
}

if ($process.ExitCode -ne 0) {
    $err = if (Test-Path -LiteralPath $stderr) { Get-Content -LiteralPath $stderr -Raw } else { "" }
    throw "Machine tuning smoke failed with exit code $($process.ExitCode). $err"
}

if (-not (Test-Path -LiteralPath $ConfigPath -PathType Leaf)) {
    throw "Machine tuning smoke did not write config: $ConfigPath"
}
if (-not (Test-Path -LiteralPath $ReportPath -PathType Leaf)) {
    throw "Machine tuning smoke did not write report: $ReportPath"
}
if (-not (Test-Path -LiteralPath $ProgressPath -PathType Leaf)) {
    throw "Machine tuning smoke did not write progress: $ProgressPath"
}

$config = Get-Content -LiteralPath $ConfigPath -Raw
foreach ($required in @("format = MiniEngineEngineConfig", "tuning_schema_version = 2", "allocator", "tuning_mode = quick", "job_worker_count", "tuning_duration_ms")) {
    if ($config -notmatch [regex]::Escape($required)) {
        throw "Machine tuning smoke config is missing '$required'."
    }
}

$report = Get-Content -LiteralPath $ReportPath -Raw | ConvertFrom-Json
if ($report.format -ne "MiniEngineMachineTuning") {
    throw "Machine tuning smoke report has unexpected format."
}
if ([int]$report.version -ne 2) {
    throw "Machine tuning smoke report has unexpected version."
}
if ($report.mode -ne "quick") {
    throw "Machine tuning smoke report did not record quick mode."
}
if (-not $report.selectedAllocator) {
    throw "Machine tuning smoke report is missing selectedAllocator."
}
if (-not $report.selectedJobWorkerCount) {
    throw "Machine tuning smoke report is missing selectedJobWorkerCount."
}
if (-not $report.probeSummary -or @($report.probeSummary).Count -lt 3) {
    throw "Machine tuning smoke report is missing probeSummary rows."
}
if (-not $report.startupProfile) {
    throw "Machine tuning smoke report is missing startupProfile."
}
if (-not $report.decisionSummary.restartRequired) {
    throw "Machine tuning smoke report is missing restart decision summary."
}

$progress = Get-Content -LiteralPath $ProgressPath -Raw | ConvertFrom-Json
if ($progress.format -ne "MiniEngineMachineTuningProgress" -or [int]$progress.version -ne 2) {
    throw "Machine tuning smoke progress has unexpected format/version."
}
if ($progress.mode -ne "quick") {
    throw "Machine tuning smoke progress did not record quick mode."
}
if (-not $progress.completed) {
    throw "Machine tuning smoke progress did not finish cleanly."
}

& (Join-Path $PSScriptRoot "inspect-engine-config.ps1") -ConfigPath $ConfigPath -ReportPath $ReportPath

Write-Host "Machine tuning smoke passed."
Write-Host "Report: $ReportPath"
