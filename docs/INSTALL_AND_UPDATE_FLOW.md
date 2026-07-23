# Install And Update Flow

MiniEngine RC builds use a portable-first installer/update contract. The release artifact is still a zip/archive, but every archive should carry enough metadata for a future installer or launcher to verify files, compare versions, and preserve user data safely.

## Install Model

Recommended RC install shape:

```text
MiniEngine-<version>-windows-x64/
  Demo.exe
  VERSION
  README.md
  LICENSE
  CHANGELOG.md
  Config/
    runtime_manifest.json
    package_validation.json
    install_manifest.json
  docs/
  tools/
  Samples/
```

The RC package should not require admin rights. Users can unzip it anywhere, run `Demo.exe`, and keep projects outside the install folder where possible.

## Generate Install Metadata

After creating a package/archive folder:

```powershell
.\tools\write-rc-install-manifest.ps1 -PackageRoot .\PackagedBuild -ReleaseUrl "https://example.invalid/MiniEngine.zip"
```

This writes:

- `Config/install_manifest.json` inside the package.
- `Build/Reports/rc-update-feed.json` for release review or upload.

The manifest records version, channel, platform, install/update policy, payload file count, byte size, and SHA-256 hashes for package files. Runtime-generated folders such as `Logs`, `RuntimeData`, and `Saves` are excluded.

## Verify Install Metadata

Before publishing:

```powershell
.\tools\verify-rc-install-update.ps1 -PackageRoot .\PackagedBuild -Strict
```

The verifier checks:

- Manifest schema and required fields.
- Update feed schema and latest entry.
- Manifest/feed version and package ID agreement.
- Package files exist.
- SHA-256 hashes match.

The report is written to `Build/Reports/rc-install-update-validation.json`.

## Update Policy

For RC, prefer safe side-by-side updates:

1. Install the new archive into a new folder.
2. Launch it once and confirm first-run config/tuning state.
3. Open existing projects from their original location.
4. Only copy machine-local settings such as `engine.cfg` when intentionally preserving them.
5. Keep the previous install folder until the tester confirms their project opens and runs.

Do not overwrite user projects, `Saves`, `Logs`, or machine-local config during an update.

## Future Installer

A future installer or launcher can consume `Config/install_manifest.json` and the update feed without changing engine data formats. The installer should remain a thin shell over this manifest contract: verify, install, preserve user data, and open the editor.
