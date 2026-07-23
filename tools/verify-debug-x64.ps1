param(
    [switch]$Clean,
    [switch]$SkipTests,
    [switch]$DemoOnly
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
$msbuildCandidates = @(
    "C:\Program Files\Microsoft Visual Studio\18\Community\MSBuild\Current\Bin\amd64\MSBuild.exe",
    "C:\Program Files\Microsoft Visual Studio\18\Professional\MSBuild\Current\Bin\amd64\MSBuild.exe",
    "C:\Program Files\Microsoft Visual Studio\18\Enterprise\MSBuild\Current\Bin\amd64\MSBuild.exe"
)

$msbuild = $msbuildCandidates | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $msbuild) {
    throw "MSBuild for Visual Studio 2026 was not found. Install VS 2026 or update tools/verify-debug-x64.ps1."
}

if ($Clean) {
    Get-Process MSBuild,CL,link,mspdbsrv,Tests,Demo -ErrorAction SilentlyContinue |
        Stop-Process -Force -ErrorAction SilentlyContinue

    $targets = @(
        "Build\Intermediate",
        "x64\Debug",
        "Engine\x64\Debug",
        "Engine\Engine\x64\Debug",
        "Demo\x64\Debug",
        "Demo\Demo\x64\Debug",
        "Tests\x64\Debug",
        "Engine\ThirdParty\lua\lua\x64\Debug",
        "Engine\ThirdParty\lua\lua\lua\x64\Debug"
    )

    foreach ($target in $targets) {
        $resolved = [System.IO.Path]::GetFullPath((Join-Path $repo $target))
        if ($resolved.StartsWith($repo, [System.StringComparison]::OrdinalIgnoreCase) -and (Test-Path $resolved)) {
            Remove-Item -LiteralPath $resolved -Recurse -Force
        }
    }
}

$buildPath = if ($DemoOnly) {
    Join-Path $repo "Demo\Demo.vcxproj"
} else {
    Join-Path $repo "MiniEngine.sln"
}

$parallelArg = if ($DemoOnly) { "/m" } else { "/m:1" }
& $msbuild $buildPath /p:Configuration=Debug /p:Platform=x64 $parallelArg /nodeReuse:false /v:minimal
if ($LASTEXITCODE -ne 0) {
    exit $LASTEXITCODE
}

if (-not $SkipTests -and -not $DemoOnly) {
    $tests = Join-Path $repo "x64\Debug\Tests.exe"
    if (-not (Test-Path $tests)) {
        throw "Tests.exe was not produced at $tests"
    }

    & (Join-Path $PSScriptRoot "run-regression-suite.ps1") -SkipBuild -Profile full
    if ($LASTEXITCODE -ne 0) {
        exit $LASTEXITCODE
    }
}
