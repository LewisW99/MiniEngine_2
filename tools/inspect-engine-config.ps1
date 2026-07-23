param(
    [string]$ConfigPath,
    [string]$ReportPath,
    [switch]$Json
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($ConfigPath)) {
    $ConfigPath = Join-Path $repo "engine.cfg"
}

$expectedFormat = "MiniEngineEngineConfig"
$expectedSchemaVersion = 2
$expectedReportFormat = "MiniEngineMachineTuning"
$expectedReportVersion = 2

$errors = New-Object System.Collections.Generic.List[string]
$warnings = New-Object System.Collections.Generic.List[string]

function Read-EngineConfig {
    param([string]$Path)

    $values = [ordered]@{}
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) {
        $errors.Add("Config is missing: $Path")
        return $values
    }

    foreach ($line in Get-Content -LiteralPath $Path) {
        $trimmed = $line.Trim()
        if ([string]::IsNullOrWhiteSpace($trimmed) -or $trimmed.StartsWith("#")) {
            continue
        }

        $equals = $trimmed.IndexOf("=")
        if ($equals -lt 0) {
            continue
        }

        $key = $trimmed.Substring(0, $equals).Trim()
        $value = $trimmed.Substring($equals + 1).Trim()
        if (-not [string]::IsNullOrWhiteSpace($key)) {
            $values[$key] = $value
        }
    }

    return $values
}

function Test-IntegerValue {
    param($Config, [string]$Key)

    if (-not $Config.Contains($Key)) {
        $errors.Add("Missing '$Key'.")
        return $false
    }

    $parsed = 0
    if (-not [int]::TryParse([string]$Config[$Key], [ref]$parsed) -or $parsed -le 0) {
        $errors.Add("'$Key' must be a positive integer.")
        return $false
    }

    return $true
}

$config = Read-EngineConfig $ConfigPath

if ($config.Count -gt 0) {
    if (($config["format"] -as [string]) -ne $expectedFormat) {
        $errors.Add("Config format is missing or stale.")
    }

    $schemaVersion = 0
    if (-not [int]::TryParse([string]$config["tuning_schema_version"], [ref]$schemaVersion) -or
        $schemaVersion -ne $expectedSchemaVersion) {
        $errors.Add("Config tuning_schema_version must be $expectedSchemaVersion.")
    }

    $allocator = [string]$config["allocator"]
    if ($allocator -notin @("Linear", "Stack", "Pool")) {
        $errors.Add("Unsupported allocator '$allocator'.")
    }

    [void](Test-IntegerValue $config "block_size")
    [void](Test-IntegerValue $config "num_blocks")
    [void](Test-IntegerValue $config "job_worker_count")

    if (($config["machine_tuned"] -as [string]) -ne "true") {
        $warnings.Add("Config is usable as a fallback but was not produced by successful tuning.")
    }

    if ([string]::IsNullOrWhiteSpace($ReportPath) -and $config.Contains("tuning_report")) {
        $ReportPath = [string]$config["tuning_report"]
        if (-not [System.IO.Path]::IsPathRooted($ReportPath)) {
            $ReportPath = Join-Path $repo $ReportPath
        }
    }
}

$report = $null
if (-not [string]::IsNullOrWhiteSpace($ReportPath)) {
    if (-not (Test-Path -LiteralPath $ReportPath -PathType Leaf)) {
        $warnings.Add("Tuning report is missing: $ReportPath")
    } else {
        try {
            $report = Get-Content -LiteralPath $ReportPath -Raw | ConvertFrom-Json
            if ($report.format -ne $expectedReportFormat) {
                $errors.Add("Report format is missing or stale.")
            }
            if ([int]$report.version -ne $expectedReportVersion) {
                $errors.Add("Report version must be $expectedReportVersion.")
            }
            if (-not $report.probeSummary -or @($report.probeSummary).Count -eq 0) {
                $errors.Add("Report probeSummary is missing or empty.")
            }
            if (-not $report.startupProfile) {
                $errors.Add("Report startupProfile is missing.")
            }
        } catch {
            $errors.Add("Invalid tuning report JSON: $($_.Exception.Message)")
        }
    }
}

$result = [ordered]@{
    passed = $errors.Count -eq 0
    configPath = $ConfigPath
    reportPath = $ReportPath
    errors = @($errors)
    warnings = @($warnings)
}

if ($Json) {
    $result | ConvertTo-Json -Depth 6
} else {
    if ($errors.Count -eq 0) {
        Write-Host "Engine config inspection passed: $ConfigPath"
    } else {
        foreach ($err in $errors) {
            Write-Error $err -ErrorAction Continue
        }
    }

    foreach ($warning in $warnings) {
        Write-Warning $warning
    }
}

if ($errors.Count -gt 0) {
    exit 1
}
