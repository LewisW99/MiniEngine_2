param(
    [string]$ReportPath = "Build\Reports\source-archive-audit.json"
)

$ErrorActionPreference = "Stop"
$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
$gitCommand = Get-Command git -ErrorAction SilentlyContinue
$git = if ($gitCommand) { $gitCommand.Source } else { Join-Path $env:ProgramFiles "Git\cmd\git.exe" }
if (-not (Test-Path -LiteralPath $git -PathType Leaf)) { throw "Windows Git was not found." }
function Invoke-Git([string[]]$Arguments) {
    $start = [Diagnostics.ProcessStartInfo]::new()
    $start.FileName = $git
    $start.UseShellExecute = $false
    $start.RedirectStandardOutput = $true
    $start.RedirectStandardError = $true
    foreach ($argument in $Arguments) { [void]$start.ArgumentList.Add($argument) }
    $process = [Diagnostics.Process]::Start($start)
    $stdout = $process.StandardOutput.ReadToEnd()
    $stderr = $process.StandardError.ReadToEnd()
    $process.WaitForExit()
    if ($process.ExitCode -ne 0) { throw "Git failed: $stderr" }
    return $stdout
}
Push-Location $repo.Path
try {
    $tracked = @((Invoke-Git @("-C", $repo.Path, "ls-files", "--cached", "--others", "--exclude-standard")) -split "`r?`n" | Where-Object { $_ -ne "" })
    $archiveExclusionPatterns = @(
        "^Build/",
        "^build/",
        "^External/",
        "^Samples/[^/]+/Build/",
        "^engine-lib-contents\.txt"
    )
    $excludedTracked = @($tracked | Where-Object {
        $path = $_
        @($archiveExclusionPatterns | Where-Object { $path -match $_ }).Count -gt 0
    })
    $archiveTracked = @($tracked | Where-Object { $excludedTracked -notcontains $_ })
    $forbiddenPatterns = @(
        '(^|/)(x64|Debug|Release|ipch|\.vs)(/|$)',
        '\.(obj|pdb|ilk|idb|tlog|recipe|exe|dll|lib)$',
        '(^|/)(Build/Reports|Build/Verification)(/|$)'
    )
    $generated = @($archiveTracked | Where-Object {
        $path = $_
        @($forbiddenPatterns | Where-Object { $path -match $_ }).Count -gt 0
    })

    $absoluteLeaks = New-Object System.Collections.Generic.List[object]
    $textExtensions = @(".cpp", ".h", ".hpp", ".c", ".ps1", ".json", ".props", ".targets", ".vcxproj", ".cmake", ".yml", ".yaml")
    foreach ($relative in $archiveTracked) {
        if ($relative -like "tools/audit-*.ps1") { continue }
    $full = Join-Path $repo $relative
        if (-not (Test-Path -LiteralPath $full -PathType Leaf) -or $textExtensions -notcontains [IO.Path]::GetExtension($relative)) { continue }
        $lineNumber = 0
        foreach ($line in Get-Content -LiteralPath $full -ErrorAction SilentlyContinue) {
            ++$lineNumber
            if ($line -match "(?i)C:\\Users\\(?!\.\.\.\\)[^\\\s`"]+\\" -or $line -match "(?i)C:\\Libraries\\") {
                $absoluteLeaks.Add([pscustomobject]@{ path = $relative; line = $lineNumber; text = $line.Trim() })
            }
        }
    }
    $passed = $generated.Count -eq 0 -and $absoluteLeaks.Count -eq 0
    $reportFile = if ([IO.Path]::IsPathRooted($ReportPath)) { $ReportPath } else { Join-Path $repo $ReportPath }
    $report = [ordered]@{
        format = "MiniEngineSourceArchiveAudit"
        version = 1
        generatedAtUtc = (Get-Date).ToUniversalTime().ToString("o")
        passed = $passed
        trackedFileCount = $tracked.Count
        archiveCandidateCount = $archiveTracked.Count
        excludedTrackedPaths = $excludedTracked
        trackedGeneratedArtifacts = $generated
        machineLocalPathLeaks = @($absoluteLeaks.GetEnumerator())
    }
    New-Item -ItemType Directory -Path (Split-Path -Parent $reportFile) -Force | Out-Null
    $report | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $reportFile -Encoding utf8
    if (-not $passed) { throw "Source archive audit failed. See $reportFile" }
    Write-Host "Source archive audit passed: $reportFile"
} finally {
    Pop-Location
}
