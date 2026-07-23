# Beta Release Archive Layout

A beta archive should be boring, predictable, and easy to inspect.

```text
MiniEngine-<version>-windows-x64/
  Demo.exe
  SDL2.dll
  glew32.dll
  assimp*.dll
  other runtime DLLs
  VERSION
  CHANGELOG.md
  LICENSE
  README.md
  docs/
  tools/
  Config/
    install_manifest.json
  Samples/
    RetroPSXVerticalSlice/
  Build/
    Reports/
      beta-release-candidate.json
      rc-install-update-validation.json
      rc-update-feed.json
      performance-baseline.json
      alpha-readiness.json
```

Do not include:

- `Build/Intermediate/`
- compiler `.obj`, `.pdb`, `.ilk`, `.tlog`, or `.recipe` files
- local `engine.cfg`
- benchmark CSVs
- personal projects

Before upload, inspect the archive with:

```powershell
.\tools\beta-release-candidate.ps1
.\tools\write-rc-install-manifest.ps1 -PackageRoot .\PackagedBuild
.\tools\verify-rc-install-update.ps1 -PackageRoot .\PackagedBuild -Strict
```
