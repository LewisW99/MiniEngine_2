param(
    [string]$ProjectPath,
    [string]$TemplateRoot,
    [string]$TemplateId,
    [string]$ReportPath,
    [string]$MarkdownPath
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($TemplateRoot)) {
    $TemplateRoot = Join-Path $repo "Samples\Templates"
}

function Read-JsonFile {
    param([string]$Path)
    try {
        return Get-Content -LiteralPath $Path -Raw | ConvertFrom-Json
    } catch {
        throw "Invalid JSON in '$Path': $($_.Exception.Message)"
    }
}

function Get-PropertyValue {
    param($Object, [string]$Name, $Fallback = $null)
    if ($null -ne $Object -and $null -ne $Object.PSObject.Properties[$Name]) {
        return $Object.PSObject.Properties[$Name].Value
    }
    return $Fallback
}

function Resolve-ProjectFile {
    param([string]$Path)
    if ([string]::IsNullOrWhiteSpace($Path)) {
        throw "ProjectPath is required."
    }

    if (Test-Path -LiteralPath $Path -PathType Leaf) {
        return (Resolve-Path -LiteralPath $Path).Path
    }

    if (Test-Path -LiteralPath $Path -PathType Container) {
        $projectFiles = @(Get-ChildItem -LiteralPath $Path -Filter *.meproj -File)
        if ($projectFiles.Count -eq 1) {
            return $projectFiles[0].FullName
        }
        throw "Expected exactly one .meproj under '$Path', found $($projectFiles.Count)."
    }

    throw "ProjectPath does not exist: $Path"
}

function Find-TemplateFile {
    param([string]$Root, [string]$Id)
    $files = @(Get-ChildItem -LiteralPath $Root -Recurse -Filter template.json -File -ErrorAction SilentlyContinue)
    foreach ($file in $files) {
        $template = Read-JsonFile $file.FullName
        if ([string](Get-PropertyValue $template "id" "") -eq $Id) {
            return $file.FullName
        }
    }
    return $null
}

function Test-StepCompleted {
    param(
        [string]$ProjectRoot,
        $Step,
        $StateById
    )

    $id = [string](Get-PropertyValue $Step "id" "")
    if ($StateById.ContainsKey($id) -and [bool](Get-PropertyValue $StateById[$id] "completed" $false)) {
        return $true
    }

    $target = [string](Get-PropertyValue $Step "targetPath" "")
    if ([string]::IsNullOrWhiteSpace($target)) {
        return $false
    }

    $targetPath = Join-Path $ProjectRoot $target
    return Test-Path -LiteralPath $targetPath
}

$projectFile = Resolve-ProjectFile $ProjectPath
$projectRoot = Split-Path -Parent $projectFile
$project = Read-JsonFile $projectFile

if ([string]::IsNullOrWhiteSpace($TemplateId)) {
    $templateEntry = Get-PropertyValue $project "template" $null
    $TemplateId = [string](Get-PropertyValue $templateEntry "id" "guided-first-game")
}

$templateFile = Find-TemplateFile $TemplateRoot $TemplateId
if ($null -eq $templateFile) {
    throw "Could not find template '$TemplateId' under '$TemplateRoot'."
}

$template = Read-JsonFile $templateFile
$onboardingStatePath = Join-Path $projectRoot "Config\onboarding.json"
$state = $null
$stateById = @{}
if (Test-Path -LiteralPath $onboardingStatePath -PathType Leaf) {
    $state = Read-JsonFile $onboardingStatePath
    foreach ($item in @(Get-PropertyValue $state "checklist" @())) {
        $id = [string](Get-PropertyValue $item "id" "")
        if (-not [string]::IsNullOrWhiteSpace($id)) {
            $stateById[$id] = $item
        }
    }
}

$steps = New-Object System.Collections.Generic.List[object]
$completedCount = 0
$nextStep = $null
foreach ($step in @(Get-PropertyValue (Get-PropertyValue $template "onboarding" $null) "checklist" @())) {
    $completed = Test-StepCompleted $projectRoot $step $stateById
    if ($completed) {
        $completedCount += 1
    } elseif ($null -eq $nextStep) {
        $nextStep = $step
    }

    $targetPath = [string](Get-PropertyValue $step "targetPath" "")
    $steps.Add([pscustomobject][ordered]@{
        id = [string](Get-PropertyValue $step "id" "")
        title = [string](Get-PropertyValue $step "title" "")
        howTo = [string](Get-PropertyValue $step "howTo" "")
        targetPath = $targetPath
        targetExists = if ([string]::IsNullOrWhiteSpace($targetPath)) { $false } else { Test-Path -LiteralPath (Join-Path $projectRoot $targetPath) }
        successSignal = [string](Get-PropertyValue $step "successSignal" "")
        docs = [string](Get-PropertyValue $step "docs" "")
        troubleshooting = [string](Get-PropertyValue $step "troubleshooting" "")
        completed = $completed
    })
}

$totalCount = $steps.Count
$percentComplete = if ($totalCount -eq 0) { 100 } else { [math]::Round(($completedCount / $totalCount) * 100, 1) }
$nextStepReport = if ($null -eq $nextStep) {
    $null
} else {
    [ordered]@{
        id = [string](Get-PropertyValue $nextStep "id" "")
        title = [string](Get-PropertyValue $nextStep "title" "")
        howTo = [string](Get-PropertyValue $nextStep "howTo" "")
        docs = [string](Get-PropertyValue $nextStep "docs" "")
        troubleshooting = [string](Get-PropertyValue $nextStep "troubleshooting" "")
    }
}

if ([string]::IsNullOrWhiteSpace($ReportPath)) {
    $ReportPath = Join-Path $projectRoot "Build\Reports\onboarding-status.json"
}
if ([string]::IsNullOrWhiteSpace($MarkdownPath)) {
    $MarkdownPath = [System.IO.Path]::ChangeExtension($ReportPath, ".md")
}

$report = [ordered]@{
    format = "MiniEngineOnboardingStatus"
    version = 1
    generatedAtUtc = (Get-Date).ToUniversalTime().ToString("o")
    project = [ordered]@{
        name = [string](Get-PropertyValue $project "name" (Split-Path -Leaf $projectRoot))
        path = $projectFile
        root = $projectRoot
    }
    template = [ordered]@{
        id = [string](Get-PropertyValue $template "id" "")
        name = [string](Get-PropertyValue $template "name" "")
        category = [string](Get-PropertyValue $template "category" "")
        difficulty = [string](Get-PropertyValue $template "difficulty" "")
        estimatedMinutes = [int](Get-PropertyValue $template "estimatedMinutes" 0)
    }
    onboardingStatePath = if (Test-Path -LiteralPath $onboardingStatePath -PathType Leaf) { $onboardingStatePath } else { "" }
    enabled = [bool](Get-PropertyValue (Get-PropertyValue $template "onboarding" $null) "enabledByDefault" $false)
    completedCount = $completedCount
    totalCount = $totalCount
    percentComplete = $percentComplete
    nextStep = $nextStepReport
    steps = @($steps.ToArray())
}

New-Item -ItemType Directory -Path (Split-Path -Parent $ReportPath) -Force | Out-Null
$report | ConvertTo-Json -Depth 12 | Set-Content -LiteralPath $ReportPath -Encoding UTF8

$lines = New-Object System.Collections.Generic.List[string]
$lines.Add("# Onboarding Status")
$lines.Add("")
$lines.Add("Project: $($report.project.name)")
$lines.Add("Template: $($report.template.name) ($($report.template.id))")
$lines.Add("Progress: $completedCount / $totalCount ($percentComplete%)")
$lines.Add("")
if ($null -ne $nextStepReport) {
    $lines.Add("## Next Step")
    $lines.Add("")
    $lines.Add("**$($nextStepReport.title)**")
    $lines.Add("")
    $lines.Add($nextStepReport.howTo)
    $lines.Add("")
    $lines.Add(("- Docs: {0}" -f $nextStepReport.docs))
    $lines.Add(("- Troubleshooting: {0}" -f $nextStepReport.troubleshooting))
} else {
    $lines.Add("## Next Step")
    $lines.Add("")
    $lines.Add("The template checklist is complete. Package a build and capture beta evidence next.")
}
$lines.Add("")
$lines.Add("## Checklist")
$lines.Add("")
foreach ($step in $steps) {
    $mark = if ($step.completed) { "x" } else { " " }
    $lines.Add("- [$mark] $($step.title) - $($step.howTo)")
}

$lines | Set-Content -LiteralPath $MarkdownPath -Encoding UTF8

Write-Host "Onboarding status written: $ReportPath"
