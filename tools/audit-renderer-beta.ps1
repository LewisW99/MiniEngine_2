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
    $ReportPath = Join-Path $repo "Build\Reports\renderer-beta-audit.json"
}

$errors = New-Object System.Collections.Generic.List[string]
$warnings = New-Object System.Collections.Generic.List[string]

function Add-Error {
    param([string]$Message)
    $errors.Add($Message)
}

function Test-Content {
    param([string]$RelativePath, [string]$Pattern, [string]$Description)
    $path = Join-Path $repo $RelativePath
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) {
        Add-Error "Missing file for ${Description}: $RelativePath"
        return
    }

    $content = Get-Content -LiteralPath $path -Raw
    if ($content -notmatch $Pattern) {
        Add-Error "Missing $Description in $RelativePath"
    }
}

Test-Content "Engine\Renderer.h" "struct GLQuery" "GPU query RAII wrapper"
Test-Content "Engine\Renderer.h" "liveFramebuffers" "Debug live GL resource counters"
Test-Content "Engine\Renderer.h" "materialSwitches" "material switch frame stat"
Test-Content "Engine\Renderer.h" "renderTargetWidth" "render target size frame stat"
Test-Content "Engine\Renderer.cpp" "GL_TIME_ELAPSED" "optional GPU timer query path"
Test-Content "Engine\Renderer.cpp" "DrawEditorDebugOverlays" "editor overlay separation after Retro PSX upscale"
Test-Content "Demo\Editor.cpp" "GL live FBO/RBO/Tex/VAO/VBO/Q" "Debug live GL object scene-view readout"
Test-Content "docs\RENDERER_BETA.md" "Retro PSX Capture Checklist" "Retro PSX capture checklist"
Test-Content "docs\RENDERER_BETA.md" "Low-end Windows PC" "low-end performance target"
Test-Content "docs\RENDERER_BETA.md" "Mid-range Windows PC" "mid-range performance target"

if (-not (Test-Path -LiteralPath $ProjectPath -PathType Leaf)) {
    Add-Error "Project file is missing: $ProjectPath"
} else {
    try {
        $project = Get-Content -LiteralPath $ProjectPath -Raw | ConvertFrom-Json
        if ($null -eq $project.PSObject.Properties["buildProfile"] -or
            $null -eq $project.buildProfile.PSObject.Properties["renderProfile"]) {
            Add-Error "Project buildProfile.renderProfile is missing; Retro PSX must be profile-owned."
        } elseif ([string]$project.buildProfile.renderProfile -ne "RetroPSX" -and
            -not ([string]$project.buildProfile.renderProfile).StartsWith("psx-", [System.StringComparison]::OrdinalIgnoreCase)) {
            $warnings.Add("Sample project renderProfile is '$($project.buildProfile.renderProfile)', expected a Retro PSX profile for the vertical slice.")
        }
    } catch {
        Add-Error "Failed to read project JSON: $($_.Exception.Message)"
    }
}

$report = [ordered]@{
    format = "MiniEngineRendererBetaAudit"
    version = 1
    projectPath = $ProjectPath
    generatedAt = (Get-Date).ToString("o")
    passed = $errors.Count -eq 0
    errors = @($errors)
    warnings = @($warnings)
}

$parent = Split-Path -Parent $ReportPath
if (-not [string]::IsNullOrWhiteSpace($parent)) {
    New-Item -ItemType Directory -Path $parent -Force | Out-Null
}
$report | ConvertTo-Json -Depth 12 | Set-Content -LiteralPath $ReportPath -Encoding UTF8

foreach ($warning in $warnings) {
    Write-Warning $warning
}

if ($errors.Count -gt 0) {
    foreach ($err in $errors) {
        Write-Error $err -ErrorAction Continue
    }
    Write-Host "Renderer beta audit failed: $ReportPath"
    exit 1
}

Write-Host "Renderer beta audit passed: $ReportPath"
