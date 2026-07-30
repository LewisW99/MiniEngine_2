# Milestone Status

This document tracks the roadmap baseline so later work does not skip unfinished foundation items.

## M0: Roadmap And Product Direction

Status: complete enough for the next foundation pass.

- `Roadmap.md` defines the product target, public-alpha path, milestone order, critical path, and risk register.
- `AGENTS.md` converts the roadmap into working rules for agents and contributors.

Remaining follow-up:

- Keep the roadmap updated when scope or milestone order changes.

## M1: Repo And Build Health

Status: mostly complete for Visual Studio 2026 Debug x64.

Done:

- `.gitignore` covers Visual Studio state, build outputs, compiler artifacts, local runtime files, vcpkg output, and temporary verification folders.
- `.gitattributes` marks historic build outputs as generated.
- `Build/MiniEngine.Dependencies.props` centralizes dependency include/library paths and MSVC stability settings.
- `vcpkg.json` declares the current dependency set.
- `README.md`, `docs/BUILDING.md`, and `docs/DEPENDENCIES.md` document the current setup.
- The projects use repo-relative dependency settings instead of personal machine paths.

Known gaps:

- CI is not added yet.
- CMake is not added yet; the supported path is still Visual Studio solution plus `.props`.
- Release-package dependency copying is still a later packaging milestone.

## M2: Core Safety Pass

Status: complete enough to treat M3/M4 as the active boundary.

Done:

- `ComponentArray<T>::Clear()` resets active size.
- `ComponentArray<T>` exposes active count/raw-active access.
- Entity handles include index and generation.
- Component storage keys by full generational entity identity.
- Stale handles are rejected when entity slots are reused.
- Scene save writes version metadata and entity generations.
- Scene load supports old integer-ID scenes through a two-pass old-id to new-handle remap.
- Camera follow, nav waypoint, and nav agent references remap on scene load.
- Missing serialized entity references become invalid handles and log warnings.
- `JobSystem` uses `JobHandle` and shared job state instead of raw owning `Job*`.
- Job waits no longer read worker-deleted memory.
- Audio runtime state is keyed by full generational `Entity` handles instead of raw entity IDs.
- Tests cover component clear/re-add, component removal/destroy, generational stale handles, scene reference remap, invalid references, and job lifetime stress cases.
- Obvious allocator helper ownership in `Demo/main.cpp` and tests now uses `std::unique_ptr`.

Known gaps:

- Prefab and save-game serializers currently do not persist cross-entity handles; add remap tests immediately if that changes.
- Scene migration is versioned but still minimal; future schema changes need explicit migration functions.
- Raw ownership audit is not exhaustive across renderer/OpenGL/resource systems.
- OpenGL/resource RAII remains a later renderer/resource pass.

## M3: Engine/Editor Separation

Status: complete for the current Visual Studio engine/editor layout.

Done:

- `Engine/` no longer includes `Demo/Editor/Managers/ProjectManager.h` or other Demo headers.
- `ProjectContext` owns the engine-level project root and asset root.
- Demo/editor project loading sets both roots before engine systems resolve assets, scripts, audio, or models.
- Asset importer, resource manager, audio system, and script system route asset-like paths through `ProjectContext::ResolveAssetPath`.
- Runtime/project config boundaries are documented in `README.md`, `docs/BUILDING.md`, and this status file.

Known gaps:

- The `Demo` executable still hosts both editor shell and runtime launch modes. A separate runtime player remains a later packaging milestone.
- Editor-only ImGui panels still live under `Demo`; keep them out of `Engine`.

## M4: Test Harness And Regression Safety

Status: complete enough for foundation work; future systems should add focused suites.

Done:

- `Tests.exe` is still command-line friendly and is run by `tools/verify-debug-x64.ps1`.
- A small custom test harness groups suites by system while avoiding a new dependency.
- Test suites now cover ECS, serialization, jobs, project context, asset failure handling, Lua script environment isolation, and an engine lifecycle smoke test.
- The smoke test creates entities/components, updates transforms through the job system, saves/loads a scene, and verifies the loaded component shape.

Known gaps:

- Tests still build as one Visual Studio project rather than a folder-per-suite source layout.
- doctest/Catch2 remains an option later if assertions or reporting need to grow.
- Rendering smoke tests should wait until renderer baseline cleanup reduces OpenGL context fragility.

## M5: Editor Usability Alpha

Status: started; project health and validation are in place.

Done:

- Added a Project Health panel toggle under the Debug menu.
- Project Health checks missing asset folders, missing active scenes, missing mesh/material/audio/script/UI texture paths, invalid camera/nav entity references, and duplicate asset GUID warnings.
- Asset details now show GUID and sidecar metadata path in the Assets panel.

Known gaps:

- Undo/redo, autosave/recovery, broader inspector reset/copy tools, and layout reset remain future M5 work.
- Component add/remove UX exists in pieces but still needs a searchable Add Component popup.

## M6: Asset Pipeline Alpha

Status: first metadata/GUID foundation complete; GUID-backed serialization remains next.

Done:

- `AssetDatabase` creates and preserves `.meta` sidecar files for recognized project assets.
- Metadata includes GUID, type, source/imported paths, last-write timestamp, importer version, import settings, and dependencies.
- Project asset scans detect duplicate GUIDs.
- Config, save, logs, runtime data, and packaged output folders are skipped by asset scans.
- `docs/ASSET_PIPELINE.md` documents the current metadata contract.

Known gaps:

- Scene/prefab serialization still stores project-relative asset paths instead of GUID references.
- Reimport/cache decisions still need a real import cache and importer-specific settings.
- Thumbnails remain simple, with model/audio thumbnails deferred.

## M7: Scripting Alpha

Status: core isolation and error survivability are in place; generated API reference and beta error UX now continue under B8.

Done:

- Lua scripts load into per-component environments, preventing global lifecycle collisions.
- Runtime script errors now mark only the failing `ScriptComponent` as disabled.
- Script components store last error text, function, and line when available.
- The inspector exposes script enabled/error state and an Enable + Reload path.
- Project Health surfaces disabled script errors.

Known gaps:

- Lifecycle support is still limited to the currently wired functions; `OnCreate`, fixed update, and collision callbacks need explicit timing decisions before broadening.
- Script API docs generation is not implemented.
- Hot reload validates syntax before reload, but preserving old runtime state across reloads is still future work.

## M8: Renderer Foundation

Status: started; core-profile cleanup and stats are in place.

Done:

- Removed the editor grid `glBegin`/`glEnd` path.
- Editor grid rendering now uses a VAO/VBO with the existing debug shader.
- Renderer tracks draw calls, visible mesh count, triangle count, and simple texture bind count.
- Scene view displays current renderer stats.

Known gaps:

- OpenGL resource ownership still needs RAII wrappers.
- Material/PBR field scaffolding and deeper uniform cleanup are not complete.
- Rendering smoke tests should be added after the renderer mode/profile work settles.

## M9: Retro PSX Render Profile

Status: first visible vertical slice complete.

Done:

- Added `Renderer::RenderProfile` with `Modern` and `RetroPSX`.
- Added `RetroRenderSettings` with internal resolution, texture filtering, mipmap, vertex snapping, affine UV, color banding, dithering, and fog fields.
- Scene view has a Retro PSX preview toggle plus color-level, dithering, and nearest-filter controls.
- Retro profile applies nearest/linear texture filtering without permanently destroying modern texture settings.
- Retro profile has shader hooks for color banding and ordered Bayer dithering.
- Retro profile renders through a configurable low-resolution framebuffer and upscales with nearest-neighbour sampling.
- Retro fog and projected vertex snapping are wired as shader-controlled settings.
- The scene view exposes internal resolution presets, fog, snapping, nearest filtering, dithering, and active retro stats.
- A Retro PSX starter scene template creates a low-poly room, player controller, camera follow, prompt UI, and a Lua interactable.

Known gaps:

- Affine UV interpolation is still a clean setting/scaffold and needs a separate material shader path.
- UI and ImGui overlays remain outside the retro shader path; debug primitives still render through the debug shader.
- OpenGL resources are still manually owned and should move toward RAII wrappers.

## M10: Gameplay Template Systems

Status: complete for the current public-alpha gameplay-template scope.

Done:

- Default input actions cover movement, jump, interact, fire, pause, and camera toggle.
- Freshly created projects write `Config/input_bindings.json` immediately, so Lua gameplay can use mapped inputs without relying on hardcoded SDL constants.
- The editor has an Input Bindings panel that can add/rebind actions and axes, then save/reload `Config/input_bindings.json`.
- Lua exposes mapped input queries, scene load helpers, dialogue lookup, runtime UI callbacks, and key-value save-slot APIs.
- Player controller, camera follow, trigger/collision callbacks, runtime UI, and dialogue components are wired into play mode.
- The Retro PSX starter scene template includes a player/camera/interactable loop and saves a gameplay flag through Lua.
- Project, settings, input, scene, and asset metadata JSON loaders now reject malformed or partial files without throwing first-chance exceptions from `json.hpp`.

Deferred polish:

- Controller and camera templates are usable component/script presets, not a full one-click wizard yet.
- The save-slot API persists lightweight gameplay values, not complete world-state snapshots.
- Runtime UI is still implemented through the current ImGui-backed launcher path.

## M11: Physics And Navigation Usability

Status: complete for the current small-game usability slice.

Done:

- The roadmap keeps the physics direction on the simple custom physics path for now, with Jolt/Bullet deferred until production reliability demands it.
- Physics debug drawing covers colliders, grounded state, velocity, and navigation waypoint links from the editor Debug menu.
- `PhysicsSystem` exposes raycast, overlap box, and line-of-sight query APIs with layer/trigger filtering.
- Lua exposes `Physics.Raycast(...)` for gameplay interaction checks.
- Physics components expose gravity, ground height, jump impulse, slope-limit, and step-offset tuning in the inspector.
- Navigation has waypoint graph path helpers, nearest-waypoint lookup, and path assignment helpers.
- The inspector can author waypoint links, agent waypoint lists, and agent target entities.
- A lightweight `PopulationComponent` plus `PopulationSystem` supports idle/wander showcase behavior and despawn-distance guards.

Deferred polish:

- The custom physics controller remains AABB-based; true capsule sweeps, slopes, and robust step climbing are still future physics work.
- Navigation is waypoint-graph based, not navmesh based.
- Population support is intentionally lightweight showcase behavior, not a full AI spawning framework.

## M12: Audio System Maturity

Status: complete for the current small-game audio slice.

Done:

- Added `AudioListenerComponent`; audio listeners can be attached to camera/player entities and update miniaudio listener position/orientation.
- Audio sources now support play-on-start, loop, volume, pitch, spatialization, min/max distance, play/pause/resume/stop requests, and bus assignment.
- Added Master, Music, SFX, UI, and Ambience bus volume foundation.
- Lua exposes audio play, pause, resume, stop, one-shot, source volume, source pitch, and bus-volume helpers.
- The asset browser shows audio duration, channels, sample rate, and Play/Stop preview controls for selected audio assets.
- Scene and prefab serialization persist the new source/listener audio fields.

Deferred polish:

- Bus volumes are runtime/editor-session state; project-level persisted mixer settings remain a later packaging/settings pass.
- Audio preview is intentionally simple and does not yet show waveforms.
- Spatial audio uses transform position/orientation; occlusion and reverb zones are future work.

## M13: Animation Foundation

Status: complete for the current foundation slice.

Done:

- Static mesh import handles multiple Assimp meshes, imported node transforms, and material slot metadata.
- Mesh data stores submesh ranges and material indices for future per-slot rendering/material UI.
- Assimp skeletal meshes, bones, and animation clips are detected and reported as importer diagnostics.
- `AnimationComponent` includes animation asset, playback state, loop, speed, current time, transform clip, and event data.
- Scene, prefab, and save-game serialization persist animation asset, speed, transform keys, and animation events.
- The inspector can assign animation assets, add transform keys from the current transform, and author Lua/audio animation events.
- Animation events publish Lua callbacks into the owning script environment and audio one-shots through the runtime audio system.
- `docs/ANIMATION.md` records the M13 boundary and future skeletal path.

Deferred polish:

- Skeletal animation is scoped and diagnosed but not yet a runtime skinning/clip playback system.
- Submesh material-slot rendering metadata exists, but per-slot editor assignment/rendering is still future work.

## M14: Packaging Pipeline

Status: complete for the current local Windows project packaging slice.

Done:

- Visual Studio intermediates now go to ignored `Build/Intermediate/<Project>/<Platform>/<Configuration>/` folders, with final binaries in repo-level `x64/<Configuration>/`.
- Build clean tooling deletes verified generated output/intermediate folders and stops stale MSBuild/compiler/PDB helper processes.
- Project files persist `buildProfile` settings for DebugGame/Development/Release, resolution, fullscreen, render profile, asset/script copy, and runtime debug overlay.
- The editor Build Settings panel exposes build profile, window, render profile, copy, debug-console, scene inclusion, and startup-scene controls.
- Packaging creates a predictable `Assets`, `Scenes`, `Scripts`, `Config`, `RuntimeData`, and `Logs` layout.
- Packaging writes `Config/runtime.cfg`, `Config/runtime_manifest.json`, and `Logs/package_report.txt`.
- Runtime mode applies packaged resolution, fullscreen, render profile, and debug-console settings.
- Packaged runtime writes `Logs/runtime.log` and records version/project/OpenGL/GPU details.
- Top-level runtime exceptions are caught and reported through a fatal Windows dialog plus stderr/log output.
- `docs/PACKAGING.md` documents the current package layout and config fields.

Deferred polish:

- `Game.exe` is still the `Demo` launcher copied and switched into runtime mode by filename; a separate RuntimePlayer project remains future work.
- Dependency validation is local-machine oriented and should still be tested on a clean Windows VM.
- Release profile optimization/signing/installer work is future public-alpha release work.

## M15: Documentation System

Status: complete for public-alpha onboarding.

Done:

- `README.md` now points users through build, editor launch, project workflow, Lua scripting, Retro PSX preview, packaging, samples, and current limitations.
- `docs/GETTING_STARTED.md` provides a first moving-script tutorial.
- `docs/RETRO_PSX_TUTORIAL.md` documents the stylized render profile and current limits.
- `docs/COMPONENT_REFERENCE.md` maps public-alpha components and serialized fields.
- `docs/SCRIPTING_API.md` documents lifecycle, script isolation, common APIs, and error behavior.
- `docs/ARCHITECTURE.md` documents project boundaries, data flow, threading, and renderer direction.
- `CONTRIBUTING.md` records build/review expectations for public contributors.

Deferred polish:

- Script API docs are handwritten; an automated API doc generator remains future M7/M15 polish.
- Component reference should eventually include screenshots and exact inspector control names.

## M16: Sample Game / Vertical Slice

Status: complete for a minimal repository sample.

Done:

- Added `Samples/RetroPSXVerticalSlice` with a project file, scene, config, input bindings, Lua interactable, and sample README.
- The sample uses only built-in cube meshes and one Lua script so it does not require external asset downloads.
- The sample build profile selects `RetroPSX` and is suitable for package-build smoke checks.
- The sample scene covers low-poly geometry, player/camera components, runtime UI text, a light, physics/collider data, and a save-writing interactable.

Deferred polish:

- The sample is intentionally minimal and should be visually polished with real low-poly art before a marketing release.
- A clean-machine package/run verification pass is still needed before attaching it to a public binary release.

## M17: Public Alpha

Status: public-alpha scaffolding complete; release validation remains.

Done:

- Added `LICENSE` using the MIT license.
- Added `VERSION` with `0.1.0-alpha`.
- Added `CHANGELOG.md` with the alpha foundation summary.
- Added `.github/ISSUE_TEMPLATE` bug and feature-request templates.
- Added `docs/PUBLIC_ROADMAP.md` and `docs/RELEASE_CHECKLIST.md`.
- Documented the current MSBuild/Visual Studio scheduling limits and the recommended `Demo.vcxproj` build path.

Deferred polish:

- Public binaries are not produced in-repo.
- No installer or signed build exists yet.
- CI is still missing.
- Full-solution parallel builds remain a known MSBuild 18 scheduling risk; build `Demo.vcxproj` directly or use solution `/m:1` until the solution is split/reshaped.

## M18: Beta Hardening

Status: first beta-hardening pass complete; long-run validation remains.

Done:

- Added explicit migration entry points for scene, prefab, and project JSON.
- Scene loading now accepts legacy array-root scenes, stamps migrated data as `MiniEngineScene` version `1`, and rejects newer unsupported versions.
- Prefab saves now include `format` and `version`; prefab loads warn on legacy unversioned files and reject newer unsupported versions.
- Project saves now include `format` and `version`; project loads warn on legacy unversioned `.meproj` files and reject newer unsupported versions.
- Entity-reference remapping now validates serialized IDs before use so malformed reference lists warn and skip invalid entries.
- Added `docs/PERFORMANCE_BASELINE.md` and `docs/CRASH_REPORTING.md`.

Deferred polish:

- Automated migration regression tests are still needed.
- Clean-machine packaging verification and CI are still needed before a real beta release.
- Editor UX polish remains incremental rather than complete.

## M19: Version 1.0 Scope

Status: v1 scope frozen for this repository state; no v1 tag produced.

Done:

- Added `docs/V1_SCOPE.md` with in-scope, out-of-scope, and release-gate rules.
- Added `Engine/Version.h` so runtime manifests, project files, and logs use one version string.
- Updated release checklist and changelog to include v1 scope, migration gates, performance baseline, and crash triage.

Deferred polish:

- No public binary, release tag, signed package, screenshots, or source archive has been produced from this workspace.
- CI and release packaging automation remain future work.

## M20: Maintenance And Release Operations

Status: complete as an operating model.

Done:

- Added `docs/MAINTENANCE.md` with routine verification, release cadence, compatibility, dependency, and issue triage policies.
- Extended `Roadmap.md` with M20 so post-alpha maintenance has explicit acceptance criteria.
- Updated `docs/FAST_TRACK.md` with M18-M20 completion status and remaining watch items.
- Added `tools/verify-debug-x64.ps1 -DemoOnly` for build-only Demo plus Engine verification without launching executables or building tests.

Deferred polish:

- Maintenance policy still needs automation: CI, smoke packaging, baseline collection scripts, and issue labels.

## M21: Build QA Automation

Status: complete for local no-launch verification.

Done:

- `tools/verify-debug-x64.ps1 -DemoOnly` builds Demo plus Engine without tests or executable launch.
- `tools/qa-release.ps1` provides one local no-launch QA entry point.

Deferred polish:

- CI does not run this automatically yet.

## M22: Data Validation Tools

Status: complete for first-pass project data validation.

Done:

- `tools/validate-project-data.ps1` validates `.meproj`, `.scene`, and `.prefab` JSON shape.
- The validator checks format/version metadata, required project paths, duplicate scene entity IDs, serialized entity references, and common asset/script path fields.

Deferred polish:

- It is a structural validator, not a full engine deserializer.

## M23: Asset Metadata QA

Status: complete for first-pass metadata validation.

Done:

- `tools/validate-assets.ps1` checks recognized imported assets for `.meta` sidecars.
- The validator checks metadata version, GUID, type, source/imported paths, importer version, settings, dependencies, and duplicate GUIDs.

Deferred polish:

- Built-in-only sample projects produce a warning because they do not exercise asset metadata.

## M24: Packaging Preflight

Status: complete for no-launch package readiness checks.

Done:

- `tools/package-preflight.ps1` checks built output files such as `Demo.exe`, `Engine.lib`, Lua, SDL2, GLEW, and Assimp.
- The script validates sample project build profile/startup scene and warns when package output is missing or stale.

Deferred polish:

- It does not launch `Game.exe`; manual or CI smoke launch remains separate.

## M25: Release Readiness Report

Status: complete for local release readiness checks.

Done:

- `tools/release-readiness.ps1` compares `VERSION`, `Engine/Version.h`, and sample `engineVersion`.
- The script checks public docs, roadmap coverage for M21-M25, `.gitignore` essentials, and local-path regressions in solution/project settings.
- Added `docs/QA.md` and linked the no-launch QA path from build/release docs.

Deferred polish:

- Release tagging, binaries, screenshots, and upload automation are still manual.

## M26: CI Release QA

Status: complete for the no-launch QA path.

Done:

- Added `.github/workflows/qa-release.yml`.
- The workflow runs `tools/qa-release.ps1 -Clean` on a Windows runner for pushes, pull requests, and manual dispatch.

Deferred polish:

- Hosted runners still need the same VS 2026/vcpkg dependency availability as a local machine.

## M27: Migration Regression Tests

Status: complete for the current migration surface.

Done:

- Added `Tests.exe` coverage for legacy array-root scenes and unsupported future scene versions.
- Added `Tests.exe` coverage for legacy unversioned prefabs and unsupported future prefab versions.
- Added `Demo.exe --validate-project` so project metadata can be loaded from scripts without opening a window.
- Added `tools/test-migrations.ps1` to create and validate a legacy `.meproj` fixture during release QA.

Deferred polish:

- Future schema bumps should add explicit migration cases instead of only relying on defaults.

## M28: Renderer Resource Lifetime Pass

Status: first RAII cache pass complete.

Done:

- `Mesh` GPU handles are now move-only and self-releasing.
- Cached texture handles in `ResourceManager` are now move-only and self-releasing.
- `ResourceManager::Clear()` still releases resources deterministically before renderer shutdown.

Deferred polish:

- Framebuffers, renderbuffers, vertex arrays owned directly by `Renderer`, and shader programs still need a follow-up RAII pass.

## M29: GUID-Aware Asset References

Status: first backward-compatible GUID reference pass complete.

Done:

- Added `AssetReference` helpers for reading `.meta` GUIDs, resolving missing paths by GUID, and keeping path-first compatibility.
- Scene saves now persist GUIDs beside mesh, material texture, script, audio, animation, and runtime UI texture paths when metadata exists.
- Prefab saves now persist GUIDs beside mesh, material texture, script, audio, and animation paths when metadata exists.
- Scene/prefab loads still read path-only files, but can resolve missing stored paths through metadata GUIDs.
- Project data validation checks serialized GUIDs against sidecar metadata.
- Tests cover scene save GUID output and moved-asset recovery through GUID lookup.

Deferred polish:

- Editor UI still edits path strings directly; a GUID-first picker and asset move operation would make this more complete.

## M30: Package Smoke And Baseline Capture

Status: complete for local no-launch release QA.

Done:

- Added `tools/package-smoke.ps1` to build the sample project package and rerun package preflight.
- Added optional hidden packaged-game launch support for manual smoke checks.
- Added `tools/capture-performance-baseline.ps1` to write static build/package/sample metrics to `Build/Reports/performance-baseline.json`.
- `tools/qa-release.ps1 -Clean` now runs migration smoke, package smoke, release readiness, and baseline capture.

Deferred polish:

- Baseline capture is static/no-launch; real startup time, FPS, and long-run stability measurements still require manual captures, while runtime memory counters are available on Windows.

## M31: Renderer RAII Completion Pass

Status: complete for renderer-owned GL handles.

Done:

- `Shader` is now move-only and releases program objects through one explicit `Release()` path.
- Renderer-owned framebuffers, renderbuffers, textures, vertex arrays, and buffers are wrapped in move-only RAII helpers.
- Renderer shutdown remains explicit and repeatable, while member destructors provide a last-resort cleanup path.
- Main and Retro framebuffer storage is now reallocated only when the target size changes.

Deferred polish:

- Broader renderer work, such as material/shader specialization and affine Retro PSX UV paths, should build on this ownership cleanup instead of changing it incidentally.

## M32: Asset Move/Rename Workflow

Status: complete for scriptable asset moves.

Done:

- Added `tools/move-asset.ps1`.
- The script moves an asset and its `.meta` sidecar together inside the project root.
- Metadata `sourcePath` and `importedPath` are updated to the new project-relative path.
- Scene and prefab asset path fields are updated by matching either the old path or serialized GUID fallback.

Deferred polish:

- Editor UI still needs a first-class asset rename/move command; the script is the safe workflow until then.

## M33: Clean-Machine Package Audit

Status: complete for static package output auditing.

Done:

- Added `tools/package-clean-machine-audit.ps1`.
- The audit checks required runtime files, config, manifest, package report, and SDL2/GLEW DLL presence.
- Package smoke now runs the clean-machine audit after package preflight.
- The audit warns on development artifacts and fails on source-machine paths in package text/config data.

Deferred polish:

- A real VM or CI image with no developer environment installed is still needed before public binary release confidence.

## M34: Editor Build Topology

Status: complete for editor-only build entry points.

Done:

- Added `MiniEngine.Editor.slnf` for the Lua, Engine, and Demo projects.
- Added `tools/build-editor-x64.ps1`, which builds `Demo.vcxproj` directly and does not build Tests.
- Build docs now steer editor/runtime verification toward the Demo plus Engine path when tests are not the goal.

Deferred polish:

- Full solution validation is still useful for solution topology changes, but day-to-day editor/runtime work can avoid scheduling Tests.

## M35: Runtime Telemetry

Status: complete for first-pass runtime/package metrics.

Done:

- Runtime/package mode records project load time, scene load time, total runtime time, frame count, average frame time, and max frame time.
- Runtime metrics are written to `Logs/runtime_metrics.json` beside packaged runtime logs.
- The metrics include version, runtime identifier, render profile, and loaded scene for release-note attachment.

Deferred polish:

- Memory, GPU timing, and editor startup telemetry remain future instrumentation work.

## M36: Machine Tuning Contract

Status: complete for first-pass command-mode tuning.

Done:

- `Tests.exe --machine-tune` runs allocator benchmarks without the normal regression suite.
- The tuning command writes `engine.cfg` with the selected allocator, sizing values, hardware thread count, job worker count, timestamp, and tuning report path.
- The tuning command writes `Build/Reports/machine-tuning.json` with benchmark rows and aggregate scores.
- Normal `Tests.exe` behavior remains the regression suite when no command is supplied.

Deferred polish:

- Additional non-allocator machine probes can be added once they have clear runtime consumers.

## M37: First-Run Engine Bootstrap

Status: complete for editor first launch.

Done:

- Editor startup checks for `engine.cfg` before allocator creation.
- Missing config launches the machine-tuning command through `Tests.exe` and shows an ImGui first-run progress screen.
- If `Tests.exe` is missing, a safe fallback `Linear` allocator config is written so the editor can still start.

Deferred polish:

- The first-run UI is intentionally simple; richer charts can use the JSON report later.

## M38: Editor Tuning UX

Status: complete for manual re-tuning.

Done:

- Added `Tools > Machine Tuning...` in the editor.
- The panel shows the current allocator/config/report paths.
- Re-running tuning prompts that `engine.cfg` is rewritten and restart is required.
- After tuning completes, the panel offers to restart MiniEngine so the allocator choice is applied.

Deferred polish:

- The panel could visualize historical tuning reports after multiple runs.

## M39: Tuned Config Runtime Integration

Status: complete for startup allocator selection.

Done:

- Startup loads the selected allocator from `engine.cfg`.
- Startup loads the tuned job worker count from `engine.cfg`.
- Startup logs the allocator name instead of only the allocator pointer.
- Generated tuning artifacts remain ignored as local machine output.
- Package smoke remains independent from developer-machine tuning unless a package explicitly includes config.

Deferred polish:

- Runtime/package tuning policy should be revisited if a separate RuntimePlayer project lands.

## M40: Tuning QA And Documentation

Status: complete for current workflow docs and readiness checks.

Done:

- Added machine tuning docs to build, testing, QA, maintenance, and README workflows.
- Release readiness now checks the machine tuning source files and docs.
- The normal regression suite does not run allocator benchmarks unless requested.

Deferred polish:

- A future CI job can smoke `Tests.exe --machine-tune` with reduced counts if hosted runtime cost becomes acceptable.

## M41: Regression Suite CLI

Status: complete for focused suite execution.

Done:

- Added `Tests.exe --list-suites`.
- Added repeatable `Tests.exe --suite <name>` filtering.
- Added `Tests.exe --report <path>` JSON report output.
- No-argument `Tests.exe` still runs the full regression suite.

Deferred polish:

- Test names are still suite-level; individual test-case selection can wait until the harness grows case objects.

## M42: Regression Failure Diagnostics

Status: complete for suite-level diagnostics.

Done:

- Each suite is exception-isolated by the test harness.
- Suite durations are printed and written to the JSON report.
- Filtered-out suites are counted as skipped in reports.
- Report write failure marks the run failed.

Deferred polish:

- Per-assertion timing and structured assertion messages remain future harness work.

## M43: Machine Tuning Regression Coverage

Status: complete for deterministic tuning contract coverage.

Done:

- Added a normal regression suite named `Machine Tuning`.
- The suite validates synthetic allocator selection without running the expensive benchmark loop.
- The suite validates `engine.cfg` and `machine-tuning.json` output shape.
- Real benchmark execution remains isolated to `Tests.exe --machine-tune`.

Deferred polish:

- A smaller real benchmark smoke mode can be added later if CI runtime allows it.

## M44: Scriptable Regression QA

Status: complete for local wrapper tooling.

Done:

- Added `tools/run-regression-suite.ps1`.
- The wrapper can build `Tests.vcxproj`, list suites, filter suites, and write `Build/Reports/regression-suite.json`.
- `tools/verify-debug-x64.ps1` now writes the same regression JSON report when it runs tests.

Deferred polish:

- CI can call the wrapper directly once dependency restore is proven on hosted runners.

## M45: Regression Release Gates

Status: complete for current docs/readiness checks.

Done:

- Updated testing, QA, build, maintenance, and roadmap docs with the suite CLI/report flow.
- Release readiness now checks the regression wrapper and M41-M45 roadmap coverage.
- Regression reports remain ignored under `Build/Reports/`.

Deferred polish:

- Release notes can start attaching the JSON report once the public release process is active.

## M46: Isolated Regression Shards

Status: complete for wrapper-managed suite isolation.

Done:

- `tools/run-regression-suite.ps1` now runs selected suites as separate `Tests.exe` processes by default.
- The wrapper preserves `-Combined` for quick local runs.
- Each isolated suite writes stdout, stderr, and child JSON report files under `Build/Reports/`.
- The wrapper aggregates child results into `Build/Reports/regression-suite.json`.

Deferred polish:

- The C++ harness still runs filtered suites in one process when called directly; process isolation lives in the wrapper.

## M47: Regression Timeout Safety

Status: complete for wrapper-launched runs.

Done:

- Added `-SuiteTimeoutSeconds` to the regression wrapper.
- Timed-out suite processes are stopped and marked as failures.
- Timeout status is written into the aggregate report.
- Stale `Tests.exe` processes from interrupted wrapper runs can be avoided by using isolated mode.

Deferred polish:

- Direct `Tests.exe` invocations cannot be force-stopped by the harness itself; use the wrapper for bounded runs.

## M48: Regression Profiles

Status: complete for script-level profiles.

Done:

- Added `-Profile smoke`, `-Profile core`, and `-Profile full`.
- `full` remains the default.
- Explicit `-Suite` values override the profile.
- `smoke` covers fast health checks, while `core` covers foundation systems without the full surface.

Deferred polish:

- Profiles can be tuned over time as suite runtimes stabilize.

## M49: Slow Suite Budgets

Status: complete for reporting and optional failure.

Done:

- Added `-SlowSuiteThresholdSeconds`.
- Slow suites are flagged in console output and aggregate reports.
- Added `-FailOnSlow` for stricter release/CI use.

Deferred polish:

- Long-term slow-suite history still requires CI artifacts or a small report trend tool.

## M50: Regression CI Readiness

Status: complete for a separate regression workflow path.

Done:

- Added `.github/workflows/regression-suite.yml`.
- The workflow runs `tools/run-regression-suite.ps1` independently from release QA.
- Manual runs can choose `smoke`, `core`, or `full`; pull requests default to `core`.
- Release readiness now checks the regression workflow and M46-M50 roadmap coverage.

Deferred polish:

- The workflow still depends on hosted runner dependency availability being proven.

## M51: Extended Machine Tuning Probes

Status: complete for first-pass game-oriented machine probes.

Done:

- `Tests.exe --machine-tune` still benchmarks allocator candidates, but now also runs bounded transform-update, visibility-culling, draw-batch sorting, and job-worker scaling probes.
- Machine tuning repeats real work long enough to be visible while keeping benchmark memory sizes capped for ordinary PCs.
- `machine-tuning.json` now records category/name/work-item/worker-count fields, a `probeSummary`, selected job workers, and total benchmark duration.

Deferred polish:

- The probes are CPU-side approximations; GPU timer queries and real renderer smoke captures remain future instrumentation.

## M52: Tuning Report Visualization

Status: complete for first-run/editor summary display.

Done:

- The first-run tuning screen rotates through actual benchmark phase labels while tuning runs.
- The first-run result view and `Tools > Machine Tuning...` show selected allocator, selected job workers, total benchmark time, and representative probe timings from the JSON report.
- The first-run tuning card now sizes responsively and allows scrolling for small windows.

Deferred polish:

- Historical report charts are still future UI polish.

## M53: Tuned Worker Runtime Contract

Status: complete for current runtime startup.

Done:

- `JobSystem` now treats an explicit constructor value as the actual worker count.
- The default `JobSystem` constructor still reserves one hardware thread for the main thread.
- Runtime startup applies `job_worker_count` from `engine.cfg` without an extra hidden subtraction.

Deferred polish:

- Worker-count selection can be revisited when a separate RuntimePlayer exists and runtime workloads are broader.

## M54: Tuning Regression And Docs Refresh

Status: complete for the expanded tuning contract.

Done:

- The deterministic `Machine Tuning` regression suite validates selected job workers, total duration, and probe summary report fields.
- Testing, performance baseline, QA, and maintenance docs describe the expanded tuning probes and report shape.
- Release readiness checks now include M51-M55 roadmap coverage.

Deferred polish:

- CI still should not run the full real tuning command unless a reduced benchmark mode is added.

## M55: Performance Stability Sweep

Status: complete for this tuning/runtime pass.

Done:

- Machine tuning caps allocator arena sizes and job-worker candidates.
- Tuning writes to machine-local config/report paths only and does not touch project data.
- The expanded tuning path is intended to feel substantial without becoming an unbounded first-launch workload.

Deferred polish:

- Real clean-machine timing should still be captured on low-end hardware before a public binary release.

## M56: Bounded Tuning Modes

Status: complete for current machine-tuning modes.

Done:

- `Tests.exe --machine-tune` accepts `--mode quick`, `--mode standard`, and `--mode deep`.
- First launch and editor retuning use standard mode.
- Quick mode is available for smoke QA and temporary report/config validation.
- Tuning config and report output record the selected mode.

Deferred polish:

- Deep mode remains opt-in and should be used only for deliberate profiling.

## M57: Tuning Progress Telemetry

Status: complete for hidden-process editor progress.

Done:

- `Tests.exe --machine-tune` accepts `--progress <path>`.
- The tuning command writes progress JSON with current phase, step counts, ratio, and completed status.
- First-run tuning and `Tools > Machine Tuning...` poll the progress file and fall back to rotating phase labels if it is not available.

Deferred polish:

- The progress file is intentionally ephemeral under `Build/Reports/`; richer live charts can come later.

## M58: Machine Tuning Smoke QA

Status: complete for quick real-command validation.

Done:

- Added `tools/run-machine-tuning-smoke.ps1`.
- The script runs quick-mode tuning into temporary config/report/progress files under `Build/Reports/`.
- It enforces a timeout and validates selected allocator, selected worker count, probe summary, tuning mode, and completed progress.

Deferred polish:

- CI should use this only after dependency setup is proven; the deterministic regression suite remains the default fast gate.

## M59: Roadmap Status Audit

Status: complete for milestone documentation drift checks.

Done:

- Added `tools/audit-roadmap-status.ps1`.
- The audit now checks roadmap table rows, detailed milestone sections, and status entries through the current audited milestone.
- Release readiness now requires the audit script and current milestone coverage.

Deferred polish:

- The audit checks milestone coverage, not semantic correctness of every acceptance criterion.

## M60: Post-Tuning Release Gate

Status: complete for local release-style coverage.

Done:

- Testing, QA, build, performance, maintenance, fast-track, and README docs now describe tuning modes/progress/smoke usage.
- Release readiness checks M56-M60 roadmap coverage and required tooling.
- The intended local QA path is editor build, core regression, machine-tuning smoke, roadmap audit, and release readiness.

Deferred polish:

- Full public-release confidence still requires clean-machine package runs and hosted CI validation.

## M61: Machine Profile Schema

Status: complete for current profile schema tagging.

Done:

- Added a shared engine profile contract for machine config, tuning report, and progress schema values.
- Tuned and fallback `engine.cfg` files now record config format, schema version, engine version, and tuning schema version.
- The deterministic Machine Tuning regression suite asserts the new schema fields without running the slow real benchmark path.

Deferred polish:

- Future schema migrations should get explicit migration notes once profile fields become user-editable.

## M62: Startup Profile Health

Status: complete for editor startup profile inspection.

Done:

- Startup now inspects machine profile health instead of only checking whether `engine.cfg` exists.
- Editor startup triggers first-run tuning for missing, stale, fallback, or incomplete profiles.
- Allocator startup parses sizing values defensively and falls back safely instead of crashing on malformed config values.
- Startup logs profile schema/tuned/fallback state and warnings.

Deferred polish:

- A dedicated non-editor runtime player should decide whether stale profile refresh is allowed or only logged.

## M63: Tuning Decision Report

Status: complete for first-pass decision metadata.

Done:

- Progress JSON now records version, mode, elapsed milliseconds, and estimated remaining milliseconds.
- Tuning reports now record engine version, config schema version, startup profile, decision summary, category totals, and recommendations.
- First-run and editor tuning UI can show elapsed/remaining timing while tuning runs.

Deferred polish:

- Report history and charts are still future UI polish.

## M64: Engine Config Inspector

Status: complete for local config/report validation.

Done:

- Added `tools/inspect-engine-config.ps1`.
- The inspector validates `engine.cfg` schema, allocator, sizing, worker count, tuned/fallback state, and optional report shape.
- The script can emit JSON for future automation.

Deferred polish:

- CI should run the inspector against generated quick-mode tuning artifacts once hosted dependency setup is stable.

## M65: Profile Release Gate

Status: complete for local release-style coverage.

Done:

- Release readiness now requires the config inspector script.
- Roadmap/status audits now cover M1-M65 and require status blocks to contain a status line.
- The M61-M65 profile hardening layer is documented in roadmap/status files.

Deferred polish:

- Clean-machine alpha release checks still need real package execution on a machine with no development DLLs on PATH.

## M66: Tuning Plan Dry Run

Status: complete for no-benchmark tuning plan generation.

Done:

- `Tests.exe --machine-tune` now accepts `--dry-run`, `--describe`, or `--plan-only`.
- Dry-run writes a plan and exits before allocator, CPU, renderer-CPU, or job-worker probe loops run.
- Dry-run planning is independent of whether an active `engine.cfg` already exists.

Deferred polish:

- The editor UI can later expose plan generation directly from the Machine Tuning panel.

## M67: Workload Transparency Schema

Status: complete for first-pass plan schema.

Done:

- Added `MiniEngineMachineTuningPlan` JSON with versioned format metadata.
- Plans record mode, engine version, hardware thread count, workload sizes, pass limits, target duration, worker candidates, phases, output paths, and no-benchmark notes.
- The Machine Tuning regression suite validates plan shape without running real benchmark probes.

Deferred polish:

- Future GPU timing or renderer probes should extend this plan before they are added to real tuning.

## M68: No-Benchmark Planning Tool

Status: complete for local planning wrapper.

Done:

- Added `tools/write-machine-tuning-plan.ps1`.
- The wrapper can build Tests unless skipped, call the dry-run path, and validate the generated plan.
- The wrapper rejects any plan that does not explicitly mark itself as dry-run/no-benchmark.

Deferred polish:

- CI can run this wrapper cheaply once hosted Windows dependency setup is stable.

## M69: Planning Docs And Workflow

Status: complete for current docs refresh.

Done:

- README, build, testing, QA, performance, maintenance, and fast-track docs describe the planning path.
- Docs distinguish dry-run planning from quick smoke tuning and real standard/deep tuning.
- Generated plan files live under ignored `Build/Reports/` paths.

Deferred polish:

- A short visual example of the plan JSON can be added to public docs later.

## M70: Planning Release Gate

Status: complete for no-benchmark release-style coverage.

Done:

- Release readiness now requires `tools/write-machine-tuning-plan.ps1`.
- Roadmap/status audits now cover M1-M70.
- The M66-M70 planning layer is documented in roadmap/status files.

Deferred polish:

- Full release confidence still requires a clean-machine GUI/editor/package pass separate from this no-benchmark gate.

## M71: Alpha Readiness Ledger

Status: complete for current alpha readiness tracking.

Done:

- Added `docs/ALPHA_READINESS.md`.
- The ledger separates automated no-launch checks from manual editor/package QA checks.
- The document records current readiness, blockers, and public-alpha exit criteria.

Deferred polish:

- Record an actual manual alpha pass once the editor/package workflow has been exercised end to end.

## M72: Known Limitations Register

Status: complete for first public-alpha limitations register.

Done:

- Added `docs/KNOWN_LIMITATIONS.md`.
- Public-alpha limitations and beta/v1 limitations are listed separately.
- Release readiness now requires the limitations document.

Deferred polish:

- Convert the limitations list into release-note bullets when tagging an actual alpha.

## M73: Alpha Readiness Reporter

Status: complete for no-launch readiness reporting.

Done:

- Added `tools/alpha-readiness.ps1`.
- The script checks required docs, tools, sample files, ignored generated paths, and optional recent reports.
- The script writes `Build/Reports/alpha-readiness.json` and can emit JSON to the terminal.

Deferred polish:

- The report can later ingest recorded manual QA results once a manual-pass file format exists.

## M74: Manual Alpha QA Contract

Status: complete for manual QA visibility.

Done:

- The alpha readiness report lists manual checks that still need human confirmation.
- Manual checks cover editor launch, fresh project creation, sample open, play mode, packaging, packaged runtime launch, runtime logs/metrics, clean-machine run, and release-note review.
- Automated and manual readiness are reported separately.

Deferred polish:

- Add a signed/manual QA artifact before a real public alpha tag.

## M75: Alpha Readiness Gate

Status: complete for local no-launch alpha tracking.

Done:

- Release readiness now requires alpha readiness docs and tooling.
- Roadmap/status audits now cover M1-M75.
- The M71-M75 alpha tracking layer is documented in roadmap/status files.

Deferred polish:

- Public-alpha confidence still requires a manual GUI/package pass and clean-machine runtime launch.

## M76: Readiness Score Calibration

Status: complete for calibrated alpha reporting.

Done:

- `tools/alpha-readiness.ps1` now reports public-alpha estimate separately from evidence-backed gate coverage.
- Automated readiness and manual evidence percentages are visible independently.
- The readiness report keeps `overallPercent` as the practical estimate for compatibility while exposing stricter evidence coverage.

Deferred polish:

- Calibrate the estimate again after a full manual alpha pass on clean hardware.

## M77: Manual QA Evidence Schema

Status: complete for manual QA evidence ingestion.

Done:

- Manual alpha checks now have stable IDs.
- `tools/alpha-readiness.ps1` reads `Build/Reports/alpha-manual-qa.json` when present.
- Manual evidence coverage can improve incrementally as checks are marked passed.

Deferred polish:

- Add timestamped/manual signer validation if the project starts shipping signed public builds.

## M78: Manual QA Template Tool

Status: complete for evidence template creation.

Done:

- Added `tools/write-alpha-manual-qa-template.ps1`.
- The tool writes a fillable `Build/Reports/alpha-manual-qa.json` with all current manual alpha checks.
- Generated evidence stays under ignored `Build/Reports/`.

Deferred polish:

- Add a short contributor guide showing a filled example after the first real manual pass.

## M79: Readiness Calibration Docs

Status: complete for current readiness semantics.

Done:

- `docs/ALPHA_READINESS.md` explains the difference between readiness estimate and evidence-backed gate coverage.
- Docs explain how to generate and fill manual alpha QA evidence.
- README, QA, and release checklist reference the alpha readiness/reporting workflow.

Deferred polish:

- Public release notes should quote both the estimate and the remaining manual/clean-machine evidence status.

## M80: Calibrated Readiness Gate

Status: complete for local no-launch calibration checks.

Done:

- Release readiness now requires the manual QA template tool.
- Roadmap/status audits now cover M1-M80.
- The M76-M80 readiness calibration layer is documented in roadmap/status files.

Deferred polish:

- Manual alpha QA remains the next major blocker before claiming public-alpha readiness.

## M81: Canonical Lua Script Location

Status: complete for editor-created scripts.

Done:

- The editor now creates Lua scripts under `Assets/Scripts`.
- New script component assignments store `Assets/Scripts/<name>.lua`.
- The script dropdown scans `Assets/Scripts` and opens scripts through `ProjectContext::ResolveAssetPath`.
- Existing top-level `Scripts/*.lua` files are copied into `Assets/Scripts` during editor script scans when the canonical copy is missing.
- Fresh project creation now creates `Assets/Scripts` instead of a top-level script folder.

Deferred polish:

- A future migration command can offer to remove or archive copied legacy top-level script files after user confirmation.

## M82: Packaged Script Layout

Status: complete for current packaging behavior.

Done:

- Packaging copies canonical Lua scripts into packaged `Assets/Scripts` when script copying is enabled and full asset copying is disabled.
- Legacy top-level project scripts are copied into packaged `Assets/Scripts` for compatibility.
- The Retro PSX sample scene now references `Assets/Scripts/SpinAndSave.lua`, and the sample Lua file lives under `Assets/Scripts`.
- Getting Started and Packaging docs now show scripts under `Assets/Scripts`.

Deferred polish:

- The package still creates an empty top-level `Scripts` folder for legacy layout tolerance; this can be removed once all templates and existing users are migrated.

## M83: Benchmarking Restore Assurance

Status: complete for current startup/editor tuning paths.

Done:

- First editor launch still inspects `engine.cfg` before allocator/job startup.
- Missing, stale, fallback-only, or incomplete machine profiles still trigger `Tests.exe --machine-tune` through the first-run ImGui tuning screen.
- `Tools > Machine Tuning...` remains a real benchmark path with a restart prompt.
- Dry-run planning remains separate from real machine tuning and is documented as no-benchmark review tooling.

Deferred polish:

- Do not run real standard/deep tuning during routine no-launch QA; use quick-mode smoke only when explicitly measuring the command path.

## M84: Script Path Inspection

Status: complete for project and package script-reference checks.

Done:

- Added `tools/inspect-script-paths.ps1`.
- The inspector scans project scenes for `ScriptComponent` paths.
- It fails new top-level `Scripts/...` references by default and verifies every referenced Lua file resolves under the project asset root.
- It can also validate a packaged runtime folder contains the referenced script files.
- Package smoke runs the inspector after package audit.

Deferred polish:

- Prefab script-reference scanning can be added if prefabs begin carrying standalone script-heavy templates.

## M85: Script/Benchmark Release Gate

Status: complete for local no-launch release hygiene.

Done:

- Release readiness now requires `tools/inspect-script-paths.ps1`.
- `tools/qa-release.ps1` runs script path inspection before release readiness.
- Roadmap/status audits now cover M1-M85.
- M81-M85 are documented in `Roadmap.md` and this status ledger.

Deferred polish:

- A clean package rebuild should be run before public tagging so generated package output reflects the new `Assets/Scripts` sample layout.

## M86: Asset Move Planning

Status: complete for no-write asset move previews.

Done:

- Added `tools/plan-asset-move.ps1`.
- The planner resolves source/destination through the project root and asset root.
- Plans report source/destination stored paths, metadata sidecar movement, GUID, warnings, and serialized scene/prefab references that would be updated.
- Plans write JSON under `Build/Reports` by default and do not modify project files.

Deferred polish:

- The editor UI can later show the same plan before confirming an asset move.

## M87: Asset Move Execution Reports

Status: complete for scriptable move reports.

Done:

- `tools/move-asset.ps1` now accepts `-ReportPath`.
- Move reports record old/new stored paths, GUID, metadata movement, asset movement, and updated serialized files.
- Existing project-root path guards and `ShouldProcess` behavior remain in place.

Deferred polish:

- Reports are command-level artifacts; editor integration can later expose a friendlier summary.

## M88: Asset Move Smoke QA

Status: complete for disposable project-copy smoke coverage.

Done:

- Added `tools/run-asset-move-smoke.ps1`.
- The smoke copies the Retro PSX sample into `Build/Reports`, plans and moves the sample Lua asset, and verifies the moved file plus `.meta` sidecar.
- The smoke checks the rewritten scene script path, then runs script path inspection, project data validation, and asset metadata validation against the copy.
- The sample Lua script now has a metadata sidecar and the sample scene stores its script GUID fallback.

Deferred polish:

- Add more smoke cases when texture/audio-heavy sample assets exist in the repository.

## M89: Asset Move Workflow Docs

Status: complete for current no-launch workflow.

Done:

- Asset pipeline docs describe planning, execution reports, and smoke QA.
- README, QA docs, and the release checklist reference asset move smoke.
- Generated asset move plan/report artifacts stay under ignored `Build/Reports` paths.

Deferred polish:

- Add editor screenshots once an in-editor asset move/rename command exists.

## M90: Asset Move Release Gate

Status: complete for local release hygiene.

Done:

- Release readiness now requires `tools/plan-asset-move.ps1` and `tools/run-asset-move-smoke.ps1`.
- Release readiness runs asset move smoke without launching the editor or running real machine tuning.
- `tools/qa-release.ps1` includes asset move smoke.
- Roadmap/status audits now cover M1-M90.

Deferred polish:

- A true clean-machine or hosted CI package run is still required before public binary confidence is claimed.

## M91: Alpha Candidate Criteria

Status: complete for explicit alpha candidacy semantics.

Done:

- Public-alpha estimate remains visible for planning.
- Alpha release candidacy is now treated as a stricter true/false verdict.
- The candidate verdict requires zero automated readiness errors and complete manual alpha QA evidence.
- The roadmap now avoids treating percentage estimates as a release certificate.

Deferred polish:

- The actual manual evidence still needs to be recorded from a real editor/package/clean-machine pass.

## M92: Alpha Candidate Reporter

Status: complete for machine-readable alpha candidate reporting.

Done:

- Added `tools/alpha-release-candidate.ps1`.
- The reporter reads `tools/alpha-readiness.ps1` output plus manual QA evidence.
- The reporter writes `Build/Reports/alpha-release-candidate.json`.
- Reports include readiness percentages, manual evidence counts, recent report availability, warnings, blockers, and `publicAlphaReady`.

Deferred polish:

- Future CI can publish the JSON report as an artifact when hosted Windows runs are stable.

## M93: Manual Evidence Gate

Status: complete for strict candidate mode.

Done:

- `tools/alpha-release-candidate.ps1` supports `-RequireManual`.
- Strict mode fails while any manual alpha check is missing.
- Normal release readiness generates the candidate report without falsely passing manual checks.

Deferred polish:

- A signed tester field or attachment support can be added before public binary release if needed.

## M94: End-Of-Roadmap Alpha Contract

Status: complete for current docs.

Done:

- Alpha readiness docs state that the roadmap endpoint is the public-alpha candidate and manual evidence gate.
- Docs explain that no-launch checks can pass before alpha is ready if manual evidence is incomplete.
- README, QA, release checklist, and fast-track docs reference the alpha release candidate report.

Deferred polish:

- Once manual evidence is complete, update docs/changelog with the actual release-candidate date and evidence summary.

## M95: Alpha Candidate Release Gate

Status: complete for local no-launch release hygiene.

Done:

- Release readiness now requires `tools/alpha-release-candidate.ps1`.
- Release readiness runs the alpha candidate reporter in non-strict mode and preserves its blocker list.
- Roadmap/status audits now cover M1-M95.
- M91-M95 are documented in `Roadmap.md` and this status ledger.

Deferred polish:

- Public alpha is not certifiably ready until `tools/alpha-release-candidate.ps1 -RequireManual` passes with recorded manual evidence.

## M96: Manual Evidence Inspector

Status: complete for standalone manual evidence validation.

Done:

- Added `tools/inspect-alpha-manual-qa.ps1`.
- The inspector validates manual QA format, stable check IDs, duplicate IDs, missing checks, and boolean `passed` fields.
- The inspector writes `Build/Reports/alpha-manual-qa-inspection.json`.
- `-RequireComplete` fails when any expected manual alpha check is incomplete.

Deferred polish:

- Add attachment/signature support later if real release process needs tester artifacts beyond notes.

## M97: Manual Evidence Updater

Status: complete for command-driven manual evidence updates.

Done:

- Added `tools/update-alpha-manual-qa.ps1`.
- Testers can mark each stable manual QA check passed or failed with notes, tester, machine, and build fields.
- The updater can create a missing manual QA evidence file with `-CreateIfMissing`.
- The updater handles older evidence files that do not yet contain timestamp fields.

Deferred polish:

- A future editor UI could call the same command model after each manual alpha step.

## M98: Manual Evidence Tooling Smoke

Status: complete for disposable manual evidence tooling QA.

Done:

- Added `tools/run-alpha-manual-qa-smoke.ps1`.
- The smoke creates a disposable manual evidence file under `Build/Reports`, inspects it incomplete, updates every stable check, then inspects it in strict mode.
- The smoke writes a tooling-only report at `Build/Reports/alpha-manual-qa-smoke/alpha-manual-qa-smoke.json`.
- `tools/qa-release.ps1` includes the smoke in no-launch release QA.

Deferred polish:

- Real manual evidence still has to be recorded separately from smoke output before public alpha can be claimed.

## M99: Manual Evidence Workflow Docs

Status: complete for current alpha evidence workflow docs.

Done:

- Alpha readiness docs now explain template, update, inspect, smoke, and strict candidate commands.
- README, QA docs, release checklist, and fast-track docs reference the command-driven manual evidence workflow.
- Docs state that tooling smoke is not release evidence.

Deferred polish:

- Add screenshots once the manual QA flow gets an editor-facing checklist.

## M100: Manual Evidence Release Gate

Status: complete for local no-launch release hygiene.

Done:

- Release readiness now requires manual evidence inspector, updater, template, and smoke tooling.
- Release readiness runs manual QA tooling smoke before the alpha candidate report.
- Alpha candidate reports track recent manual QA tooling smoke and inspection report availability.
- Roadmap/status audits now cover M1-M100.
- M96-M100 are documented in `Roadmap.md` and this status ledger.

Deferred polish:

- Public alpha is certifiable only after a real manual GUI/package/clean-machine pass is recorded and `tools/alpha-release-candidate.ps1 -RequireManual` passes.

## M101: Alpha Evidence Summary

Status: complete for current release-review summaries.

Done:

- Added `tools/summarize-alpha-evidence.ps1`.
- The tool reads the current alpha candidate report and manual evidence when present.
- It writes `Build/Reports/alpha-evidence-summary.json` and `Build/Reports/alpha-evidence-summary.md`.
- The summary lists readiness percentages, manual evidence counts, blockers, and next actions.

Deferred polish:

- Add release-manager signoff fields once a real public alpha process exists.

## M102: Alpha Evidence Pack

Status: complete for ignored evidence snapshot generation.

Done:

- Added `tools/write-alpha-evidence-pack.ps1`.
- The tool generates a fresh evidence summary and collects available reports under `Build/Reports/alpha-evidence-pack`.
- The pack manifest records which expected reports existed and whether the current candidate is alpha-ready.
- Generated evidence packs remain under ignored `Build/Reports` paths.

Deferred polish:

- Add optional zip creation once release artifacts are intentionally archived outside the repo.

## M103: Clean-Machine Evidence Inspector

Status: complete for focused clean-machine proof inspection.

Done:

- Added `tools/inspect-clean-machine-evidence.ps1`.
- The inspector checks package build, packaged runtime launch, runtime logs/metrics, and clean-machine runtime manual evidence.
- Passed clean-machine proof requires notes.
- Default mode reports missing proof without failing release readiness; `-RequireComplete` fails certification when proof is incomplete.

Deferred polish:

- Real clean-machine proof still needs a VM/CI/second-PC run before public alpha can be certified.

## M104: Alpha Certification Smoke

Status: complete for disposable strict-gate smoke coverage.

Done:

- Added `tools/run-alpha-certification-smoke.ps1`.
- The smoke creates disposable manual evidence, marks all stable manual checks passed with smoke-only notes, then runs manual evidence inspection, clean-machine inspection, strict alpha candidate reporting, and evidence summary.
- The smoke verifies that `publicAlphaReady` becomes true only with complete disposable evidence.
- Smoke output is marked tooling-only and stays under `Build/Reports/alpha-certification-smoke`.

Deferred polish:

- Add a future editor-visible checklist that maps each real manual step to the same evidence IDs.

## M105: Certification Release Gate

Status: complete for local no-launch release hygiene.

Done:

- Release readiness now requires evidence summary, evidence pack, clean-machine evidence, and certification smoke tooling.
- Release readiness runs clean-machine evidence inspection, alpha certification smoke, alpha candidate reporting, and alpha evidence pack generation.
- `tools/qa-release.ps1` includes the same certification-layer checks in no-build QA.
- Roadmap/status audits now cover M1-M105.
- M101-M105 are documented in `Roadmap.md` and this status ledger.

Deferred polish:

- Public alpha remains blocked until real manual evidence and clean-machine proof are recorded, then `tools/alpha-release-candidate.ps1 -RequireManual` passes.

## M106: Manual Check Catalog

Status: complete for command-line manual check discovery.

Done:

- Added `tools/list-alpha-manual-checks.ps1`.
- The tool lists every stable manual alpha check with current pass state, notes, timestamps, and how-to guidance.
- It writes `Build/Reports/alpha-manual-checks.json`.
- Missing manual evidence is reported without failing the listing command.

Deferred polish:

- Add an editor panel that reads the same report when manual QA moves into the UI.

## M107: Manual Checklist Generator

Status: complete for generated manual QA checklists.

Done:

- Added `tools/write-alpha-manual-checklist.ps1`.
- The tool writes `Build/Reports/alpha-manual-checklist.md`.
- The checklist includes each check, how to verify it, current notes, pass/fail record commands, and final certification commands.

Deferred polish:

- Add optional tester/build defaults so repeated local passes need less typing.

## M108: Manual QA User Guide

Status: complete for contributor-facing manual QA docs.

Done:

- Added `docs/MANUAL_ALPHA_QA.md`.
- The guide explains starting evidence, listing checks, generating the checklist, recording pass/fail results, and final certification.
- README, QA docs, release checklist, and alpha readiness docs reference the manual alpha QA workflow.

Deferred polish:

- Add screenshots after the editor workflow is stable enough for release docs.

## M109: Manual Checklist Smoke

Status: complete for disposable checklist QA.

Done:

- Added `tools/run-alpha-manual-checklist-smoke.ps1`.
- The smoke creates disposable manual evidence, lists checks, generates a checklist, records one passed check, and verifies the status report updates.
- Smoke output is marked tooling-only and stays under `Build/Reports/alpha-manual-checklist-smoke`.

Deferred polish:

- Expand smoke coverage if the manual checklist gains optional tester/build defaults.

## M110: Manual Checklist Release Gate

Status: complete for local no-launch release hygiene.

Done:

- Release readiness now requires manual check listing, checklist generation, checklist smoke, and the manual QA guide.
- Release readiness runs manual check listing, checklist generation, and checklist smoke.
- `tools/qa-release.ps1` includes the same checklist-layer checks in no-build QA.
- Roadmap/status audits now cover M1-M110.
- M106-M110 are documented in `Roadmap.md` and this status ledger.

Deferred polish:

- Public alpha still requires a real person to perform and record the checklist before strict certification can pass.

## M111: Manual QA Session Defaults

Status: complete for current command-line manual QA sessions.

Done:

- Added `tools/start-alpha-manual-qa-session.ps1`.
- The tool writes `Build/Reports/alpha-manual-qa-session.json`.
- Session data captures tester, machine, build, manual evidence path, and checklist path.
- The tool creates the manual evidence template when needed and can generate the checklist.

Deferred polish:

- Add an editor entry point that starts the same session from a Manual QA panel.

## M112: Manual QA Record Helper

Status: complete for session-aware manual check recording.

Done:

- Added `tools/record-alpha-manual-check.ps1`.
- The helper reads tester, machine, build, and evidence path from the active session.
- Real records require notes by default.
- The helper delegates persistence to `tools/update-alpha-manual-qa.ps1` and prints status after each record.

Deferred polish:

- Add optional note templates per check if repeated public-alpha passes need more consistency.

## M113: Manual QA Status Report

Status: complete for pass/fail/remaining reporting.

Done:

- Added `tools/show-alpha-manual-qa-status.ps1`.
- The tool writes `Build/Reports/alpha-manual-qa-status.json` and `.md`.
- The report separates passed, failed, and remaining manual checks and names the next check ID.

Deferred polish:

- Add a compact terminal table if the checklist grows beyond the current 9 checks.

## M114: Manual QA Session Smoke

Status: complete for disposable session workflow QA.

Done:

- Added `tools/run-alpha-manual-session-smoke.ps1`.
- The smoke starts a disposable session, records one passed check and one failed check, and verifies status counts.
- Smoke output is marked tooling-only and stays under `Build/Reports/alpha-manual-session-smoke`.

Deferred polish:

- Expand the smoke if session defaults later include attachments or release-manager signoff.

## M115: Manual Session Release Gate

Status: complete for local no-launch release hygiene.

Done:

- Release readiness now requires session start, record helper, status report, and session smoke tooling.
- Release readiness runs manual QA status reporting and session smoke.
- `tools/qa-release.ps1` includes the same session-layer checks in no-build QA.
- Roadmap/status audits now cover M1-M115.
- M111-M115 are documented in `Roadmap.md` and this status ledger.

Deferred polish:

- Public alpha still requires a real tester to start a session, perform checks, and record honest pass/fail notes.

## M116: Alpha Manual QA Runbook

Status: complete for generated manual alpha runbooks.

Done:

- Added `tools/write-alpha-qa-runbook.ps1`.
- The runbook is generated from the stable manual check catalog and writes to `Build/Reports/alpha-manual-qa-runbook.md`.
- The runbook includes setup, ordered check sections, pass/fail record commands, strict certification commands, evidence pack generation, and beta input generation.

Deferred polish:

- Add screenshots or editor-panel links if the manual QA workflow later moves into the UI.

## M117: Roadmap Completion Audit

Status: complete for roadmap closeout reporting.

Done:

- Added `tools/audit-roadmap-completion.ps1`.
- The report runs the roadmap/status audit through M120 and records alpha candidate state, manual QA counts, remaining manual work, warnings, and blockers.
- `-RequireAlphaReady` can make the audit fail when public alpha has not been manually certified.

Deferred polish:

- Add signed release-manager fields once public releases need approval metadata.

## M118: Beta Roadmap Input Brief

Status: complete for alpha-to-beta handoff preparation.

Done:

- Added `tools/write-beta-roadmap-input.ps1`.
- The generated report lists required beta-planning inputs, alpha/manual QA status, evidence pack paths, and likely beta themes.
- Added `docs/BETA_ROADMAP_INPUT.md` as the stable guide for what to bring back after manual QA.

Deferred polish:

- Replace likely beta themes with evidence-ranked beta epics after real manual QA and clean-machine reports are recorded.

## M119: Roadmap Closeout Smoke

Status: complete for no-build closeout QA.

Done:

- Added `tools/run-roadmap-closeout-smoke.ps1`.
- The smoke generates disposable closeout reports under `Build/Reports/roadmap-closeout-smoke`.
- It verifies the manual QA runbook, roadmap completion report, beta roadmap JSON, and beta roadmap Markdown contain the expected identifiers.

Deferred polish:

- Add stricter schema validation if closeout reports become public release artifacts.

## M120: Final Roadmap Release Gate

Status: complete for local no-launch release hygiene through M120.

Done:

- Release readiness now requires the M116-M120 closeout tools and beta handoff doc.
- Release readiness and no-build QA release run the runbook, beta input, roadmap completion, and closeout smoke steps.
- Roadmap/status audits now cover M1-M120.
- The alpha evidence pack collects closeout reports when they are available.
- M116-M120 are documented in `Roadmap.md` and this status ledger.

Deferred polish:

- Public alpha still requires a real manual pass before `tools/alpha-release-candidate.ps1 -RequireManual` can certify the build.

## Next Recommended Work

Move to post-M120 beta roadmap preparation next:

1. Complete the ordered manual alpha QA pass and record all nine checks with `tools/record-alpha-manual-check.ps1`.
2. Run strict alpha certification and generate the alpha evidence pack.
3. Bring back failed-check notes, clean-machine notes, runtime logs, runtime metrics, and hardware observations.
4. Use `tools/write-beta-roadmap-input.ps1` plus the evidence pack to draft the beta roadmap.
5. Rank beta work by release risk and user pain, especially crash diagnostics, undo/redo, clean-machine validation, renderer/resource stability, and migration hardening.

For a condensed execution order, see `docs/FAST_TRACK.md`.

## Release Candidate Phase 4: Data Model And Cooking

Status: implemented foundation and validated through the solution build.

Done:

- Stable type GUIDs, stable field IDs, and shared field policy metadata no longer depend on compiler RTTI names.
- Scene/prefab version maps, registered Transform/Tag serializers, explicit migration steps, unknown-field diagnostics, atomic saves, and bounded recovery backups are in place.
- Asset metadata version `2` tracks source/settings hashes, dependencies, and outputs; the database validates the graph and performs relevant-input incremental reuse.
- Versioned cooked envelopes and a deterministic cooked manifest cover runtime asset categories through one extensible kind field.
- `MiniAssetWorker` provides process isolation, structured progress/results, cancellation, timeout, quarantine, and full-input cache reuse.
- `MiniEnginePlayer` is isolated from editor/importer libraries and consumes the cooked sample project using package-relative read-only resolution.

Follow-up beyond Phase 4:

- Convert each remaining legacy component block to the registered serializer table as that component is next changed.
- Replace the generic payload envelope with optimized per-asset binary layouts where profiling demonstrates a loading or size benefit.
- Migrate the full gameplay launcher from authoring-path compatibility to direct cooked payload decoding.

## Release-Candidate Phase 5 — Editor Design Refresh (Complete)

- Semantic MiniEngine theme, density, DPI, high-contrast and reduced-animation preferences replace default ImGui styling.
- Seven project-local, resettable, quarantined layout presets; command palette and persistent status bar.
- Hierarchy search/multi-selection/lock/visibility/cycle-safe reparenting and asset filter/list/dependency workflows.
- Automated theme/layout/workspace safety tests pass in Debug and Release.

## Release-Candidate Phase 6 — Lua 2.0 (Complete)

- Full documented lifecycle with fixed updates, enable/disable/destroy, collision/trigger/input/event dispatch and deferred structural mutation.
- Isolated chunk environments, debug-preserving bytecode cache, serializable `State` hot reload, failure rollback, structured traces and debugger snapshots.
- Default safe-library sandbox, instruction budgets, explicit trusted-project policy, real cooked Lua bytecode, and runtime-only package API.
- Shared versioned API registry generates docs/stubs and marks graph-callable functions; Lua/visual events interoperate.
- Focused lifecycle, reload, sandbox, runaway script, parity, packaging-boundary, interoperability and memory tests pass.


## Release-Candidate Phase 7 — Visual Programming Language (Complete)

- Version 2 graph schema, stable graph/node IDs, typed links, migration diagnostics, constant folding, unreachable-node analysis, bounded-cycle validation, and versioned compiled IR are implemented.
- Per-entity VM state, deterministic event execution, delays, gates, bounded loops, safe entity validation, instruction budgets, source-node runtime errors, breakpoints, watches, and authoring/cooked caching replace per-event JSON traversal.
- The registry-driven RC node catalogue, graph-editor document model, compiler diagnostics UI, isolated visual-graph cooking, and the visual acceptance project are present.
- Focused compiler, VM, migration, budget, editor-command, and cooked-worker validation pass.

## Release-Candidate Phase 8 — Renderer Foundation And Capabilities (Complete)

- Backend-facing typed generational resource handles and live-count tracking cover buffers, textures, samplers, programs, pipelines, framebuffers, and queries.
- Scene shaders are external files; preprocessing, variant keys/cache, reflected uniform validation, readable diagnostics, and last-valid fallback are available.
- Component-population extraction produces a sorted/cullable frame snapshot and exposes visibility, draw/state, and upload counters.
- The dependency-validated render graph declares shadow, opaque, transparent, debug/selection, post-process, and UI/composite passes and resizes safely.
- Modern rendering uses a linear RGBA16F scene target with one final gamma conversion; startup capability resolution selects BaselineGL33 or EnhancedGL43Plus and reports fallbacks.
- Debug output/object labels, GPU frame timing, capability/fallback details, and the active pass graph are visible through renderer diagnostics/editor UI.
- Focused handle-lifetime, capability fallback, graph ordering/validation, shader-cache, extraction/culling/sort, and minimise-size tests pass.


## Release-Candidate Phase 9 — Modern Render Profile (Complete)

- The modern path consumes the complete visible RC metallic/roughness material set with correct colour/data texture spaces, deterministic opaque/cutout/transparent/overlay queues, two-sided policy and a hidden deferred height field.
- Scene sky, global environment reflections, ambient contribution, exposure and configurable fog affect output.
- Versioned data-first profiles are editable, copyable and validated; Modern Low/Balanced/High/Ultra share one renderer and remain separate from machine quality selection.
- Profile serialization, validation, render-queue ordering and reopen tests pass.

## Release-Candidate Phase 10 — Retro Render-Profile Family (Complete)

- Retro style is selected by profile asset ID independently of quality, with exact low-resolution, upscale, filtering, mipmap, texture-budget, vertex-snap, shading, quantization, dither, fog and shadow-policy data.
- PSX Authentic, PSX Clean, Low-Poly Unlit, Pixel 3D and Early-3D Smooth ship as packaged assets with documented costs.
- The viewport profile picker, profile editor, non-destructive texture warnings, material compatibility inspector and four compatibility debug views are available; editor UI remains full resolution.
- Affine warp is implemented as an explicitly experimental approximation. Integer/aspect resize, serialization/reopen, preset validation and quality/style separation tests pass.


## Release-Candidate Phase 11 — Runtime Lighting, Shadows, And Baking (Complete)

- Transform-aware directional, point, spot, ambient, and explicitly experimental area-approximation lights feed a stable profile-limited GL 3.3 list.
- Range/frustum proxy culling, stable importance, layer enablement, mixed/baked policy, and live renderer counters are implemented.
- Directional one-to-three-cascade and spot depth shadows use a profile/device-bounded atlas, bias/normal bias, hard/PCF tiers, conservative static spot caching, warnings, and editor atlas/cost inspection. Point shadows remain intentionally unavailable on the baseline RC path.
- The replacement baker collects receivers and casters, validates/generates deterministic charts, traces geometry-aware direct light and AO, dilates padding, hashes all relevant inputs, publishes atomically, supports progress/cancellation, and restores cached metadata.
- Static materials sample linear lightmaps at runtime; dynamic objects use realtime lights plus ambient/environment.
- Focused attenuation, cone, transform, stable-limit, shadow-budget, deterministic-cache, cancellation, and runtime-metadata tests pass.

## Release-Candidate Phase 12 — Post-Processing, Tone Mapping, And LUT Workflow (Complete)

- The renderer executes an explicit linear HDR order with quality-tiered bloom mip downsample/reconstruction, exposure, linear/Reinhard/filmic/ACES curves, RGB16F `.cube` grading, lens effects, FXAA, and exactly one final gamma conversion.
- Global/bounded volumes resolve deterministically by priority/entity, blend radius/weight, and per-property overrides; active contributors/pass plans are inspectable.
- `.cube` validation, identity LUT, gradient thumbnails, runtime strip upload/blending, isolated worker cooking, cooked-manifest packaging, and colour-space documentation are present.
- Low/retro profiles omit bloom and unsupported depth of field is hidden from normal inspector controls.
- Focused identity/tone-map, volume, tier plan, neutral LUT, malformed LUT, preview, and cooked-kind tests pass.

## Release-Candidate Phase 13 -- Runtime Gameplay Systems (Complete)

- Fixed-step physics now supports scaled box/sphere/capsule bodies, forces, queries, character motion, paired contact/trigger events, interpolation, and bounded teardown behind an explicit fallback-backend boundary.
- Skeletal model/clip import, hierarchy evaluation, transitions, crossfades, events, root motion, GPU palettes, shadow skinning, editor preview, Lua functions, and graph nodes are connected.
- Bounded asynchronous navmesh baking/pathfinding, smoothed agent paths, miniaudio buses/streaming/voice policy/recovery, and an ImGui-independent retained runtime UI contract are present.
- Actual cancellable file streaming, chunk activation, transactional staged scene transitions, cycle-safe hierarchy activation/destruction, and persistent-object repair are covered by focused tests.
- `Samples/RuntimeGameplayAcceptance` validates and packages as a package-relative two-scene acceptance project.

Known boundary:

- The RC physics and grid-nav implementations are deterministic built-in backends intended to preserve stable component APIs; advanced production physics or polygon-nav backends remain replaceable future work.

## Release-Candidate Phase 14 -- Hardware Scalability And Performance (Complete Framework)

- Render style, quality budget, and executable capability are independent, with auditable resolution/fallback output.
- Windows hardware probing, five versioned quality assets, dynamic resolution hysteresis, screen-size LOD selection, and renderer/audio/streaming/background-work budgets are implemented.
- Eight deterministic benchmark scenario fixtures and validation cover rendering, entities, lighting, particles, streaming, physics, scripting, and combined gameplay.
- Performance summaries record median CPU/GPU/load, one-percent-low FPS, hitches, memory/VRAM, and draw calls in atomic JSON.

External evidence still required before RC certification:

- Run and attach the benchmark suite on identified low-end, mainstream, and high-end reference PCs. The repository intentionally does not fabricate those three hardware measurements.

## Release-Candidate Phase 15 — Packaging, Installer, Updates, And Project Safety (Automated Scope Complete)

- Referenced-only cooking follows the validated asset dependency closure and explicit loose-asset list.
- Development and Shipping policy, deterministic SHA-256 package manifest, release-only DLL selection, separate build-ID symbols, isolated player, read-only package paths, and build-aware crash reports are implemented.
- Per-user install/repair/uninstall preserves project data. Signed manifest verification, failed-update preservation, rollback, and retained-version tooling have automated smoke coverage.
- Canonical confinement, traversal/symlink rejection, bounded package parsing, Unicode paths, and crash-report path redaction have focused tests.
- Clean-VM launch and production signing remain external certification work.

## Release-Candidate Phase 16 — Test Architecture And Production Evidence (Automated Scope Complete)

- The first-party suite registry and MiniTest layer coexist with the integration harness.
- Unit/integration coverage spans the Phase 16 subsystem matrix; deterministic render fixtures, malformed-input fuzzing, bounded stress, performance thresholds, source archive audit, licences, and SPDX SBOM tooling are present.
- Release CI describes MSVC Debug/Release, clang-cl ASan, analysis, shaders, package, archive, licence, and SBOM lanes.
- Real GPU goldens, reference-PC performance, eight-hour soak, 100-cycle certification, installer VM, and external beta evidence remain external.

## Release-Candidate Phase 17 — Stabilisation And Sign-Off (Automated Scope Complete; Certification Blocked)

- Feature-freeze policy, defect ledger, RC checklist, current candidate records, two-candidate enforcement, and sign-off reporting are implemented.
- All local automated candidate evidence is green for build me-0.1.0-alpha-3b7621b98d48080f4a46.
- The full gate is intentionally false while external evidence is pending. Local smoke records are not release certification.
- The next development roadmap is MiniEngine_Post_RC_Product_Roadmap.md; feature work must not be merged into the frozen RC line before external closure.


## Post-RC Phase 18 -- External Certification Foundation (Ready; External Work Pending)

- Build-bound evidence workspaces, SHA-256 artifact validation, hardware/role/duration/cycle policy checks, and RC-gate integration are implemented.
- The current authoritative package has a generated preflight whose result is deliberately incomplete and false while all real external missions remain pending.

## Post-RC Phase 19 -- Editor Ownership Decomposition (Automated Scope Complete)

- The editor lifecycle now delegates shell/layout, typed commands, explicit panel dispatch/context, universal search integration, and visual-graph state to owned translation units; the legacy panel implementation unit is capped by a checked-in exception budget.
- Stable panel IDs support per-panel open/close plus reset/open-all/close-all behavior, and stable command IDs are shared by menus, shortcuts, and search.
- Visual graph model implementation moved out of its public header. The older scene/prefab static serializer headers remain measured exceptions until a fixture-backed ABI extraction is safe.
- `tools/report-editor-ownership.ps1` enforces line/direct-include budgets, while CI captures MSBuild binary logs for compile-time inspection. The existing suite split remains one `Tests.exe`.

## Post-RC Phase 20 -- Universal Search And Keyboard Flow (Complete)

- One ranked index covers commands, assets, live generational entities, registered components/fields, script APIs, visual nodes, settings, and documentation.
- Exact/prefix/token/acronym/substring/keyword/context/recent/favourite/priority ranking, paged virtualized presentation, measured memory, owner release, generation rejection, cancellation, and atomic incremental publication are covered.
- Command and visual-node popups request focus once, preserve UTF-8 buffered input, expose visible reasons, and support arrows, Enter, Tab, and Escape. Right-click and drag-off-pin flows share the service.
- Asset/project refreshes and committed scene changes rebuild the project-owned index incrementally without exposing partial generations.

## Post-RC Phase 21 -- Blueprint-Style Visual Scripting Interaction (Complete)

- Graph tabs, breadcrumbs, pan/zoom, frame-all/selection, minimap, box selection, alignment, distribution, straightening, duplicate, remapped copy/paste, safe replacement/reconnection/delete, reroutes, notes, and movable/collapsible groups are implemented.
- Typed pins distinguish execution/data flow; drag-off search filters compatible inputs, ranks nearby/entity/event/recent context, creates and autoconnects the best input, and keeps keyboard chaining active.
- Begin Play, Tick, Fixed Tick, collision, trigger, input, scene, UI, animation, dialogue, and custom events are first-class registry nodes. `Entity.Rotate` is a real compiler/VM opcode.
- Invalid link kinds/types, occupied inputs, duplicate pasted IDs, and stale endpoints cannot be persisted by the model. All editor output continues through the versioned compiler IR and VM.
- Transactional graph actions, breakpoint/watch/current-node diagnostics, pulsing execution wires, error navigation, proportional visible-node layout, and a 2,000-node culling budget have focused automated coverage.

Manual evidence still required:

- Complete the mouse and keyboard editor missions on a real DPI-scaled desktop, including IME composition, drag feel, reduced-motion preference, and sustained interaction with a representative 2,000-node graph. Automated model tests do not fabricate those UI observations.

## Post-RC Phase 22 -- Visual Graph Semantics And Lua Translation (Complete)

- A deterministic graph-wide index covers events, variables, functions, component fields, asset references, and cross-graph calls. Rename preview/apply, extract-to-function, and inline use single editor transactions with stable ID remapping and typed boundaries.
- Compiler diagnostics cover dead paths, constant/impossible branches, missing lifecycle events, uninitialised values, illegal cycles, and declared instruction budgets. Extracted function calls expand through the existing versioned compiler IR.
- One-way Lua generation uses stable formatting, collision-free locals, explicit lifecycle functions, shared ScriptApiRegistry metadata, graph/node comments, explicit compatibility shims, and Lua-line-to-node source maps. Unchanged input produces byte-identical output in the versioned conformance tests.
- The editor provides rename/find-reference preview, extract/inline controls, side-by-side graph/Lua preview, warnings, source-map navigation, confined new-asset export, and a confirmed detach workflow that retains the original graph path. Existing Lua assets are never overwritten.

Manual evidence still required:

- Review generated Lua and the preview/diff at normal and high-DPI scales, exercise source-map navigation using a real Lua runtime error, and confirm the detach workflow on a disposable project. Automated coverage does not claim lossless Lua-to-graph conversion or certify every graph-only compatibility shim as native Lua semantics.

## Post-RC Phase 23 -- Lua Authoring And Debugging Workspace (Complete)

- `LuaAuthoringWorkspace` provides project-relative, versioned diagnostics plus completion, signature text, hover documentation, outline, references, safe API/asset refactor previews, repository formatting/lint policy, and sandbox capability reporting from shared scripting metadata.
- The Script Editor now synchronizes the active project Lua document and shows focused metadata-backed completion for incomplete member expressions without taking keyboard focus.
- Conditional breakpoints, watches, locals, call stack, entity context, pause/step/continue commands, instruction budgets, and shutdown rejection have a deterministic editor-side debug session model.
- Hot reload reports preserve/reset/reject from the serializable `State` contract, while graph/Lua comparisons and generated source maps connect runtime Lua lines back to graph node GUIDs.

## Post-RC Phase 24 -- Scene, Hierarchy, Selection, And Inspector Flow (Complete Foundation)

- `SceneEditingModel` owns typed/saved/paged hierarchy queries, 100,000-entry virtualization, generational selection/history, focus/frame/reveal, lock/hide/isolate state, cycle-safe keep-local/keep-world reparent previews, and ordered undo/redo snapshots.
- Component add search ranks exact/prefix/category/current-workflow/recent/common matches. Component and batch rename operations expose preview scope before one atomic transaction.
- Shared component/field metadata drives mixed-value inspection, type/range/unit/asset validation, tooltips, reset, copy/paste, and animation/script affordances. Local/world transform previews reject stale concurrent edits.
- Scene validation groups empty/duplicate names, stale parents, and cycles into fixable entity issues. Hierarchy destruction explicitly previews selected and descendant scope, rejects stale previews, and restores records and ordering through undo.

## Post-RC Phase 25 -- Prefab, Variant, And Reusable Content Workflow (Complete Foundation)

- `PrefabWorkflow` resolves source/variant inheritance and nested prefabs on temporary documents, rejects cycles/missing sources/future schemas before publication, and applies stable-order overrides with inherited/overridden/added/removed/conflicted states.
- Field, component, entity, and whole-instance apply/revert scopes are transactional. Three-way source/variant/instance comparison exposes ownership conflicts.
- Confirmed unpack removes prefab linkage and repairs internal entity references through a stable ID map without partially mutating rejected operations.
- Schema v3 adds explicit nested and override tables. Migration preview lists changes and publishes through atomic JSON writes only after retaining the original as a version-labelled backup.

Manual evidence still required:

- Exercise completion, hover/signature presentation, breakpoints, watches, hot reload, graph/Lua navigation, hierarchy drag preview, 100,000-row scrolling, multi-edit widgets, prefab comparison, override apply/revert, unpack and migration recovery in the real DPI-scaled editor. Automated model and build evidence does not certify mouse feel, popup layout, runtime debugger hook timing, or every component-specific asset picker.

## Post-RC Phase 26 -- Asset Browser, Import, And Dependency Workflow (Complete)

- `AssetWorkflow` supplies paged searches over 100,000 assets with type, tag, favourite, recent, and saved-collection facets. The Assets panel uses row clipping and project-relative atomic `Config/asset_browser.json` persistence.
- Thumbnail work is priority ordered, budgeted, cancellable, and deduplicated.
- The editor presents a confirmable import preview with detected type, destination, settings, duplicates, and actionable errors. Reimport diff models report source, settings, dependency, and cooked-output changes before publication.
- Forward/reverse dependency traversal, inclusion explanations, missing references, and cycles are explicit. Transactional moves publish through a caller-supplied operation and retain the prior record if publication fails.
- Quarantine/retry state and bulk-setting dry runs keep failed imports and large edits reviewable rather than silently mutating the asset database.

## Post-RC Phase 27 -- Rendering Authoring And Shipping Reachability (Complete)

- `RenderWorkflow` drives material color-space/fallback presentation, profile cost comparison, shader reachability, per-light budgets, bake preflight/progress/cancellation, post contribution inspection, and real `.cube` LUT before/after samples in existing editor panels.
- Shader reachability is deterministic and emits package metadata. Release package construction removes editor-only `debug.vert` and `debug.frag`.
- The runtime treats its debug shader as optional, while all editor-grid, physics, navigation, and light-debug rendering remains guarded behind successful debug-shader creation. Shipping content therefore does not require an editor debug shader.

## Post-RC Phase 28 -- Animation Authoring And Runtime Contract (Complete)

- `AnimationWorkflow` covers clip trim/speed/loop, event markers, root-motion paths, retarget diagnostics, state search, transition authoring, blend-tree weights, runtime snapshots, script/graph event insertion, and tiered skinning budgets.
- Preview and runtime transform animation use the same `AnimationSystem::SampleClip` sampler and persisted trim bounds. Reimport replaces imported clip/skeleton data while preserving state names, trim/speed/loop, transitions, parameters, events, and root-motion policy.
- The animation inspector provides state search, trim/root-path controls, transition priority/interruption, blend weights, runtime state, retarget/budget diagnostics, and transactional marker insertion into Lua or an open visual graph. Runtime chooses the highest valid priority and protects a non-interruptible active cross-fade.

Manual evidence still required:

- Exercise the asset, material/lighting/bake, and animation workflow presentation in the real editor at normal and high DPI. Validate thumbnail GPU upload behaviour, material and LUT preview fidelity, real-device lighting/bake cost, skeleton overlays, retarget results on representative production rigs, and long-running animation playback. The deterministic model tests do not fabricate those GPU or UX observations.

## Post-RC Phase 29 -- Physics And Navigation Authoring (Complete)

- Stable generational collider handles and an explicit deterministic-backend capability contract keep future backend replacement isolated.
- The Physics & Navigation panel provides layer/mask editing, contact/trigger and collider-handle inspection, read-only query previews, fixed-step/interpolation diagnostics, reusable physics-material and character-controller assets, nav source/bounds validation, tile inspection, agent overlays, and blocked-path explanations.
- All heavy overlay and bake-preview models live in MiniEngineEditor; Runtime exposes only backend, material, controller, and query contracts.

## Post-RC Phase 30 -- Audio, Dialogue, And Runtime UI Workflow (Complete)

- The Audio, Dialogue & Runtime UI panel exposes bus activity and quality budgets, streaming voice pressure, spatial attenuation handles, silent platform fallback diagnostics, localization-aware dialogue validation, shared Lua/visual/engine event search, retained UI hierarchy, navigation order, safe areas, and UI style assets.
- Dialogue schema 2 persists speaker, localization key, graph links, and Lua/visual event bindings while loading schema-1 content with defaults.
- Headless tests cover audio lifecycle fallback, dialogue and style serialization, layout/safe-area behavior, event search, and low-end audio/UI budgets.

## Post-RC Phase 31 -- World Streaming And Large-Project Scale (Complete)

- Chunk descriptors now carry spatial bounds, dependencies, asset groups, estimated memory, priority, attempts, and retry state. The editor exposes live async states, cancellation, retry, dependency diagnostics, group budgets, resident/high-water memory, and publication generation state.
- Streaming concurrency, memory, and background slices resolve from the active quality preset. Cancelled or incomplete generations cannot publish.
- Deterministic persistent-entity handoff, evidence-driven origin-rebase assessment, and a bounded 100-cycle/256-chunk lifecycle fixture cover scale foundations without prematurely enabling origin rebasing.

Manual evidence still required:

- Validate collider/nav overlays, audio meters and spatial handles, dialogue graph flow, safe-area presentation, and chunk maps in the real DPI-scaled editor.
- Run representative navmesh geometry, audio devices, localized content, controller navigation, and large-world projects on low-end/reference hardware. Automated contracts do not fabricate device, GPU, UX, or long-duration memory evidence.

## Post-RC Phase 32 -- Play Mode, Debugging, Replay, And Recovery (Complete Foundation)

- Play mode now uses explicit Edit, Playing, Paused, Stepping, Stopping, and Recovering states. Frame/fixed stepping, clamped timescale, and input/event pause gate the real simulation loop.
- Edit and runtime scenes are isolated under project-relative .mini/play. Stop first captures a runtime snapshot and opens a field diff; Discard, Keep Snapshot, and Apply Selected are explicit. Project/scene mismatches and prefab-owned fields block apply.
- Replay documents are versioned, deterministically ordered, bounded by event count and bytes, and confined to the project. Timeline events retain entity/component, CPU-zone, and script-line links.
- Recovery manifests contain only project-relative paths. Restart offers Open Recovered Copy or Keep Project Scene; recovery never writes the project scene without an explicit Save.
- The automated lifecycle fixture covers 100 enter/pause/step/stop cycles. Reference-machine leak/race certification remains external evidence.

## Post-RC Phase 33 -- Project Creation, Templates, Samples, And Learning (Complete Foundation)

- Project creation checks writable location, native SDK, manifest dependency provider, and the already-created baseline GPU context with actionable recovery text.
- Versioned Lua, Visual Scripting, Modern 3D, Retro 3D, Dialogue, and Runtime UI templates are available alongside Guided and Blank projects. Template artifacts remain project-relative and exclude generated output.
- In-editor contextual help is searchable, keyboard-focused, and routes Show Me actions through stable command IDs. Template and onboarding validators reject stale tutorial command IDs.
- Release CI validates the template catalog and sample fixture before packaging the acceptance project.

## Post-RC Phase 34 -- Cooking, Packaging, And Release Manager UX (Complete Foundation)

- The Release Manager consumes the same deterministic PackageManifest model as package CLI output. Development and Shipping policy, asset dependency errors, debug-DLL/signature blockers, and navigation targets are visible before publication.
- Every manifest file and project asset receives an inclusion/exclusion explanation. Build-ID diffs cover path, hash, bytes, role, DLL, shader, and cooked-asset changes.
- Separate symbols, update signature/retained versions/rollback history, reproducible local/CI commands, and an explicit build-ID-isolated external smoke launch are exposed in the editor.
- Shipping preflight refuses obvious debug runtimes or an invalid update signature policy. Real certificate trust, installer, and clean-machine evidence remain external gates.