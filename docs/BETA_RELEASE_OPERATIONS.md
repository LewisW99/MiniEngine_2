# Beta Release Operations

MiniEngine beta releases should be auditable from a clean runner or a clearly documented release machine.

## CI Expectations

The release QA workflow should:

- Run on Windows.
- Restore or cache dependencies predictably.
- Run no-launch QA.
- Validate package manifests.
- Upload `Build/Reports` as artifacts.

Current workflow:

```text
.github/workflows/qa-release.yml
```

## Local Candidate Command

Before tagging a beta candidate:

```powershell
.\tools\beta-release-candidate.ps1 -ProjectPath .\Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj
```

Use `-RequireExternal` only when real external tester evidence is ready.

## Version Consistency

The candidate check compares:

- `VERSION`
- `Engine/Version.h`
- Sample project `engineVersion`
- `CHANGELOG.md`
- Required docs and release notes template

## Archive

Use `docs/BETA_RELEASE_ARCHIVE.md` as the target layout before uploading a beta zip.

## Install And Update Metadata

Before any RC archive leaves the release machine, generate and verify install/update metadata:

```powershell
.\tools\write-rc-install-manifest.ps1 -PackageRoot .\PackagedBuild -ReleaseUrl "<release-asset-url>"
.\tools\verify-rc-install-update.ps1 -PackageRoot .\PackagedBuild -Strict
```

This produces `Config/install_manifest.json` in the package and `Build/Reports/rc-update-feed.json` for the release notes or future launcher. The package should remain portable-first: no admin install, no automatic overwrite of projects, saves, logs, or machine-local config. See `docs/INSTALL_AND_UPDATE_FLOW.md`.
