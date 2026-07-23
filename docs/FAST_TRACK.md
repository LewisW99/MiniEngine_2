# Fast Track Plan

Use this order to move quickly without skipping foundation work.

## Now: Close M2

High-confidence done:

- ECS clear/re-add and generational handle safety.
- Component storage keyed by full entity identity.
- Scene two-pass load and reference remap.
- Job lifetime moved to safe handles.
- Build/test docs and verification script.

Do next only if directly touching these systems:

- Add prefab/save-game reference tests if those formats start storing entity handles.
- Continue raw ownership audit around OpenGL resources, audio state, and asset caches.
- Add scene migration functions when version 2 is introduced.

## Done: M3 Engine/Editor Separation

Completed foundation:

- Keep `Engine/` free of `Demo/` includes.
- Route all project-relative path lookup through `ProjectContext`.
- Document runtime/editor config boundaries.
- Route asset/script/audio/model paths through the engine-level asset resolver.

Keep watching:

- Audit packaging for editor-only assumptions as M14 grows.

## Done: M4 Test Harness

Completed foundation:

- Keep `Tests.exe` command-line friendly.
- Add grouped suites for ECS, Serialization, Jobs, Project Context, Assets, Scripting, and Engine Smoke.
- Add a smoke test for engine lifecycle: create scene, add components, save/load, update one tick, shut down.
- Add Lua environment isolation regression coverage.

Acceptance:

- `tools/verify-debug-x64.ps1 -Clean` builds and runs all tests.
- New risky systems have a natural test location.

## Done: M5/M6 First Pass

Completed foundation:

- Project Health panel for missing paths, invalid entity references, and duplicate asset GUIDs.
- Asset sidecar `.meta` files with stable GUIDs and import metadata.
- Asset panel shows GUID and metadata path for selected assets.

Keep watching:

- Scene/prefab serialization still needs GUID-backed asset references.
- Undo/redo, autosave, and searchable Add Component remain later M5 work.

## Done: M7 Core Scripting Safety

Completed foundation:

- Isolated script environments.
- Failing script components disable themselves without stopping the engine.
- Inspector and Project Health expose script error state and reload recovery.

Keep watching:

- Lifecycle expansion needs timing decisions before adding more callbacks.
- Script API docs generation is still pending.

## Done: M8 Renderer Foundation Start

Completed foundation:

- Core-profile-safe VAO/VBO editor grid path.
- Renderer stats for draw calls, visible meshes, triangles, and texture binds.
- Scene view stats display.

Keep watching:

- GL resource ownership still needs RAII wrappers.
- PBR-ready material field scaffolding is still pending.

## Done: M9 Retro PSX Profile First Vertical Slice

Completed foundation:

- Optional Modern/RetroPSX render profile.
- Retro settings struct with low-res, texture, snapping, affine, banding, dithering, and fog fields.
- Scene view Retro PSX preview toggle with internal-resolution presets and live stats.
- Low-resolution framebuffer rendering with nearest-neighbour upscale.
- Nearest texture filtering plus color banding/dither shader hooks.
- Retro fog and projected vertex snapping shader hooks.
- Retro PSX starter scene template with player, camera follow, prompt UI, and a Lua interactable.

Keep watching:

- Affine UV warping remains scaffolding until a separate material shader path is added.
- GL resource ownership still needs RAII wrappers.

## Done: M10 Gameplay Template Systems First Pass

Completed foundation:

- Project-editable input bindings saved to `Config/input_bindings.json`.
- New projects create a default `Config/input_bindings.json` during project creation.
- Default gameplay actions cover Move, Jump, Interact, Fire, Pause, and camera toggle.
- Lua exposes mapped input, scene transitions, dialogue lookup, runtime UI callbacks, and key-value save slots.
- Player controller, camera follow, trigger/collision script callbacks, dialogue, and runtime UI have usable component paths.
- Retro PSX starter scene proves the player/camera/interactable/save loop without engine-code changes.
- Project/settings/input/scene/asset metadata JSON loading is defensive so malformed files fail cleanly instead of breaking inside `json.hpp`.

Keep watching:

- Controller templates are still component/script presets rather than a polished one-click wizard.
- Save slots currently store small key-value gameplay state, not full world snapshots.
- Runtime UI still uses ImGui-backed drawing in the current launcher.

## Done: M11 Physics And Navigation Usability

Completed foundation:

- Simple custom physics remains the explicit current direction.
- Physics debug rendering covers colliders, grounded state, velocity, and nav waypoint links.
- Physics raycast, overlap box, and line-of-sight query APIs exist, with Lua `Physics.Raycast`.
- Inspector controls expose gravity/ground/jump/controller tuning.
- Waypoint graph path helpers and inspector link/agent authoring are in place.
- Lightweight population idle/wander behavior exists for small showcase scenes.

Keep watching:

- AABB controller behavior is usable but not a production character controller.
- Waypoint navigation is the chosen minimal path before any navmesh work.

## Done: M12 Audio System Maturity

Completed foundation:

- Audio listener component updates miniaudio listener transform.
- Audio sources support pitch, spatial distance, bus assignment, and play/pause/resume/stop requests.
- Master/Music/SFX/UI/Ambience bus volume foundation exists.
- Lua audio helpers cover source control and bus volume.
- Asset browser can preview selected audio and display duration/channels/sample rate.

Keep watching:

- Mixer settings are runtime state until project-level audio settings are added.
- Audio preview is simple playback only; waveform/loop-region tooling can wait.

## Done: M13 Animation Foundation

Completed foundation:

- Static mesh import preserves node transforms, submesh ranges, and material-slot metadata.
- Import diagnostics detect skeletal meshes, bones, and animation clips for future glTF-first skeletal work.
- Transform animation clips support position/rotation/scale keys, speed, current time, loop/play state, and animation asset path.
- Animation events can invoke Lua callbacks in the owning script environment and play audio one-shots.
- Scene, prefab, and save-game serializers persist the new animation fields.

Keep watching:

- Runtime skeletal skinning and clip playback remain future scope.
- Per-submesh material assignment and rendering still need a focused renderer/editor pass.

## Done: M14 Packaging Pipeline

Completed foundation:

- MSVC intermediates moved to ignored `Build/Intermediate` folders while outputs stay in repo-level `x64/<Config>`.
- Build profiles persist project packaging settings for resolution, fullscreen, render profile, copy behavior, and debug overlay.
- Editor Build Settings exposes package profile controls and one-click project builds.
- Packages create `Assets`, `Scenes`, `Scripts`, `Config`, `RuntimeData`, and `Logs`.
- Runtime config, manifest, package report, runtime log, GPU info logging, and top-level exception handling are in place.

Keep watching:

- A separate RuntimePlayer project is still future work; current packages use `Demo.exe` copied as `Game.exe`.
- Dependency validation needs clean-machine testing before public alpha.

## Done: M15 Documentation System

Completed foundation:

- Added getting-started, Retro PSX, component-reference, scripting API, architecture, contribution, release-checklist, and public-roadmap docs.
- README now links the public-alpha workflow and sample project.

Keep watching:

- Script API docs are handwritten until an API documentation generator exists.

## Done: M16 Sample Game / Vertical Slice

Completed foundation:

- Added `Samples/RetroPSXVerticalSlice` with project metadata, config, scene, input bindings, Lua interactable, and sample README.
- Sample uses built-in geometry so it remains portable without large binary assets.

Keep watching:

- The sample needs real low-poly art and clean-machine package verification before marketing use.

## Done: M17 Public Alpha Scaffolding

Completed foundation:

- Added MIT license, version file, changelog, issue templates, public roadmap, and release checklist.
- Documented the stable Visual Studio build path and current solution-level parallel scheduling limitation.

Keep watching:

- CI, signed binaries, installer/release packaging, and solution parallel-build cleanup remain M18/Beta hardening.

## Done: M18 Beta Hardening First Pass

Completed foundation:

- Scene, prefab, and project loaders now have explicit version/migration entry points.
- Prefab and project saves now write format/version metadata.
- Malformed serialized entity-reference lists warn and skip bad values instead of throwing through `json.hpp`.
- Added performance baseline and crash triage docs.

Keep watching:

- Automated migration regression tests still need a dedicated suite.
- Clean-machine packaging verification and CI remain open release work.

## Done: M19 V1 Scope Freeze

Completed foundation:

- Added `docs/V1_SCOPE.md` with v1 in-scope, out-of-scope, and release gates.
- Centralized the engine version in `Engine/Version.h`.
- Runtime manifests, project files, and runtime logs now use the same `0.1.0-alpha` version string.

Keep watching:

- No v1 tag or public binary has been produced from this workspace.

## Done: M20 Maintenance And Release Operations

Completed foundation:

- Added `docs/MAINTENANCE.md` with verification, compatibility, dependency, and issue-triage policy.
- Extended the roadmap with M20 so post-alpha work has a stable operating model.
- Release checklist now covers versioned saves, v1 scope docs, baseline docs, crash reporting, and known limitations.
- `tools/verify-debug-x64.ps1 -DemoOnly` provides a build-only Demo plus Engine verification path.

Keep watching:

- CI and automated smoke packaging should become the next major reliability multiplier.

## Done: M21-M25 No-Launch QA Foundation

Completed foundation:

- `tools/qa-release.ps1` chains build-only verification, project data validation, asset metadata validation, packaging preflight, and release readiness checks.
- `tools/validate-project-data.ps1` checks `.meproj`, `.scene`, and `.prefab` JSON shape, version metadata, required project paths, duplicate entity IDs, serialized entity references, and common asset/script paths.
- `tools/validate-assets.ps1` audits recognized imported assets for `.meta` sidecars, metadata fields, source paths, type drift, and duplicate GUIDs.
- `tools/package-preflight.ps1` checks required Debug/Release output files and sample package/project shape without launching executables.
- `tools/release-readiness.ps1` checks version consistency, public docs, roadmap milestones, generated-output ignores, and local-path regressions in solution/project settings.
- `docs/QA.md` documents how to run the checks and what they do not prove.

Keep watching:

- These checks are still local scripts; CI should run them automatically later.
- No-launch QA does not replace manual editor/play-mode/package launch testing for public binary releases.

## Done: M26-M30 Release Reliability Layer

Completed foundation:

- Added `.github/workflows/qa-release.yml` to run `tools/qa-release.ps1 -Clean` on Windows CI.
- Added migration regression coverage for legacy scenes, legacy prefabs, unsupported future scene/prefab versions, and legacy project metadata validation through `Demo.exe --validate-project`.
- Moved cached mesh and texture OpenGL handles toward RAII ownership so cache cleanup is move-only and self-releasing.
- Scene and prefab serialization now writes metadata GUID fallbacks beside asset path fields and can resolve missing paths by GUID during load.
- Project data validation checks serialized GUIDs against `.meta` sidecars.
- Added `tools/package-smoke.ps1` and `tools/capture-performance-baseline.ps1`; release QA now builds the sample package and writes `Build/Reports/performance-baseline.json`.

Keep watching:

- CI runner dependency restore still needs a real-hosted run before it can be called public-release proven.
- Baseline capture is static; package/runtime telemetry now covers frame, load timing, and Windows memory counters, but not GPU timing.

## Done: M31-M35 Runtime Reliability Layer

Completed foundation:

- Renderer-owned GL handles and shader programs now have move-only RAII wrappers with deterministic shutdown.
- Framebuffer storage is resized only when dimensions change.
- `tools/move-asset.ps1` safely moves assets plus `.meta` sidecars and updates scene/prefab path fields by path or GUID.
- `tools/package-clean-machine-audit.ps1` checks package file shape, runtime DLL presence, development artifacts, and local path leaks.
- `MiniEngine.Editor.slnf` and `tools/build-editor-x64.ps1` provide a Demo plus Engine build path that does not build Tests.
- Packaged/runtime mode writes `Logs/runtime_metrics.json` with version, render profile, load timing, frame count, average frame time, max frame time, and Windows memory counters.

Keep watching:

- Asset move/rename still needs editor UI.
- Clean-machine confidence still needs a real VM or CI image run.
- Runtime telemetry still needs packaged GPU timing before performance work gets broad.

## Done: M36-M40 Machine Tuning Layer

Completed foundation:

- `Tests.exe --machine-tune` benchmarks allocator candidates and writes machine-local `engine.cfg` with allocator sizing and job worker count.
- The tuning command writes `Build/Reports/machine-tuning.json` with allocator scores and benchmark rows.
- First editor launch detects missing `engine.cfg`, shows an ImGui tuning screen, and runs tuning before allocator creation.
- If `Tests.exe` is unavailable, the editor writes a safe fallback config so first launch is not blocked.
- `Tools > Machine Tuning...` lets users rerun benchmarks from the editor, with a restart prompt so the allocator takes effect cleanly.
- Startup logs the selected allocator name.

Keep watching:

- Tuning currently focuses on allocators; add more probes only when their results directly change runtime settings.
- The tuning panel can later render charts from `machine-tuning.json`.

## Done: M41-M45 Regression Suite Layer

Completed foundation:

- `Tests.exe --list-suites` lists available regression suites.
- `Tests.exe --suite <name>` runs focused suite selections.
- `Tests.exe --report <path>` writes a JSON report with pass/fail, skipped suites, and suite timings.
- Suite execution catches exceptions so one crash-style failure does not hide the rest of the report.
- The machine-tuning contract now has deterministic regression coverage without running the slow benchmark loop.
- `tools/run-regression-suite.ps1` builds/runs Tests and writes `Build/Reports/regression-suite.json`.
- `tools/verify-debug-x64.ps1` emits the same regression report when tests run.

Keep watching:

- Individual test-case selection can wait until the harness grows beyond suite-level functions.
- CI should call the regression wrapper once hosted dependency setup is stable.

## Done: M46-M50 Bounded Regression Layer

Completed foundation:

- `tools/run-regression-suite.ps1` runs suites as isolated `Tests.exe` processes by default.
- `-SuiteTimeoutSeconds` prevents a stuck suite from trapping the whole run.
- Per-suite stdout, stderr, and JSON child reports are kept under `Build/Reports/`.
- `-Profile smoke|core|full` makes test scope explicit.
- `-SlowSuiteThresholdSeconds` flags slow suites; `-FailOnSlow` can turn that into a gate.
- `.github/workflows/regression-suite.yml` gives regression tests an independent CI path.

Keep watching:

- Use isolated mode for release-style runs; reserve `-Combined` for fast local loops.
- Treat slow-suite warnings as real workflow debt, even when they do not fail the run.

## Done: M51-M55 Tuning And Performance Stability Layer

Completed foundation:

- `Tests.exe --machine-tune` now measures allocator throughput, job worker scaling, transform updates, visibility-style culling, and draw-batch sorting.
- `engine.cfg` records the selected allocator, selected worker count, hardware thread count, and benchmark duration.
- `machine-tuning.json` includes total duration, selected job workers, a probe summary, and detailed category/name/work-item rows.
- The first-run tuning screen and editor tuning panel show what is being tested and summarize the measured results.
- `JobSystem` now applies explicit worker counts directly, while the default constructor still reserves one hardware thread for the main thread.

Keep watching:

- The tuning probes are CPU-side approximations, not GPU timer queries.
- Keep the real tuning command out of normal regression/CI runs unless a reduced mode is added.
- Validate first-launch tuning time on low-end hardware before public binaries.

## Done: M56-M60 Bounded Tuning QA Layer

Completed foundation:

- Machine tuning supports `quick`, `standard`, and `deep` workload modes.
- First launch and editor retuning use standard mode; quick mode is available for smoke QA.
- `Tests.exe --machine-tune --progress <path>` writes phase/ratio progress JSON for editor polling.
- First-run tuning and the editor tuning panel use progress telemetry when available.
- `tools/run-machine-tuning-smoke.ps1` validates the real quick-mode command against temporary generated outputs.
- `tools/audit-roadmap-status.ps1` checks roadmap/status milestone coverage through M60.
- Release readiness now requires M56-M60 roadmap coverage and the new QA scripts.

Keep watching:

- Standard-mode timing still needs real low-end hardware observation before public binary release.
- Deep mode should stay opt-in.

## Done: M61-M65 Machine Profile Hardening Layer

Completed foundation:

- `engine.cfg` now records a machine-profile format, schema version, engine version, and tuning schema version.
- Editor startup refreshes missing, stale, fallback-only, or incomplete profiles before allocator/job startup.
- Allocator startup handles malformed numeric config values with safe fallbacks.
- Machine-tuning progress includes mode, elapsed time, and estimated remaining time.
- `machine-tuning.json` includes startup profile, decision summary, category totals, schema version, and recommendations.
- `tools/inspect-engine-config.ps1` validates active or generated machine config/report outputs.
- Roadmap/status audits and release readiness now cover M1-M65.

Keep watching:

- Clean-machine package/runtime execution remains the big alpha confidence gap.
- Hosted CI should eventually generate quick-mode tuning artifacts and run the config inspector against them.

## Done: M66-M70 No-Benchmark Tuning Planning Layer

Completed foundation:

- `Tests.exe --machine-tune --dry-run` writes a plan and exits before benchmark probes run.
- `MiniEngineMachineTuningPlan` records mode, engine version, hardware threads, workload sizes, worker candidates, phases, output paths, and safety notes.
- The Machine Tuning regression suite validates the dry-run plan shape without running real benchmarks.
- `tools/write-machine-tuning-plan.ps1` generates and validates the plan through a contributor-friendly wrapper.
- README, build, testing, QA, performance, and maintenance docs now distinguish planning from smoke tuning and real tuning.
- Roadmap/status audits and release readiness now cover M1-M70.

Keep watching:

- The editor Machine Tuning panel can later expose the same plan preview.
- Real benchmark confidence still needs low-end and clean-machine measurement; dry-run planning only explains intent.

## Done: M71-M75 Alpha Readiness Tracking Layer

Completed foundation:

- `docs/ALPHA_READINESS.md` is now the source-of-truth public-alpha readiness ledger.
- `docs/KNOWN_LIMITATIONS.md` records current alpha and beta/v1 limitations.
- `tools/alpha-readiness.ps1` writes `Build/Reports/alpha-readiness.json` without launching the editor, runtime, or benchmarks.
- Automated and manual readiness are reported separately so no-launch scripts do not overclaim GUI/runtime confidence.
- Release readiness now requires the alpha readiness docs/tooling and audits milestones through M75.

Keep watching:

- The next real alpha blocker is manual proof: launch editor, create project, open/play/package sample, launch packaged runtime, and repeat on a clean Windows machine.

## Done: M76-M80 Readiness Calibration Layer

Completed foundation:

- Alpha readiness now reports the practical public-alpha estimate separately from evidence-backed gate coverage.
- Automated readiness and manual evidence percentages are visible independently.
- Manual alpha checks have stable IDs and can be read from `Build/Reports/alpha-manual-qa.json`.
- `tools/write-alpha-manual-qa-template.ps1` generates a fillable manual QA evidence file.
- Release readiness now requires the manual QA template tool and audits milestones through M80.

Keep watching:

- The current estimate remains near 75%, while evidence-backed coverage stays lower until manual GUI/package checks are recorded.

## Done: M81-M85 Script Path And Benchmark Reliability Layer

Completed foundation:

- Editor-created Lua scripts now live under `Assets/Scripts` and new `ScriptComponent` paths store `Assets/Scripts/<name>.lua`.
- The editor scans `Assets/Scripts` and copies legacy top-level `Scripts/*.lua` files into the canonical folder when needed.
- Packaging copies canonical scripts into packaged `Assets/Scripts`, including legacy top-level project scripts for compatibility.
- The Retro PSX sample scene and scripting tutorial now use `Assets/Scripts`.
- First-run and editor machine tuning remain real `Tests.exe --machine-tune` benchmark paths; dry-run planning stays separate.
- `tools/inspect-script-paths.ps1` validates project/package Lua references, and release readiness audits milestones through M85.

Keep watching:

- Regenerate package outputs before tagging a public build so ignored packaged artifacts reflect the canonical script layout.
- A future cleanup can offer a user-confirmed migration that removes old top-level script folders after copying.

## Done: M86-M90 Asset Move Safety Layer

Completed foundation:

- `tools/plan-asset-move.ps1` previews source/destination, metadata movement, GUID, and serialized scene/prefab references without modifying files.
- `tools/move-asset.ps1` can write a JSON move report with old/new paths, GUID, metadata movement, and updated serialized files.
- `tools/run-asset-move-smoke.ps1` copies the sample into `Build/Reports`, moves the sample Lua asset, and validates the rewritten scene, script path, project data, and asset metadata.
- The sample Lua script now has a `.meta` sidecar and its scene reference stores the matching GUID fallback.
- Release readiness and QA release now include the asset move smoke, and roadmap/status audits cover milestones through M90.

Keep watching:

- The editor still needs a first-class asset move/rename UI that can surface the same plan before executing a move.
- Add broader move smoke coverage once repository samples include texture, audio, and prefab assets.

## Done: M91-M95 Alpha Candidate Gate Layer

Completed foundation:

- Public-alpha readiness now has a true/false candidate verdict separate from the practical readiness estimate.
- `tools/alpha-release-candidate.ps1` writes `Build/Reports/alpha-release-candidate.json` with blockers, warnings, recent report availability, manual evidence state, and `publicAlphaReady`.
- `tools/alpha-release-candidate.ps1 -RequireManual` fails until all manual alpha checks are recorded as passed.
- Release readiness requires the candidate reporter and, at this layer, audited milestones through M95.
- Alpha docs now state that the candidate report is not a substitute for manual GUI/package/clean-machine evidence.

Keep watching:

- To actually claim public alpha readiness, record a real manual alpha pass and rerun `tools/alpha-release-candidate.ps1 -RequireManual`.

## Done: M96-M100 Manual Evidence Tooling Layer

Completed foundation:

- `tools/inspect-alpha-manual-qa.ps1` validates manual alpha QA evidence independently and can require full completion.
- `tools/update-alpha-manual-qa.ps1` records individual manual checks with pass/fail state, notes, tester, machine, build, and timestamps.
- `tools/run-alpha-manual-qa-smoke.ps1` proves the template, updater, and inspector on disposable evidence under `Build/Reports`.
- Release readiness and QA release include the manual evidence tooling smoke, and roadmap/status audits cover milestones through M100.
- Alpha docs now describe the template, update, inspect, smoke, and strict candidate commands.

Keep watching:

- The smoke report proves tooling only. Public alpha still needs a real editor/package/clean-machine pass recorded in `Build/Reports/alpha-manual-qa.json`.

## Done: M101-M105 Alpha Certification Evidence Layer

Completed foundation:

- `tools/summarize-alpha-evidence.ps1` writes compact JSON and Markdown summaries of the current alpha candidate state.
- `tools/write-alpha-evidence-pack.ps1` collects available readiness, candidate, smoke, clean-machine, regression, performance, and script-path reports under `Build/Reports/alpha-evidence-pack`.
- `tools/inspect-clean-machine-evidence.ps1` focuses on package/runtime/clean-machine proof and can fail strict checks with `-RequireComplete`.
- `tools/run-alpha-certification-smoke.ps1` proves that the strict alpha gate reaches `publicAlphaReady: true` when disposable complete evidence is supplied.
- Release readiness and QA release include the certification-layer checks, and roadmap/status audits cover milestones through M105.

Keep watching:

- The certification smoke proves the tooling path only. Real public alpha still requires real manual evidence and clean-machine proof.

## Done: M106-M110 Manual Alpha QA Checklist Layer

Completed foundation:

- `tools/list-alpha-manual-checks.ps1` prints every stable manual alpha check with current status, notes, and how-to guidance.
- `tools/write-alpha-manual-checklist.ps1` writes `Build/Reports/alpha-manual-checklist.md` with step-by-step checks and pass/fail record commands.
- `docs/MANUAL_ALPHA_QA.md` explains the real manual alpha QA workflow.
- `tools/run-alpha-manual-checklist-smoke.ps1` proves checklist generation and status updates on disposable evidence.
- Release readiness and QA release include the checklist-layer checks, and roadmap/status audits cover milestones through M110.

Keep watching:

- The generated checklist makes manual QA easier, but a real human still has to perform the checks and record honest notes.

## Done: M111-M115 Manual Alpha QA Session Layer

Completed foundation:

- `tools/start-alpha-manual-qa-session.ps1` writes tester, machine, build, evidence path, and checklist defaults for a manual pass.
- `tools/record-alpha-manual-check.ps1` records pass/fail results with required notes and session defaults.
- `tools/show-alpha-manual-qa-status.ps1` writes pass/fail/remaining JSON and Markdown reports.
- `tools/run-alpha-manual-session-smoke.ps1` proves session start, record, and status behavior on disposable evidence.
- Release readiness and QA release include the session-layer checks, and roadmap/status audits cover milestones through M115.

Keep watching:

- The session tools reduce typing, but they do not replace the real editor/package/clean-machine manual pass.

## Done: M116-M120 Roadmap Closeout And Beta Handoff Layer

Completed foundation:

- `tools/write-alpha-qa-runbook.ps1` writes the ordered manual alpha QA runbook under `Build/Reports`.
- `tools/audit-roadmap-completion.ps1` reports M1-M120 roadmap/status coverage plus alpha candidate and manual QA state.
- `tools/write-beta-roadmap-input.ps1` writes the beta-planning input JSON and Markdown reports.
- `docs/BETA_ROADMAP_INPUT.md` explains what evidence to bring back before beta planning.
- `tools/run-roadmap-closeout-smoke.ps1` proves the closeout reports on disposable paths.
- Release readiness and QA release include the closeout-layer checks, and roadmap/status audits cover milestones through M120.

Keep watching:

- The roadmap is closed through M120, but public alpha is still not certified until a real manual alpha pass is recorded and the strict candidate command passes.
