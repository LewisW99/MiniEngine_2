param(
    [string]$CandidateDirectory = "Build\Reports\rc-candidates",
    [switch]$AllowBlocked,
    [string]$ReportPath = "Build\Reports\two-candidate-rule.json"
)

$ErrorActionPreference = "Stop"
$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
function Resolve-RepoPath([string]$Path) {
    if ([IO.Path]::IsPathRooted($Path)) { return $Path }
    return Join-Path $repo $Path
}
$directory = Resolve-RepoPath $CandidateDirectory
$candidates = @(Get-ChildItem -LiteralPath $directory -Filter "*.json" -File -ErrorAction SilentlyContinue |
    ForEach-Object { Get-Content -LiteralPath $_.FullName -Raw | ConvertFrom-Json } |
    Where-Object { $_.format -eq "MiniEngineRcCandidate" } |
    Sort-Object generatedAtUtc)
$latest = @($candidates | Select-Object -Last 2)
$reasons = New-Object System.Collections.Generic.List[string]
if ($latest.Count -lt 2) { $reasons.Add("Two candidate records do not exist.") }
foreach ($candidate in $latest) {
    if (-not $candidate.gatePassed) { $reasons.Add("Candidate '$($candidate.candidateName)' did not pass its full gate.") }
}
if ($latest.Count -eq 2 -and $latest[0].candidateName -eq $latest[1].candidateName) {
    $reasons.Add("Candidate identities are not distinct.")
}
$passed = $reasons.Count -eq 0
$reportFile = Resolve-RepoPath $ReportPath
$report = [ordered]@{
    format = "MiniEngineTwoCandidateRule"
    version = 1
    generatedAtUtc = (Get-Date).ToUniversalTime().ToString("o")
    passed = $passed
    candidates = @($latest)
    blockers = @($reasons.GetEnumerator())
}
New-Item -ItemType Directory -Path (Split-Path -Parent $reportFile) -Force | Out-Null
$report | ConvertTo-Json -Depth 15 | Set-Content -LiteralPath $reportFile -Encoding utf8
if (-not $passed -and -not $AllowBlocked) { throw "Two-candidate rule is blocked. See $reportFile" }
Write-Host "Two-candidate rule passed: $passed"
