param(
    [string]$WorkRoot
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
$reportsRoot = Join-Path $repo "Build\Reports"
if ([string]::IsNullOrWhiteSpace($WorkRoot)) {
    $WorkRoot = Join-Path $reportsRoot "roadmap-closeout-smoke"
}

function Assert-PathInside {
    param([string]$Path, [string]$Root)

    $pathFull = [System.IO.Path]::GetFullPath($Path)
    $rootFull = [System.IO.Path]::GetFullPath($Root)
    if (-not $pathFull.StartsWith($rootFull, [System.StringComparison]::OrdinalIgnoreCase)) {
        throw "Refusing to use path outside expected root. Path: $pathFull Root: $rootFull"
    }
}

function Assert-FileContains {
    param([string]$Path, [string]$Text)

    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) {
        throw "Expected smoke output is missing: $Path"
    }

    $content = Get-Content -LiteralPath $Path -Raw
    if ($content -notmatch [regex]::Escape($Text)) {
        throw "Expected '$Text' in smoke output: $Path"
    }
}

Assert-PathInside $WorkRoot $reportsRoot
if (Test-Path -LiteralPath $WorkRoot) {
    Remove-Item -LiteralPath $WorkRoot -Recurse -Force
}
New-Item -ItemType Directory -Path $WorkRoot -Force | Out-Null

$manualChecks = Join-Path $WorkRoot "alpha-manual-checks.json"
$runbook = Join-Path $WorkRoot "alpha-manual-qa-runbook.md"
$roadmapCompletion = Join-Path $WorkRoot "roadmap-completion.json"
$betaJson = Join-Path $WorkRoot "beta-roadmap-input.json"
$betaMarkdown = Join-Path $WorkRoot "beta-roadmap-input.md"

& (Join-Path $PSScriptRoot "write-alpha-qa-runbook.ps1") `
    -ReportPath $manualChecks `
    -OutputPath $runbook | Out-Host

& (Join-Path $PSScriptRoot "audit-roadmap-completion.ps1") `
    -ThroughMilestone 120 `
    -ReportPath $roadmapCompletion | Out-Host

& (Join-Path $PSScriptRoot "write-beta-roadmap-input.ps1") `
    -ReportPath $betaJson `
    -MarkdownPath $betaMarkdown | Out-Host

Assert-FileContains $runbook "MiniEngine Alpha Manual QA Runbook"
Assert-FileContains $roadmapCompletion "MiniEngineRoadmapCompletion"
Assert-FileContains $betaJson "MiniEngineBetaRoadmapInput"
Assert-FileContains $betaMarkdown "Beta Roadmap Input"

$report = [ordered]@{
    format = "MiniEngineRoadmapCloseoutSmoke"
    version = 1
    generatedAt = (Get-Date).ToString("s")
    workRoot = $WorkRoot
    outputs = @(
        $manualChecks,
        $runbook,
        $roadmapCompletion,
        $betaJson,
        $betaMarkdown
    )
}

$reportPath = Join-Path $WorkRoot "roadmap-closeout-smoke.json"
$report | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $reportPath -Encoding UTF8

Write-Host "Roadmap closeout smoke passed: $reportPath"
