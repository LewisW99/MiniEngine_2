param(
    [string]$SourcePath,
    [string]$OutputPath
)

$ErrorActionPreference = "Stop"

$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([string]::IsNullOrWhiteSpace($SourcePath)) {
    $SourcePath = Join-Path $repo "Engine\Scripting\ScriptApiRegistry.cpp"
}
if ([string]::IsNullOrWhiteSpace($OutputPath)) {
    $OutputPath = Join-Path $repo "docs\LUA_API_REFERENCE.md"
}

if (-not (Test-Path -LiteralPath $SourcePath -PathType Leaf)) {
    throw "Script API source is missing: $SourcePath"
}

function Convert-CppStringLiteral {
    param([string]$Token)

    $text = $Token.Substring(1, $Token.Length - 2)
    $text = $text -replace '\\n', "`n"
    $text = $text -replace '\\"', '"'
    $text = $text -replace '\\\\', '\'
    return $text
}

$literalPattern = '"(?:\\.|[^"\\])*"'
$categories = New-Object System.Collections.Generic.List[object]
$currentCategory = $null
$pendingCategory = $false
$pendingCategoryStrings = New-Object System.Collections.Generic.List[string]
$braceDepth = 0

foreach ($line in Get-Content -LiteralPath $SourcePath) {
    $tokens = [regex]::Matches($line, $literalPattern)

    if ($line -match '^\s*\{\s*$' -and $braceDepth -eq 2) {
        $pendingCategory = $true
        $pendingCategoryStrings.Clear()
    } elseif ($pendingCategory) {
        foreach ($token in $tokens) {
            $pendingCategoryStrings.Add((Convert-CppStringLiteral $token.Value))
        }
        if ($pendingCategoryStrings.Count -ge 2) {
            $currentCategory = [ordered]@{
                name = $pendingCategoryStrings[0]
                description = $pendingCategoryStrings[1]
                functions = New-Object System.Collections.Generic.List[object]
            }
            $categories.Add([pscustomobject]$currentCategory)
            $pendingCategory = $false
        }
    } elseif ($null -ne $currentCategory -and $tokens.Count -ge 4 -and $braceDepth -ge 4) {
        $currentCategory.functions.Add([pscustomobject][ordered]@{
            name = Convert-CppStringLiteral $tokens[0].Value
            signature = Convert-CppStringLiteral $tokens[1].Value
            description = Convert-CppStringLiteral $tokens[2].Value
            example = Convert-CppStringLiteral $tokens[3].Value
        })
    }

    $cleanLine = [regex]::Replace($line, $literalPattern, '""')
    $braceDepth += ([regex]::Matches($cleanLine, '\{')).Count
    $braceDepth -= ([regex]::Matches($cleanLine, '\}')).Count
}

if ($categories.Count -eq 0) {
    $apiPattern = "Api\(\s*(" + $literalPattern + ")\s*,\s*(" + $literalPattern + ")\s*,\s*(" + $literalPattern + ")\s*,\s*(" + $literalPattern + ")"
    $source = Get-Content -LiteralPath $SourcePath -Raw
    foreach ($match in [regex]::Matches($source, $apiPattern)) {
        $module = Convert-CppStringLiteral $match.Groups[1].Value
        $category = $categories | Where-Object { $_.name -eq $module } | Select-Object -First 1
        if ($null -eq $category) {
            $category = [pscustomobject][ordered]@{
                name = $module
                description = "Generated from the shared MiniEngine runtime API registry."
                functions = New-Object System.Collections.Generic.List[object]
            }
            $categories.Add($category)
        }
        $category.functions.Add([pscustomobject][ordered]@{
            name = Convert-CppStringLiteral $match.Groups[2].Value
            signature = Convert-CppStringLiteral $match.Groups[3].Value
            description = Convert-CppStringLiteral $match.Groups[4].Value
            example = ""
        })
    }
}

if ($categories.Count -eq 0) {
    throw "No Lua API categories were parsed from $SourcePath"
}

$lines = New-Object System.Collections.Generic.List[string]
$lines.Add("# Lua API Reference")
$lines.Add("")
$lines.Add('Generated from `Engine/Scripting/ScriptApiRegistry.cpp`. Regenerate with `tools/generate-lua-api-reference.ps1` after changing the shared runtime API registry.')
$lines.Add("")

foreach ($category in $categories) {
    $lines.Add("## $($category.name)")
    $lines.Add("")
    $lines.Add($category.description)
    $lines.Add("")

    foreach ($function in $category.functions) {
        $lines.Add("### $($category.name).$($function.name)")
        $lines.Add("")
        $lines.Add('```lua')
        $lines.Add($function.signature)
        $lines.Add('```')
        $lines.Add("")
        $lines.Add($function.description)
        if (-not [string]::IsNullOrWhiteSpace($function.example)) {
            $lines.Add("")
            $lines.Add("Example:")
            $lines.Add("")
            $lines.Add('```lua')
            foreach ($exampleLine in $function.example -split "`n") {
                $lines.Add($exampleLine)
            }
            $lines.Add('```')
        }
        $lines.Add("")
    }
}

$parent = Split-Path -Parent $OutputPath
if (-not [string]::IsNullOrWhiteSpace($parent)) {
    New-Item -ItemType Directory -Path $parent -Force | Out-Null
}
$lines | Set-Content -LiteralPath $OutputPath -Encoding UTF8

Write-Host "Lua API reference written: $OutputPath ($($categories.Count) categories)"
