# Changelog

## 0.1.0-alpha

Public-alpha foundation snapshot.

- Visual Studio 2026 Debug x64 build path documented.
- Engine/editor boundary cleaned through `ProjectContext`.
- ECS generational handles, scene remapping, and safer jobs are in place.
- Retro PSX render profile has a first visible vertical slice.
- Gameplay template systems, physics/navigation usability, audio maturity, animation foundation, and packaging pipeline have initial public-alpha coverage.
- Documentation, sample project, issue templates, release checklist, v1 scope, migration gates, performance baseline, crash triage, maintenance policy, and no-launch QA scripts added.
- Post-M25 release reliability added: CI release QA workflow, migration smoke, package smoke, static baseline capture, GUID-aware asset reference fallbacks, and first RAII cache ownership for renderer resources.
- Post-M30 runtime reliability added: renderer-owned GL RAII wrappers, scriptable GUID-preserving asset moves, clean-machine package audits, editor-only build entry points, and packaged/runtime telemetry.
- Post-M35 machine tuning added: `Tests.exe --machine-tune`, first-run ImGui tuning, editor re-tuning with restart prompt, and machine-local tuning reports.
- Post-M40 regression hardening added: suite listing/filtering, JSON regression reports, exception-isolated suite diagnostics, machine-tuning contract tests, and a regression wrapper script.
- Post-M45 regression reliability added: isolated suite processes, per-suite timeouts, smoke/core/full profiles, slow-suite flags, and a standalone regression CI workflow.
