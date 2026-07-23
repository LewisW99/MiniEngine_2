# Release Candidate Roadmap

This roadmap starts from the current MiniEngine beta-track state: alpha workflow evidence exists, beta docs/tooling exist, editor/runtime features are broad, and the next goal is release-candidate reliability rather than feature expansion.

## RC0: RC Scope Freeze

Goal: stop feature creep and define what is allowed into the RC.

- Freeze RC feature scope around editor creation, templates, asset import, Lua/visual scripting basics, play mode, lighting/VFX/post-process foundations, packaging, diagnostics, and docs.
- Move larger renderer/GI/node-editor ambitions to post-RC unless they block shipped workflows.
- Keep `docs/KNOWN_LIMITATIONS.md` current.

Done when: every remaining RC item maps to stability, install/update, crash recovery, packaging, docs, or QA evidence.

## RC1: Crash And Diagnostic Evidence

Goal: every fatal failure creates useful local evidence.

- Keep `Logs/fatal_error.json` for compatibility.
- Write timestamped `Logs/CrashReports/*.json`.
- Capture Windows native unhandled exception context when possible.
- Include breadcrumb and runtime log tails.
- Collect editor and package crash reports through `tools/collect-diagnostics.ps1`.

Done when: `Demo.exe --simulate-crash-report` creates reports and `collect-diagnostics.ps1` bundles them.

## RC2: Installer And Update Contract

Goal: release archives are verifiable and update-safe before a real installer exists.

- Generate `Config/install_manifest.json`.
- Generate `Build/Reports/rc-update-feed.json`.
- Verify file hashes and manifest/feed agreement.
- Document side-by-side updates and protected user data.

Done when: `write-rc-install-manifest.ps1` and `verify-rc-install-update.ps1 -Strict` pass on a package.

## RC3: Release Archive Hygiene

Goal: packages contain only intentional runtime/editor files.

- Keep debug DLL/PDB policy explicit.
- Confirm no source-tree local paths.
- Confirm `VERSION`, `CHANGELOG.md`, docs, tools, sample project, package validation, install manifest, and update feed are present.
- Record package file count and byte size.

Done when: package audit, install/update verification, and release candidate checks agree.

## RC4: Editor Workflow Stability

Goal: core editor workflows are repeatable without source edits.

- Fresh project creation.
- Guided template creation.
- Existing sample open.
- Scene save/load.
- Prefab save/load.
- Asset import/reimport.
- Add Entity modal.
- Details panel editing for transform/material/light/audio/VFX/post-process/script.
- Machine tuning prompt and rerun flow.

Done when: manual QA records each workflow with notes and no blocking crashes.

## RC5: Runtime And Packaging Stability

Goal: a small project can become a packaged runtime and run away from the source tree.

- Package development and release profiles.
- Confirm canonical `Assets/Scripts` layout.
- Confirm startup scene and runtime config.
- Confirm runtime logs, metrics, diagnostic events, and fatal reports.
- Confirm persistent scene transitions and scripting still work after packaging.

Done when: packaged runtime manual QA passes on the development machine and clean machine.

## RC6: Visual Quality And Authoring UX

Goal: shipped editor controls are usable and clear.

- Keep colored light wheel/presets available in Details.
- Keep lighting bake progress and outputs visible.
- Keep particle preview controls visible.
- Keep material map warnings visible.
- Keep onboarding/tutorial links current.

Done when: manual QA finds no overlapping text, broken controls, or unclear critical workflows.

## RC7: Data Compatibility

Goal: old projects either load safely or fail clearly.

- Keep project/scene/prefab versions documented.
- Keep migration fixture tooling current.
- Add migration notes for any serialization change.
- Validate sample/template projects every release.

Done when: migration fixtures and project validation pass before manual smoke testing.

## RC8: RC Candidate Gate

Goal: one command family produces a candidate report.

- `tools/beta-release-candidate.ps1`
- `tools/release-readiness.ps1`
- `tools/package-preflight.ps1`
- `tools/verify-rc-install-update.ps1`
- `tools/collect-diagnostics.ps1` for any failure

Done when: candidate reports have no blockers and warnings are reviewed.

## RC9: Smoke Testing

Goal: prove the candidate by launching real editor/package flows.

- Generate a stable smoke plan with `tools/write-rc-smoke-plan.ps1`.
- Run `tools/run-rc-build-project-smoke.ps1` to prove the renamed Build Project path, package audit, install manifest, and update validation.
- Create and update `Build/Reports/rc-manual-smoke-evidence.json` with `tools/write-rc-manual-smoke-evidence-template.ps1` and `tools/record-rc-manual-smoke.ps1`.
- Editor launch smoke.
- Fresh project smoke.
- Guided template smoke.
- Package build smoke.
- Packaged runtime smoke.
- Clean-machine smoke.

Done when: all smoke results are recorded with logs, metrics, and notes.

## RC10: Candidate Signoff

Goal: turn beta gates, RC package metadata, and smoke evidence into one release-candidate verdict.

- Run `tools/rc10-candidate.ps1` after the RC9 build-project smoke.
- Use `-RequireManualSmoke` only for a real promotion candidate after editor/package/manual smoke has been recorded.
- Treat missing manual smoke as a warning during development and as a blocker for a release upload.
- Collect diagnostics for every crash or confusing failure before changing code.

Done when: `Build/Reports/rc10-candidate.json` has no blockers, manual smoke is complete for a real candidate, and all warnings are reviewed in release notes or known limitations.
