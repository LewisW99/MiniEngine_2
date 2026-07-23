param(
    [switch]$Clean,
    [string]$Configuration = "Debug"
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
    throw "MSBuild for Visual Studio 2026 was not found."
}

if ($Clean) {
    Get-Process MSBuild,CL,link,mspdbsrv,Demo -ErrorAction SilentlyContinue |
        Stop-Process -Force -ErrorAction SilentlyContinue

    $targets = @(
        "Build\Intermediate\Demo",
        "Build\Intermediate\Engine",
        "Build\Intermediate\lua",
        "x64\$Configuration",
        "Engine\x64\$Configuration",
        "Engine\Engine\x64\$Configuration",
        "Demo\x64\$Configuration",
        "Demo\Demo\x64\$Configuration",
        "Engine\ThirdParty\lua\lua\x64\$Configuration",
        "Engine\ThirdParty\lua\lua\lua\x64\$Configuration"
    )

    foreach ($target in $targets) {
        $resolved = [System.IO.Path]::GetFullPath((Join-Path $repo $target))
        if ($resolved.StartsWith($repo, [System.StringComparison]::OrdinalIgnoreCase) -and (Test-Path -LiteralPath $resolved)) {
            Remove-Item -LiteralPath $resolved -Recurse -Force
        }
    }
}

$buildPath = Join-Path $repo "Demo\Demo.vcxproj"
& $msbuild $buildPath /p:Configuration=$Configuration /p:Platform=x64 /m /nodeReuse:false /v:minimal
if ($LASTEXITCODE -ne 0) {
    exit $LASTEXITCODE
}

Write-Host "Editor build passed: $Configuration|x64"
