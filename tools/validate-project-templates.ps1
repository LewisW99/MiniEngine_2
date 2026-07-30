param(
    [string]$TemplateRoot,
    [string]$ReportPath
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($TemplateRoot)) {
    $TemplateRoot = Join-Path $repo "Samples\Templates"
}
if ([string]::IsNullOrWhiteSpace($ReportPath)) {
    $ReportPath = Join-Path $repo "Build\Reports\project-template-validation.json"
}

$errors = New-Object System.Collections.Generic.List[string]
$templates = New-Object System.Collections.Generic.List[object]
$ids = @{}
$knownCommandIds = @(
    "scene.save", "scene.add-entity", "play.toggle", "project.build-settings",
    "project.health", "project.asset-workflow", "project.render-profiles",
    "project.media-ui", "project.release-manager", "help.context",
    "script.new-lua", "script.visual-graph"
)

function Add-Error {
    param([string]$Message)
    $errors.Add($Message)
}

function Has-Property {
    param($Object, [string]$Name)
    return $null -ne $Object -and $null -ne $Object.PSObject.Properties[$Name]
}

if (-not (Test-Path -LiteralPath $TemplateRoot -PathType Container)) {
    Add-Error "Template root is missing: $TemplateRoot"
} else {
    $templateFiles = Get-ChildItem -LiteralPath $TemplateRoot -Recurse -Filter template.json -File -ErrorAction SilentlyContinue
    foreach ($templateFile in $templateFiles) {
        try {
            $template = Get-Content -LiteralPath $templateFile.FullName -Raw | ConvertFrom-Json
        } catch {
            Add-Error "Invalid template JSON '$($templateFile.FullName)': $($_.Exception.Message)"
            continue
        }

        foreach ($required in @(
            "format",
            "version",
            "id",
            "name",
            "templateVersion",
            "description",
            "summary",
            "category",
            "difficulty",
            "estimatedMinutes",
            "accentColor",
            "tags",
            "projectKind",
            "scene",
            "docs",
            "starterScripts",
            "reactiveStatus",
            "onboarding"
        )) {
            if (-not (Has-Property $template $required)) {
                Add-Error "Template '$($templateFile.FullName)' is missing '$required'."
            }
        }

        if ((Has-Property $template "format") -and [string]$template.format -ne "MiniEngineProjectTemplate") {
            Add-Error "Template '$($templateFile.FullName)' has unsupported format '$($template.format)'."
        }

        if (Has-Property $template "id") {
            $id = [string]$template.id
            if ($id -notmatch '^[a-z][a-z0-9-]*$') {
                Add-Error "Template '$($templateFile.FullName)' has non-slug id '$id'."
            }
            if ($ids.ContainsKey($id)) {
                Add-Error "Duplicate template id '$id' in '$($templateFile.FullName)' and '$($ids[$id])'."
            } else {
                $ids[$id] = $templateFile.FullName
            }
        }

        $accentColor = if (Has-Property $template "accentColor") { [string]$template.accentColor } else { "" }
        if (-not [string]::IsNullOrWhiteSpace($accentColor) -and $accentColor -notmatch '^#[0-9a-fA-F]{6}$') {
            Add-Error "Template '$($template.id)' accentColor must be a #RRGGBB value."
        }

        if ((Has-Property $template "estimatedMinutes") -and ([int]$template.estimatedMinutes -lt 1 -or [int]$template.estimatedMinutes -gt 120)) {
            Add-Error "Template '$($template.id)' estimatedMinutes should be between 1 and 120."
        }

        if ((Has-Property $template "tags") -and @($template.tags).Count -eq 0) {
            Add-Error "Template '$($template.id)' must include at least one tag."
        }

        if (Has-Property $template "docs") {
            foreach ($docPath in @($template.docs)) {
                $resolvedDoc = Join-Path $repo ([string]$docPath)
                if (-not (Test-Path -LiteralPath $resolvedDoc -PathType Leaf)) {
                    Add-Error "Template '$($template.id)' references missing doc '$docPath'."
                }
            }
        }

        if (Has-Property $template "starterScripts") {
            foreach ($scriptPath in @($template.starterScripts)) {
                $resolved = [System.IO.Path]::GetFullPath((Join-Path $templateFile.DirectoryName ([string]$scriptPath)))
                if (-not (Test-Path -LiteralPath $resolved -PathType Leaf)) {
                    Add-Error "Template '$($template.id)' references missing starter script '$scriptPath'."
                }
            }
        }

        if (Has-Property $template "reactiveStatus") {
            foreach ($requiredStatus in @("tool", "stateFile", "reportFile")) {
                $statusValue = if (Has-Property $template.reactiveStatus $requiredStatus) { $template.reactiveStatus.PSObject.Properties[$requiredStatus].Value } else { "" }
                if ([string]::IsNullOrWhiteSpace([string]$statusValue)) {
                    Add-Error "Template '$($template.id)' reactiveStatus is missing '$requiredStatus'."
                }
            }

            if ((Has-Property $template.reactiveStatus "tool") -and -not (Test-Path -LiteralPath (Join-Path $repo ([string]$template.reactiveStatus.tool)) -PathType Leaf)) {
                Add-Error "Template '$($template.id)' reactiveStatus tool is missing: $($template.reactiveStatus.tool)"
            }
        }

        if (-not (Has-Property $template "tutorials")) {
            Add-Error "Template '$($template.id)' is missing versioned tutorial command references."
        } else {
            foreach ($tutorial in @($template.tutorials)) {
                if (-not (Has-Property $tutorial "commandId") -or $knownCommandIds -notcontains [string]$tutorial.commandId) {
                    Add-Error "Template '$($template.id)' tutorial references an unknown commandId '$($tutorial.commandId)'."
                }
            }
        }

        if (Has-Property $template "onboarding" -and Has-Property $template.onboarding "checklist") {
            $checkIds = @{}
            foreach ($check in @($template.onboarding.checklist)) {
                if (-not (Has-Property $check "id") -or [string]::IsNullOrWhiteSpace([string]$check.id)) {
                    Add-Error "Template '$($template.id)' has checklist item without id."
                    continue
                }
                if (-not (Has-Property $check "title") -or [string]::IsNullOrWhiteSpace([string]$check.title)) {
                    Add-Error "Template '$($template.id)' checklist '$($check.id)' is missing title."
                }
                if (-not (Has-Property $check "howTo") -or [string]::IsNullOrWhiteSpace([string]$check.howTo)) {
                    Add-Error "Template '$($template.id)' checklist '$($check.id)' is missing howTo."
                }
                foreach ($requiredCheck in @("targetPath", "successSignal", "docs", "troubleshooting")) {
                    if (-not (Has-Property $check $requiredCheck) -or [string]::IsNullOrWhiteSpace([string]$check.$requiredCheck)) {
                        Add-Error "Template '$($template.id)' checklist '$($check.id)' is missing $requiredCheck."
                    }
                }
                if (-not (Has-Property $check "commandId") -or $knownCommandIds -notcontains [string]$check.commandId) {
                    Add-Error "Template '$($template.id)' checklist '$($check.id)' references an unknown commandId '$($check.commandId)'."
                }
                if ((Has-Property $check "docs") -and -not (Test-Path -LiteralPath (Join-Path $repo ([string]$check.docs)) -PathType Leaf)) {
                    Add-Error "Template '$($template.id)' checklist '$($check.id)' docs target is missing: $($check.docs)"
                }
                if ((Has-Property $check "troubleshooting") -and -not (Test-Path -LiteralPath (Join-Path $repo ([string]$check.troubleshooting)) -PathType Leaf)) {
                    Add-Error "Template '$($template.id)' checklist '$($check.id)' troubleshooting target is missing: $($check.troubleshooting)"
                }
                if ($checkIds.ContainsKey([string]$check.id)) {
                    Add-Error "Template '$($template.id)' has duplicate checklist id '$($check.id)'."
                } else {
                    $checkIds[[string]$check.id] = $true
                }
            }
        }

        $templates.Add([pscustomobject][ordered]@{
            id = if (Has-Property $template "id") { [string]$template.id } else { "" }
            name = if (Has-Property $template "name") { [string]$template.name } else { "" }
            path = [System.IO.Path]::GetRelativePath($repo, $templateFile.FullName)
        })
    }
}

if ($templates.Count -lt 3) {
    Add-Error "Expected at least three project templates, found $($templates.Count)."
}

$templateArray = @($templates.ToArray())
$errorArray = @($errors.ToArray())
$report = [ordered]@{
    format = "MiniEngineProjectTemplateValidation"
    version = 1
    templateRoot = $TemplateRoot
    generatedAt = (Get-Date).ToString("o")
    templateCount = $templates.Count
    templates = $templateArray
    passed = $errors.Count -eq 0
    errors = $errorArray
}

$parent = Split-Path -Parent $ReportPath
if (-not [string]::IsNullOrWhiteSpace($parent)) {
    New-Item -ItemType Directory -Path $parent -Force | Out-Null
}
$report | ConvertTo-Json -Depth 12 | Set-Content -LiteralPath $ReportPath -Encoding UTF8

if ($errors.Count -gt 0) {
    foreach ($err in $errors) {
        Write-Error $err -ErrorAction Continue
    }
    Write-Host "Project template validation failed: $ReportPath"
    exit 1
}

Write-Host "Project template validation passed: $ReportPath"
