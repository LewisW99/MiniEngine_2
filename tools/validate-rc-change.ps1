param(
    [Parameter(Mandatory = $true)]
    [ValidateSet("defect", "diagnostics", "documentation", "migration", "performance-regression", "release-engineering")]
    [string]$Category,
    [string]$RegressionTest,
    [string]$NoTestReason,
    [string]$PolicyPath = "Config\rc-policy.json",
    [string]$ReportPath = "Build\Reports\rc-change-validation.json"
)

$ErrorActionPreference = "Stop"
$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
$policyFile = if ([IO.Path]::IsPathRooted($PolicyPath)) { $PolicyPath } else { Join-Path $repo $PolicyPath }
$policy = Get-Content -LiteralPath $policyFile -Raw | ConvertFrom-Json
if ($policy.format -ne "MiniEngineRcPolicy" -or -not $policy.featureFreeze) { throw "RC feature-freeze policy is missing or inactive." }
if (@($policy.allowedChangeCategories) -notcontains $Category) { throw "Change category '$Category' is not permitted during feature freeze." }
if ([string]::IsNullOrWhiteSpace($RegressionTest) -and [string]::IsNullOrWhiteSpace($NoTestReason)) {
    throw "Every RC change requires a regression test or an explicit reason why one is impossible."
}
$reportFile = if ([IO.Path]::IsPathRooted($ReportPath)) { $ReportPath } else { Join-Path $repo $ReportPath }
$report = [ordered]@{
    format = "MiniEngineRcChangeValidation"
    version = 1
    generatedAtUtc = (Get-Date).ToUniversalTime().ToString("o")
    passed = $true
    category = $Category
    regressionTest = $RegressionTest
    noTestReason = $NoTestReason
}
New-Item -ItemType Directory -Path (Split-Path -Parent $reportFile) -Force | Out-Null
$report | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath $reportFile -Encoding utf8
Write-Host "RC change policy passed: $Category"
