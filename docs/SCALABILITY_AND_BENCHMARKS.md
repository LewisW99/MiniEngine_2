# Scalability And Performance Evidence

Release-candidate Phase 14 keeps three decisions separate:

1. A render profile selects the visual model, such as Modern Balanced or PSX Authentic.
2. A quality preset selects resource and frame budgets: Potato, Low, Balanced, High, or Ultra.
3. A hardware capability tier records which graphics paths can execute: Baseline, Mainstream, or Enhanced.

`ScalabilityResolver` is the only layer that combines them. A low-end machine can therefore retain a chosen visual style while reducing shadows, particles, texture/mesh residency, background work, audio voices, LOD detail, and resolution scale. Unsupported effects produce explicit fallbacks rather than silently changing the selected style.

## Hardware probe and quality assets

`HardwareProfile` records logical and physical CPU cores, RAM, estimated VRAM, GPU vendor/renderer, display information, graphics capabilities, tier, and probe notes. On Windows, physical topology comes from `GetLogicalProcessorInformationEx` when available; the resolver does not infer capability from thread count alone.

Quality data is versioned in `Engine/QualityPresets/*.qualitypreset` and copied beside all executables. The assets are editable without changing render profiles. `HardwareProfile::ToJson` and `ScalabilityResolution::ToJson` provide auditable startup evidence.

## Runtime adaptation

- `DynamicResolutionController` uses a rolling frame-time window and separate up/down hysteresis.
- `LodSelector` selects screen-size LODs and applies the active quality bias.
- Renderer particle capacity, audio voices, streaming residency, and background-job budgets use the resolved preset.
- Capability fallbacks remain visible in renderer diagnostics.

## Deterministic benchmark suite

Eight versioned scenarios live in `Samples/PerformanceBenchmarks/Scenarios`:

- draw/material stress;
- entity/transform stress;
- lighting/shadow stress;
- particles/transparency;
- streaming traversal;
- physics bodies;
- script/visual-graph update;
- combined representative gameplay.

Every scenario supplies a deterministic seed, warm-up frames, sample frames, and explicit content counts. `PerformanceBenchmark` records median CPU/GPU/load time, one-percent-low FPS, maximum hitch, peak resident memory, estimated VRAM, and draw calls, then writes JSON atomically.

Validate fixture structure with:

```powershell
.\tools\validate-performance-scenarios.ps1
```

Capture and compare results with the existing performance tools described in `docs/PERFORMANCE.md`. Reference result records cover low-end, mainstream, and high-end classes and must identify the exact hardware and build.

## Evidence boundary

The code, deterministic fixtures, schema validation, counters, and report format are automated. Real measurements on three physical hardware classes are release evidence and cannot be substituted with synthetic values or a single development machine. `reference-results.template.json` deliberately remains `measurement-required` until those runs are attached.
