param(
    [string]$OutputPath,
    [switch]$Force
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($OutputPath)) {
    $OutputPath = Join-Path $repo "Build\Reports\alpha-manual-qa.json"
}

if ((Test-Path -LiteralPath $OutputPath -PathType Leaf) -and -not $Force) {
    throw "Manual QA file already exists: $OutputPath. Use -Force to replace it."
}

$checks = @(
    @{ id = "editor_launch"; description = "Launch x64/Debug/Demo.exe and reach the editor shell."; passed = $false; notes = ""; checkedAt = "" },
    @{ id = "fresh_project"; description = "Create a fresh project from the startup workflow."; passed = $false; notes = ""; checkedAt = "" },
    @{ id = "sample_open"; description = "Open Samples/RetroPSXVerticalSlice."; passed = $false; notes = ""; checkedAt = "" },
    @{ id = "play_mode"; description = "Enter play mode and verify player, camera, Lua, audio, UI, and Retro PSX profile basics."; passed = $false; notes = ""; checkedAt = "" },
    @{ id = "prototype_package"; description = "Build a playable project package from the editor or package script."; passed = $false; notes = ""; checkedAt = "" },
    @{ id = "packaged_runtime_launch"; description = "Launch packaged Game.exe outside the source tree."; passed = $false; notes = ""; checkedAt = "" },
    @{ id = "runtime_logs_metrics"; description = "Confirm runtime log and runtime_metrics.json are generated."; passed = $false; notes = ""; checkedAt = "" },
    @{ id = "clean_machine_runtime"; description = "Run package/runtime smoke on a clean Windows machine."; passed = $false; notes = ""; checkedAt = "" },
    @{ id = "release_notes_review"; description = "Review known limitations and changelog before tagging."; passed = $false; notes = ""; checkedAt = "" }
)

$report = [ordered]@{
    format = "MiniEngineManualAlphaQA"
    version = 1
    generatedAt = (Get-Date).ToString("s")
    tester = ""
    machine = ""
    build = "Debug|x64"
    notes = ""
    updatedAt = ""
    checks = $checks
}

$root = Split-Path -Parent $OutputPath
if (-not [string]::IsNullOrWhiteSpace($root)) {
    New-Item -ItemType Directory -Path $root -Force | Out-Null
}

$report | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $OutputPath -Encoding UTF8
Write-Host "Manual alpha QA template written: $OutputPath"
