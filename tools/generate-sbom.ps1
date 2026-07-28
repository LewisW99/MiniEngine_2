param(
    [string]$OutputPath = "Build\Reports\MiniEngine.spdx.json"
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
$manifestPath = Join-Path $repo "vcpkg.json"
$configurationPath = Join-Path $repo "vcpkg-configuration.json"
$manifest = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
$configuration = if (Test-Path -LiteralPath $configurationPath) {
    Get-Content -LiteralPath $configurationPath -Raw | ConvertFrom-Json
} else { $null }

$revision = (Invoke-Git @("-C", $repo.Path, "rev-parse", "HEAD")).Trim()
$namespaceId = "https://miniengine.local/spdx/$revision"
$packages = New-Object System.Collections.Generic.List[object]
$packages.Add([ordered]@{
    SPDXID = "SPDXRef-Package-MiniEngine"
    name = "MiniEngine"
    versionInfo = [string]$manifest.version
    downloadLocation = "NOASSERTION"
    filesAnalyzed = $false
    licenseConcluded = "NOASSERTION"
    licenseDeclared = "NOASSERTION"
    supplier = "Organization: MiniEngine contributors"
})

$dependencyNames = foreach ($dependency in @($manifest.dependencies)) {
    if ($dependency -is [string]) { $dependency } else { [string]$dependency.name }
}
foreach ($name in @($dependencyNames | Sort-Object -Unique)) {
    $safe = $name -replace '[^A-Za-z0-9.-]', '-'
    $packages.Add([ordered]@{
        SPDXID = "SPDXRef-Package-vcpkg-$safe"
        name = $name
        versionInfo = "resolved-by-vcpkg-baseline"
        downloadLocation = "NOASSERTION"
        filesAnalyzed = $false
        licenseConcluded = "NOASSERTION"
        licenseDeclared = "NOASSERTION"
        supplier = "NOASSERTION"
        externalRefs = @([ordered]@{
            referenceCategory = "PACKAGE-MANAGER"
            referenceType = "purl"
            referenceLocator = "pkg:vcpkg/$name"
        })
    })
}

$relationships = foreach ($package in @($packages | Select-Object -Skip 1)) {
    [ordered]@{
        spdxElementId = "SPDXRef-Package-MiniEngine"
        relationshipType = "DEPENDS_ON"
        relatedSpdxElement = $package.SPDXID
    }
}
$document = [ordered]@{
    spdxVersion = "SPDX-2.3"
    dataLicense = "CC0-1.0"
    SPDXID = "SPDXRef-DOCUMENT"
    name = "MiniEngine-$revision"
    documentNamespace = $namespaceId
    creationInfo = [ordered]@{
        created = (Get-Date).ToUniversalTime().ToString("yyyy-MM-ddTHH:mm:ssZ")
        creators = @("Tool: MiniEngine-generate-sbom.ps1")
        comment = "Dependency identities come from manifest mode; authoritative versions and licences must be reconciled with the installed vcpkg status in release CI."
    }
    packages = @($packages.GetEnumerator())
    relationships = @($relationships)
    annotations = @([ordered]@{
        annotationDate = (Get-Date).ToUniversalTime().ToString("yyyy-MM-ddTHH:mm:ssZ")
        annotationType = "OTHER"
        annotator = "Tool: MiniEngine-generate-sbom.ps1"
        comment = if ($null -ne $configuration) { "vcpkg registry baseline/configuration is present." } else { "No vcpkg-configuration.json was present." }
    })
}
$output = if ([IO.Path]::IsPathRooted($OutputPath)) { $OutputPath } else { Join-Path $repo $OutputPath }
New-Item -ItemType Directory -Path (Split-Path -Parent $output) -Force | Out-Null
$document | ConvertTo-Json -Depth 12 | Set-Content -LiteralPath $output -Encoding utf8
Write-Host "SPDX SBOM generated: $output"
