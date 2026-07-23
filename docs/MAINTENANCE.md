# Maintenance And Release Operations

This is the M20 operating model for keeping MiniEngine shippable after alpha and v1.

## Routine Verification

- Build `Demo.vcxproj` in `Debug|x64` before finishing engine/editor work.
- Use `tools/build-editor-x64.ps1` when you want the editor/runtime build without scheduling Tests.
- Use `tools/verify-debug-x64.ps1 -DemoOnly` for a no-launch, no-tests Demo plus Engine verification pass.
- Use `tools/run-regression-suite.ps1` when you are changing fragile engine systems and want a bounded, isolated test report.
- Use `tools/run-regression-suite.ps1 -Profile smoke` for quick sanity checks and `-Profile core` before larger handoffs.
- Use `tools/qa-release.ps1 -Clean` before release-style handoffs when you want build plus offline validation.
- Use full solution `/m:1` when validating solution-level changes.
- Launch `x64/Debug/Demo.exe` after project workflow changes.
- Create a fresh project after changes touching `ProjectManager`, serializers, asset database, or packaging.
- Open and package `Samples/RetroPSXVerticalSlice` before release-style changes.
- Run `tools/package-clean-machine-audit.ps1` against package output before handing off a build.
- Let the editor create `engine.cfg` on first launch, or run `Tests.exe --machine-tune --config .\engine.cfg --report .\Build\Reports\machine-tuning.json --force` after hardware/build changes. That command intentionally does real allocator, job-worker, transform, culling, and draw-sort work; use the synthetic `Machine Tuning` regression suite for quick contract checks and `tools/run-machine-tuning-smoke.ps1` for a bounded real-command smoke.
- Use `tools/write-machine-tuning-plan.ps1 -Mode standard` when reviewing tuning changes but avoiding real benchmark execution.
- Use `tools/inspect-engine-config.ps1 -ConfigPath .\engine.cfg` when changing startup/profile code or before trusting a manually edited machine profile.

## Release Cadence

- Patch releases should contain bug fixes, build fixes, documentation corrections, and migration safety only.
- Minor releases can add focused editor/runtime improvements that do not destabilize the sample workflow.
- Major releases can change larger architecture, but must include migration notes and updated docs.

## Compatibility Policy

- Saved scenes, prefabs, and project files must carry a version field.
- New loaders should reject newer unsupported versions with a clear warning.
- Legacy files without a version should load through migration entry points when practical.
- Missing entity references should become invalid handles, not entity `0`.
- Missing assets should warn clearly and keep the editor alive.

## Dependency Policy

- Keep dependency locations repo-relative or environment-variable based.
- Prefer `VCPKG_ROOT` or repo-local `vcpkg_installed/x64-windows`.
- Do not add hardcoded user paths.
- Update `docs/DEPENDENCIES.md` when dependency restoration changes.

## Issue Triage

- Label crashes, build failures, project-load failures, packaging failures, data-loss risks, scripting errors, renderer regressions, and documentation gaps separately.
- Reproduce against the latest `main` before closing.
- Keep release notes honest about remaining limitations.
- Treat `engine.cfg` and `Build/Reports/machine-tuning.json` as generated machine-local artifacts.
- Treat `Build/Reports/machine-tuning-progress.json` and smoke tuning reports as generated machine-local artifacts too.
- If `engine.cfg` has a stale schema or fallback-only profile, the editor is expected to refresh it on startup before allocator/job services are created.
