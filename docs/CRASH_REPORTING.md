# Crash Reporting And Triage

MiniEngine does not have automated crash upload yet. For now, crash handling is local and explicit.

## Where To Look

- Editor/runtime console output.
- `Logs/runtime.log` in packaged builds.
- `Logs/diagnostic_events.jsonl` for startup, package self-check, project load, scene load, and shutdown breadcrumbs.
- `Logs/package_report.txt` after building a project package.
- `Logs/package_summary.md` and `Config/package_validation.json` after building a project package.
- `Logs/fatal_error.json` after a top-level editor/runtime exception.
- `Logs/CrashReports/*.json` for timestamped local fatal reports, including Windows native unhandled exceptions when the process reaches the top-level filter.
- Visual Studio call stack and exception message.
- The exact project, scene, asset, or script that triggered the crash.

## Diagnostic Bundle

For beta triage, collect one local diagnostic folder:

```powershell
.\tools\collect-diagnostics.ps1 -ProjectPath .\Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj
```

When diagnosing a package, pass the package folder too:

```powershell
.\tools\collect-diagnostics.ps1 -ProjectPath path\to\Project.meproj -PackageRoot path\to\PackagedBuild -Label "package-startup-crash" -Notes "Describe the exact action before the failure."
```

The bundle is written under `Build/Reports/diagnostics` and includes project metadata, selected reports, package logs, runtime metrics, diagnostic events, package manifests, package validation, fatal error reports, timestamped crash reports when present, machine summary, and git status.

## Crash Report QA

To verify the crash reporter without crashing the editor:

```powershell
.\x64\Debug\Demo.exe --simulate-crash-report
```

Expected output:

- `x64/Debug/Logs/fatal_error.json`
- `x64/Debug/Logs/CrashReports/<timestamp>-fatal-error.json`
- `x64/Debug/Logs/diagnostic_events.jsonl` contains `crash_report_simulation_requested`

Then collect it:

```powershell
.\tools\collect-diagnostics.ps1 -EditorLogRoot .\x64\Debug\Logs -Label "crash-report-simulation"
```

## Useful Crash Report Details

- MiniEngine version from `VERSION`.
- Build configuration, usually `Debug|x64`.
- Exact action taken before the crash.
- Whether it happens after a fresh editor launch.
- Whether it happens in the sample project.
- Scene, prefab, project, save-game, or asset metadata file involved.
- Call stack top frames, especially engine/editor source lines.

## Triage Policy

1. Fix data loss and startup/package crashes first.
2. Fix repeatable scene load, project creation, and JSON parse failures before cosmetic issues.
3. Add defensive validation around malformed project data when it prevents a crash.
4. Add regression tests when the touched system is in the test harness and tests are being run for that milestone.
5. Update `docs/MIGRATIONS.md` when the fix changes saved data behavior.
