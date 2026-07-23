# Run Binary Release

Use this path when you received a MiniEngine release archive rather than source code.

## Folder Layout

A beta archive should contain:

```text
MiniEngine-<version>-windows-x64/
  Demo.exe
  DLL dependencies
  Samples/
  docs/
  tools/
  Config/
    install_manifest.json
  VERSION
  CHANGELOG.md
  LICENSE
```

## Steps

1. Extract the archive to a writable folder, such as `C:\MiniEngineBeta`.
2. Run `Demo.exe`.
3. Let first-launch machine tuning complete if prompted.
4. Open `Samples/RetroPSXVerticalSlice/RetroPSXVerticalSlice.meproj`.
5. Enter play mode and interact with the orange cube.
6. Package a Development build from Build Settings.
7. Launch the packaged `Game.exe`.

For updates, extract the new archive beside the old one first. Keep projects, saves, logs, and machine-local config until the new build opens your project successfully. See `docs/INSTALL_AND_UPDATE_FLOW.md`.

## What To Send Back

If anything fails, send a diagnostic bundle:

```powershell
.\tools\collect-diagnostics.ps1 -ProjectPath .\Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj
```

Also send `Logs/runtime_metrics.json` from any packaged runtime that launched successfully.
