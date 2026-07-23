param(
    [string]$WorkRoot
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($WorkRoot)) {
    $WorkRoot = Join-Path $repo "Build\Reports\external-beta-smoke"
}

New-Item -ItemType Directory -Path $WorkRoot -Force | Out-Null

$templatePath = Join-Path $WorkRoot "external-beta-evidence-template.json"
& (Join-Path $PSScriptRoot "write-external-beta-evidence-template.ps1") -EvidencePath $templatePath

$completeEvidencePath = Join-Path $WorkRoot "external-beta-evidence-complete.json"
$testers = @()
for ($i = 1; $i -le 3; $i++) {
    $testers += [ordered]@{
        id = "smoke_tester_$i"
        tester = "Smoke Tester $i"
        machine = "Windows smoke machine $i"
        windowsVersion = "Windows 11 smoke"
        gpu = "Smoke GPU"
        gpuDriver = "Smoke Driver"
        visualCppRedistributable = "Installed"
        checks = [ordered]@{
            editorLaunch = $true
            samplePlay = $true
            developmentPackage = $true
            packagedRuntimeLaunch = $true
            runtimeLogsMetrics = $true
            noBlockingIssues = $true
        }
        diagnosticsBundle = ""
        runtimeMetrics = "Logs/runtime_metrics.json"
        notes = "Disposable smoke evidence."
        blockers = @()
    }
}

$completeEvidence = [ordered]@{
    format = "MiniEngineExternalBetaEvidence"
    version = 1
    generatedAtUtc = (Get-Date).ToUniversalTime().ToString("o")
    minimumTesterCount = 3
    testers = $testers
}
$completeEvidence | ConvertTo-Json -Depth 10 | Set-Content -LiteralPath $completeEvidencePath -Encoding UTF8

$inspectionPath = Join-Path $WorkRoot "external-beta-evidence-inspection.json"
& (Join-Path $PSScriptRoot "inspect-external-beta-evidence.ps1") `
    -EvidencePath $completeEvidencePath `
    -ReportPath $inspectionPath `
    -RequireComplete

$packRoot = Join-Path $WorkRoot "beta-evidence-pack"
& (Join-Path $PSScriptRoot "write-beta-evidence-pack.ps1") `
    -ExternalEvidencePath $completeEvidencePath `
    -OutputRoot $packRoot

$inspection = Get-Content -LiteralPath $inspectionPath -Raw | ConvertFrom-Json
if ($inspection.format -ne "MiniEngineExternalBetaEvidenceInspection") {
    throw "Unexpected external evidence inspection format."
}
if ($inspection.complete -ne $true) {
    throw "External beta smoke evidence was not complete."
}

$manifestPath = Join-Path $packRoot "beta-evidence-pack-manifest.json"
if (-not (Test-Path -LiteralPath $manifestPath -PathType Leaf)) {
    throw "Beta evidence pack manifest was not written."
}

$reportPath = Join-Path $WorkRoot "external-beta-smoke.json"
$report = [ordered]@{
    format = "MiniEngineExternalBetaSmoke"
    version = 1
    generatedAtUtc = (Get-Date).ToUniversalTime().ToString("o")
    templatePath = $templatePath
    completeEvidencePath = $completeEvidencePath
    inspectionPath = $inspectionPath
    packManifestPath = $manifestPath
    status = "passed"
}
$report | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $reportPath -Encoding UTF8

Write-Host "External beta smoke passed: $reportPath"
