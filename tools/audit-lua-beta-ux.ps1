param(
    [string]$ReportPath
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($ReportPath)) {
    $ReportPath = Join-Path $repo "Build\Reports\lua-beta-ux-audit.json"
}

$errors = New-Object System.Collections.Generic.List[string]
$warnings = New-Object System.Collections.Generic.List[string]

function Add-Error {
    param([string]$Message)
    $errors.Add($Message)
}

function Test-File {
    param([string]$RelativePath)
    $path = Join-Path $repo $RelativePath
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) {
        Add-Error "Missing required file: $RelativePath"
    }
}

function Test-Content {
    param([string]$RelativePath, [string]$Pattern, [string]$Description)
    $path = Join-Path $repo $RelativePath
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) {
        Add-Error "Missing required file for ${Description}: $RelativePath"
        return
    }

    $content = Get-Content -LiteralPath $path -Raw
    if ($content -notmatch $Pattern) {
        Add-Error "Missing $Description in $RelativePath"
    }
}

foreach ($file in @(
    "docs\LUA_BETA_UX.md",
    "docs\LUA_API_REFERENCE.md",
    "tools\generate-lua-api-reference.ps1",
    "Samples\Templates\Lua\PlayerController.lua",
    "Samples\Templates\Lua\TriggerInteractable.lua",
    "Samples\Templates\Lua\RuntimeUIPrompt.lua",
    "Samples\Templates\Lua\SaveLoadPoint.lua"
)) {
    Test-File $file
}

Test-Content "Demo\Editor.h" "DrawScriptErrorsPanel" "script error panel declaration"
Test-Content "Demo\Editor.cpp" "void Editor::DrawScriptErrorsPanel" "script error panel implementation"
Test-Content "Demo\Editor.cpp" "Script Errors" "script error menu/window label"
Test-Content "Demo\Editor.cpp" "scriptJump\.pending" "clickable script error navigation"
Test-Content "Demo\Editor.cpp" "RuntimeUIPrompt" "Runtime UI script template"
Test-Content "Demo\Editor.cpp" "SaveLoadPoint" "save/load script template"
Test-Content "Engine\Scripting\ScriptSystem.cpp" "AutoReloadModifiedScripts" "explicit script auto-reload path"
Test-Content "Engine\Scripting\ScriptSystem.h" "GetLastReloadMessage" "script reload status message"

$apiSource = Join-Path $repo "Demo\Scripting\ScriptAPI.cpp"
$runtimeSource = Join-Path $repo "Engine\Scripting\ScriptSystem.cpp"
if ((Test-Path -LiteralPath $apiSource -PathType Leaf) -and (Test-Path -LiteralPath $runtimeSource -PathType Leaf)) {
    $apiText = Get-Content -LiteralPath $apiSource -Raw
    $runtimeText = Get-Content -LiteralPath $runtimeSource -Raw
    $literalPattern = '"(?:\\.|[^"\\])*"'
    $braceDepth = 0
    $pendingCategory = $false
    $pendingCategoryStrings = New-Object System.Collections.Generic.List[string]
    $categories = New-Object System.Collections.Generic.List[string]

    foreach ($line in ($apiText -split "`r?`n")) {
        $tokens = [regex]::Matches($line, $literalPattern)
        if ($line -match '^\s*\{\s*$' -and $braceDepth -eq 2) {
            $pendingCategory = $true
            $pendingCategoryStrings.Clear()
        } elseif ($pendingCategory) {
            foreach ($token in $tokens) {
                $pendingCategoryStrings.Add($token.Value.Substring(1, $token.Value.Length - 2))
            }
            if ($pendingCategoryStrings.Count -ge 2) {
                $categories.Add($pendingCategoryStrings[0])
                $pendingCategory = $false
            }
        }

        $cleanLine = [regex]::Replace($line, $literalPattern, '""')
        $braceDepth += ([regex]::Matches($cleanLine, '\{')).Count
        $braceDepth -= ([regex]::Matches($cleanLine, '\}')).Count
    }

    foreach ($category in $categories) {
        if ($category -eq "Debug") {
            if ($runtimeText -notmatch 'lua_setglobal\(m_L,\s*"print"\)') {
                Add-Error "Debug/print API is documented but not registered by ScriptSystem."
            }
            continue
        }

        $registrationPattern = 'lua_setglobal\(m_L,\s*"' + [regex]::Escape($category) + '"\)'
        if ($runtimeText -notmatch $registrationPattern) {
            Add-Error "Lua API category '$category' is documented but not registered by ScriptSystem."
        }
    }
} else {
    Add-Error "Lua API comparison sources are missing."
}

$report = [ordered]@{
    format = "MiniEngineLuaBetaUXAudit"
    version = 1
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

if ($errors.Count -gt 0) {
    foreach ($err in $errors) {
        Write-Error $err -ErrorAction Continue
    }
    Write-Host "Lua beta UX audit failed: $ReportPath"
    exit 1
}

Write-Host "Lua beta UX audit passed: $ReportPath"
