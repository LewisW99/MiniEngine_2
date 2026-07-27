param(
    [Parameter(Mandatory = $true)][string]$Worker,
    [Parameter(Mandatory = $true)][string]$SourceRoot,
    [Parameter(Mandatory = $true)][string]$OutputRoot,
    [Parameter(Mandatory = $true)][string]$IntermediateRoot
)

$ErrorActionPreference = 'Stop'
New-Item -ItemType Directory -Force -Path $IntermediateRoot, $OutputRoot | Out-Null
$requestPath = Join-Path $IntermediateRoot 'request.json'
$responsePath = Join-Path $IntermediateRoot 'response.json'
$progressPath = Join-Path $IntermediateRoot 'progress.json'
@{
    format = 'MiniAssetWorkerRequest'
    version = 1
    sourceRoot = [IO.Path]::GetFullPath($SourceRoot)
    outputRoot = [IO.Path]::GetFullPath($OutputRoot)
    responsePath = [IO.Path]::GetFullPath($responsePath)
    progressPath = [IO.Path]::GetFullPath($progressPath)
    timeoutMs = 120000
} | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $requestPath -Encoding utf8

$workerProcess = Start-Process -FilePath $Worker -ArgumentList @('--request', $requestPath) -NoNewWindow -Wait -PassThru
$workerExitCode = $workerProcess.ExitCode
$workerResponse = if (Test-Path $responsePath) { Get-Content -Raw -LiteralPath $responsePath | ConvertFrom-Json } else { $null }
if (($null -ne $workerExitCode -and $workerExitCode -ne 0) -or $null -eq $workerResponse -or !$workerResponse.success) {
    $detail = if ($null -ne $workerResponse) { $workerResponse | ConvertTo-Json -Depth 8 -Compress } else { 'No worker response was written.' }
    throw "MiniAssetWorker failed with exit code $workerExitCode. $detail"
}
