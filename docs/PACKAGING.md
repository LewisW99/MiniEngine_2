# Packaging

MiniEngine packages a playable Windows project build by copying the editor/runtime launcher as `Game.exe` and writing runtime config beside it.

## Build Settings

Open the editor Build Settings panel to configure:

- build output folder
- runtime identifier
- build profile: `DebugGame`, `Development`, or `Release`
- window width and height
- fullscreen
- render profile: `Modern` or `RetroPSX`
- whether to copy assets and scripts
- whether to show the runtime debug console overlay
- included scenes and startup scene

The settings are stored in the project `.meproj` under `buildProfile`.

## Package Folder

The current package layout is:

```text
PackagedBuild/
  Game.exe
  Assets/
    Scripts/
  Scenes/
  Config/
    game.cfg
    runtime.cfg
    runtime_manifest.json
    package_validation.json
  RuntimeData/
  Logs/
    package_report.txt
    package_summary.md
```

Dependency DLLs are profile-aware:

- `DebugGame` packages may copy debug DLLs from the local build output so developers can diagnose local issues.
- `Development` and `Release` packages prefer release DLLs from `vcpkg_installed/x64-windows/bin` and treat debug DLLs such as `SDL2d.dll`, `glew32d.dll`, `zlibd1.dll`, or `*-mtd.dll` as validation failures.

This keeps tester-facing packages smaller and avoids shipping debug runtime payloads by accident. The package report records copied files, skipped debug DLLs, copied DLL count, total package size, and dynamic-library size. The package summary is the human-readable build receipt, while `Config/package_validation.json` is the machine-readable pass/fail result for required files, local path leaks, and debug DLL policy.

Use `DebugGame` only for local debugging. Use `Development` for tester builds and `Release` for release-candidate packages.

For a no-launch package smoke check:

```powershell
.\tools\package-smoke.ps1 -ProjectPath .\Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj -CleanPackage
```

Package smoke runs package preflight and the clean-machine package audit. To audit an existing package folder without rebuilding it:

```powershell
.\tools\package-clean-machine-audit.ps1 -ProjectPath .\Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj
```

Add `-Launch` only for an interactive/manual smoke run; the default release QA path does not launch the packaged game.

Development package launch smoke is opt-in:

```powershell
.\tools\package-smoke.ps1 -ProjectPath .\Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj -CleanPackage -Launch
```

## Runtime Config

`Config/runtime.cfg` controls packaged launch:

- `startup_scene`
- `asset_dir`
- `config_dir`
- `window_width`
- `window_height`
- `fullscreen`
- `render_profile`
- `include_debug_console`

When launched as `Game.exe`, the app switches to runtime mode automatically, resolves paths relative to the package folder, and runs a startup self-check for `runtime.cfg`, `runtime_manifest.json`, the asset directory, and the startup scene.

## Runtime Logging

Packaged runtime logs are written to `Logs/runtime.log`. The log includes MiniEngine version, project/runtime root, OpenGL version, GPU vendor, and renderer string. Startup and shutdown breadcrumbs are appended to `Logs/diagnostic_events.jsonl`. Top-level exceptions are caught, shown through a fatal error dialog on Windows, and written to `Logs/fatal_error.json` plus timestamped `Logs/CrashReports/*.json` for diagnostic bundles.

Before publishing an RC archive, generate and verify install/update metadata:

```powershell
.\tools\write-rc-install-manifest.ps1 -PackageRoot .\PackagedBuild
.\tools\verify-rc-install-update.ps1 -PackageRoot .\PackagedBuild -Strict
```

Runtime/package mode also writes `Logs/runtime_metrics.json` on shutdown. The metrics file records MiniEngine version, runtime identifier, render profile, loaded scene, total runtime time, project load time, scene load time, frame count, average frame time, max frame time, and Windows memory counters when available.

## Package Size

If a basic package is unexpectedly large, check:

1. Build Settings uses `Development` or `Release`, not `DebugGame`.
2. `vcpkg_installed/x64-windows/bin` contains release DLLs such as `SDL2.dll`, `glew32.dll`, and `assimp-vc145-mt.dll`.
3. `Config/package_validation.json` has `dependencyPolicy` set to `release-only` and an empty `debugDynamicLibraries` array.
4. `Logs/package_summary.md` shows the total package size and dynamic-library size.

Typical large offenders are debug dependency DLLs. For example, debug Assimp can be several times larger than the release Assimp DLL. The packager now skips debug DLLs for Development/Release packages and reports how many were skipped.

## Cooked Runtime Package

Package builds now invoke `MiniAssetWorker.exe` through a structured request/response process boundary. A successful package requires `Cooked/cooked_assets.json` and includes the dependency-light `MiniEnginePlayer.exe`. The player reads only the package-relative cooked manifest and versioned cooked envelopes; it does not link MiniEngine editor, Assimp, or authoring importer code.

The package layout additionally contains:

```text
PackagedBuild/
  MiniEnginePlayer.exe
  Cooked/
    cooked_assets.json
    Data/
      <asset-guid>.cooked
```

`Config/runtime.cfg` records `cooked_dir = Cooked`. Authoring `Game.exe` compatibility remains available while systems are migrated incrementally to native cooked payload readers.

## Lua 2.0 Packaging

The isolated asset worker compiles `.lua` sources into versioned `LuaBytecode` cooked envelopes using the bundled Lua compiler. Symbols are retained by default for script line diagnostics. `stripDebugSymbols: true` in asset metadata is an explicit opt-in. Bytecode is regenerated when source/settings/importer inputs change and is not portable across unrelated Lua VM versions. Player-facing APIs contain no editor host functions.

## Deterministic Phase 15 Package Contract

Shipping builds now write Config/package_manifest.json with SHA-256 file hashes, file roles, engine version, configuration, distribution, platform, dependency policy, and deterministic build ID. The package is built from referenced assets plus explicit loose inclusions; missing and cyclic dependencies block publication. Shipping strips authoring assets, source scripts, debug UI, and excluded content according to profile policy.

Use tools/run-phase15-release-smoke.ps1 against an existing package to verify the signed update model, install/repair/uninstall preservation, corruption rejection, and Unicode path handling. Use tools/validate-crash-report-privacy.ps1 to launch the package crash simulation and reject personal or rooted paths. Release symbols are exported separately with tools/export-symbol-archive.ps1 and indexed by the exact build ID.

MiniEnginePlayer.exe validates the package manifest and reads package-relative cooked data only. Game.exe remains the full gameplay launcher during incremental cooked-runtime migration. Production signing and clean-VM installer evidence are external release gates.

## In-editor Release Manager

Open **Build > Release Manager** to inspect the current Config/package_manifest.json using the same C++ model that validates command-line package output. The panel shows Development/Shipping policy, asset dependency blockers, debug-runtime and signature-policy failures, why each project/package file is included or excluded, separate symbol status, update channel and rollback history, and build-ID package differences.

Set package diff baseline holds an explicit manifest snapshot; it does not depend on transient editor selection. Stage and launch external smoke copies the declared package to the operating-system temporary directory under its build ID and launches only a manifest-declared executable. The source package is not mutated. Shipping publication remains blocked when the package contains an obvious debug-postfix DLL or the configured update signature policy is invalid.