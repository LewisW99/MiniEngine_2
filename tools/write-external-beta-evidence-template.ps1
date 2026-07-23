param(
    [string]$EvidencePath
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($EvidencePath)) {
    $EvidencePath = Join-Path $repo "Build\Reports\external-beta-evidence.json"
}

$testerTemplate = {
    param([int]$Index)
    return [ordered]@{
        id = "tester_$Index"
        tester = ""
        machine = ""
        windowsVersion = ""
        gpu = ""
        gpuDriver = ""
        visualCppRedistributable = ""
        checks = [ordered]@{
            editorLaunch = $false
            samplePlay = $false
            developmentPackage = $false
            packagedRuntimeLaunch = $false
            runtimeLogsMetrics = $false
            noBlockingIssues = $false
        }
        diagnosticsBundle = ""
        runtimeMetrics = ""
        notes = ""
        blockers = @()
    }
}

$evidence = [ordered]@{
    format = "MiniEngineExternalBetaEvidence"
    version = 1
    generatedAtUtc = (Get-Date).ToUniversalTime().ToString("o")
    minimumTesterCount = 3
    testers = @(
        (& $testerTemplate 1),
        (& $testerTemplate 2),
        (& $testerTemplate 3)
    )
}

New-Item -ItemType Directory -Path (Split-Path -Parent $EvidencePath) -Force | Out-Null
$evidence | ConvertTo-Json -Depth 10 | Set-Content -LiteralPath $EvidencePath -Encoding UTF8

Write-Host "External beta evidence template written: $EvidencePath"
