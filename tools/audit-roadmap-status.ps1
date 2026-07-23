param(
    [int]$ThroughMilestone = 120
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
$roadmapPath = Join-Path $repo "Roadmap.md"
$statusPath = Join-Path $repo "docs\MILESTONE_STATUS.md"

if (-not (Test-Path -LiteralPath $roadmapPath -PathType Leaf)) {
    throw "Roadmap.md is missing."
}
if (-not (Test-Path -LiteralPath $statusPath -PathType Leaf)) {
    throw "docs\MILESTONE_STATUS.md is missing."
}

$roadmap = Get-Content -LiteralPath $roadmapPath -Raw
$status = Get-Content -LiteralPath $statusPath -Raw
$errors = New-Object System.Collections.Generic.List[string]

for ($index = 1; $index -le $ThroughMilestone; ++$index) {
    $milestone = "M$index"

    if ($roadmap -notmatch "\|\s*$milestone\s*\|") {
        $errors.Add("Roadmap table is missing $milestone.")
    }

    if ($roadmap -notmatch "## Milestone $milestone\b") {
        $errors.Add("Roadmap details are missing Milestone $milestone.")
    }

    if ($status -notmatch "## $milestone\b") {
        $errors.Add("Milestone status is missing $milestone.")
    } else {
        $blockPattern = "(?ms)^## $milestone\b(?:(?!^## M\d+\b).)*^Status:"
        if ($status -notmatch $blockPattern) {
            $errors.Add("Milestone status for $milestone is missing a Status line.")
        }
    }
}

if ($status -notmatch "## M0\b") {
    $errors.Add("Milestone status is missing M0.")
}

$nextWorkMatch = [regex]::Match($status, 'Move to post-M(\d+)\b')
if ($nextWorkMatch.Success -and [int]$nextWorkMatch.Groups[1].Value -lt $ThroughMilestone) {
    $errors.Add("Next Recommended Work points to post-M$($nextWorkMatch.Groups[1].Value), behind audited M$ThroughMilestone.")
}

if ($errors.Count -gt 0) {
    foreach ($errorMessage in $errors) {
        Write-Error $errorMessage -ErrorAction Continue
    }
    Write-Host "Roadmap/status audit failed: $($errors.Count) issue(s)."
    exit 1
}

Write-Host "Roadmap/status audit passed through M$ThroughMilestone."
