param(
    [string]$OutputPath = "Build\Reports\editor-ownership.json",
    [switch]$FailOnBudget
)

$ErrorActionPreference = "Stop"
$repo = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$policy = Get-Content -LiteralPath (Join-Path $repo "Config\editor-ownership-budgets.json") -Raw | ConvertFrom-Json
$results = @()
$passed = $true

foreach ($property in $policy.files.PSObject.Properties) {
    $relative = $property.Name
    $rule = $property.Value
    $full = Join-Path $repo $relative
    if (-not (Test-Path -LiteralPath $full -PathType Leaf)) {
        $results += [ordered]@{ path = $relative; exists = $false; passed = $false }
        $passed = $false
        continue
    }
    $content = Get-Content -LiteralPath $full
    $lineCount = @($content).Count
    $includeCount = @($content | Where-Object { $_ -match '^\s*#\s*include\b' }).Count
    $maximum = if ($rule.PSObject.Properties["maximumLines"]) {
        [int]$rule.maximumLines
    } else {
        [int]$policy.defaultMaximumLines
    }
    $withinBudget = $lineCount -le $maximum
    if (-not $withinBudget) { $passed = $false }
    $results += [ordered]@{
        path = $relative
        exists = $true
        lines = $lineCount
        bytes = (Get-Item -LiteralPath $full).Length
        directIncludes = $includeCount
        maximumLines = $maximum
        passed = $withinBudget
        exception = if ($rule.PSObject.Properties["exception"]) { [string]$rule.exception } else { "" }
    }
}

$report = [ordered]@{
    format = "MiniEngineEditorOwnershipReport"
    version = 1
    generatedAtUtc = (Get-Date).ToUniversalTime().ToString("o")
    passed = $passed
    files = $results
    note = "Line/include counts are a deterministic ownership signal. Compiler /Bt+ timing remains an optional machine-local diagnostic."
}
$destination = if ([IO.Path]::IsPathRooted($OutputPath)) { $OutputPath } else { Join-Path $repo $OutputPath }
New-Item -ItemType Directory -Path (Split-Path -Parent $destination) -Force | Out-Null
$report | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $destination -Encoding utf8
Write-Host "Editor ownership report: $destination"
Write-Host "Passed: $passed"
if ($FailOnBudget -and -not $passed) { throw "Editor ownership budget failed. See $destination" }
