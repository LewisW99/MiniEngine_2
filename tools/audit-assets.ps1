param(
    [string]$ProjectPath,
    [string]$ReportPath
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($ProjectPath)) {
    $ProjectPath = Join-Path $repo "Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj"
}
if ([string]::IsNullOrWhiteSpace($ReportPath)) {
    $ReportPath = Join-Path $repo "Build\Reports\asset-audit.json"
}

if (-not (Test-Path -LiteralPath $ProjectPath -PathType Leaf)) {
    throw "Project file is missing: $ProjectPath"
}

$projectFile = (Resolve-Path -LiteralPath $ProjectPath).Path
$projectRoot = Split-Path -Parent $projectFile
$project = Get-Content -LiteralPath $projectFile -Raw | ConvertFrom-Json

function Has-Property {
    param($Object, [string]$Name)
    return $null -ne $Object -and $null -ne $Object.PSObject.Properties[$Name]
}

function Get-PropertyValue {
    param($Object, [string]$Name, $Fallback = $null)
    if (Has-Property $Object $Name) {
        return $Object.PSObject.Properties[$Name].Value
    }
    return $Fallback
}

function Resolve-ProjectPath {
    param([string]$ProjectRoot, [string]$StoredPath)
    if ([string]::IsNullOrWhiteSpace($StoredPath)) {
        return $null
    }
    if ([System.IO.Path]::IsPathRooted($StoredPath)) {
        return [System.IO.Path]::GetFullPath($StoredPath)
    }
    return [System.IO.Path]::GetFullPath((Join-Path $ProjectRoot $StoredPath))
}

function Test-IsGeneratedProjectPath {
    param([string]$ProjectRoot, [string]$Path)
    $relative = [System.IO.Path]::GetRelativePath($ProjectRoot, $Path).Replace("\", "/")
    foreach ($segment in $relative.Split("/", [System.StringSplitOptions]::RemoveEmptyEntries)) {
        if ($segment -in @(".mini", "Build", "PackagedBuild", "Logs", "RuntimeData", "Saves")) {
            return $true
        }
    }
    return $false
}

function Get-AssetType {
    param([string]$Path)
    switch ([System.IO.Path]::GetExtension($Path).ToLowerInvariant()) {
        ".fbx" { return "Model" }
        ".obj" { return "Model" }
        ".gltf" { return "Model" }
        ".glb" { return "Model" }
        ".dae" { return "Model" }
        ".3ds" { return "Model" }
        ".blend" { return "Model" }
        ".ply" { return "Model" }
        ".stl" { return "Model" }
        ".png" { return "Texture" }
        ".jpg" { return "Texture" }
        ".jpeg" { return "Texture" }
        ".tga" { return "Texture" }
        ".bmp" { return "Texture" }
        ".hdr" { return "Texture" }
        ".psd" { return "Texture" }
        ".wav" { return "Audio" }
        ".mp3" { return "Audio" }
        ".ogg" { return "Audio" }
        ".flac" { return "Audio" }
        ".lua" { return "Script" }
        ".prefab" { return "Prefab" }
        ".scene" { return "Scene" }
        default { return "Unknown" }
    }
}

function Invoke-AuditStep {
    param([string]$Name, [scriptblock]$Command)

    $global:LASTEXITCODE = 0
    $output = & $Command 2>&1
    $exitCode = if ($null -eq $LASTEXITCODE) { 0 } else { $LASTEXITCODE }
    return [pscustomobject]@{
        name = $Name
        exitCode = $exitCode
        passed = $exitCode -eq 0
        output = @($output | ForEach-Object { $_.ToString() })
    }
}

$assetRoot = Resolve-ProjectPath $projectRoot ([string](Get-PropertyValue $project "assetDir" "Assets"))
$counts = [ordered]@{
    Model = 0
    Texture = 0
    Audio = 0
    Script = 0
    Prefab = 0
    Scene = 0
    Unknown = 0
}
if ($null -ne $assetRoot -and (Test-Path -LiteralPath $assetRoot -PathType Container)) {
    $assetFiles = Get-ChildItem -LiteralPath $assetRoot -File -Recurse -ErrorAction SilentlyContinue |
        Where-Object {
            $_.Extension -ne ".meta" -and
            $_.Name -ne ".gitkeep" -and
            -not (Test-IsGeneratedProjectPath $projectRoot $_.FullName)
        }
    foreach ($assetFile in $assetFiles) {
        $type = Get-AssetType $assetFile.FullName
        if ($counts.Contains($type)) {
            $counts[$type] += 1
        } else {
            $counts.Unknown += 1
        }
    }
}

$steps = New-Object System.Collections.Generic.List[object]
$steps.Add((Invoke-AuditStep -Name "asset metadata/cache validation" -Command {
    & (Join-Path $PSScriptRoot "validate-assets.ps1") -ProjectRoots $projectRoot
}))
$steps.Add((Invoke-AuditStep -Name "scene and prefab asset references" -Command {
    & (Join-Path $PSScriptRoot "validate-project-data.ps1") -ProjectRoots $projectRoot
}))
$steps.Add((Invoke-AuditStep -Name "Lua script path canonicalization" -Command {
    & (Join-Path $PSScriptRoot "inspect-script-paths.ps1") -ProjectPath $projectFile
}))

$passed = $true
foreach ($step in $steps) {
    $passed = $passed -and [bool]$step.passed
}

$report = [ordered]@{
    format = "MiniEngineAssetAudit"
    version = 1
    projectPath = $projectFile
    projectRoot = $projectRoot
    assetRoot = $assetRoot
    counts = $counts
    steps = $steps
    passed = $passed
}

$reportDirectory = Split-Path -Parent $ReportPath
if (-not [string]::IsNullOrWhiteSpace($reportDirectory)) {
    New-Item -ItemType Directory -Path $reportDirectory -Force | Out-Null
}
$report | ConvertTo-Json -Depth 16 | Set-Content -LiteralPath $ReportPath -Encoding UTF8

foreach ($step in $steps) {
    foreach ($line in $step.output) {
        Write-Host "[$($step.name)] $line"
    }
}

if (-not $passed) {
    Write-Error "Asset audit failed. Report: $ReportPath" -ErrorAction Continue
    exit 1
}

Write-Host "Asset audit passed. Report: $ReportPath"
