# Building MiniEngine

MiniEngine is currently a Visual Studio 2026, C++17, Windows-first project.

## Supported Path

- Configuration: `Debug` or `Release`
- Platform: `x64`
- IDE: Visual Studio 2026
- Toolset: x64 projects use the VS 2026 `v145` platform toolset
- Runtime dependencies: restored through vcpkg or a repo-local `vcpkg_installed` folder

## One-Time Setup

1. Install Visual Studio 2026 with Desktop development with C++.
2. Install vcpkg.
3. Set `VCPKG_ROOT` to the vcpkg checkout.
4. From the repo root, restore dependencies:

```powershell
vcpkg install --triplet x64-windows
```

5. Ensure the ImGui docking source tree exists at:

```text
External/imgui-docking
```

The current Visual Studio projects compile ImGui docking source files directly from that folder.

## Visual Studio Build

1. Open `MiniEngine.sln`.
2. Select `Debug|x64`.
3. Set `Demo` as the startup project.
4. Build `Demo`. It builds Lua and Engine first.
5. Run `x64/Debug/Demo.exe` for the editor.
6. Run `x64/Debug/Tests.exe` only when you explicitly want regression tests.

For editor/runtime work that should avoid the Tests project entirely, open `MiniEngine.Editor.slnf` or build `Demo.vcxproj` directly.

If Visual Studio is building the entire solution in parallel and reports silent project cancellation, set **Tools > Options > Projects and Solutions > Build and Run > maximum number of parallel project builds** to `1` for this solution, or build the `Demo` project directly. The project files avoid compiler PDB writes, but the full solution still contains multiple top-level projects that can be scheduled aggressively by MSBuild 18.

## Command-Line Build

```powershell
& "C:\Program Files\Microsoft Visual Studio\18\Community\MSBuild\Current\Bin\amd64\MSBuild.exe" Demo\Demo.vcxproj /p:Configuration=Debug /p:Platform=x64 /m /nodeReuse:false /v:minimal
```

For a full solution build, keep `/m:1` for now:

```powershell
& "C:\Program Files\Microsoft Visual Studio\18\Community\MSBuild\Current\Bin\amd64\MSBuild.exe" MiniEngine.sln /p:Configuration=Debug /p:Platform=x64 /m:1 /nodeReuse:false /v:minimal
```

Build outputs are written to the repo-level `x64/<Configuration>/` folder. Compiler intermediates are written to `Build/Intermediate/<Project>/<Platform>/<Configuration>/`, which is ignored by Git. This keeps Visual Studio object/PDB/tlog files out of `Engine/`, `Demo/`, and `Tests/` source folders.

Debug builds intentionally use embedded object debug information (`/Z7`) instead of shared compiler PDB writes. Do not change Lua or the main projects back to `/ZI` while this centralized intermediate layout is in use; Visual Studio can launch many compiles at once and produce hundreds of `cannot update program database` errors.

If Visual Studio reports tracker/database, `.tlog`, `.pdb`, or `Cannot open compiler generated file` errors, close any running `Demo.exe`/`Tests.exe`/Visual Studio build, then run:

```powershell
.\tools\verify-debug-x64.ps1 -Clean -SkipTests
```

For a build-only Demo plus Engine check that does not build tests and does not launch any executable, run:

```powershell
.\tools\verify-debug-x64.ps1 -DemoOnly
```

The direct editor/runtime build wrapper does the same project-level build without touching Tests:

```powershell
.\tools\build-editor-x64.ps1
```

For the full no-launch release QA pass, run:

```powershell
.\tools\qa-release.ps1 -Clean
```

This builds Demo plus Engine, runs migration smoke, builds the sample project package, validates project data/assets, checks release readiness, and captures `Build/Reports/performance-baseline.json`.

## Machine Tuning

`Tests.exe` has two roles:

- With no arguments, it runs the regression suite.
- With `--machine-tune`, it benchmarks allocator candidates, job worker scaling, and bounded game-style CPU probes, then writes the schema-versioned machine-local engine config used at startup, including allocator sizing and job worker count.

The editor runs machine tuning automatically on first launch when `engine.cfg` is missing, stale, fallback-only, or incomplete. To run the tuning command directly after building `Tests.exe`:

```powershell
.\x64\Debug\Tests.exe --machine-tune --config .\engine.cfg --report .\Build\Reports\machine-tuning.json --force
```

Useful tuning options:

- `--mode quick`: real tuning smoke checks and temporary reports.
- `--mode standard`: default first-launch/editor retuning workload.
- `--mode deep`: opt-in profiling workload.
- `--progress <path>`: writes phase/progress JSON for the editor UI.
- `--dry-run --plan <path>`: writes a no-benchmark tuning plan and exits before probes run.

To preview the tuning workload without running benchmarks:

```powershell
.\tools\write-machine-tuning-plan.ps1 -Mode standard
```

For a safe quick-mode smoke run that does not touch your active `engine.cfg`:

```powershell
.\tools\run-machine-tuning-smoke.ps1
```

To inspect a machine profile without launching the editor:

```powershell
.\tools\inspect-engine-config.ps1 -ConfigPath .\engine.cfg
```

To rerun it from the editor, use `Tools > Machine Tuning...`. The editor prompts for restart because allocator selection is applied during startup.

If the same tracker/database errors are present and you want the targeted clean path, run:

```powershell
.\tools\verify-debug-x64.ps1 -Clean -DemoOnly
```

The clean step deletes only verified generated output/intermediate folders inside the repo and also stops stale MSBuild/compiler/PDB helper processes before rebuilding.

## Shared Project Settings

Dependency and compiler settings are centralized in:

```text
Build/MiniEngine.Dependencies.props
```

Do not add personal include/library paths to `.vcxproj` files. Add repo-relative properties or environment-variable-based paths to the shared props file instead.

## Tests

After building:

```powershell
.\x64\Debug\Tests.exe
```

For suite listing/filtering and JSON report output:

```powershell
.\tools\run-regression-suite.ps1
.\tools\run-regression-suite.ps1 -ListSuites
.\tools\run-regression-suite.ps1 -Suite ECS,Jobs
.\tools\run-regression-suite.ps1 -Profile smoke
```

The wrapper runs suites as isolated processes by default, applies per-suite timeouts, and writes `Build/Reports/regression-suite.json`.

For the fastest repeatable local verification:

```powershell
.\tools\verify-debug-x64.ps1 -Clean
```

Allocator benchmarks are opt-in because they are slow:

```powershell
$env:MINIENGINE_RUN_ALLOCATOR_BENCHMARKS = "1"
.\x64\Debug\Tests.exe
```

Prefer `Tests.exe --machine-tune` for normal machine profile updates; the environment variable path is retained for legacy benchmark runs inside the full regression executable.

## Cleaning Generated Output

Generated build folders and compiler outputs are ignored by `.gitignore`. Safe generated folders include:

- `x64/`
- `Debug/`
- `Release/`
- `Build/Intermediate/`
- `Engine/**/x64/`
- `Demo/**/x64/`
- `Tests/**/x64/`

Do not delete source folders such as `Build/`, `Engine/`, `Demo/`, `Tests/`, or `External/imgui-docking`.
