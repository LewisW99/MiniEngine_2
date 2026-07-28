# Testing

MiniEngine currently uses a small custom C++ test harness in `Tests.exe`.

The choice is intentional for the M4 foundation pass: it avoids adding another dependency while keeping tests runnable from Visual Studio, command line, and the verification script.

## Run

```powershell
.\x64\Debug\Tests.exe
```

List suites:

```powershell
.\x64\Debug\Tests.exe --list-suites
```

Run one or more suites:

```powershell
.\x64\Debug\Tests.exe --suite ECS --suite Jobs
```

Write a JSON report:

```powershell
.\x64\Debug\Tests.exe --report .\Build\Reports\regression-suite.json
```

Build and run through the wrapper:

```powershell
.\tools\run-regression-suite.ps1
```

The wrapper runs suites in isolated processes by default and writes an aggregate report to `Build/Reports/regression-suite.json`. Useful options:

```powershell
.\tools\run-regression-suite.ps1 -Profile smoke
.\tools\run-regression-suite.ps1 -Profile core -SuiteTimeoutSeconds 180
.\tools\run-regression-suite.ps1 -Suite Serialization -SlowSuiteThresholdSeconds 20
.\tools\run-regression-suite.ps1 -Combined
```

Use isolated mode for release-style checks because it can stop a timed-out suite process. Use `-Combined` only for quick local loops when you trust the selected suites.

Machine tuning uses the same executable in a separate command mode:

```powershell
.\x64\Debug\Tests.exe --machine-tune --config .\engine.cfg --report .\Build\Reports\machine-tuning.json --force
```

That mode skips the regression suite, benchmarks allocator candidates plus bounded game-style CPU probes, writes schema-versioned `engine.cfg`, and stores benchmark details in `Build/Reports/machine-tuning.json`. The editor uses it on first launch when `engine.cfg` is missing, stale, fallback-only, or incomplete, and from `Tools > Machine Tuning...` when the user asks to re-tune.

Machine tuning supports bounded workload modes and progress output:

```powershell
.\x64\Debug\Tests.exe --machine-tune --mode quick --config .\Build\Reports\tuning-smoke.cfg --report .\Build\Reports\tuning-smoke.json --progress .\Build\Reports\tuning-smoke-progress.json --force
.\x64\Debug\Tests.exe --machine-tune --mode standard --config .\engine.cfg --report .\Build\Reports\machine-tuning.json --progress .\Build\Reports\machine-tuning-progress.json --force
```

Use `quick` for smoke QA, `standard` for first launch/editor retuning, and `deep` only for deliberate profiling.

To preview the workload without running benchmark probes:

```powershell
.\x64\Debug\Tests.exe --machine-tune --dry-run --mode standard --plan .\Build\Reports\machine-tuning-plan.json
.\tools\write-machine-tuning-plan.ps1 -Mode standard
```

The dry-run plan writes `MiniEngineMachineTuningPlan` JSON and exits before allocator, CPU, renderer-CPU, or job-worker probe loops run.

The real machine-tuning command intentionally takes longer than a normal regression suite because it measures:

- Memory allocation throughput across Linear, Stack, Pool, and standard allocation paths.
- Job worker scaling to choose the `job_worker_count` written to `engine.cfg`.
- 3D transform update loops.
- Visibility-style culling loops.
- Renderer-CPU draw-batch sorting.

Keep those real probes out of default CI/regression runs. The `Machine Tuning` regression suite uses synthetic rows to validate config/report behavior without running the expensive benchmark loop.

Real command smoke check:

```powershell
.\tools\run-machine-tuning-smoke.ps1
```

Inspect a generated or active machine profile:

```powershell
.\tools\inspect-engine-config.ps1 -ConfigPath .\engine.cfg
.\tools\inspect-engine-config.ps1 -ConfigPath .\Build\Reports\machine-tuning-smoke.engine.cfg -ReportPath .\Build\Reports\machine-tuning-smoke.json
```

Or run the full clean verification path:

```powershell
.\tools\verify-debug-x64.ps1 -Clean
```

## Current Suites

- ECS: component array clear/re-add, component manager lifecycle, generational stale handle safety.
- Serialization: scene save/load, entity reference remapping, invalid reference handling.
- Jobs: single jobs, many jobs, parent/child jobs, nested jobs, shutdown drain.
- Project Context: project-root and asset-root path resolution.
- Assets: missing and invalid texture failure reporting.
- Scripting: per-script Lua environment isolation and named callback lookup.
- Engine Smoke: entity/component setup, transform update, scene save/load, second transform update.
- Templates: main-menu/template regression coverage for runtime UI/script component registration.
- Machine Tuning: deterministic config/report contract checks without slow allocator benchmarks.

## Adding Tests

Add focused suites to `Tests.exe` before changing fragile engine behavior. Keep tests deterministic, file-system cleanup scoped to `_MiniEngineTest_*` directories, and avoid requiring an OpenGL context unless the suite is explicitly a renderer smoke test.

## Phase 15–17 Production Evidence

Run the current focused production tools after both solution configurations pass:

    .\tools\run-malformed-input-fuzz.ps1 -Configuration Debug
    .\tools\run-malformed-input-fuzz.ps1 -Configuration Release -ReportPath Build\Reports\malformed-input-fuzz-release.json
    .\tools\run-render-regression.ps1
    .\tools\run-rc-stress.ps1 -Configuration Release -Mode bounded
    .\tools\audit-source-archive.ps1
    .\tools\generate-sbom.ps1

The checked-in PPM render fixtures validate comparator behavior and deterministic CPU-side cases; they are not reference-GPU evidence. Bounded stress is not the eight-hour/100-cycle certification run. RC candidate and sign-off tools leave the gate false until Config/rc-external-evidence.json is populated with evidence for the same build ID.


## Post-RC Phase 19-21 validation

Run the focused suites after building either configuration:

```powershell
.\x64\Debug\Tests.exe --suite "Editor Ownership" --suite "Universal Search" --suite "Visual Graph Interaction"
.\x64\Release\Tests.exe --suite "Editor Ownership" --suite "Universal Search" --suite "Visual Graph Interaction"
.\tools\report-editor-ownership.ps1 -FailOnBudget
```

For manual Phase 21 review, open a visual graph, create `Begin Play -> Set Position` and `Tick -> Rotate` using only the keyboard after opening node search, then repeat with pin dragging. Verify pin filtering, autoconnection, reroute creation, group collapse/movement, undo/redo, minimap framing, breakpoints, watches, diagnostics navigation, and a large graph at the project DPI scale.
