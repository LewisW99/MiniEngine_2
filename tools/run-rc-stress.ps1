param(
    [ValidateSet("Debug", "Release")][string]$Configuration = "Release",
    [ValidateSet("bounded", "certification")][string]$Mode = "bounded",
    [ValidateRange(1, 1000)][int]$Cycles = 10,
    [ValidateRange(0.01, 24.0)][double]$DurationHours = 0.05,
    [string]$ReportPath = "Build\Reports\rc-stress.json"
)

$ErrorActionPreference = "Stop"
$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
$tests = Join-Path $repo "x64\$Configuration\Tests.exe"
if (-not (Test-Path -LiteralPath $tests -PathType Leaf)) { throw "Tests.exe is missing: $tests" }
if ($Mode -eq "certification" -and ($Cycles -lt 100 -or $DurationHours -lt 8.0)) {
    throw "Certification mode requires at least 100 cycles and eight hours."
}

$deadline = (Get-Date).AddHours($DurationHours)
$suiteNames = @("Jobs", "Assets", "Runtime Gameplay Hardening", "Renderer Foundation")
$results = New-Object System.Collections.Generic.List[object]
$quote = [char]34
for ($cycle = 1; $cycle -le $Cycles -and (Get-Date) -lt $deadline; ++$cycle) {
    foreach ($suite in $suiteNames) {
        $started = Get-Date
        $arguments = @("--suite", ($quote + $suite + $quote))
        $process = Start-Process -FilePath $tests -ArgumentList $arguments -WindowStyle Hidden -Wait -PassThru
        $exitCode = $process.ExitCode
        $results.Add([pscustomobject]@{
            cycle = $cycle
            suite = $suite
            passed = $exitCode -eq 0
            exitCode = $exitCode
            durationMilliseconds = [Math]::Round(((Get-Date) - $started).TotalMilliseconds, 3)
        })
        if ($exitCode -ne 0) { break }
    }
    if (@($results | Where-Object { -not $_.passed }).Count -gt 0) { break }
}
$completedCycles = if ($results.Count -eq 0) { 0 } else { ($results | Measure-Object cycle -Maximum).Maximum }
$passed = @($results | Where-Object { -not $_.passed }).Count -eq 0 -and $completedCycles -gt 0
$reportFile = if ([IO.Path]::IsPathRooted($ReportPath)) { $ReportPath } else { Join-Path $repo $ReportPath }
$report = [ordered]@{
    format = "MiniEngineRcStress"
    version = 1
    generatedAtUtc = (Get-Date).ToUniversalTime().ToString("o")
    configuration = $Configuration
    mode = $Mode
    requestedCycles = $Cycles
    completedCycles = $completedCycles
    requestedDurationHours = $DurationHours
    passed = $passed
    results = @($results.GetEnumerator())
    coverage = @("job shutdown races", "import/cook cancellation", "world lifecycle", "render device resize/restore contracts")
    externalEvidence = if ($Mode -eq "certification") { "operator must preserve this report plus machine/GPU telemetry" } else { "eight-hour/100-cycle certification still required" }
}
New-Item -ItemType Directory -Path (Split-Path -Parent $reportFile) -Force | Out-Null
$report | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $reportFile -Encoding utf8
if (-not $passed) { throw "RC stress gate failed. See $reportFile" }
Write-Host "RC stress gate passed: $reportFile"
