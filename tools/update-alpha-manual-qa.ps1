param(
    [string]$ManualReportPath,
    [Parameter(Mandatory = $true)]
    [string]$CheckId,
    [switch]$Passed,
    [switch]$Failed,
    [string]$Notes,
    [string]$Tester,
    [string]$Machine,
    [string]$Build,
    [switch]$CreateIfMissing
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($ManualReportPath)) {
    $ManualReportPath = Join-Path $repo "Build\Reports\alpha-manual-qa.json"
}

if ($Passed -and $Failed) {
    throw "Use either -Passed or -Failed, not both."
}
if (-not $Passed -and -not $Failed) {
    throw "Specify -Passed or -Failed."
}

$checkTemplates = @(
    @{ id = "editor_launch"; description = "Launch x64/Debug/Demo.exe and reach the editor shell." },
    @{ id = "fresh_project"; description = "Create a fresh project from the startup workflow." },
    @{ id = "sample_open"; description = "Open Samples/RetroPSXVerticalSlice." },
    @{ id = "play_mode"; description = "Enter play mode and verify player, camera, Lua, audio, UI, and Retro PSX profile basics." },
    @{ id = "prototype_package"; description = "Build a playable project package from the editor or package script." },
    @{ id = "packaged_runtime_launch"; description = "Launch packaged Game.exe outside the source tree." },
    @{ id = "runtime_logs_metrics"; description = "Confirm runtime log and runtime_metrics.json are generated." },
    @{ id = "clean_machine_runtime"; description = "Run package/runtime smoke on a clean Windows machine." },
    @{ id = "release_notes_review"; description = "Review known limitations and changelog before tagging." }
)

function New-ManualQAReport {
    $checks = @()
    foreach ($check in $checkTemplates) {
        $checks += [ordered]@{
            id = $check.id
            description = $check.description
            passed = $false
            notes = ""
            checkedAt = ""
        }
    }

    return [ordered]@{
        format = "MiniEngineManualAlphaQA"
        version = 1
        generatedAt = (Get-Date).ToString("s")
        tester = ""
        machine = ""
        build = "Debug|x64"
        notes = ""
        checks = $checks
    }
}

function Set-ObjectProperty {
    param($Object, [string]$Name, $Value)

    if ($null -eq $Object) {
        throw "Cannot set property '$Name' on a null object."
    }

    if ($Object -is [System.Collections.IDictionary]) {
        $Object[$Name] = $Value
        return
    }

    if ($null -ne $Object.PSObject.Properties[$Name]) {
        $Object.PSObject.Properties[$Name].Value = $Value
        return
    }

    $Object | Add-Member -NotePropertyName $Name -NotePropertyValue $Value
}

$knownIds = @($checkTemplates | ForEach-Object { $_.id })
if ($knownIds -notcontains $CheckId) {
    throw "Unknown manual alpha QA check '$CheckId'. Known ids: $($knownIds -join ', ')"
}

if (-not (Test-Path -LiteralPath $ManualReportPath -PathType Leaf)) {
    if (-not $CreateIfMissing) {
        throw "Manual QA evidence is missing: $ManualReportPath. Use -CreateIfMissing to create it."
    }

    $root = Split-Path -Parent $ManualReportPath
    if (-not [string]::IsNullOrWhiteSpace($root)) {
        New-Item -ItemType Directory -Path $root -Force | Out-Null
    }
    $evidence = New-ManualQAReport
} else {
    $evidence = Get-Content -LiteralPath $ManualReportPath -Raw | ConvertFrom-Json
}

if ($evidence.format -ne "MiniEngineManualAlphaQA") {
    throw "Manual QA evidence has unexpected format '$($evidence.format)'."
}

if (-not [string]::IsNullOrWhiteSpace($Tester)) {
    Set-ObjectProperty $evidence "tester" $Tester
}
if (-not [string]::IsNullOrWhiteSpace($Machine)) {
    Set-ObjectProperty $evidence "machine" $Machine
}
if (-not [string]::IsNullOrWhiteSpace($Build)) {
    Set-ObjectProperty $evidence "build" $Build
}

$target = $null
foreach ($check in @($evidence.checks)) {
    if ([string]$check.id -eq $CheckId) {
        $target = $check
        break
    }
}

if ($null -eq $target) {
    throw "Manual QA evidence does not contain check '$CheckId'. Regenerate the template."
}

Set-ObjectProperty $target "passed" ([bool]$Passed)
if ($PSBoundParameters.ContainsKey("Notes")) {
    Set-ObjectProperty $target "notes" $Notes
}
$now = (Get-Date).ToString("s")
Set-ObjectProperty $target "checkedAt" $now
Set-ObjectProperty $evidence "updatedAt" $now

$evidence | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $ManualReportPath -Encoding UTF8

$state = if ($Passed) { "passed" } else { "failed" }
Write-Host "Manual alpha QA check '$CheckId' marked $state in $ManualReportPath"
