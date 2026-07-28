# Test Architecture and Production Evidence

## Purpose

MiniEngine separates reproducible automated evidence from hardware, installer, signing, soak, and external-user certification. A green local or CI run means the checked-in contracts passed; it never implies that an external evidence item was performed.

## Test layers

1. `MiniTest.h` is the lightweight first-party unit layer. It coexists with `TestHarness` and lets focused cases fail with an explanatory exception without forcing a wholesale migration.
2. `Tests.exe` remains the integration entry point. Existing suites cover handles/ECS, allocators, paths, jobs, metadata, serialization/migrations, assets, Lua and visual graphs, maths/culling, lighting, profiles, renderer foundations, runtime lifecycle, cooking, package manifests, and editor behavior.
3. Process tests exercise `Demo.exe`, `MiniAssetWorker.exe`, `MiniEnginePlayer.exe`, packaged `Game.exe`, and installer/update scripts across real filesystem and process boundaries.
4. Release evidence scripts write versioned JSON beneath `Build/Reports`. Reports are generated evidence and are not source-controlled.

## Determinism and isolation

- Tests use bounded `_MiniEngineTest_*` or `Build/Reports/*` roots and do not write into user projects.
- Every random malformed-input run records its seed and maximum mutation size.
- Render fixtures record profile, tolerance, fallback, and dimensions. Checked-in P3 PPM fixtures validate the comparator itself; real GPU captures are a separate certification item.
- Stress scripts have an intentionally short bounded mode. Certification mode refuses to run unless configured for at least eight hours and 100 cycles.
- Performance captures must identify the machine class, GPU/driver, resolution, profile, build ID, and capture procedure before they can be used for RC sign-off.

## Commands

```powershell
.\x64\Debug\Tests.exe
.\x64\Release\Tests.exe
.\tools\run-malformed-input-fuzz.ps1 -Configuration Debug -Iterations 64
.\tools\run-render-regression.ps1
.\tools\run-rc-stress.ps1 -Configuration Release -Mode bounded
.\tools\validate-performance-thresholds.ps1 -CapturePath .\Build\Reports\performance-capture.json -Profile balanced
.\tools\audit-source-archive.ps1
.\tools\generate-third-party-notices.ps1 -OutputPath Build\Reports\THIRD_PARTY_NOTICES.md
.\tools\generate-sbom.ps1
```

Certification soak:

```powershell
.\tools\run-rc-stress.ps1 -Configuration Release -Mode certification -Cycles 100 -DurationHours 8
```

## Render regression policy

Golden cases cover UI scaling, modern lighting, post-processing, and both clean/authentic retro profiles. Per-channel tolerance absorbs documented cross-vendor rounding only; the mismatch fraction prevents a broad visual change from hiding behind the tolerance. GPU captures must be produced from a package with a known build ID. Baseline-forward, tone-map-only, and integer-nearest fallbacks must each have a result.

## Malformed-input policy

The bounded harness covers scenes, prefabs, metadata, visual graphs, import boundaries, package manifests, paths, and invalid script handles. It runs the engine’s focused parser/contract suites and rejects a malformed/traversing project at the process boundary. clang-cl AddressSanitizer CI and future coverage-guided fuzz runs complement this harness.

## Performance policy

`Config/rc-performance-thresholds.json` defines maxima for Potato, Balanced, and High machine classes:

- startup and project load;
- package build and asset import;
- CPU/GPU frame time and maximum hitch;
- memory high-water mark;
- draw calls and live resources.

A missing metric is a failure. Thresholds are ceilings, not marketing claims. Updating a threshold requires a recorded reason, before/after evidence, and RC review.

## CI matrix

`.github/workflows/release-candidate.yml` defines:

- MSVC x64 Debug and Release build plus complete tests;
- deterministic malformed-input runs;
- clang-cl AddressSanitizer and MSVC analysis CMake presets;
- shader inventory, cooking, packaging, package audit, and render-comparator validation;
- tracked source-archive audit;
- third-party notice and SPDX 2.3 SBOM generation.

The workflow does not claim GPU correctness, clean-machine install behavior, production signing, an eight-hour soak, or external-beta success. Those require preserved external evidence.

## External certification checklist

- Clean Windows user and clean VM install/repair/uninstall.
- Production Authenticode signatures and trusted update key custody.
- NVIDIA, AMD, and Intel GPU render captures at supported DPI/resolutions.
- Potato, Balanced, and High performance captures.
- Eight-hour runtime soak and 100-cycle project/package/update loop.
- Suspend/resume, device loss/restore, repeated resize/fullscreen changes.
- External-beta missions and consented diagnostic bundles.
- Security review of Lua trust prompts, package/update paths, and installer preservation.

