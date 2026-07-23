param(
    [switch]$SkipBuild,
    [switch]$Clean,
    [string[]]$Suite,
    [ValidateSet("smoke", "core", "full")]
    [string]$Profile = "full",
    [string]$ReportPath,
    [switch]$ListSuites,
    [switch]$Combined,
    [int]$SuiteTimeoutSeconds = 120,
    [int]$SlowSuiteThresholdSeconds = 30,
    [switch]$FailOnSlow
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($ReportPath)) {
    $ReportPath = Join-Path $repo "Build\Reports\regression-suite.json"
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

function Invoke-Build {
    if ($SkipBuild) {
        return
    }

    $target = if ($Clean) { "Rebuild" } else { "Build" }
    & $msbuild (Join-Path $repo "Tests\Tests.vcxproj") /t:$target /p:Configuration=Debug /p:Platform=x64 /m /nodeReuse:false /v:minimal
    if ($LASTEXITCODE -ne 0) {
        exit $LASTEXITCODE
    }
}

function Get-TestsExe {
    $tests = Join-Path $repo "x64\Debug\Tests.exe"
    if (-not (Test-Path -LiteralPath $tests -PathType Leaf)) {
        throw "Tests.exe is missing: $tests"
    }
    return $tests
}

function Get-SuiteList {
    param([string]$TestsExe)

    $names = & $TestsExe --list-suites
    if ($LASTEXITCODE -ne 0) {
        throw "Failed to list regression suites."
    }
    return @($names | Where-Object { -not [string]::IsNullOrWhiteSpace($_) })
}

function Select-Suites {
    param([string[]]$AllSuites)

    if ($Suite.Count -gt 0) {
        return @($Suite)
    }

    if ($Profile -eq "smoke") {
        return @("ECS", "Project Context", "Machine Tuning")
    }

    if ($Profile -eq "core") {
        return @("ECS", "Serialization", "Jobs", "Project Context", "Assets", "Scripting", "Templates", "Machine Tuning")
    }

    return @($AllSuites)
}

function Test-SuiteNames {
    param([string[]]$SelectedSuites, [string[]]$AllSuites)

    foreach ($name in $SelectedSuites) {
        if ($AllSuites -notcontains $name) {
            throw "Unknown regression suite '$name'. Known suites: $($AllSuites -join ', ')"
        }
    }
}

function New-RegressionReportRoot {
    param([string]$Path)

    $reportRoot = Split-Path -Parent $Path
    if ([string]::IsNullOrWhiteSpace($reportRoot)) {
        $reportRoot = Join-Path $repo "Build\Reports"
    }
    New-Item -ItemType Directory -Path $reportRoot -Force | Out-Null
    return $reportRoot
}

function ConvertTo-SafeFileStem {
    param([string]$Value)
    return ($Value -replace '[^A-Za-z0-9_.-]', '_')
}

function ConvertTo-ProcessArgument {
    param([string]$Value)

    if ($Value -notmatch '[\s"]') {
        return $Value
    }

    return '"' + ($Value -replace '"', '\"') + '"'
}

function Invoke-TestProcess {
    param(
        [string]$TestsExe,
        [string[]]$Arguments,
        [string]$StdOutPath,
        [string]$StdErrPath,
        [int]$TimeoutSeconds
    )

    $start = Get-Date
    $processArguments = @($Arguments | ForEach-Object { ConvertTo-ProcessArgument $_ })
    $process = Start-Process -FilePath $TestsExe `
        -ArgumentList $processArguments `
        -WorkingDirectory $repo `
        -RedirectStandardOutput $StdOutPath `
        -RedirectStandardError $StdErrPath `
        -WindowStyle Hidden `
        -PassThru

    $completed = $process.WaitForExit([Math]::Max(1, $TimeoutSeconds) * 1000)
    if (-not $completed) {
        Stop-Process -Id $process.Id -Force -ErrorAction SilentlyContinue
    }

    $end = Get-Date
    return [pscustomobject]@{
        ExitCode = if ($completed) { $process.ExitCode } else { -1 }
        TimedOut = -not $completed
        DurationMilliseconds = [Math]::Round(($end - $start).TotalMilliseconds, 3)
    }
}

function Read-ChildReport {
    param([string]$Path)

    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) {
        return $null
    }

    try {
        return Get-Content -LiteralPath $Path -Raw | ConvertFrom-Json
    } catch {
        return $null
    }
}

function New-SuiteResult {
    param(
        [string]$Name,
        $ProcessResult,
        [string]$ChildReportPath,
        [string]$StdOutPath,
        [string]$StdErrPath
    )

    $childReport = Read-ChildReport $ChildReportPath
    $duration = $ProcessResult.DurationMilliseconds
    $message = ""
    if ($null -ne $childReport -and $childReport.suites.Count -gt 0) {
        $executedSuite = @($childReport.suites | Where-Object { -not $_.skipped }) | Select-Object -First 1
        if ($null -ne $executedSuite) {
            $duration = [double]$executedSuite.durationMilliseconds
            $message = [string]$executedSuite.message
        }
    }

    $slow = $duration -gt ([Math]::Max(1, $SlowSuiteThresholdSeconds) * 1000)
    $passed = $ProcessResult.ExitCode -eq 0 -and -not $ProcessResult.TimedOut
    if ($FailOnSlow -and $slow) {
        $passed = $false
        if ([string]::IsNullOrWhiteSpace($message)) {
            $message = "Suite exceeded slow threshold of $SlowSuiteThresholdSeconds second(s)."
        }
    }
    if ($ProcessResult.TimedOut) {
        $message = "Suite timed out after $SuiteTimeoutSeconds second(s)."
    }

    return [pscustomobject]@{
        name = $Name
        passed = $passed
        skipped = $false
        timedOut = [bool]$ProcessResult.TimedOut
        slow = [bool]$slow
        exitCode = [int]$ProcessResult.ExitCode
        durationMilliseconds = $duration
        message = $message
        reportPath = $ChildReportPath
        stdoutPath = $StdOutPath
        stderrPath = $StdErrPath
    }
}

function Write-AggregateReport {
    param(
        [string]$Path,
        [string]$Mode,
        [string[]]$SelectedSuites,
        [object[]]$SuiteResults
    )

    $passed = -not (@($SuiteResults | Where-Object { -not $_.passed }).Count -gt 0)
    $slowCount = @($SuiteResults | Where-Object { $_.slow }).Count
    $timedOutCount = @($SuiteResults | Where-Object { $_.timedOut }).Count
    $duration = 0.0
    foreach ($result in $SuiteResults) {
        $duration += [double]$result.durationMilliseconds
    }

    $report = [ordered]@{
        format = "MiniEngineRegressionAggregate"
        version = 1
        mode = $Mode
        profile = $Profile
        passed = $passed
        failOnSlow = [bool]$FailOnSlow
        suiteTimeoutSeconds = $SuiteTimeoutSeconds
        slowSuiteThresholdSeconds = $SlowSuiteThresholdSeconds
        executed = $SuiteResults.Count
        skipped = 0
        slow = $slowCount
        timedOut = $timedOutCount
        durationMilliseconds = [Math]::Round($duration, 3)
        selectedSuites = $SelectedSuites
        suites = $SuiteResults
    }

    $report | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $Path -Encoding UTF8
    return $passed
}

Invoke-Build
$tests = Get-TestsExe
$allSuites = Get-SuiteList $tests

if ($ListSuites) {
    $allSuites
    exit 0
}

$selectedSuites = Select-Suites $allSuites
Test-SuiteNames $selectedSuites $allSuites
$reportRoot = New-RegressionReportRoot $ReportPath

if ($Combined) {
    $combinedArgs = New-Object System.Collections.Generic.List[string]
    foreach ($name in $selectedSuites) {
        $combinedArgs.Add("--suite")
        $combinedArgs.Add($name)
    }
    $combinedArgs.Add("--report")
    $combinedArgs.Add($ReportPath)
    & $tests @combinedArgs
    exit $LASTEXITCODE
}

$results = New-Object System.Collections.Generic.List[object]
foreach ($name in $selectedSuites) {
    $stem = ConvertTo-SafeFileStem $name
    $childReport = Join-Path $reportRoot "regression-$stem.json"
    $stdout = Join-Path $reportRoot "regression-$stem.out.txt"
    $stderr = Join-Path $reportRoot "regression-$stem.err.txt"
    foreach ($path in @($childReport, $stdout, $stderr)) {
        if (Test-Path -LiteralPath $path -PathType Leaf) {
            Remove-Item -LiteralPath $path -Force
        }
    }
    $arguments = @("--suite", $name, "--report", $childReport)
    Write-Host "== Regression suite: $name =="
    $processResult = Invoke-TestProcess $tests $arguments $stdout $stderr $SuiteTimeoutSeconds
    $suiteResult = New-SuiteResult $name $processResult $childReport $stdout $stderr
    $results.Add($suiteResult)

    $status = if ($suiteResult.passed) { "PASS" } else { "FAIL" }
    $flags = @()
    if ($suiteResult.timedOut) { $flags += "timeout" }
    if ($suiteResult.slow) { $flags += "slow" }
    $flagText = if ($flags.Count -gt 0) { " [$($flags -join ', ')]" } else { "" }
    Write-Host "[$status] $name $([Math]::Round($suiteResult.durationMilliseconds, 2)) ms$flagText"
}

$passed = Write-AggregateReport $ReportPath "isolated" $selectedSuites $results.ToArray()
Write-Host "Regression report: $ReportPath"
if (-not $passed) {
    exit 1
}
