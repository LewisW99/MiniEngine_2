# Tutorial: Package A Release Build

Goal: make a cleaner package shape for beta distribution checks.

## Editor Path

1. Open Build Settings.
2. Select profile `Release`.
3. Disable the runtime debug console.
4. Keep scripts and assets copied unless you are deliberately testing a stripped package.
5. Save build settings.
6. Build the package.

## Audit

```powershell
.\tools\package-clean-machine-audit.ps1 -ProjectPath .\Path\To\Project\Project.meproj -RequireReleaseStripped
```

If the audit reports development artifacts, remove them or rebuild with Release profile settings.

## Evidence

For beta evidence, record:

- Package folder path.
- Windows version/build.
- GPU and driver.
- Whether Visual C++ redistributable was already installed.
- `Logs/runtime.log`.
- `Logs/runtime_metrics.json`.
- Any diagnostic bundle from failures.
