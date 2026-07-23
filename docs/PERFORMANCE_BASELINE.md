# Performance Baseline

Use this file to keep performance measurable instead of anecdotal. Record numbers before and after renderer, asset, scene loading, packaging, or editor loop changes.

## Baseline Targets To Track

| Metric | How To Measure | Current Status |
|---|---|---|
| Editor startup time | Launch `Demo.exe` and time to first editor frame | Manual capture needed |
| Empty scene FPS | Open a new project scene and watch renderer stats | Manual capture needed |
| Sample scene FPS | Open `Samples/RetroPSXVerticalSlice` and enter play mode | Manual capture needed |
| Runtime frame/load timing | Launch a packaged/runtime build and inspect `Logs/runtime_metrics.json` | Runtime telemetry available |
| Scene load time | Load a representative `.scene` file in runtime mode | Runtime telemetry available |
| Asset scan/import time | Refresh asset database on a known project | Manual capture needed |
| Memory usage | `Logs/runtime_metrics.json` plus summary report on Windows | Runtime telemetry available |
| Draw calls | Scene view renderer stats | Available |
| Visible meshes | Scene view renderer stats | Available |
| Triangle count | Scene view renderer stats | Available |
| Material switches | Scene view renderer stats | Available |
| GPU frame time | Scene view renderer stats when timer queries are supported | Optional |
| Static package/build shape | `tools/capture-performance-baseline.ps1` | Scripted capture available |
| Runtime summary | `tools/summarize-runtime-metrics.ps1` | Scripted summary available |
| Regression comparison | `tools/compare-performance-captures.ps1` | Scripted comparison available |

## Static Baseline Script

```powershell
.\tools\capture-performance-baseline.ps1 -ProjectPath .\Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj
```

The script writes `Build/Reports/performance-baseline.json`, which is intentionally ignored as generated output. It records build output sizes, package file count/size, sample startup-scene entity counts, renderable entity count, and recognized asset count. This is not a substitute for startup/FPS/memory telemetry, but it gives release QA a repeatable baseline artifact today.

## Runtime Metrics

Packaged/runtime launches write `Logs/runtime_metrics.json` on shutdown. Use it alongside the static baseline when you need timing data from a real run: project load time, scene load time, total runtime time, frame count, average frame time, max frame time, and Windows memory counters where available. Scene-view GPU timing is available when OpenGL timer queries are supported; packaged runtime metrics do not yet record GPU timings.

Summarize a runtime metrics file:

```powershell
.\tools\summarize-runtime-metrics.ps1 -RuntimeMetricsPath .\Samples\RetroPSXVerticalSlice\PackagedBuild\Logs\runtime_metrics.json
```

Compare two captures:

```powershell
.\tools\compare-performance-captures.ps1 -BaselinePath .\Build\Reports\baseline.json -CandidatePath .\Build\Reports\candidate.json
```

For the beta workflow, see `docs/PERFORMANCE_BETA.md`.

## Machine Tuning Report

`Tests.exe --machine-tune` writes `Build/Reports/machine-tuning.json`. This report is machine-local and records allocator benchmark rows, job worker scaling, transform-update probes, visibility-style culling probes, draw-batch sorting probes, aggregate scores, category totals, startup profile, decision summary, recommendations, and a short `probeSummary` used by the editor UI. The command also writes the selected allocator and `job_worker_count` to schema-versioned `engine.cfg`. Keep generated reports out of source control unless you are intentionally attaching one to a release/debug note.

Tuning modes:

- `quick`: bounded real-command smoke checks.
- `standard`: first-launch and editor retuning default.
- `deep`: deliberate profiling only.

When `--progress <path>` is provided, the command also writes a small progress JSON file with the current phase, mode, completion ratio, elapsed time, and estimated remaining time.

Use `tools/inspect-engine-config.ps1` when you need to validate an active or generated machine profile before comparing benchmark results.

Use `tools/write-machine-tuning-plan.ps1` when you want to review the workload shape, worker candidates, output paths, and safety notes without collecting new benchmark numbers.

## Recording Rules

- Record machine, GPU, driver version, build config, resolution, and render profile.
- Measure Debug and Release separately.
- Keep raw captures out of source control unless they are small, intentional baseline notes.
- Do not optimize based on one-off numbers. Confirm repeated regressions first.

## Suggested Baseline Note Format

```text
Date:
Commit:
Machine:
GPU/Driver:
Build:
Scene:
Render profile:
Startup time:
Average FPS:
Draw calls:
Visible meshes:
Triangles:
Memory:
Notes:
```
