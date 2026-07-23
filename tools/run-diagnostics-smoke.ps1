param(
    [string]$WorkRoot
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
$reportsRoot = Join-Path $repo "Build\Reports"
if ([string]::IsNullOrWhiteSpace($WorkRoot)) {
    $WorkRoot = Join-Path $reportsRoot "diagnostics-smoke"
}

function Assert-PathInside {
    param([string]$Path, [string]$Root)
    $pathFull = [System.IO.Path]::GetFullPath($Path)
    $rootFull = [System.IO.Path]::GetFullPath($Root)
    if (-not $pathFull.StartsWith($rootFull, [System.StringComparison]::OrdinalIgnoreCase)) {
        throw "Refusing to use path outside expected root. Path: $pathFull Root: $rootFull"
    }
}

Assert-PathInside $WorkRoot $reportsRoot
if (Test-Path -LiteralPath $WorkRoot) {
    Remove-Item -LiteralPath $WorkRoot -Recurse -Force
}

$fakePackage = Join-Path $WorkRoot "FakePackage"
New-Item -ItemType Directory -Path (Join-Path $fakePackage "Logs") -Force | Out-Null
New-Item -ItemType Directory -Path (Join-Path $fakePackage "Config") -Force | Out-Null

"runtime smoke log" | Set-Content -LiteralPath (Join-Path $fakePackage "Logs\runtime.log") -Encoding UTF8
"package smoke report" | Set-Content -LiteralPath (Join-Path $fakePackage "Logs\package_report.txt") -Encoding UTF8
"# Package Smoke Summary" | Set-Content -LiteralPath (Join-Path $fakePackage "Logs\package_summary.md") -Encoding UTF8
'{"format":"MiniEngineDiagnosticEvent","version":1,"event":"smoke","detail":"ok"}' | Set-Content -LiteralPath (Join-Path $fakePackage "Logs\diagnostic_events.jsonl") -Encoding UTF8
'{"format":"MiniEngineRuntimeMetrics","frameCount":3}' | Set-Content -LiteralPath (Join-Path $fakePackage "Logs\runtime_metrics.json") -Encoding UTF8
'{"format":"MiniEngineRuntimeManifest","version":1}' | Set-Content -LiteralPath (Join-Path $fakePackage "Config\runtime_manifest.json") -Encoding UTF8
'{"format":"MiniEnginePackageValidation","version":2,"passed":true,"dependencyPolicy":"release-only","packageBytes":0,"dynamicLibraryBytes":0,"copiedDllCount":0,"skippedDebugDllCount":0,"missingRequiredFiles":[],"pathLeakFiles":[],"debugDynamicLibraries":[]}' | Set-Content -LiteralPath (Join-Path $fakePackage "Config\package_validation.json") -Encoding UTF8
"profile=Development" | Set-Content -LiteralPath (Join-Path $fakePackage "Config\runtime.cfg") -Encoding UTF8

$bundleRoot = Join-Path $WorkRoot "Bundle"
& (Join-Path $PSScriptRoot "collect-diagnostics.ps1") `
    -ProjectPath (Join-Path $repo "Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj") `
    -PackageRoot $fakePackage `
    -BundleRoot $bundleRoot `
    -Label "diagnostics-smoke" `
    -Notes "Diagnostics smoke only." | Out-Host

$manifestPath = Join-Path $bundleRoot "diagnostic-bundle.json"
if (-not (Test-Path -LiteralPath $manifestPath -PathType Leaf)) {
    throw "Diagnostic bundle manifest was not written."
}

$manifest = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
if ($manifest.format -ne "MiniEngineDiagnosticBundle") {
    throw "Unexpected diagnostic bundle format: $($manifest.format)"
}
foreach ($relativePath in @(
    "Package\Logs\runtime.log",
    "Package\Logs\runtime_metrics.json",
    "Package\Logs\diagnostic_events.jsonl",
    "Package\Logs\package_report.txt",
    "Package\Logs\package_summary.md",
    "Package\Config\package_validation.json",
    "Package\Config\runtime_manifest.json"
)) {
    if (-not (Test-Path -LiteralPath (Join-Path $bundleRoot $relativePath) -PathType Leaf)) {
        throw "Diagnostic smoke missing copied file: $relativePath"
    }
}

$smokeReport = [ordered]@{
    format = "MiniEngineDiagnosticSmoke"
    version = 1
    generatedAt = (Get-Date).ToString("s")
    bundleRoot = $bundleRoot
    manifestPath = $manifestPath
    passed = $true
}
$smokePath = Join-Path $WorkRoot "diagnostics-smoke.json"
$smokeReport | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $smokePath -Encoding UTF8

Write-Host "Diagnostics smoke passed: $smokePath"
