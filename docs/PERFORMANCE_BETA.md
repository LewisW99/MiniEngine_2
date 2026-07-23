# Performance Beta Workflow

MiniEngine beta performance work is evidence-driven. A tester should be able to capture one folder of metrics, compare it with an earlier capture, and explain whether the engine became slower, larger, or more memory hungry.

## What To Capture

- Editor scene view frame time and FPS from the Scene toolbar.
- Renderer stats: draw calls, visible meshes, submitted meshes, triangles, texture binds, material switches, render target size, optional GPU frame time, and live GL resource counts.
- Packaged runtime `Logs/runtime_metrics.json` after shutdown.
- Static package/project shape from `tools/capture-performance-baseline.ps1`.
- Machine tuning reports from `Build/Reports/machine-tuning.json` only when the tester intentionally runs tuning.

## Runtime Summary

```powershell
.\tools\summarize-runtime-metrics.ps1 -RuntimeMetricsPath .\Samples\RetroPSXVerticalSlice\PackagedBuild\Logs\runtime_metrics.json
```

The summary writes JSON and Markdown under `Build/Reports`. It records runtime duration, load timings, frame count, average frame time, max frame time, average FPS, and memory counters when the runtime build includes them.

For beta evidence, aim for a five-minute Development package run:

```powershell
.\tools\summarize-runtime-metrics.ps1 `
  -RuntimeMetricsPath .\MyPackage\Logs\runtime_metrics.json `
  -LongRunSeconds 300
```

## Capture Comparison

```powershell
.\tools\compare-performance-captures.ps1 `
  -BaselinePath .\Build\Reports\baseline-runtime-summary.json `
  -CandidatePath .\Build\Reports\candidate-runtime-summary.json
```

The comparison accepts runtime summaries or static performance baselines. It compares matching fields and writes `Build/Reports/performance-regression-report.json` plus Markdown.

Regression defaults:

- Average and max frame time: warn above 10% slower.
- Peak memory and package size: warn above 15% larger.
- Scene/package counts: report changes without failing the run.

## Machine Tiers

Use these as early beta targets, then replace them with real tester data:

| Tier | Target |
|---|---|
| Low-end Windows PC | 1280x720 Retro PSX sample, average frame under 33 ms, no repeated memory growth across a five-minute run |
| Mid-range Windows PC | 1280x720 Retro PSX sample, average frame near 16.7 ms, package startup and scene load under one second after disk cache warm-up |
| Dev machine | Debug editor stays interactive while showing renderer stats, packaged Development runtime produces logs and metrics every run |

## No-Launch Smoke

```powershell
.\tools\run-performance-beta-smoke.ps1
```

This does not run the engine or benchmarks. It creates disposable captures, summarizes runtime metrics, compares a candidate against a baseline, and verifies that the B9 report format is usable.
