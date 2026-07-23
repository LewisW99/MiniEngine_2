# Build From Source

Use this path when you cloned the repository and want to run the editor from Visual Studio.

## Requirements

- Windows 10 or 11.
- Visual Studio 2026 with Desktop development with C++.
- Windows SDK 10.0 or newer.
- Git.
- vcpkg with the `x64-windows` triplet.
- `External/imgui-docking` present in the repo.

## Steps

1. Open PowerShell at the repo root.
2. Restore dependencies:

```powershell
vcpkg install --triplet x64-windows
```

3. Open `MiniEngine.sln`.
4. Select `Debug|x64`.
5. Set `Demo` as the startup project.
6. Build `Demo`.
7. Launch `x64/Debug/Demo.exe`.

For editor/runtime work without building the test executable:

```powershell
.\tools\build-editor-x64.ps1
```

For a build-only Demo plus Engine check:

```powershell
.\tools\verify-debug-x64.ps1 -DemoOnly
```

## First Launch

On the first run, MiniEngine checks `engine.cfg`. If the file is missing or incomplete, the editor runs machine tuning through `Tests.exe --machine-tune`, writes the local config, and continues. You can preview that workload without benchmarks:

```powershell
.\tools\write-machine-tuning-plan.ps1 -Mode standard
```

## Expected Result

The editor opens to the startup screen. From there, create a project, open the Retro PSX sample, or continue through `docs/TUTORIAL_CREATE_PROJECT.md`.
