param(
    [string]$WorkRoot
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
$reportsRoot = Join-Path $repo "Build\Reports"
if ([string]::IsNullOrWhiteSpace($WorkRoot)) {
    $WorkRoot = Join-Path $reportsRoot "onboarding-template-smoke"
}

function Assert-PathInside {
    param([string]$Path, [string]$Root)
    $pathFull = [System.IO.Path]::GetFullPath($Path)
    $rootFull = [System.IO.Path]::GetFullPath($Root)
    if (-not $pathFull.StartsWith($rootFull, [System.StringComparison]::OrdinalIgnoreCase)) {
        throw "Refusing to use path outside expected root. Path: $pathFull Root: $rootFull"
    }
}

Assert-PathInside $WorkRoot $reportsRoot
if (Test-Path -LiteralPath $WorkRoot) {
    Remove-Item -LiteralPath $WorkRoot -Recurse -Force
}
New-Item -ItemType Directory -Path $WorkRoot -Force | Out-Null

foreach ($doc in @(
    "docs\ONBOARDING_FLOW.md",
    "docs\FIRST_GAME_TUTORIAL.md",
    "docs\REACTIVE_ONBOARDING.md",
    "docs\TEMPLATE_AUTHORING.md",
    "docs\TROUBLESHOOTING.md",
    "docs\TROUBLESHOOTING_SCRIPT_ERRORS.md"
)) {
    if (-not (Test-Path -LiteralPath (Join-Path $repo $doc) -PathType Leaf)) {
        throw "Missing onboarding doc: $doc"
    }
}

$validationReport = Join-Path $WorkRoot "project-template-validation.json"
& (Join-Path $PSScriptRoot "validate-project-templates.ps1") -ReportPath $validationReport

$guided = Get-Content -LiteralPath (Join-Path $repo "Samples\Templates\GuidedFirstGame\template.json") -Raw | ConvertFrom-Json
if (-not [bool]$guided.onboarding.enabledByDefault) {
    throw "Guided First Game should start with onboarding enabled."
}
if (@($guided.onboarding.checklist).Count -lt 5) {
    throw "Guided First Game should have at least five checklist items."
}

$projectRoot = Join-Path $WorkRoot "ReactiveProject"
New-Item -ItemType Directory -Path (Join-Path $projectRoot "Scenes") -Force | Out-Null
New-Item -ItemType Directory -Path (Join-Path $projectRoot "Assets\Scripts") -Force | Out-Null
New-Item -ItemType Directory -Path (Join-Path $projectRoot "Config") -Force | Out-Null
"{}" | Set-Content -LiteralPath (Join-Path $projectRoot "Scenes\Main.scene") -Encoding UTF8
Get-Content -LiteralPath (Join-Path $repo "Samples\Templates\Lua\PlayerController.lua") -Raw |
    Set-Content -LiteralPath (Join-Path $projectRoot "Assets\Scripts\PlayerController.lua") -Encoding UTF8

$projectFile = Join-Path $projectRoot "ReactiveProject.meproj"
[ordered]@{
    format = "MiniEngineProject"
    version = 1
    name = "ReactiveProject"
    engine = "MiniEngine"
    engineVersion = "smoke"
    assetDir = "Assets"
    sceneDir = "Scenes"
    activeScene = "Scenes/Main.scene"
    startupScene = "Scenes/Main.scene"
    configDir = "Config"
    buildOutputDir = "PackagedBuild"
    runtimeId = "ReactiveProject"
    template = [ordered]@{
        id = "guided-first-game"
        onboardingEnabled = $true
        onboardingState = "Config/onboarding.json"
    }
} | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $projectFile -Encoding UTF8

$statusPath = Join-Path $WorkRoot "onboarding-status.json"
& (Join-Path $PSScriptRoot "write-onboarding-status.ps1") -ProjectPath $projectFile -ReportPath $statusPath
$status = Get-Content -LiteralPath $statusPath -Raw | ConvertFrom-Json
if ($status.format -ne "MiniEngineOnboardingStatus") {
    throw "Unexpected onboarding status report format."
}
if ([int]$status.totalCount -lt 5) {
    throw "Onboarding status should report the guided checklist."
}
if ($null -eq $status.nextStep) {
    throw "Onboarding status should report a next step for the disposable project."
}

[ordered]@{
    format = "MiniEngineOnboardingTemplateSmoke"
    version = 1
    validationReport = $validationReport
    statusReport = $statusPath
    guidedChecklistCount = @($guided.onboarding.checklist).Count
    statusPercentComplete = $status.percentComplete
    nextStep = $status.nextStep.id
    passed = $true
} | ConvertTo-Json -Depth 12 | Set-Content -LiteralPath (Join-Path $WorkRoot "onboarding-template-smoke.json") -Encoding UTF8

Write-Host "Onboarding template smoke passed: $WorkRoot"
