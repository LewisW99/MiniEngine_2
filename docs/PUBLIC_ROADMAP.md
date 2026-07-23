# Public Roadmap

MiniEngine is aiming for a focused Windows-first public alpha, not a general-purpose Unity/Unreal replacement.

## Public Alpha

- Repeatable Visual Studio 2026 build.
- Project creation and loading.
- Scene save/load with safe entity references.
- Lua scripting with isolated environments.
- Asset metadata and clear missing-asset warnings.
- Retro PSX preview/profile vertical slice.
- Project packaging to a Windows folder.
- Sample project and getting-started docs.

## Beta

The detailed beta plan lives in `docs/BETA_ROADMAP.md`. The short version:

- Stronger serialization migrations and migration regression tests.
- More editor undo/redo coverage.
- Renderer resource RAII.
- GUID-backed asset references in scenes/prefabs.
- Cleaner runtime-player separation.
- More sample content and release testing on clean machines.
- Build-only verification and eventually CI-backed packaging smoke checks.
- Offline validation for project data, asset metadata, package preflight, and release readiness.
- Local diagnostic bundles, crash triage, package profiles, asset import cache, scripting UX, profiling baselines, and external beta tester evidence.

## V1

- A small Windows 3D game can be built and packaged without engine source edits.
- Public docs cover core components, scripting, importing, rendering, packaging, and known limits.
- Retro PSX mode is stable enough to be a real engine identity, not only a demo effect.
