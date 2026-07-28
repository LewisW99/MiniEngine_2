param(
    [string]$OutputPath = "docs\THIRD_PARTY_NOTICES.md"
)

$ErrorActionPreference = "Stop"
$repo = Resolve-Path (Join-Path $PSScriptRoot "..")
$manifestPath = Join-Path $repo "vcpkg.json"
$manifest = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
$output = Join-Path $repo $OutputPath

$lines = @(
    "# Third-Party Notices",
    "",
    'Generated from `vcpkg.json` by `tools/generate-third-party-notices.ps1`.',
    "The vcpkg builtin baseline pins the registry revision used to resolve these ports.",
    "",
    "## vcpkg dependencies",
    ""
)

foreach ($dependency in $manifest.dependencies | Sort-Object) {
    $lines += ('- `{0}` — see the installed port''s `share/{0}/copyright` file for the authoritative license text.' -f $dependency)
}

$lines += @(
    "",
    "## Vendored dependencies",
    "",
    '- Lua — `Engine/ThirdParty/lua`; license text is distributed with the Lua source.',
    '- Dear ImGui docking branch — `External/imgui-docking`; license text is distributed with that source tree.',
    '- ImGuizmo — `Engine/ImGuizmo.*`; license text is distributed with the source/header provenance.',
    "",
    "## Update policy",
    "",
    "Dependency updates require a deliberate manifest/baseline change, license review, Debug and Release build verification, and a package smoke pass."
)

$directory = Split-Path -Parent $output
New-Item -ItemType Directory -Path $directory -Force | Out-Null
Set-Content -LiteralPath $output -Value $lines -Encoding utf8
Write-Host "Wrote $output"