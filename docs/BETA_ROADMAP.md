# MiniEngine Beta Roadmap

This roadmap starts after the public-alpha manual QA pass. It assumes the alpha workflow has been proven end to end: editor launch, fresh project, sample open, play mode, project package, packaged runtime launch, runtime logs/metrics, clean-machine runtime, and release notes review.

MiniEngine beta should not mean "Unity clone" or "Unreal competitor." It should mean a focused Windows-first C++/Lua engine that a small external group can use repeatedly without source edits, data loss, mystery crashes, or hand-held setup.

## Research Baseline

The engines below set the practical expectations users bring with them:

- Godot has a mature editor surface, documented export workflows, command-line export, and an editor profiler.
- Unity has build profiles, an asset database/import cache model, and a profiler that can inspect editor/play/runtime performance.
- Unreal separates build, cook, stage, package, deploy, and run operations, and treats crash reports as first-class debugging artifacts.
- Defold positions itself as a turn-key editor, runtime, scripting, build pipeline, tooling, and deployment flow.
- Stride documents the difference between design-time assets and compiled runtime content, which is the useful model for MiniEngine's asset pipeline.
- Flax exposes cooked builds and integrated profiling in editor/development builds.

Useful references:

- Godot export docs: https://docs.godotengine.org/en/stable/tutorials/export/
- Godot command-line export: https://docs.godotengine.org/en/latest/tutorials/export/exporting_projects.html
- Godot profiler: https://docs.godotengine.org/en/4.5/tutorials/scripting/debug/the_profiler.html
- Unity build profiles: https://docs.unity3d.com/Manual/build-profiles.html
- Unity asset database: https://docs.unity3d.com/Manual/AssetDatabase.html
- Unity profiler: https://docs.unity3d.com/Manual/Profiler.html
- Unreal packaging: https://dev.epicgames.com/documentation/unreal-engine/packaging-your-project
- Unreal crash reporting: https://dev.epicgames.com/documentation/unreal-engine/crash-reporting-in-unreal-engine
- Defold product overview: https://defold.com/product/
- Stride build pipeline: https://doc.stride3d.net/latest/en/manual/engine/build-pipeline.html
- Flax game cooker: https://docs.flaxengine.com/manual/editor/game-cooker/index.html
- Flax Tracy profiler: https://docs.flaxengine.com/manual/editor/profiling/tracy.html

## Where MiniEngine Is Now

Strong:

- The alpha workflow has been manually proven.
- The project has real editor, runtime, Lua scripting, scene serialization, asset metadata, packaging, tuning, QA, and release-readiness tooling.
- The engine has a focused identity: lightweight C++/Lua plus optional Retro PSX rendering.
- Build, release, alpha evidence, manual QA, and roadmap closeout paths are scriptable.
- B0-B13 now have initial no-launch implementation coverage: alpha evidence freezing, diagnostics, package profile audits, asset pipeline checks, editor safety snapshots, migration fixtures, runtime-boundary audits, renderer/Retro PSX audits, Lua UX audits, onboarding/template validation, reactive onboarding status, performance report comparison, sample/template beta audits, tutorial-doc audits, release-ops audits, and external beta evidence tooling.

Still behind beta expectations:

- Crash and diagnostic bundles are local and useful, but still need repeated external-user evidence.
- Undo/redo, asset pipeline, migration, and runtime-boundary coverage have first beta passes, but still need real GUI/package usage on fresh machines.
- Packaging works for project builds with stricter manifests, but still needs repeated clean-machine validation.
- Profiling and performance data exist as reports, but not yet as a practical editor/runtime performance workflow.
- The sample needs more real imported assets and stronger "make a small game" proof.
- Docs now have a task-focused beta tutorial set, a troubleshooting hub, and reactive onboarding docs, but they still need screenshots, real user feedback, and release-package proof.

## Beta Definition

MiniEngine reaches beta when:

- At least three external machines can run the editor and packaged runtime using documented steps.
- A user can create, save, reload, play, package, and relaunch a small 3D project without engine source edits.
- Crashes and serious errors produce a useful local diagnostic bundle.
- Common editor workflows are undoable or clearly guarded.
- Scene, prefab, project, and asset metadata changes have migration tests.
- Asset move/rename/import workflows preserve references and show clear errors.
- Development and release packages are separate, repeatable, and auditable.
- The Retro PSX sample proves the engine identity with real imported assets, Lua gameplay, UI, audio, save/load, and packaging.
- Docs can carry a new user from download to packaged sample without private explanation.

## Non-Goals For Beta

- Multi-platform shipping.
- Console support.
- Visual scripting.
- Full PBR/editor material graph.
- Networked gameplay.
- AAA renderer parity.
- Marketplace or plugin ecosystem.

## Ordered Beta Milestones

### B0: Alpha Evidence Freeze

Goal: Turn the completed alpha pass into the baseline for beta work.

Steps:

1. Regenerate manual QA status after the 9/9 pass.
2. Run strict alpha candidate certification.
3. Generate a fresh alpha evidence pack.
4. Generate beta roadmap input reports.
5. Archive exact hardware, OS, GPU driver, build config, logs, and metrics used for the pass.
6. Update `CHANGELOG.md` with the alpha pass summary.
7. Update `docs/KNOWN_LIMITATIONS.md` with anything seen during the pass.

Implementation started:

- `tools/freeze-alpha-evidence.ps1 -ManualPassConfirmed` refreshes the manual status, strict alpha candidate, roadmap completion, beta input, evidence pack, and alpha-freeze diagnostics bundle.

Done when:

- `alpha-release-candidate.ps1 -RequireManual` reports `publicAlphaReady: true`.
- `Build/Reports/beta-roadmap-input.json` reflects the completed alpha evidence.

### B1: Diagnostic Bundle And Crash Triage

Goal: Make every beta-blocking failure reportable without guesswork.

Steps:

8. Add an engine/editor diagnostic bundle writer.
9. Include version, build config, command line, project path, current scene, selected render profile, machine tuning profile, and recent log tail.
10. Include packaged runtime logs and `runtime_metrics.json` when available.
11. Add crash/exception boundary logging around editor startup, project load, play mode, and runtime startup.
12. Add a `tools/collect-diagnostics.ps1` wrapper.
13. Add a diagnostic bundle smoke test that creates fake logs and verifies the manifest.
14. Update crash reporting docs with "send this folder" instructions.

Implementation:

- `tools/collect-diagnostics.ps1` creates the local beta triage bundle.
- `tools/run-diagnostics-smoke.ps1` proves bundle generation on disposable package logs.
- Top-level editor/runtime exceptions write `Logs/fatal_error.json`.
- Runtime/editor startup writes local breadcrumbs to `Logs/diagnostic_events.jsonl`.
- Packaged runtime startup runs a self-check for runtime config, manifest, assets, and startup scene.

Done when:

- A tester can zip one generated folder and provide enough information to triage a crash.

### B2: Packaging Profiles And Clean-Machine Reliability

Goal: Move project packaging toward beta-grade development and release packages.

Steps:

15. Split package profiles into `Development` and `Release`.
16. Write explicit package manifests for executable, DLLs, config, scenes, assets, scripts, logs, and metrics.
17. Add missing-file and path-leak errors before package success is reported.
18. Add package build summary Markdown for humans.
19. Add packaged runtime self-check at startup.
20. Add clean-machine checklist fields for GPU driver, Windows version, and redistributables.
21. Add a no-launch manifest validator for both package profiles.
22. Add a launch smoke option for development packages when the tester chooses to run it.

Done when:

- A clean Windows machine can run a Development package and a Release package with clear diagnostics.

Implementation:

- Runtime manifests now include explicit profile, executable, DLL, config, scene, log, diagnostics, and package-profile sections.
- Project packaging writes `Config/package_validation.json` and `Logs/package_summary.md`.
- Package success fails on missing required package files or machine-local path leaks.
- Package preflight warns on stale packages, while clean-machine audit enforces the new manifest and validation result.
- Clean-machine evidence now calls out Windows build, GPU, GPU driver, and Visual C++ redistributable fields.
- `tools/package-smoke.ps1 -Launch` remains the opt-in development package launch smoke path.

### B3: Asset Pipeline Beta

Goal: Treat source assets, metadata, imported runtime data, and references as separate stable concepts.

Steps:

23. Define a beta asset pipeline contract in docs.
24. Add import cache metadata for source hash, importer version, output path, and import warnings.
25. Track imported runtime artifacts under ignored project cache folders.
26. Validate model, texture, audio, and Lua sidecars in one asset audit.
27. Add editor asset move/rename UI backed by the existing plan/report tools.
28. Add a missing asset repair UI using path plus GUID fallback.
29. Add asset reimport from editor and command line.
30. Add smoke coverage for model, texture, audio, and Lua asset references.

Implementation:

- `docs/ASSET_PIPELINE.md` defines the source asset, metadata, import cache, and reference contract.
- Asset metadata now records source hash, importer version, ignored cache output path, cache version, and import warnings.
- `.mini/cache/imports/<guid>/` stores ignored cache artifacts and `MiniEngineImportCache` manifests.
- `tools/reimport-assets.ps1`, `tools/audit-assets.ps1`, `tools/repair-asset-references.ps1`, and `tools/run-asset-pipeline-smoke.ps1` cover command-line reimport, audit, repair, and disposable model/texture/audio/Lua smoke validation.
- The editor Assets panel exposes selected-asset reimport, missing-reference repair, and script-backed move/rename plan/apply actions.

Done when:

- Moving or reimporting an asset does not silently break scene or prefab references.

### B4: Editor Undo/Redo And Dirty-State Safety

Goal: Prevent common editor actions from causing irreversible mistakes.

Steps:

31. Define the beta undo contract.
32. Add undo/redo for transform edits.
33. Add undo/redo for entity create/delete/duplicate.
34. Add undo/redo for component add/remove.
35. Add undo/redo for common component property edits.
36. Add dirty-state prompts for scene, project settings, and build settings.
37. Add autosave or recovery snapshot for scene edits.
38. Add editor smoke tests for command-stack serialization where possible.

Implementation:

- `docs/EDITOR_SAFETY.md` defines the beta undo/dirty/recovery contract.
- The editor records scene snapshots under ignored `.mini/cache/editor/undo`, supports undo/redo for common entity/component/property edits, and guards scene reload/open/exit with an unsaved-scene modal.
- Scene edits write periodic autosave/recovery snapshots under ignored `.mini/recovery`, and dirty build settings now block project builds until saved.
- `tools/run-editor-history-smoke.ps1` verifies the history/recovery JSON shape on disposable data.

Done when:

- A normal editing session can recover from accidental edits without reloading or hand-editing files.

### B5: Serialization And Migration Hardening

Goal: Make saved data survivable across beta updates.

Steps:

39. Freeze beta scene, prefab, project, and asset metadata schema versions.
40. Add migration fixtures for at least five historical scene/project/prefab formats.
41. Add missing component and missing asset migration warnings.
42. Add old-ID to new-entity remap checks for all serialized entity references.
43. Add prefab instance/reference migration notes.
44. Add a migration report writer.
45. Add one command that runs all migration fixtures and writes a JSON report.

Implementation:

- `docs/BETA_SCHEMA.md` freezes beta-facing project, scene, prefab, asset metadata, runtime manifest, and package validation schema versions.
- `tools/validate-project-data.ps1` now accepts legacy array-root scenes, rejects unsupported future versions, warns on unknown component payloads, and treats missing serialized entity references as migration warnings.
- `tools/run-migration-fixtures.ps1` creates disposable legacy/current fixtures and writes `MiniEngineMigrationFixtureReport` JSON plus Markdown.
- `docs/MIGRATIONS.md` records the beta schema freeze and fixture coverage.

Done when:

- Old alpha projects either load correctly or fail with clear migration instructions.

### B6: Runtime/Editor Separation Proof

Goal: Ensure packaged games do not depend on editor-only state.

Steps:

46. Audit runtime code paths for editor-only dependencies.
47. Add package runtime config that never reads editor project manager state.
48. Add runtime asset/script path resolver tests.
49. Add build-time validation for editor-only files in package output.
50. Add runtime startup logs that show project, scene, config, and render profile source.
51. Add a stripped package audit for Release packages.

Implementation:

- Packaged runtime startup now writes `runtime_config_applied` and detailed `runtime_layout_loaded` breadcrumbs to `Logs/diagnostic_events.jsonl`.
- `tools/audit-runtime-boundary.ps1` checks Engine source for editor/demo includes, runtime package config/manifest shape, package editor-file leakage, source-machine path leakage, and Release stripped-package constraints.
- `tools/run-runtime-boundary-smoke.ps1` builds a disposable Release-shaped package and proves the runtime-boundary audit without launching an executable.

Done when:

- A package copied outside the repo can start, find its scene/scripts/assets, and write logs without editor files.

### B7: Renderer And Retro PSX Beta

Goal: Make the renderer stable enough for repeated sample development and package runs.

Steps:

52. Complete remaining GL resource RAII cleanup.
53. Add renderer resource leak counters in Debug.
54. Add frame stats for draw calls, submitted meshes, texture binds, material switches, and render target size.
55. Add optional GPU timing when available, with safe fallback.
56. Make Retro PSX settings project/profile-owned.
57. Add validation that UI/gizmos/debug overlays are not affected by retro post effects.
58. Add a Retro PSX sample capture checklist.
59. Add low-end and mid-range performance targets for the sample.

Done when:

- The Retro PSX sample can run repeatedly in editor and packaged runtime with stable visuals and useful stats.

Implementation:

- Renderer stats now include submitted/visible meshes, material switches, render target size, optional GPU timing, and Debug live GL handle counters.
- Renderer-owned framebuffer, texture, renderbuffer, VAO/VBO, shader, mesh, resource texture, and query handles use move-only RAII cleanup.
- Retro editor texture rendering draws debug overlays after the low-resolution scene upscale so editor overlays are not part of the retro post effect.
- `docs/RENDERER_BETA.md` defines the renderer beta contract, Retro PSX capture checklist, and low/mid-range sample targets.
- `tools/audit-renderer-beta.ps1` and `tools/run-renderer-beta-smoke.ps1` provide no-launch B7 validation.

### B8: Lua Scripting Beta UX

Goal: Make Lua iteration safer and clearer.

Steps:

60. Add script error panel grouping by entity/script.
61. Add clickable script path and line number where possible.
62. Add script reload/restart behavior that is explicit and safe.
63. Add API availability checks for packaged runtime.
64. Add script template variants for player, trigger, interactable, UI, and save/load.
65. Add generated Lua API reference from the C++ binding list.
66. Add sample scripts that cover common beta gameplay patterns.

Done when:

- Script mistakes fail loudly, locally, and fixably without corrupting editor state.

Implementation:

- `Scripts > Script Errors` groups failing ScriptComponents by entity/script and preserves clickable path/line navigation.
- Script templates now cover input-driven player movement, trigger/interactable logic, runtime UI callbacks, and save/load checkpoints.
- Shared source Lua templates live under `Samples/Templates/Lua`.
- `docs/LUA_API_REFERENCE.md` is generated from `Demo/Scripting/ScriptAPI.cpp` by `tools/generate-lua-api-reference.ps1`.
- `tools/audit-lua-beta-ux.ps1` checks grouped diagnostics, template variants, reload messaging, and packaged/runtime API registration from `Engine/Scripting/ScriptSystem.cpp`.
- `tools/run-lua-beta-smoke.ps1` proves the generator and audit without launching the editor or benchmark path.

### B9: Profiling And Performance Baselines

Goal: Give beta users enough performance visibility to know what changed.

Steps:

67. Add editor-visible frame timing and runtime metric summary.
68. Add long-run packaged runtime metrics capture.
69. Add memory high-water counters where practical.
70. Add benchmark history comparison under `Build/Reports`.
71. Add machine tuning report viewer improvements.
72. Define low-end, mid-range, and dev-machine baseline targets.
73. Add a performance regression report that can compare two captures.

Done when:

- A beta tester can say "this got slower" and provide a useful report.

Implementation:

- The Scene view toolbar now shows editor frame milliseconds and FPS next to renderer stats.
- Packaged/runtime metrics now include Windows memory counters where available: working set, private usage, peak working set, and peak observed private usage.
- `tools/summarize-runtime-metrics.ps1` converts `Logs/runtime_metrics.json` into JSON/Markdown beta evidence.
- `tools/compare-performance-captures.ps1` compares runtime summaries or static performance baselines and writes a regression report under `Build/Reports`.
- `tools/run-performance-beta-smoke.ps1` proves the report formats without launching the editor, packaged runtime, tests, or benchmark path.
- `docs/PERFORMANCE_BETA.md` defines low-end, mid-range, and dev-machine targets plus long-run capture rules.

### B10: Sample Project And Templates

Goal: Prove a small game workflow, not just an engine feature list.

Steps:

74. Expand `RetroPSXVerticalSlice` with real imported model, texture, and audio assets.
75. Add a tiny objective loop: start, explore, interact, collect/use, save, quit, reload.
76. Add UI prompts and audio feedback.
77. Add a second minimal blank 3D template.
78. Add a Lua gameplay template.
79. Add sample package validation for Development and Release profiles.
80. Add screenshots or short capture notes for the sample docs.

Onboarding seed:

- `docs/ONBOARDING_FLOW.md` defines an optional guided "first game" flow that can be turned off.
- `docs/FIRST_GAME_TUTORIAL.md` describes the first-game path from scripts to Development package.
- `Samples/Templates/GuidedFirstGame/template.json`, `Samples/Templates/Blank3D/template.json`, and `Samples/Templates/LuaGameplay/template.json` record beta template metadata.
- Shared starter scripts live under `Samples/Templates/Lua`.
- The startup screen has a lightweight template selector that persists template/onboarding intent and writes starter Lua scripts under `Assets/Scripts`.
- `tools/write-onboarding-status.ps1` writes reactive next-step JSON/Markdown for template-backed projects.
- `tools/validate-project-templates.ps1` and `tools/run-onboarding-template-smoke.ps1` validate the metadata/checklist/script/status contract before the full tutorial overlay exists.

Implementation:

- `RetroPSXVerticalSlice` now includes a tiny imported OBJ mesh, PNG texture, and WAV cue with `.meta` sidecars.
- The interactable Lua script saves progress and plays an audio cue through `Audio.Play(self)`.
- The scene includes runtime UI, Lua objective logic, audio feedback, imported model/texture references, and the existing player/camera loop.
- `Samples/RetroPSXVerticalSlice/Config/package_profiles.json` records Development and Release sample package expectations.
- `Samples/RetroPSXVerticalSlice/CAPTURES.md` records screenshot, clip, and metrics capture notes.
- `Samples/Templates/README.md` documents the template set.
- `docs/REACTIVE_ONBOARDING.md` and `docs/TEMPLATE_AUTHORING.md` document the reactive status contract and template authoring rules.
- `tools/audit-sample-beta.ps1` checks imported asset coverage, objective-loop script calls, runtime UI, audio feedback, package profile coverage, and sample docs.
- `tools/run-sample-template-smoke.ps1` validates templates and runs the sample beta audit without launching the editor or package.

Done when:

- A new user can inspect the sample, copy its patterns, and package it.

### B11: Documentation And Tutorial Pass

Goal: Make beta usable without private explanation.

Steps:

81. Add "Build from source" and "Run binary release" split docs.
82. Add "Create your first project" tutorial.
83. Add "Import model/texture/audio/script" tutorial.
84. Add "Make a Lua interactable" tutorial.
85. Add "Package a Development build" tutorial.
86. Add "Package a Release build" tutorial.
87. Add troubleshooting pages for missing scripts, missing assets, package startup failure, and machine tuning.
88. Add a beta release notes template.

Done when:

- A new tester can follow docs from download to packaged sample without help.

Implementation:

- `docs/BETA_TUTORIAL_INDEX.md` links the beta learning path.
- Split setup docs now exist for source users (`docs/BUILD_FROM_SOURCE.md`) and binary-release users (`docs/RUN_BINARY_RELEASE.md`).
- Task tutorials cover project creation, asset import, Lua interactables, Development packaging, and Release packaging.
- Troubleshooting pages now include a hub, script-error triage, missing scripts, missing assets, package startup failure, and machine tuning.
- `docs/BETA_RELEASE_NOTES_TEMPLATE.md` gives a beta notes skeleton.
- `tools/audit-docs-beta.ps1` checks the tutorial/troubleshooting page set for required content.
- `tools/run-docs-beta-smoke.ps1` proves the B11 docs audit without launching the editor.

### B12: CI And Release Operations

Goal: Make beta release health repeatable.

Steps:

89. Run Windows CI on a real hosted or self-hosted runner.
90. Cache or restore dependencies predictably.
91. Run no-launch release QA in CI.
92. Run package manifest validation in CI.
93. Upload generated reports as CI artifacts.
94. Add release-candidate checklist command for beta.
95. Add version/changelog/docs consistency checks.
96. Add a release archive layout for beta builds.

Done when:

- A beta candidate can be produced and audited from a clean runner or documented release machine.

Implementation:

- `.github/workflows/qa-release.yml` now includes vcpkg cache/restore shape and uploads `Build/Reports` as a QA artifact.
- `docs/BETA_RELEASE_OPERATIONS.md` defines the release operations flow.
- `docs/BETA_RELEASE_ARCHIVE.md` defines the expected beta archive layout and excluded generated files.
- `tools/audit-beta-release-ops.ps1` checks workflow, artifact upload, no-launch QA, package validation, and release-operation docs.
- `tools/beta-release-candidate.ps1` writes `Build/Reports/beta-release-candidate.json` with version/docs/workflow/evidence status.
- `tools/run-beta-release-ops-smoke.ps1` proves the B12 release-ops checks without building or launching.

### B13: External Beta Candidate

Goal: Prove beta with people outside the main development machine.

Steps:

97. Recruit 3-5 testers on different Windows machines.
98. Give them only the public docs and release package/source instructions.
99. Collect diagnostic bundles from every crash or confusing failure.
100. Require each tester to create/open/play/package the sample or a tiny project.
101. Fix all beta-blocking startup, save/load, package, and data-loss issues.
102. Move non-blocking feature requests to post-beta.
103. Regenerate beta evidence pack.
104. Tag beta only when the release candidate has no known data-loss or startup/package blockers.

Done when:

- MiniEngine can be called beta without depending on the developer's machine, memory, or private explanation.

Implementation:

- `docs/BETA_TESTER_GUIDE.md` gives external testers a short, focused checklist.
- `docs/EXTERNAL_BETA_TESTING.md` defines the evidence fields and beta cut rule.
- `tools/write-external-beta-evidence-template.ps1` writes a three-tester evidence template.
- `tools/inspect-external-beta-evidence.ps1` validates real tester evidence and can require completion.
- `tools/write-beta-evidence-pack.ps1` gathers beta candidate/evidence reports into a reviewable generated pack.
- `tools/run-external-beta-smoke.ps1` proves the B13 evidence tooling on disposable complete evidence.

## Estimated Distance

Assuming the alpha 9/9 pass is real and repeatable:

- Public alpha: effectively reached after reports are regenerated and strict candidate certification passes.
- Beta: about 78-84% of the way there. The biggest remaining work is real package/runtime verification, long-run performance evidence, screenshots/captures, sample/template polish in the editor UI, hosted CI proof, and actual external tester evidence.
- Commercially viable v1: about 35-42% of the way there. V1 needs beta stability plus polish, docs, sample quality, release packaging, issue intake, and enough repeated usage to trust the engine.

## Beta Cut Rule

If a task does not help startup, project creation, asset import, Lua iteration, scene save/load, play mode, packaging, diagnostics, performance visibility, sample quality, or docs, it waits until post-beta.
