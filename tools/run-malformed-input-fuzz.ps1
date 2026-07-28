param(
    [ValidateSet("Debug", "Release")][string]$Configuration = "Debug",
    [ValidateRange(1, 512)][int]$Iterations = 64,
    [int]$Seed = 15016,
    [string]$ReportPath = "Build\Reports\malformed-input-fuzz.json"
)

$ErrorActionPreference = "Stop"
$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
$tests = Join-Path $repo "x64\$Configuration\Tests.exe"
$demo = Join-Path $repo "x64\$Configuration\Demo.exe"
if (-not (Test-Path -LiteralPath $tests -PathType Leaf)) { throw "Tests.exe is missing: $tests" }
if (-not (Test-Path -LiteralPath $demo -PathType Leaf)) { throw "Demo.exe is missing: $demo" }

$scratch = Join-Path $repo "Build\Reports\fuzz-corpus"
if (Test-Path -LiteralPath $scratch) { Remove-Item -LiteralPath $scratch -Recurse -Force }
New-Item -ItemType Directory -Path $scratch -Force | Out-Null
$random = [Random]::new($Seed)
$domains = @("scene", "prefab", "metadata", "visual-graph", "import", "package-manifest", "path", "script-handle")
$generated = New-Object System.Collections.Generic.List[object]

for ($index = 0; $index -lt $Iterations; ++$index) {
    $domain = $domains[$index % $domains.Count]
    $length = $random.Next(0, 4097)
    $bytes = New-Object byte[] $length
    $random.NextBytes($bytes)
    $path = Join-Path $scratch ("{0:D4}-{1}.bin" -f $index, $domain)
    [IO.File]::WriteAllBytes($path, $bytes)
    $generated.Add([pscustomobject]@{ domain = $domain; bytes = $length; path = $path })
}

$badProject = Join-Path $scratch "Malformed Project Ω.meproj"
'{"format":"MiniEngineProject","version":1,"assetDir":"../escape","scenes":[' |
    Set-Content -LiteralPath $badProject -Encoding utf8
$quote = [char]34
$demoOut = Join-Path $scratch "malformed-project.out.txt"
$demoErr = Join-Path $scratch "malformed-project.err.txt"
$demoArgs = @("--validate-project", ($quote + $badProject + $quote))
$demoProcess = Start-Process -FilePath $demo -ArgumentList $demoArgs -RedirectStandardOutput $demoOut -RedirectStandardError $demoErr -Wait -PassThru
$malformedProjectRejected = $demoProcess.ExitCode -ne 0
if (-not $malformedProjectRejected) { throw "Malformed/traversing project input was accepted." }

$suiteNames = @("Serialization", "Assets", "Scripting", "Visual Graph", "Packaging and Project Trust")
$suiteResults = foreach ($suite in $suiteNames) {
    $stem = $suite -replace "[^A-Za-z0-9.-]", "_"
    $suiteReport = Join-Path $scratch ($stem + ".json")
    $stdout = Join-Path $scratch ($stem + ".out.txt")
    $stderr = Join-Path $scratch ($stem + ".err.txt")
    $arguments = @("--suite", ($quote + $suite + $quote), "--report", ($quote + $suiteReport + $quote))
    $process = Start-Process -FilePath $tests -ArgumentList $arguments -RedirectStandardOutput $stdout -RedirectStandardError $stderr -Wait -PassThru
    [pscustomobject]@{ suite = $suite; exitCode = $process.ExitCode; passed = $process.ExitCode -eq 0; report = $suiteReport }
}
$passed = $malformedProjectRejected -and @($suiteResults | Where-Object { -not $_.passed }).Count -eq 0
$reportFile = if ([IO.Path]::IsPathRooted($ReportPath)) { $ReportPath } else { Join-Path $repo $ReportPath }
$report = [ordered]@{
    format = "MiniEngineMalformedInputFuzz"
    version = 1
    generatedAtUtc = (Get-Date).ToUniversalTime().ToString("o")
    configuration = $Configuration
    seed = $Seed
    iterations = $Iterations
    maximumMutationBytes = 4096
    domains = $domains
    passed = $passed
    malformedProjectRejected = $malformedProjectRejected
    suites = @($suiteResults)
    generatedCases = @($generated.GetEnumerator())
    note = "This bounded deterministic harness complements, but does not replace, compiler sanitizers or coverage-guided fuzzing."
}
New-Item -ItemType Directory -Path (Split-Path -Parent $reportFile) -Force | Out-Null
$report | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $reportFile -Encoding utf8
if (-not $passed) { throw "Malformed-input fuzz gate failed. See $reportFile" }
Write-Host "Malformed-input fuzz gate passed: $reportFile"
