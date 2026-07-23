# Tutorial: Package A Development Build

Goal: make a package that is friendly to debug during beta QA.

## Editor Path

1. Open Build Settings.
2. Select profile `Development`.
3. Keep `includeDebugConsole` enabled.
4. Include `Scenes/Main.scene`.
5. Set the startup scene.
6. Save build settings.
7. Build the project package.

## Command-Line Audit

After packaging:

```powershell
.\tools\package-clean-machine-audit.ps1 -ProjectPath .\Path\To\Project\Project.meproj
.\tools\summarize-runtime-metrics.ps1 -RuntimeMetricsPath .\Path\To\Package\Logs\runtime_metrics.json
```

## Manual Run

Launch `Game.exe` from the package folder. Confirm:

- Runtime starts without the editor.
- `Logs/runtime.log` is created.
- `Logs/runtime_metrics.json` is created after shutdown.
- `Logs/diagnostic_events.jsonl` records startup and shutdown events.

## Next

Continue with `docs/TUTORIAL_PACKAGE_RELEASE.md`.
