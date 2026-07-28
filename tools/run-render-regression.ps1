param(
    [string]$ManifestPath = "Tests\Fixtures\RenderGoldens\manifest.json",
    [string]$ReportPath = "Build\Reports\render-regression.json"
)

$ErrorActionPreference = "Stop"
$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
function Resolve-RepoPath([string]$Path) {
    if ([IO.Path]::IsPathRooted($Path)) { return $Path }
    return Join-Path $repo $Path
}
function Read-P3([string]$Path) {
    $tokens = (Get-Content -LiteralPath $Path | Where-Object { -not $_.TrimStart().StartsWith("#") }) -join " "
    $parts = @($tokens -split '\s+' | Where-Object { $_ -ne "" })
    if ($parts.Count -lt 4 -or $parts[0] -ne "P3") { throw "Only deterministic P3 PPM fixtures are supported: $Path" }
    $width = [int]$parts[1]; $height = [int]$parts[2]; $maximum = [int]$parts[3]
    if ($width -le 0 -or $height -le 0 -or $width * $height -gt 16777216 -or $maximum -ne 255) {
        throw "Unsafe or unsupported PPM dimensions: $Path"
    }
    $samples = @($parts[4..($parts.Count - 1)] | ForEach-Object { [int]$_ })
    if ($samples.Count -ne $width * $height * 3) { throw "PPM sample count mismatch: $Path" }
    return [pscustomobject]@{ Width = $width; Height = $height; Samples = $samples }
}

$manifestFile = Resolve-RepoPath $ManifestPath
$manifest = Get-Content -LiteralPath $manifestFile -Raw | ConvertFrom-Json
if ($manifest.format -ne "MiniEngineRenderRegressionManifest") { throw "Unsupported render-regression manifest." }
$manifestRoot = Split-Path -Parent $manifestFile
$results = foreach ($case in @($manifest.cases)) {
    $goldenPath = Join-Path $manifestRoot ([string]$case.golden)
    $candidatePath = Join-Path $manifestRoot ([string]$case.candidate)
    $golden = Read-P3 $goldenPath
    $candidate = Read-P3 $candidatePath
    $passed = $golden.Width -eq $candidate.Width -and $golden.Height -eq $candidate.Height
    $mismatched = 0
    $absoluteError = 0.0
    if ($passed) {
        $tolerance = [int]$case.channelTolerance
        for ($index = 0; $index -lt $golden.Samples.Count; ++$index) {
            $difference = [Math]::Abs($golden.Samples[$index] - $candidate.Samples[$index])
            $absoluteError += $difference
            if ($difference -gt $tolerance) { ++$mismatched }
        }
        $fraction = $mismatched / [Math]::Max(1.0, [double]$golden.Samples.Count)
        $passed = $fraction -le [double]$case.maximumMismatchFraction
    } else { $fraction = 1.0 }
    [pscustomobject]@{
        name = [string]$case.name
        profile = [string]$case.profile
        passed = $passed
        mismatchedChannels = $mismatched
        mismatchFraction = $fraction
        meanAbsoluteError = $absoluteError / [Math]::Max(1.0, [double]$golden.Samples.Count)
        capabilityFallback = [string]$case.capabilityFallback
    }
}
$passed = @($results | Where-Object { -not $_.passed }).Count -eq 0
$reportFile = Resolve-RepoPath $ReportPath
$report = [ordered]@{
    format = "MiniEngineRenderRegressionResult"
    version = 1
    generatedAtUtc = (Get-Date).ToUniversalTime().ToString("o")
    passed = $passed
    cases = @($results)
    certification = "Checked-in fixtures validate comparison determinism. GPU/vendor/resolution captures remain external release evidence."
}
New-Item -ItemType Directory -Path (Split-Path -Parent $reportFile) -Force | Out-Null
$report | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $reportFile -Encoding utf8
if (-not $passed) { throw "Render regression failed. See $reportFile" }
Write-Host "Render regression passed: $reportFile"
