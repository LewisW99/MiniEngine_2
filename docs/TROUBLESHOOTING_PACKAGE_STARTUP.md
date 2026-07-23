# Troubleshooting: Package Startup Failure

Use this page when an editor project works, but the packaged `Game.exe` fails to launch, exits immediately, or cannot locate runtime files.

## Symptoms

- Packaged `Game.exe` exits immediately.
- Runtime opens but cannot find the startup scene.
- Logs mention missing config, manifest, assets, or scripts.
- `runtime_manifest.json` does not match the files in the package.
- `diagnostic_events.jsonl` contains a startup self-check failure.

## Likely Causes

- `Config/runtime.cfg` points at a startup scene that was not copied.
- `Config/runtime_manifest.json` is stale or incomplete.
- Scripts are referenced from top-level `Scripts/` instead of `Assets/Scripts`.
- The package was moved without all required `Assets`, `Scenes`, `Config`, or `Logs` folders.
- A release profile stripped debug files correctly, but the runtime still depends on one.
- A Development/Release package contains debug DLLs, which now fails package validation.

## Quick Fix

1. Inspect package layout:

```powershell
.\tools\package-clean-machine-audit.ps1 -ProjectPath .\Path\To\Project\Project.meproj
```

2. Confirm the package contains:

```text
Game.exe
Config/runtime.cfg
Config/runtime_manifest.json
Scenes/
Assets/
Logs/
```

3. Open `Logs/runtime.log` and `Logs/diagnostic_events.jsonl`.
4. Collect diagnostics:

```powershell
.\tools\collect-diagnostics.ps1 -ProjectPath .\Path\To\Project\Project.meproj -PackageRoot .\Path\To\Package
```

Send the generated folder with the failure report.

## Verify

For a Development package, confirm:

- `Config/runtime.cfg` contains a project-relative `startup_scene`.
- `Config/runtime_manifest.json` includes `startupScene`, `assets`, `scripts`, and `scenes`.
- `Logs/package_summary.md` lists the expected profile and output folder.
- `Config/package_validation.json` has `dependencyPolicy: release-only` and no `debugDynamicLibraries`.
- `Logs/runtime_metrics.json` appears after a successful launch.

For a Release package, also run the release candidate checks:

```powershell
.\tools\beta-release-candidate.ps1
```

## Evidence

If the issue remains, attach the diagnostic bundle plus:

- `Config/runtime.cfg`
- `Config/runtime_manifest.json`
- `Logs/runtime.log`
- `Logs/diagnostic_events.jsonl`
- `Logs/package_summary.md`
