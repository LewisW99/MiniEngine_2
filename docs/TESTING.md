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

## Post-RC Phase 22 validation

After building either configuration, run:

```powershell
.\x64\Debug\Tests.exe --suite "Visual Graph Semantics"
.\x64\Release\Tests.exe --suite "Visual Graph Semantics"
```

For manual review, open a visual graph and use `Refactor...` to preview/apply a rename, extract a single-entry/single-exit selection, undo it once, and inline the resulting call. Use `Generate Lua` to inspect graph and Lua side by side, write a new `Assets/Scripts/*.lua` path, enter a mapped Lua error line, and confirm navigation selects the originating node. On a disposable entity, confirm detach switches to Lua only after confirmation while retaining `VisualGraphPath`.

## Post-RC Phase 23-25 validation

After building both configurations, run the focused suites:

```powershell
.\x64\Debug\Tests.exe --suite "Lua Authoring" --suite "Scene Workflow" --suite "Prefab Workflow"
.\x64\Release\Tests.exe --suite "Lua Authoring" --suite "Scene Workflow" --suite "Prefab Workflow"
```

Phase 24's bounded automated fixture populates and searches 100,000 hierarchy records and verifies stale generations cannot select reused entity IDs. Phase 25 fixtures cover deterministic nested/variant resolution, all override scopes, comparison states, dependency-cycle and missing-source refusal, reference-safe unpack, and schema backup/recovery.

Manual review should open a project Lua file and type an incomplete API member, then exercise debugger/hot-reload views. In a disposable scene, test typed/saved hierarchy searches, multi-edit, keep-world/local reparenting, selection history, batch component changes, validation fixes, and delete undo. Finally create a base prefab, nested child and variant, compare and apply/revert at each scope, unpack after reviewing scope, and migrate a copied legacy fixture while verifying the backup remains readable.

## Post-RC Phase 26-28 validation

After building both configurations, run the focused suites:

```powershell
.\x64\Debug\Tests.exe --suite "Asset Workflow" --suite "Render Workflow" --suite "Animation Workflow"
.\x64\Release\Tests.exe --suite "Asset Workflow" --suite "Render Workflow" --suite "Animation Workflow"
```

The asset fixture indexes and queries 100,000 records, preserves favorite/recent/tag state across refresh, validates missing/cyclic dependencies, and verifies transactional publication rollback. Rendering fixtures cover shader reachability, Shipping exclusions, material fallback metadata, lighting budgets, bake cancellation/staleness, post-process contribution, LUT comparison, and deterministic golden-manifest lookup. Animation fixtures cover persisted trim bounds, authoring preservation across reimport, shared preview/runtime sampling, transition schema defaults, active-blend interruption protection, event insertion, and tiered skinning budgets.

Manual validation should additionally use real imported assets and a GPU-backed editor: scroll/search the large asset browser, cancel thumbnail and bake work, review reimport diffs, compare material/LUT/profile previews, and inspect retargeting, root motion, blend transitions, event markers, and skinning-budget warnings during playback.

## Post-RC Phase 29-31 validation

Focused suites:

`powershell
.\x64\Debug\Tests.exe --suite "Physics and Navigation Workflow"
.\x64\Debug\Tests.exe --suite "Audio Dialogue and Runtime UI Workflow"
.\x64\Debug\Tests.exe --suite "World Streaming Workflow"
`

Repeat with x64\Release\Tests.exe after the Release build. The suites cover generational collider handles, read-only physics previews, navmesh diagnostics, audio/dialogue/UI lifecycle and serialization, cancellation-safe chunk publication, deterministic persistent handoff, quality budgets, precision evidence, and a bounded 100-cycle large-world fixture.

Manual editor mission:

1. Open Tools > Physics & Navigation and inspect collider handles, masks, query previews, nav sources, tiles, and path diagnostics in Edit and Play.
2. Open Tools > Audio, Dialogue & Runtime UI and validate spatial handles, localization/event fields, safe areas, focus order, and Potato budgets.
3. Open Tools > World Streaming and exercise load, cancellation, failure retry, memory pressure, and origin precision evidence with a project-relative chunk set.

## Post-RC Phase 32-34 validation

After both solution configurations build, run:

`powershell
.\x64\Debug\Tests.exe --suite "Play Mode Workflow" --suite "Project Learning Workflow" --suite "Release Manager Workflow"
.\x64\Release\Tests.exe --suite "Play Mode Workflow" --suite "Project Learning Workflow" --suite "Release Manager Workflow"
.\tools\validate-project-templates.ps1
`

Manual review: create each of the six focused templates in a path containing spaces and non-ASCII characters; use F1 Show Me actions; play, pause, frame-step, fixed-step, record a replay, stop, inspect the diff, and verify prefab fields cannot be selected. Generate an autosave, restart, and open the recovered copy without saving it. Finally package Development and Shipping, inspect why-included/excluded rows and a build-ID diff, verify symbol/update state, copy both commands, and launch the package through the external-smoke action.

The 100-cycle automated fixture is bounded model evidence. Reference-hardware race/leak observation, real GPU/editor UX, signed update trust, installer behavior, and clean-machine package launch remain external manual evidence.