# MiniEngine Roadmap To A Finished, Publicly Usable Engine

**Document purpose:** define where MiniEngine is now, what "finished" means, every major milestone between the current build and a credible public v1, and the concrete steps needed to get there.

**Baseline inspected:** `MiniEngine.zip` source snapshot, including `Engine/`, `Demo/`, `Tests/`, Visual Studio project files, current editor/runtime code, and the existing engine-learning roadmap.

**Current strategic direction:** MiniEngine should not try to become a full Unreal/Unity/Godot replacement. It should become a focused, lightweight, local-first C++/Lua 3D engine with a strong editor loop, transparent internals, and a distinctive optional Retro PSX render profile.

---

## 0. Executive Summary

MiniEngine is already beyond a toy engine. It has a real editor shell, ECS, components, scene serialization, Lua scripting, asset import, OpenGL rendering, post-processing, project management, audio, physics, navigation-related components, runtime UI components, profiler/allocator work, a job system, and a prototype build pipeline.

The gap between where it is now and a finished public engine is not one single missing feature. The gap is reliability, workflow completion, renderer identity, documentation, packaging, reproducible builds, and public-user trust.

The realistic target should be:

> A solo developer can download MiniEngine, create a small 3D project, import assets, write Lua gameplay, use the editor, save/load scenes, preview and package a Windows build, and understand errors without modifying engine source.

A strong marketable identity would be:

> MiniEngine: a lightweight C++/Lua 3D engine with a built-in Retro PSX render profile for low-poly horror, demakes, stylized prototypes, and small indie games.

---

## 1. Current State: What Exists Now

### 1.1 Project Structure

Current top-level shape:

```text
MiniEngine.sln
README.md
Engine/
Demo/
Tests/
x64/
benchmarks.csv
engine.cfg
```

Important observations:

- There is a Visual Studio solution with separate `Engine`, `Demo`, and `Tests` projects.
- There is a minimal `.gitignore`, but the zip contains many generated build artifacts.
- There are Debug/Release outputs, DLLs, OBJ files, PDBs, TLOGs, and other generated files inside the source tree.
- `README.md` currently only contains the title `# MiniEngine`.
- Several engine files depend directly on `Demo/Editor/Managers/ProjectManager.h`, which means engine code is not cleanly separated from editor/demo code.
- The project appears Windows-first and Visual-Studio-first.

### 1.2 Existing Engine Systems

The codebase currently includes these major systems:

- ECS foundation:
  - `Entity`
  - `EntityManager`
  - `ComponentManager`
  - `ComponentArray<T>`
  - `EntityMeta`
- Components:
  - animation
  - audio source
  - camera follow
  - collider
  - dialogue
  - light
  - material
  - mesh
  - navigation agent
  - navigation waypoint
  - player controller
  - runtime UI
  - tag
- Core systems:
  - renderer
  - render system
  - transform system
  - input system
  - physics system
  - audio system
  - camera controller system
  - player controller system
  - navigation system
  - UI system
  - script system
  - settings manager
  - scene serializer
  - prefab serializer
  - save game manager
  - async loader
  - streaming manager
  - job system
  - thread pool
  - profiler overlay
  - allocator tests
- Rendering:
  - OpenGL/GLEW rendering
  - shaders embedded in code
  - mesh rendering
  - materials
  - framebuffer path
  - post-process pass with exposure/gamma/vignette
  - render modes/debug modes
  - editor grid rendering
- Asset pipeline:
  - Assimp model import path
  - stb image texture path
  - miniaudio-related audio import/playback path
  - asset database/importer foundation
- Editor/demo:
  - ImGui editor
  - docking-style layout
  - scene viewport
  - hierarchy/details/assets-style panels
  - startup/recent projects
  - project manager
  - gizmo controller
  - build/prototype builder
  - script API helper code
- Runtime/game mode:
  - `--game` style runtime path appears present
  - settings loading
  - prototype build pipeline
  - play-mode scene support

### 1.3 Current Strengths

MiniEngine already has some rare strengths for a solo custom engine:

- The editor exists and is not just a command-line renderer.
- There is a scripting layer, which is vital for iteration.
- The engine has a component model, not just hardcoded demos.
- Scene serialization exists.
- Asset import exists.
- There is early runtime packaging work.
- The codebase is small enough that a motivated developer can understand it.
- It has a chance to become transparent and educational, unlike very large commercial engines.
- A Retro PSX renderer direction fits the engine scale very well.

### 1.4 Current Weaknesses

These are the main blockers between the current state and public usability:

- Build is not yet clean/reproducible for strangers.
- README/docs are effectively missing.
- Generated build artifacts are mixed into the source tree.
- Engine code depends on demo/editor project manager code.
- ECS entity handles are not generational.
- `ComponentArray<T>::Clear()` clears storage but does not reset `m_Size`.
- Scene loading does not appear to remap saved entity references through an old-id to new-entity table.
- Job system uses raw `Job*` and deletes jobs while waiters may still read them.
- Lua scripts appear vulnerable to global lifecycle function collisions.
- Renderer still has `glBegin/glEnd` usage despite an OpenGL 3.3 core-style setup.
- Asset identity is not yet robust enough for public projects.
- Tests are too thin for engine-level confidence.
- Editor workflow is incomplete for public users: undo/redo, validation, clear errors, and templates are all needed.

---

## 2. Definition Of Finished

MiniEngine should have staged definitions of finished. Do not aim for "equal to Unreal". Aim for clear user-facing thresholds.

### 2.1 Internal Alpha

MiniEngine reaches internal alpha when:

- You can build it from a clean checkout on your machine.
- You can create/load projects reliably.
- You can create/save/load scenes without entity reference corruption.
- You can enter play mode repeatedly without common crashes.
- You can import at least models, textures, and audio.
- You can script basic gameplay with Lua.
- You can package a basic runtime build manually or semi-automatically.
- You have tests for the most dangerous core systems.

### 2.2 Private Alpha

MiniEngine reaches private alpha when:

- One or two trusted people can clone/build/run it using the README.
- They can create a small scene without you explaining every step.
- Errors appear in understandable places.
- The editor no longer depends on hardcoded machine paths.
- The engine can survive basic misuse: missing files, bad scripts, broken references.
- A sample project is included.

### 2.3 Public Alpha

MiniEngine reaches public alpha when:

- A stranger can download a release build and run it without compiling.
- A developer can also build from source using documented steps.
- The editor has a clear first-run experience.
- A sample Retro PSX project demonstrates the engine identity.
- Project creation, asset import, scene editing, scripting, play mode, and packaging work end-to-end.
- There is a known-issues page.
- There is a clear license.
- There is a basic issue-reporting template.

### 2.4 Beta

MiniEngine reaches beta when:

- Multiple small projects can be made without engine-source modifications.
- APIs are stable enough that old projects usually continue to load.
- Serialization has versioning and migration support.
- The Retro PSX renderer is genuinely useful, not just a shader experiment.
- Docs cover every built-in component and system.
- Crashes produce useful logs.
- Editor actions have undo/redo for common workflows.
- Build packaging is one-click for Windows.

### 2.5 Version 1.0

MiniEngine reaches v1.0 when:

- A small 3D game can be built and shipped on Windows using only the editor, Lua scripts, imported assets, and documented extension points.
- The editor is stable enough for day-to-day use.
- The runtime build does not depend on editor code.
- The engine has a strong identity: lightweight C++/Lua plus optional Retro PSX rendering.
- There is at least one polished sample game/template.
- The public repo/release package looks professional.
- There is a roadmap beyond v1.

---

## 3. Product Vision

### 3.1 What MiniEngine Should Be

MiniEngine should become:

- Lightweight.
- Local-first.
- Source-readable.
- Fast to open.
- Easy to build.
- C++ internally, Lua for gameplay.
- Editor-driven, but not bloated.
- Great for small 3D games and retro-styled prototypes.
- Transparent about performance and memory.
- Friendly to people learning engine programming.

### 3.2 What MiniEngine Should Not Try To Be Yet

Do not attempt these before v1:

- Full Unreal-scale AAA renderer.
- Full Unity-style asset store ecosystem.
- Console support.
- Multiplayer framework.
- Massive terrain/world partition system.
- Full visual scripting system.
- Full node-based material editor.
- Complex animation graph comparable to Unreal.
- Complete physics engine written from scratch unless this is the explicit learning goal.
- Cross-platform support for every desktop/mobile/web target.

### 3.3 Market Position

Best positioning:

> A tiny C++/Lua 3D engine for fast retro-styled indie prototypes and small games.

Possible tagline:

> Build small 3D games with a readable engine, Lua gameplay, and a built-in PSX-style renderer.

Primary users:

- Solo devs making retro horror/demakes.
- Students learning C++ engine architecture.
- Developers who find Unity/Unreal too heavy.
- Hobbyists who want source-level control.
- Small teams needing simple 3D plus scripting.

---

## 4. Quality Principles

These are non-negotiable rules for every milestone.

### 4.1 Build Principle

A fresh user must be able to build or run MiniEngine without editing hardcoded paths.

### 4.2 Runtime Separation Principle

Runtime engine code must not depend on editor/demo systems.

### 4.3 Serialization Principle

Saved projects/scenes must continue to load or fail with an explainable migration error.

### 4.4 Debuggability Principle

If something fails, the engine should tell the user:

- what failed
- where it failed
- why it failed if known
- how to fix it if obvious

### 4.5 Small Engine Principle

Prefer small, inspectable systems over giant black-box architecture.

### 4.6 Retro Renderer Principle

The PSX-style renderer should be optional, configurable, and marketable. It should not break the standard renderer.

### 4.7 C++ Safety Principle

Engine code should move steadily toward:

- RAII ownership
- explicit lifetimes
- no raw owning pointers
- type-safe IDs/handles
- deterministic cleanup
- clear interfaces
- small functions
- testable behavior

---

## 5. High-Level Milestone Map

| Milestone | Name | Goal | Rough Priority |
|---|---|---|---|
| M0 | Roadmap and Product Direction | Decide finished target and engine identity | Immediate |
| M1 | Repo and Build Health | Fresh checkout builds cleanly | Critical |
| M2 | Core Safety Pass | ECS, jobs, serialization, references are safe | Critical |
| M3 | Engine/Editor Separation | Runtime engine no longer depends on Demo/editor | Critical |
| M4 | Test Harness | Regression tests exist for dangerous systems | Critical |
| M5 | Editor Usability Alpha | Editor can be used without source edits | High |
| M6 | Asset Pipeline Alpha | Stable asset IDs, metadata, import cache | High |
| M7 | Scripting Alpha | Isolated Lua scripts and robust error UX | High |
| M8 | Renderer Foundation | Core-profile-safe renderer with stats | High |
| M9 | Retro PSX Render Profile | Marketable visual identity | High |
| M10 | Gameplay Template Systems | Basic player, camera, trigger, UI, save loop | High |
| M11 | Packaging Pipeline | One-click Windows playable build | High |
| M12 | Sample Project | Complete small sample game/template | High |
| M13 | Public Docs | Build guide, tutorials, API/component docs | High |
| M14 | Public Alpha Release | Strangers can try it | High |
| M15 | Documentation System | Public docs and contributor guidance | High |
| M16 | Sample Game / Vertical Slice | A visible sample proves the workflow | High |
| M17 | Public Alpha | A documented first public snapshot | High |
| M18 | Beta Hardening | Stability, migrations, UX polish | Medium |
| M19 | Version 1.0 Scope | Small games can ship | Final |
| M20 | Maintenance And Release Operations | Keep releases healthy after alpha/v1 | Ongoing |
| M21 | Build QA Automation | Repeatable no-launch build verification | Ongoing |
| M22 | Data Validation Tools | Scene/project/prefab data can be checked offline | Ongoing |
| M23 | Asset Metadata QA | GUID sidecars can be audited offline | Ongoing |
| M24 | Packaging Preflight | Package readiness can be checked without launching | Ongoing |
| M25 | Release Readiness Report | Release gates are scriptable and documented | Ongoing |
| M26 | CI Release QA | No-launch release QA runs on Windows CI | Ongoing |
| M27 | Migration Regression Tests | Legacy scene, prefab, and project formats are tested | Ongoing |
| M28 | Renderer Resource Lifetime Pass | OpenGL resources move toward RAII ownership | Ongoing |
| M29 | GUID-Aware Asset References | Scene/prefab asset references include GUID fallbacks | Ongoing |
| M30 | Package Smoke And Baseline Capture | Packaging and static baseline captures are scriptable | Ongoing |
| M31 | Renderer RAII Completion Pass | Renderer-owned GL handles and shaders clean up deterministically | Ongoing |
| M32 | Asset Move/Rename Workflow | Asset moves preserve metadata and serialized references | Ongoing |
| M33 | Clean-Machine Package Audit | Packages can be audited for missing runtime files and path leaks | Ongoing |
| M34 | Editor Build Topology | Editor/engine builds avoid dragging Tests into the graph | Ongoing |
| M35 | Runtime Telemetry | Runtime/package runs write basic timing and frame metrics | Ongoing |
| M36 | Machine Tuning Contract | Tests.exe can benchmark and write machine-local engine config | Ongoing |
| M37 | First-Run Engine Bootstrap | Missing engine.cfg triggers a guided first-run tuning pass | Ongoing |
| M38 | Editor Tuning UX | Tuning can be re-run from the editor with a restart prompt | Ongoing |
| M39 | Tuned Config Runtime Integration | Allocator startup and reports use the selected machine profile | Ongoing |
| M40 | Tuning QA And Documentation | Machine tuning is documented and checked by release readiness | Ongoing |
| M41 | Regression Suite CLI | Tests.exe can list, filter, and report suites | Ongoing |
| M42 | Regression Failure Diagnostics | Suite failures are isolated and timed | Ongoing |
| M43 | Machine Tuning Regression Coverage | Tuning config/report logic is covered without slow benchmarks | Ongoing |
| M44 | Scriptable Regression QA | Regression suite runs through a repeatable tool wrapper | Ongoing |
| M45 | Regression Release Gates | Test docs and readiness checks cover the regression workflow | Ongoing |
| M46 | Isolated Regression Shards | Each suite can run in its own bounded process | Ongoing |
| M47 | Regression Timeout Safety | Stuck suites are stopped and reported instead of trapping the run | Ongoing |
| M48 | Regression Profiles | Smoke, core, and full suite selections are scriptable | Ongoing |
| M49 | Slow Suite Budgets | Slow suites are flagged in generated reports | Ongoing |
| M50 | Regression CI Readiness | Regression workflow can run independently in CI | Ongoing |
| M51 | Extended Machine Tuning Probes | Machine tuning measures game-relevant CPU and scheduling workloads | Ongoing |
| M52 | Tuning Report Visualization | First-run and editor tuning UI explain what was measured | Ongoing |
| M53 | Tuned Worker Runtime Contract | Tuned worker counts are applied exactly at runtime | Ongoing |
| M54 | Tuning Regression And Docs Refresh | Expanded tuning report fields stay tested and documented | Ongoing |
| M55 | Performance Stability Sweep | Tuning workloads stay bounded and safe for ordinary PCs | Ongoing |
| M56 | Bounded Tuning Modes | Quick, standard, and deep tuning modes keep benchmark cost intentional | Ongoing |
| M57 | Tuning Progress Telemetry | Hidden tuning processes write progress for editor UI polling | Ongoing |
| M58 | Machine Tuning Smoke QA | Real quick-mode tuning is scriptable with timeout and report validation | Ongoing |
| M59 | Roadmap Status Audit | Roadmap and status docs can be compared automatically | Ongoing |
| M60 | Post-Tuning Release Gate | Release readiness covers the M56-M60 tuning/status layer | Ongoing |
| M61 | Machine Profile Schema | engine.cfg carries an explicit schema and engine version | Ongoing |
| M62 | Startup Profile Health | Editor startup refreshes stale or invalid machine profiles safely | Ongoing |
| M63 | Tuning Decision Report | Reports explain startup choices, totals, progress timing, and restart needs | Ongoing |
| M64 | Engine Config Inspector | Machine profile config/report validation is scriptable | Ongoing |
| M65 | Profile Release Gate | Release readiness covers the M61-M65 profile hardening layer | Ongoing |
| M66 | Tuning Plan Dry Run | Tests.exe can describe machine tuning without executing benchmark probes | Ongoing |
| M67 | Workload Transparency Schema | Dry-run plans list workloads, phases, candidates, outputs, and safety notes | Ongoing |
| M68 | No-Benchmark Planning Tool | Contributors can generate a tuning plan through a script wrapper | Ongoing |
| M69 | Planning Docs And Workflow | Docs explain when to plan, inspect, smoke, and run real tuning | Ongoing |
| M70 | Planning Release Gate | Release readiness covers the M66-M70 no-benchmark planning layer | Ongoing |
| M71 | Alpha Readiness Ledger | Public-alpha readiness has a source-of-truth doc | Ongoing |
| M72 | Known Limitations Register | Alpha limitations are explicit and release-note friendly | Ongoing |
| M73 | Alpha Readiness Reporter | No-launch alpha readiness can be summarized as JSON | Ongoing |
| M74 | Manual Alpha QA Contract | Manual launch/play/package checks are separated from automated gates | Ongoing |
| M75 | Alpha Readiness Gate | Release readiness covers the M71-M75 alpha tracking layer | Ongoing |
| M76 | Readiness Score Calibration | Alpha estimate, automated checks, and manual evidence are reported separately | Ongoing |
| M77 | Manual QA Evidence Schema | Manual alpha checks can be recorded with stable IDs | Ongoing |
| M78 | Manual QA Template Tool | Contributors can generate a fillable manual alpha QA report | Ongoing |
| M79 | Readiness Calibration Docs | Docs explain estimate versus evidence-backed coverage | Ongoing |
| M80 | Calibrated Readiness Gate | Release readiness covers the M76-M80 calibration layer | Ongoing |
| M81 | Canonical Lua Script Location | Editor-created Lua scripts live under Assets/Scripts | Ongoing |
| M82 | Packaged Script Layout | Packaging preserves canonical script paths in runtime builds | Ongoing |
| M83 | Benchmarking Restore Assurance | First-run and editor machine tuning remain real benchmark paths | Ongoing |
| M84 | Script Path Inspection | Project and package script references are validated by tooling | Ongoing |
| M85 | Script/Benchmark Release Gate | Release readiness covers the M81-M85 reliability layer | Ongoing |
| M86 | Asset Move Planning | Asset moves can be previewed without modifying project files | Ongoing |
| M87 | Asset Move Execution Reports | Asset moves write machine-readable reports | Ongoing |
| M88 | Asset Move Smoke QA | Asset move/reference rewrite behavior is scriptable on a disposable project copy | Ongoing |
| M89 | Asset Move Workflow Docs | Contributors understand plan, move, inspect, and smoke commands | Ongoing |
| M90 | Asset Move Release Gate | Release readiness covers the M86-M90 asset move layer | Ongoing |
| M91 | Alpha Candidate Criteria | Public-alpha readiness has an explicit automated/manual verdict | Ongoing |
| M92 | Alpha Candidate Reporter | A script writes the current alpha release-candidate verdict | Ongoing |
| M93 | Manual Evidence Gate | The alpha candidate can fail when manual QA evidence is incomplete | Ongoing |
| M94 | End-Of-Roadmap Alpha Contract | Roadmap/docs state exactly what makes alpha ready | Ongoing |
| M95 | Alpha Candidate Release Gate | Release readiness covers the M91-M95 alpha candidate layer | Ongoing |
| M96 | Manual Evidence Inspector | Manual alpha evidence can be validated independently | Ongoing |
| M97 | Manual Evidence Updater | Manual alpha checks can be recorded without hand-editing JSON | Ongoing |
| M98 | Manual Evidence Tooling Smoke | Manual evidence tooling is covered on disposable files | Ongoing |
| M99 | Manual Evidence Workflow Docs | Docs explain record, inspect, smoke, and strict candidate commands | Ongoing |
| M100 | Manual Evidence Release Gate | Release readiness covers the M96-M100 manual evidence layer | Ongoing |
| M101 | Alpha Evidence Summary | Alpha readiness can be summarized for release review | Ongoing |
| M102 | Alpha Evidence Pack | Current alpha evidence can be collected into a review folder | Ongoing |
| M103 | Clean-Machine Evidence Inspector | Clean-machine package proof has a focused checker | Ongoing |
| M104 | Alpha Certification Smoke | The strict alpha gate is smoke-tested with disposable complete evidence | Ongoing |
| M105 | Certification Release Gate | Release readiness covers the M101-M105 certification layer | Ongoing |
| M106 | Manual Check Catalog | Manual alpha checks can be listed with status and instructions | Ongoing |
| M107 | Manual Checklist Generator | A tester can generate a step-by-step alpha QA checklist | Ongoing |
| M108 | Manual QA User Guide | Manual alpha QA has a dedicated contributor-facing guide | Ongoing |
| M109 | Manual Checklist Smoke | Checklist generation and status updates are smoke-tested | Ongoing |
| M110 | Manual Checklist Release Gate | Release readiness covers the M106-M110 manual checklist layer | Ongoing |
| M111 | Manual QA Session Defaults | Tester, machine, build, and evidence paths can be started once per pass | Ongoing |
| M112 | Manual QA Record Helper | Manual checks can be recorded with session defaults and required notes | Ongoing |
| M113 | Manual QA Status Report | Manual QA progress has pass/fail/remaining JSON and Markdown reports | Ongoing |
| M114 | Manual QA Session Smoke | Session start, record, and status behavior are smoke-tested | Ongoing |
| M115 | Manual Session Release Gate | Release readiness covers the M111-M115 manual session layer | Ongoing |
| M116 | Alpha Manual QA Runbook | A full manual alpha pass has one ordered runbook artifact | Ongoing |
| M117 | Roadmap Completion Audit | M1-M120 completion can be reported as JSON | Ongoing |
| M118 | Beta Roadmap Input Brief | Post-alpha beta planning has required inputs and likely themes | Ongoing |
| M119 | Roadmap Closeout Smoke | Closeout reports are smoke-tested on disposable paths | Ongoing |
| M120 | Final Roadmap Release Gate | Release readiness covers the M116-M120 closeout layer | Ongoing |

---

# Phase 1: Stabilise The Project Foundation

## Milestone M1: Repo And Build Health

### Goal

Make MiniEngine clean, reproducible, and safe to clone.

### Why This Matters

No matter how good the renderer or editor becomes, people will bounce immediately if they cannot build or run it.

### Steps

#### Step 1. Clean generated files out of the repo

Tasks:

- Remove generated `x64/`, `Debug/`, `Release/`, `.obj`, `.pdb`, `.ilk`, `.tlog`, `.recipe`, `.log`, `.idb`, `.iobj`, `.ipdb` files from source control.
- Keep only intentional runtime redistributables if absolutely needed, and place them in a clear `ThirdParty/bin` or `RuntimeDependencies` folder.
- Confirm that cleaning the repo does not remove source files.

Done when:

- The repo no longer contains build artifacts as normal source files.
- A fresh clone is small enough to inspect easily.

#### Step 2. Expand `.gitignore`

Tasks:

- Add Visual Studio ignored files.
- Add CMake ignored files if CMake is introduced.
- Add build folders.
- Add generated project files.
- Add editor layout state files unless they are intentionally shared.
- Add temporary play-mode scenes unless they are required samples.

Done when:

- A full local build does not produce hundreds of untracked/generated files.

#### Step 3. Decide build-system route

Choose one:

Option A: CMake + vcpkg manifest.

Option B: Visual Studio solution plus repo-relative `.props` files.

Recommended route:

- Use CMake and `vcpkg.json` long-term.
- Keep Visual Studio support by generating VS projects from CMake.

Done when:

- Dependencies are declared in one place.
- New machines do not need manual include/lib path editing.

#### Step 4. Add `vcpkg.json`

Potential dependencies:

- SDL2
- GLEW or glad
- glm
- assimp
- nlohmann-json
- lua
- miniaudio if available or vendored intentionally
- stb if vendored intentionally

Done when:

- Dependency restoration is documented.
- Missing dependencies produce clear setup instructions.

#### Step 5. Remove hardcoded absolute include/library paths

Tasks:

- Search `.vcxproj`, `.props`, `.cpp`, `.h` for local paths.
- Remove paths like `C:\Users\...`, `C:\Libraries\SDL2`, and local vcpkg paths.
- Replace with repo-relative variables or CMake targets.

Done when:

- Project files do not reference your personal machine.

#### Step 6. Add build documentation

Create docs:

- `README.md`
- `docs/BUILDING.md`
- `docs/DEPENDENCIES.md`

Include:

- Windows setup.
- Visual Studio version.
- C++ standard.
- vcpkg setup.
- Build configs.
- How to run editor.
- How to run tests.

Done when:

- A second machine can follow the docs and build.

#### Step 7. Add CI eventually

Tasks:

- Add GitHub Actions or equivalent.
- Build Debug and Release.
- Run tests.
- Upload logs/artifacts.

Done when:

- Every commit has a basic compile/test signal.

---

## Milestone M2: Core Safety Pass

### Goal

Fix the dangerous engine foundation issues before adding more features.

### Steps

#### Step 8. Fix `ComponentArray<T>::Clear()`

Current issue:

- `Clear()` clears vectors/maps but does not reset `m_Size`.

Tasks:

- Set `m_Size = 0`.
- Add `GetActiveCount()`.
- Consider returning a span/range of active components instead of the entire backing vector.
- Ensure remove/insert keeps dense storage correct.

Done when:

- Clear -> add -> get -> iterate works correctly.

#### Step 9. Add ECS tests

Tests:

- Create entity.
- Add component.
- Get component.
- Remove component.
- Clear component array.
- Re-add component after clear.
- Destroy entity removes all components.
- Multiple component types on one entity.

Done when:

- ECS regressions are caught automatically.

#### Step 10. Add generational entity handles

Current issue:

- `Entity` is essentially a `uint32_t` ID.
- Destroyed IDs can be reused, making stale references dangerous.

Tasks:

- Change `Entity` to contain index + generation.
- Add helper functions:
  - `IsValid()`
  - equality operators
  - hash support
  - serialization helpers
- EntityManager stores generations.
- Destroy increments generation.
- Reused slot gets a new generation.

Done when:

- Old handles cannot access new entities accidentally.

#### Step 11. Update ECS maps for new entity identity

Tasks:

- Decide whether components key by packed handle or index + generation.
- Avoid using stale index alone.
- Update `ComponentArray<T>`.
- Update `ComponentManager`.
- Update component add/remove/get APIs.
- Update serializers.

Done when:

- All ECS operations respect generation validity.

#### Step 12. Add entity migration layer for old scenes

Tasks:

- Detect old scene files with plain integer entity IDs.
- Convert old IDs into new handles during load.
- Save new versioned format.

Done when:

- Existing test scenes can still load or fail with a clear migration warning.

#### Step 13. Fix scene reference remapping

Current issue:

- Scene load creates fresh entities but saved references can point to old IDs.

Tasks:

- Implement two-pass scene loading.
- Pass 1: create all entities and map `oldSerializedId -> newEntity`.
- Pass 2: load components and remap all entity references.
- References to missing entities become invalid and log warnings.

References to check:

- nav waypoint links
- nav agent waypoint list
- nav agent target
- camera follow target
- runtime UI target references
- dialogue callbacks if entity-targeted
- scripts if entity references are serialized
- prefab references

Done when:

- Save -> clear -> load preserves entity relationships correctly.

#### Step 14. Add scene serializer tests

Tests:

- Save/load one entity.
- Save/load parent-like references if present.
- Save/load camera follow target.
- Save/load nav links.
- Save/load invalid reference.
- Load old-format scene if migration is supported.

Done when:

- Scene reference corruption is prevented by tests.

#### Step 15. Replace unsafe `Job*` lifetime

Current issue:

- Job system uses raw `Job*`.
- `Finish()` can delete a job while `Wait(job)` still reads `job->remaining`.

Tasks:

- Introduce `JobHandle`.
- Store shared job state safely.
- Use RAII-managed job storage or a job pool with controlled lifetime.
- Avoid worker-side deleting memory visible to waiters.
- Make `Wait()` safe.
- Add cancellation/shutdown behavior eventually.

Done when:

- Job stress tests do not crash or read freed memory.

#### Step 16. Add job system tests

Tests:

- Single job.
- Many jobs.
- Parent-child jobs.
- Nested jobs.
- Wait on completed job.
- Shutdown with pending jobs.
- Repeated stress loop.

Done when:

- Race-prone behavior is covered.

#### Step 17. Audit raw ownership

Tasks:

- Search for `new`, `delete`, raw pointer fields, manual resource release.
- Identify true owning pointers.
- Convert to `unique_ptr`, RAII wrappers, value types, or explicit non-owning pointer comments.
- For OpenGL objects, create lightweight RAII wrappers later.

Done when:

- Critical owner lifetimes are explicit.

---

## Milestone M3: Engine/Editor Separation

### Goal

Make the engine usable without the demo/editor layer contaminating runtime code.

### Steps

#### Step 18. Remove Engine -> Demo includes

Current issue:

Engine files include `../../Demo/Editor/Managers/ProjectManager.h`.

Known affected areas:

- `Engine/AssetDatabase/AssetImporter.cpp`
- `Engine/Rendering/ResourceManager.cpp`
- `Engine/Scripting/ScriptSystem.cpp`
- `Engine/Systems/AudioSystem.cpp`

Tasks:

- Create engine-level `ProjectContext` or `IAssetPathResolver`.
- Demo/editor sets project root into the engine.
- Engine systems ask engine services to resolve paths.

Done when:

- `Engine/` can compile without including any `Demo/` header.

#### Step 19. Define runtime/editor module boundaries

Proposed boundaries:

```text
Engine/Core
Engine/ECS
Engine/Rendering
Engine/Assets
Engine/Scripting
Engine/Physics
Engine/Audio
Engine/Runtime
Editor/
Launcher/
Tests/
Samples/
```

Tasks:

- Decide what belongs in runtime.
- Decide what belongs in editor only.
- Move editor-only ImGui helpers out of runtime where practical.

Done when:

- Runtime build does not pull editor-only systems unnecessarily.

#### Step 20. Split editor runtime and game runtime config

Tasks:

- Add `EngineConfig`.
- Add `ProjectConfig`.
- Add `RuntimeConfig`.
- Keep editor layout/config separate from game runtime settings.

Done when:

- Packaged games do not depend on editor config files.

#### Step 21. Create a project service API

Possible API:

```cpp
class ProjectContext
{
public:
    void SetProjectRoot(std::filesystem::path root);
    std::filesystem::path GetProjectRoot() const;
    std::filesystem::path ResolveAssetPath(std::string_view path) const;
};
```

Tasks:

- Make path resolution consistent.
- Normalize separators.
- Use project-relative paths in saved files.

Done when:

- Asset/script/audio/model paths load the same in editor and packaged runtime.

---

## Milestone M4: Test Harness And Regression Safety

### Goal

Stop fragile systems from breaking silently.

### Steps

#### Step 22. Choose test framework

Options:

- Keep current custom tests and expand them.
- Add Catch2.
- Add doctest.
- Add GoogleTest.

Recommended:

- Use doctest or Catch2 for simplicity.

Done when:

- Tests can be run from command line and CI.

#### Step 23. Organize tests by system

Suggested structure:

```text
Tests/
  ECS/
  Serialization/
  Jobs/
  Assets/
  Scripting/
  Math/
  Physics/
  RenderingSmoke/
```

Done when:

- New features have a natural test location.

#### Step 24. Add smoke test executable

Tasks:

- Start engine core.
- Create scene.
- Add entity/components.
- Save/load.
- Run one update tick.
- Shut down cleanly.

Done when:

- A basic engine lifecycle is validated automatically.

#### Step 25. Add asset import tests

Tests:

- Import texture.
- Import missing texture.
- Import bad file.
- Import model if small test asset included.
- Reimport same asset.
- Confirm metadata written.

Done when:

- Asset pipeline failures are predictable.

#### Step 26. Add scripting tests

Tests:

- Load valid script.
- Load script with syntax error.
- Script with `OnStart`.
- Script with `OnUpdate`.
- Two scripts with same function names must not collide.
- Script error reports file and line.

Done when:

- Lua lifecycle behavior is reliable.

---

# Phase 2: Editor Usability And Workflow

## Milestone M5: Editor Usability Alpha

### Goal

Make the editor feel like a usable tool, not just a debug window.

### Steps

#### Step 27. Define editor layout contract

Tasks:

- Decide core panels:
  - Scene View
  - Game View
  - Hierarchy
  - Inspector
  - Assets
  - Console
  - Profiler
  - Renderer Settings
  - Project Settings
- Save/restore layout carefully.
- Provide reset-layout option.

Done when:

- Editor opens predictably on new machines.

#### Step 28. Improve hierarchy panel

Tasks:

- Create entity.
- Delete entity.
- Duplicate entity.
- Rename entity.
- Search/filter entities.
- Show icons by component type.
- Drag parent/child if scene hierarchy exists.

Done when:

- A user can manage scenes from the hierarchy without code.

#### Step 29. Improve inspector panel

Tasks:

- Show all components clearly.
- Add/remove components.
- Validate component fields.
- Show missing asset warnings.
- Show invalid entity reference warnings.
- Support reset component to default.
- Support copy/paste component eventually.

Done when:

- Users can inspect and fix entity setup visually.

#### Step 30. Add searchable Add Component popup

Tasks:

- Press button.
- Type component name.
- Pick component.
- Component added with sensible defaults.

Done when:

- Adding components feels immediate.

#### Step 31. Add undo/redo foundation

Minimum commands:

- entity create
- entity delete
- rename entity
- transform edit
- component add/remove
- component field edit
- asset assignment

Tasks:

- Create command stack.
- Add merge behavior for drag operations.
- Add dirty-scene flag.

Done when:

- A user can safely experiment.

#### Step 32. Add editor console improvements

Tasks:

- Categories: info/warning/error.
- Source file/line if available.
- Filter/search.
- Clear.
- Copy message.
- Double-click opens script/asset if possible later.

Done when:

- Errors are findable and useful.

#### Step 33. Add project health panel

Checks:

- missing assets
- broken GUID references
- missing scripts
- invalid entity references
- duplicate asset GUIDs
- unsupported texture sizes/formats
- missing runtime dependencies
- scene version mismatch

Done when:

- Broken projects can be diagnosed in-editor.

#### Step 34. Add editor preferences

Settings:

- theme
- layout
- autosave interval
- default project location
- default render profile
- gizmo settings
- script editor command

Done when:

- User preferences are not mixed with project settings.

#### Step 35. Add autosave and recovery

Tasks:

- Autosave scenes to a recovery folder.
- Detect crash/dirty shutdown.
- Offer recovery on next startup.

Done when:

- Users are less likely to lose work.

---

## Milestone M6: Asset Pipeline Alpha

### Goal

Make assets stable, traceable, and reliable across editor/runtime/package builds.

### Steps

#### Step 36. Introduce asset GUIDs

Tasks:

- Every imported asset gets a stable GUID.
- Store GUID in `.meta` file or asset registry.
- Never use only absolute paths in saved scenes.
- Preserve GUID when asset is moved inside project.

Done when:

- Scenes reference assets reliably.

#### Step 37. Add asset metadata files

Metadata should include:

- GUID
- source path
- imported path/cache path
- asset type
- import settings
- source timestamp/hash
- dependencies
- importer version

Done when:

- Reimport decisions are deterministic.

#### Step 38. Add asset database refresh

Tasks:

- Scan project assets.
- Detect added/removed/modified files.
- Update metadata.
- Detect duplicate GUIDs.
- Keep editor asset panel in sync.

Done when:

- Dropping a file into `Assets/` shows up reliably.

#### Step 39. Add import cache

Tasks:

- Convert expensive imports into cached engine formats.
- Cache meshes.
- Cache textures.
- Cache audio metadata.
- Track importer version.

Done when:

- Loading editor projects is faster and predictable.

#### Step 40. Improve texture importer

Features:

- nearest/linear filtering
- mipmap on/off
- wrap mode
- compression setting placeholder
- max texture size
- sRGB/linear toggle
- Retro PSX preset

Done when:

- Textures can be configured without code.

#### Step 41. Improve model importer

Features:

- mesh extraction
- material extraction
- texture reference extraction
- scale conversion
- axis conversion
- generate tangents/normals
- import static mesh first
- skeletal mesh later

Done when:

- Common glTF/FBX/OBJ imports produce usable assets.

#### Step 42. Improve audio importer

Features:

- preview audio
- loop flag
- volume default
- streaming vs memory-loaded flag
- spatial flag
- metadata display

Done when:

- Audio assets are manageable in the editor.

#### Step 43. Add thumbnails

Tasks:

- Texture thumbnails.
- Model preview thumbnails eventually.
- Audio icon/metadata.
- Script icon.
- Scene icon.

Done when:

- Asset browser becomes visually useful.

#### Step 44. Add drag-and-drop asset assignment

Tasks:

- Drag mesh to mesh component.
- Drag texture to material component.
- Drag audio to audio source.
- Drag script to script component.

Done when:

- Common workflows are natural.

---

## Milestone M7: Scripting Alpha

### Goal

Make Lua scripting robust enough for real gameplay.

### Steps

#### Step 45. Isolate Lua script environments

Current risk:

- Multiple scripts defining global `OnStart`/`OnUpdate` can collide.

Tasks:

- Load each script into its own Lua table/environment.
- Store lifecycle callbacks per script instance.
- Keep shared engine API accessible.

Done when:

- Two entities can run scripts with identical function names safely.

#### Step 46. Define script lifecycle

Lifecycle functions:

- `OnCreate`
- `OnStart`
- `OnUpdate(dt)`
- `OnFixedUpdate(dt)`
- `OnDestroy`
- `OnCollisionEnter`
- `OnCollisionStay`
- `OnCollisionExit`
- `OnTriggerEnter`
- `OnTriggerExit`

Done when:

- Lifecycle timing is documented and consistent.

#### Step 47. Improve Lua error reporting

Tasks:

- Show script file path.
- Show line number.
- Show entity name.
- Show function name.
- Keep engine running when possible.
- Disable only the failing script if appropriate.

Done when:

- Script errors are fixable by users.

#### Step 48. Add script hot reload

Tasks:

- Detect script file changes.
- Reload script environment.
- Preserve public state where possible or clearly reset it.
- Rebind lifecycle functions.
- Report reload errors without destroying old working script if possible.

Done when:

- Iterating Lua gameplay feels fast.

#### Step 49. Add script-exposed APIs carefully

Core APIs:

- entity lookup
- transform get/set
- input actions
- physics raycast/query
- audio play/stop
- scene load
- UI events
- material parameters
- light parameters
- time/delta time
- logging

Done when:

- A simple game can be authored mostly in Lua.

#### Step 50. Add script API documentation generator

Tasks:

- Document all Lua functions.
- Show argument names/types.
- Show examples.
- Generate `docs/SCRIPTING_API.md`.

Done when:

- Users do not need to read C++ to script.

#### Step 51. Add script templates

Templates:

- rotating object
- player movement
- trigger door
- collectible
- scene change trigger
- dialogue NPC
- audio trigger
- flashlight
- fixed camera trigger

Done when:

- New users can start from examples.

---

# Phase 3: Rendering, Visual Identity, And Retro PSX Mode

## Milestone M8: Renderer Foundation

### Goal

Make the renderer clean, measurable, and ready for a marketable visual style.

### Steps

#### Step 52. Remove immediate-mode OpenGL

Current issue:

- Renderer uses `glBegin/glEnd` for editor grid rendering.
- This conflicts with an OpenGL 3.3 core-style renderer.

Tasks:

- Replace grid drawing with VAO/VBO line mesh.
- Add dynamic line renderer if useful.
- Keep gizmos/editor overlays separate from game scene rendering.

Done when:

- Renderer is core-profile safe.

#### Step 53. Add renderer stats

Track:

- draw calls
- visible meshes
- submitted meshes
- triangles
- material switches
- shader switches
- texture binds
- framebuffer size
- post-process cost eventually

Done when:

- Performance claims can be measured.

#### Step 54. Clean shader management

Tasks:

- Move embedded shader strings into files or a shader asset system.
- Add reload shader button.
- Show shader compile errors in console.
- Add shader include/preprocessor support later.

Done when:

- Shader iteration is sane.

#### Step 55. Improve material model foundation

Fields:

- base color/albedo
- albedo texture
- normal texture placeholder
- metallic
- roughness
- emissive color
- emissive texture placeholder
- alpha mode
- render profile compatibility flags

Done when:

- Materials can serve both modern and retro render paths.

#### Step 56. Add lighting foundation

Light types:

- directional
- point
- spot

Light data:

- color
- intensity
- range
- inner/outer cone for spot
- shadow casting flag placeholder
- mobility placeholder: static/stationary/movable

Done when:

- Multiple lights can be submitted cleanly.

#### Step 57. Add basic shadow mapping

Start with:

- one directional shadow map
- configurable resolution
- bias controls
- debug shadow view

Done when:

- Scenes gain grounding and depth.

#### Step 58. Add skybox and ambient lighting

Tasks:

- Add skybox cubemap or simple gradient sky.
- Add ambient color/intensity.
- Add fog interaction.

Done when:

- Default scenes no longer look empty/dead.

#### Step 59. Add post-process stack structure

Effects:

- exposure
- gamma
- vignette
- color banding
- dithering
- bloom later
- CRT/retro optional later

Done when:

- Post effects can be toggled and ordered cleanly.

---

## Milestone M9: Retro PSX Render Profile

### Goal

Give MiniEngine a marketable rendering identity that is achievable with the current engine scale.

### Product Target

The target is not perfect PlayStation 1 hardware emulation. The target is:

> PSX-inspired indie rendering: low resolution, low-poly, crunchy textures, vertex wobble, affine-ish texture warping, color banding, dithering, fog, and fast authoring.

### Steps

#### Step 60. Add render profile enum

Example:

```cpp
enum class RenderProfile
{
    Modern,
    RetroPSX
};
```

Done when:

- Renderer can switch between at least Modern and RetroPSX profiles.

#### Step 61. Add `RetroRenderSettings`

Fields:

```cpp
struct RetroRenderSettings
{
    bool enabled = false;
    int internalWidth = 320;
    int internalHeight = 240;
    bool nearestTextureFiltering = true;
    bool disableMipmaps = true;
    bool vertexSnapping = true;
    bool affineTextureWarping = true;
    bool colorBanding = true;
    bool orderedDithering = true;
    bool distanceFog = true;
    float vertexSnapStrength = 1.0f;
    int colorLevels = 32;
    float fogStart = 15.0f;
    float fogEnd = 60.0f;
};
```

Done when:

- Settings are stored, editable, and serializable.

#### Step 62. Add low-resolution framebuffer rendering

Tasks:

- Render 3D scene to low-res framebuffer.
- Upscale to viewport with nearest-neighbour filtering.
- Provide presets:
  - 320x240
  - 426x240
  - 640x360
  - 640x480

Done when:

- Retro mode immediately looks distinct.

#### Step 63. Add nearest texture sampling mode

Tasks:

- Add per-texture filter mode.
- Add retro global override if enabled.
- Add texture import preset for Retro PSX.
- Disable mipmaps for retro textures if requested.

Done when:

- Textures have the crunchy PSX-style look.

#### Step 64. Add vertex snapping

Tasks:

- Add shader option to quantize projected positions or view-space positions.
- Make strength configurable.
- Ensure gizmos/UI/editor overlays are not affected.

Done when:

- Geometry subtly wobbles like retro 3D when the camera moves.

#### Step 65. Add affine texture warping option

Tasks:

- Investigate `noperspective` GLSL interpolation for UVs.
- Add retro material shader path.
- Make it optional per material/profile.
- Exclude UI/gizmos/debug overlays.

Done when:

- Textures can show convincing retro warping.

#### Step 66. Add color quantization

Tasks:

- Add post-process posterization/color-level reduction.
- Make levels configurable.

Done when:

- Color palette feels retro without destroying readability.

#### Step 67. Add ordered dithering

Tasks:

- Implement Bayer matrix dithering in post-process.
- Add strength setting.
- Add toggle.

Done when:

- Low-color gradients and fog gain retro texture.

#### Step 68. Add retro fog

Tasks:

- Add fog color.
- Add fog start/end.
- Add per-render-profile fog settings.
- Add scene/environment inspector.

Done when:

- Retro scenes have instant atmosphere and hidden draw distance.

#### Step 69. Add Retro PSX editor preview toggle

Tasks:

- Toggle in Scene View.
- Toggle in Game View.
- Show internal resolution.
- Show active retro settings.

Done when:

- Users can preview the style instantly.

#### Step 70. Add Retro PSX material preset

Presets:

- unlit textured
- vertex-lit textured
- fog affected
- affine warped
- transparent cutout

Done when:

- Users can apply the look quickly.

#### Step 71. Add Retro PSX project template

Template includes:

- low-poly room
- low-res textures
- fog
- player/camera
- interactable object
- audio source
- Lua script
- packaged build settings

Done when:

- Opening the template instantly communicates the engine identity.

#### Step 72. Add Retro PSX marketing screenshots/gifs

Tasks:

- Capture before/after Modern vs RetroPSX.
- Capture editor screenshot.
- Capture packaged runtime screenshot.
- Add images to README/docs.

Done when:

- The engine has a visual hook for public release.

---

# Phase 4: Gameplay Foundation

## Milestone M10: Gameplay Template Systems

### Goal

Make it possible to create small playable games without writing engine code.

### Steps

#### Step 73. Input action system editor

Tasks:

- Create actions: Move, Look, Jump, Interact, Fire, Pause.
- Bind keyboard/mouse/controller inputs.
- Save input map in project settings.
- Expose actions to Lua.

Done when:

- Gameplay scripts do not hardcode SDL key constants everywhere.

#### Step 74. Player controller templates

Templates:

- first-person retro horror controller
- third-person controller
- top-down controller
- free camera/debug controller

Done when:

- Users can add a playable character quickly.

#### Step 75. Camera templates

Templates:

- first-person camera
- third-person follow camera
- fixed camera zone
- orbit/editor-like camera
- cutscene camera placeholder

Done when:

- Common camera setups are one-click or scripted templates.

#### Step 76. Interaction system

Features:

- interact raycast
- trigger volumes
- prompt text
- Lua callback
- audio feedback

Done when:

- Doors, pickups, signs, and switches are easy.

#### Step 77. Trigger/collision events

Tasks:

- Connect physics events to Lua lifecycle.
- Support trigger enter/exit.
- Support collision enter/stay/exit.
- Include other entity data.

Done when:

- Basic gameplay events do not require polling everything.

#### Step 78. Save-game API

Lua API:

- `Save.SetBool`
- `Save.GetBool`
- `Save.SetNumber`
- `Save.GetNumber`
- `Save.SetString`
- `Save.GetString`
- `Save.WriteSlot`
- `Save.LoadSlot`

Done when:

- Small games can persist progress.

#### Step 79. Scene transition API

Features:

- load scene
- reload scene
- async/preload placeholder
- fade transition hook

Done when:

- Multi-scene games are possible.

#### Step 80. Dialogue foundation

Features:

- dialogue data component
- dialogue UI display
- branching choices
- Lua callbacks
- save flags

Done when:

- Retro horror/adventure style interactions are supported.

#### Step 81. Runtime UI foundation

Features:

- text
- image placeholder
- button
- prompt
- health/status display
- pause menu
- dialogue box

Done when:

- Games can have menus and HUD without ImGui dependency in runtime.

---

## Milestone M11: Physics And Navigation Usability

### Goal

Make physical interactions reliable enough for small games.

### Steps

#### Step 82. Decide physics direction

Options:

- Continue simple custom physics for learning.
- Integrate Jolt or Bullet for production reliability.

Recommendation:

- Keep simple custom physics for learning/debug.
- Consider Jolt integration before v1 if you want reliable character/collider behavior.

Done when:

- The physics direction is explicit in the roadmap.

#### Step 83. Add physics debug view

Show:

- colliders
- triggers
- contacts
- raycasts
- layers/masks
- velocity vectors

Done when:

- Physics problems can be debugged visually.

#### Step 84. Add stable character controller

Features:

- capsule or AABB controller
- ground detection
- slope handling placeholder
- step offset placeholder
- gravity
- jump
- collision response

Done when:

- First-person/third-person movement feels usable.

#### Step 85. Improve physics queries

APIs:

- raycast
- overlap sphere/box
- line of sight
- layer masks

Done when:

- Gameplay scripts can query the world easily.

#### Step 86. Navigation minimal path

Features:

- waypoint graph navigation first
- path query
- simple agent follow path
- debug draw links
- editor link tools

Done when:

- NPCs can move through a simple level.

#### Step 87. Population/showcase system

Features:

- spawn points
- despawn volumes
- simple idle/wander behavior
- background simulation placeholder
- performance stats

Done when:

- The engine can show a small living scene without complex AI.

---

# Phase 5: Audio, Animation, And Content Systems

## Milestone M12: Audio System Maturity

### Goal

Make audio usable for small games.

### Steps

#### Step 88. Add audio listener component

Tasks:

- Attach listener to camera/player.
- Update miniaudio listener position/orientation if spatial audio is used.

Done when:

- Spatial audio has a clear listener.

#### Step 89. Add audio source controls

Controls:

- play on start
- loop
- volume
- pitch
- spatial toggle
- min/max distance
- pause/resume/stop

Done when:

- Audio sources are usable from editor and Lua.

#### Step 90. Add audio mixer/bus foundation

Buses:

- Master
- Music
- SFX
- UI
- Ambience

Done when:

- Volume categories can be controlled globally.

#### Step 91. Add audio preview in asset browser

Tasks:

- Play/stop selected audio.
- Show duration/channels/sample rate if known.

Done when:

- Users can inspect audio assets in editor.

---

## Milestone M13: Animation Foundation

### Goal

Support enough animation for small games and samples.

### Steps

#### Step 92. Static mesh polish first

Tasks:

- Ensure static mesh import/render path is stable.
- Handle multiple meshes/material slots.
- Handle transforms from imported nodes.

Done when:

- Static environments are reliable.

#### Step 93. Skeletal animation research spike

Tasks:

- Inspect Assimp skeletal data path.
- Decide file format priority: glTF first recommended.
- Prototype skeleton loading.
- Prototype one clip playback.

Done when:

- You know the scope before committing fully.

#### Step 94. Add simple animation component

Fields:

- animation asset
- playing flag
- loop flag
- speed
- current time

Done when:

- One animated mesh can play a clip.

#### Step 95. Add animation events later

Features:

- footstep event
- sound event
- Lua callback event

Done when:

- Gameplay can react to animation timing.

---

# Phase 6: Packaging And Runtime Distribution

## Milestone M14: Packaging Pipeline

### Goal

Let users package a playable build without manual file copying.

### Steps

#### Step 96. Define runtime folder structure

Suggested output:

```text
Builds/MyGame/
  MyGame.exe
  engine.cfg
  project.json
  Assets/
    Scripts/
  Scenes/
  RuntimeData/
  DLLs/
  Logs/
```

Done when:

- Packaged builds are predictable.

#### Step 97. Separate editor executable from runtime executable

Tasks:

- Editor launches projects.
- Runtime loads packaged project.
- Runtime does not include editor-only panels/tools.

Done when:

- Shipped game is not the editor with hidden panels.

#### Step 98. Build profile settings

Profiles:

- DebugGame
- Development
- Release

Settings:

- start scene
- window mode
- resolution
- render profile
- copy scripts
- copy assets
- include debug console

Done when:

- Packaging behavior is configurable.

#### Step 99. Dependency copy step

Tasks:

- Copy SDL2/GLEW/Assimp/etc DLLs as needed.
- Detect missing DLLs.
- Log dependency list.

Done when:

- Packaged build runs on a clean machine with required runtimes installed.

#### Step 100. Add runtime logging

Tasks:

- Write logs to `Logs/`.
- Include engine version.
- Include GPU info.
- Include project path.
- Include script errors.
- Include asset load errors.

Done when:

- Packaged crashes/failures can be diagnosed.

#### Step 101. Add crash/error handling layer

Tasks:

- Catch top-level exceptions where appropriate.
- Create fatal error dialog/log.
- Avoid silent exit.

Done when:

- Users are not left guessing when something fails.

#### Step 102. One-click package button

Tasks:

- Add button in editor.
- Validate project.
- Build/copy runtime.
- Copy assets/scenes/scripts.
- Produce playable folder.
- Show success/failure summary.

Done when:

- A user can create a playable build from the editor.

---

# Phase 7: Documentation And Sample Content

## Milestone M15: Documentation System

### Goal

Make MiniEngine understandable without you explaining it manually.

### Steps

#### Step 103. Expand README

README should include:

- what MiniEngine is
- current status
- screenshots/gifs
- target audience
- quick start
- build instructions link
- sample project link
- current limitations
- roadmap link
- license

Done when:

- The README sells and explains the project in under 2 minutes.

#### Step 104. Add getting started tutorial

Tutorial:

1. Create project.
2. Create scene.
3. Add cube.
4. Add camera/light.
5. Add Lua script.
6. Enter play mode.
7. Package build.

Done when:

- A new user gets a moving object in-game.

#### Step 105. Add Retro PSX tutorial

Tutorial:

1. Create Retro PSX project.
2. Import low-res texture.
3. Apply retro material.
4. Enable fog.
5. Add player/camera.
6. Add interactable object.
7. Package demo.

Done when:

- The engine identity is easy to reproduce.

#### Step 106. Add component reference docs

For every component:

- purpose
- fields
- editor usage
- Lua usage if applicable
- serialization notes
- common errors

Done when:

- Users understand each component without reading source.

#### Step 107. Add scripting API docs

Include:

- lifecycle
- entity API
- transform API
- input API
- physics API
- audio API
- scene API
- UI API
- save API
- examples

Done when:

- Lua users can work from docs.

#### Step 108. Add architecture docs

Docs:

- ECS overview
- rendering overview
- asset pipeline overview
- scripting overview
- packaging overview
- editor/runtime separation
- serialization format

Done when:

- Contributors understand the engine structure.

#### Step 109. Add contributor guide

Include:

- coding style
- branch workflow
- test expectations
- how to add a component
- how to add a system
- how to add a Lua API
- how to add an asset importer

Done when:

- Future you and outside contributors can work consistently.

---

## Milestone M16: Sample Game / Vertical Slice

### Goal

Prove MiniEngine can make something complete.

### Recommended Sample

A small Retro PSX horror/adventure microgame.

Why:

- Fits the render identity.
- Small content scope.
- Shows scripting, audio, triggers, UI, save/load, scene transitions, packaging.
- Marketable in screenshots.

### Steps

#### Step 110. Define sample game scope

Example:

- 3 rooms.
- 1 locked door.
- 1 key item.
- 1 NPC/dialogue object.
- 1 audio scare trigger.
- 1 menu.
- 1 save flag.
- 1 ending screen.

Done when:

- Scope fits in days/weeks, not months.

#### Step 111. Build sample with only public tools

Rule:

- Do not modify engine source to make the sample work unless the needed feature becomes part of the engine.

Done when:

- The sample proves the engine workflow.

#### Step 112. Add sample project to repo/release

Tasks:

- Include source project.
- Include packaged build eventually.
- Include tutorial explaining how it was made.

Done when:

- New users can learn by opening the sample.

#### Step 113. Use sample as release test

Before every release:

- Open sample.
- Play sample.
- Save/load sample.
- Package sample.
- Run packaged sample.

Done when:

- Releases are validated by real content.

---

# Phase 8: Public Alpha, Beta, And V1

## Milestone M17: Public Alpha

### Goal

Release something strangers can try.

### Steps

#### Step 114. Pick license

Options:

- MIT: simple and permissive.
- Apache-2.0: permissive with patent language.
- Source-available custom license: more control, less trust.
- Dual license later if needed.

Recommendation:

- MIT or Apache-2.0 if you want adoption and goodwill.

Done when:

- The license is clear and boring.

#### Step 115. Create release package

Include:

- editor executable
- required DLLs
- sample project
- README
- license
- changelog
- known issues

Done when:

- A user can unzip and launch.

#### Step 116. Add versioning

Tasks:

- Engine version constant.
- Project version.
- Scene file version.
- Asset importer version.
- Migration version.

Done when:

- Compatibility is trackable.

#### Step 117. Add changelog

Use:

- Added
- Changed
- Fixed
- Known Issues
- Migration Notes

Done when:

- Users know what changed.

#### Step 118. Add issue templates

Templates:

- bug report
- crash report
- feature request
- asset import problem
- script problem

Done when:

- User feedback is useful.

#### Step 119. Add public roadmap

Tasks:

- Mark v0.1 alpha goals.
- Mark v0.2 goals.
- Mark v1.0 goals.
- Be honest about limitations.

Done when:

- Users understand the project stage.

---

## Milestone M18: Beta

### Goal

Move from promising to reliable.

### Steps

#### Step 120. Stabilize serialization migrations

Tasks:

- Version every saved scene/project/prefab.
- Add migration path for common old formats.
- Add tests for migration.

Done when:

- Old projects do not break silently.

#### Step 121. Polish editor UX

Tasks:

- Undo/redo coverage.
- Better selection behavior.
- Better transform gizmos.
- Better asset browser.
- Better inspector validation.
- Better script errors.

Done when:

- Editor feels intentional.

#### Step 122. Harden runtime packaging

Tasks:

- Test on clean Windows install or VM.
- Detect missing redistributables.
- Package DLLs correctly.
- Ensure relative paths work.

Done when:

- Packaged games run outside the dev machine.

#### Step 123. Performance baseline

Track:

- editor startup time
- empty scene FPS
- sample project FPS
- asset import time
- scene load time
- memory usage
- draw calls

Done when:

- Performance changes are measurable.

#### Step 124. Fix top crashers

Tasks:

- Collect crash logs.
- Prioritize repeated crashes.
- Add regression tests.

Done when:

- The editor can be used for hours, not minutes.

---

## Milestone M19: Version 1.0

### Goal

A credible small-engine release.

### v1.0 Requirements

MiniEngine v1.0 should include:

- Clean release build.
- Source build instructions.
- Working editor.
- Working runtime packaging.
- Scene save/load with versioning.
- Asset GUIDs and metadata.
- Mesh/texture/audio import.
- Lua scripting with isolated environments.
- Basic physics/collision/trigger events.
- Basic runtime UI.
- Audio playback.
- Input actions.
- Standard renderer.
- Retro PSX render profile.
- Sample project.
- Documentation.
- Known limitations.
- License.

### Steps

#### Step 125. Freeze v1 feature scope

Tasks:

- Decide what is in v1.
- Move everything else to v1.1/v2.
- Stop adding large systems before release.

Done when:

- Release scope is stable.

#### Step 126. Run release checklist

Checklist:

- Clean clone builds.
- Release package runs.
- Tests pass.
- Sample project opens.
- Sample project packages.
- Packaged sample runs.
- Docs are current.
- License included.
- Changelog updated.

Done when:

- Release can be trusted.

#### Step 127. Create v1 release

Tasks:

- Tag release.
- Upload zip.
- Upload source archive.
- Publish screenshots/gifs.
- Publish release notes.

Done when:

- MiniEngine is publicly usable.

---

## Milestone M20: Maintenance And Release Operations

### Goal

Keep MiniEngine shippable after public alpha and v1 instead of letting the project drift back into prototype habits.

### Steps

#### Step 128. Keep a routine verification loop

Tasks:

- Build `Demo.vcxproj` before finishing engine/editor changes.
- Smoke-launch the editor after project workflow changes.
- Open and package the sample before release-style changes.
- Keep full-solution builds documented separately from the safer project-level build path.

Done when:

- Contributors know the minimum validation expected before handing work back.

#### Step 129. Maintain compatibility policy

Tasks:

- Keep scene, prefab, project, and save-game version fields.
- Add migration notes when schemas change.
- Reject unsupported future versions clearly.
- Preserve legacy loading where practical.

Done when:

- Old data fails loudly or migrates intentionally.

#### Step 130. Track performance and crash baselines

Tasks:

- Track startup time, FPS, draw calls, triangles, memory, asset scan time, and scene load time.
- Keep crash reports reproducible with call stacks and project data.
- Prioritize repeated crashes over speculative rewrites.

Done when:

- Regressions can be discussed with measurements.

#### Step 131. Keep dependencies controlled

Tasks:

- Avoid hardcoded machine paths.
- Keep dependency restore docs current.
- Review third-party updates in small batches.

Done when:

- A new machine can still build without personal path surgery.

#### Step 132. Keep releases honest

Tasks:

- Update version, changelog, release checklist, docs, and known limitations together.
- Do not tag a release until the sample opens and packages.
- Move deferred features to the public roadmap instead of hiding gaps.

Done when:

- Users can trust release notes and limitations.

---

## Milestone M21: Build QA Automation

### Goal

Make the safe build path repeatable without launching the editor or tests.

### Steps

#### Step 133. Add a Demo plus Engine build-only command

Tasks:

- Build `Demo.vcxproj` directly so Engine and Lua are built first.
- Keep Tests out of this path unless explicitly requested.
- Keep executable launch out of this path.
- Support a clean option that removes only known generated output/intermediate folders.

Done when:

- Contributors can run one command to verify the main build without starting programs.

#### Step 134. Add a release QA wrapper

Tasks:

- Chain build, project data validation, asset validation, package preflight, and release readiness checks.
- Allow skipping build when only data/docs changed.
- Keep the wrapper friendly for future CI.

Done when:

- No-launch release QA has one documented entry point.

---

## Milestone M22: Data Validation Tools

### Goal

Catch malformed project, scene, and prefab data before it turns into editor exceptions.

### Steps

#### Step 135. Validate project files

Tasks:

- Check `.meproj` JSON parseability.
- Check format and version metadata.
- Check required project directories and startup/active scenes.

Done when:

- Broken project metadata is reported outside the editor.

#### Step 136. Validate scenes and prefabs

Tasks:

- Check scene format/version and entities array.
- Detect duplicate entity IDs.
- Validate serialized entity references.
- Check common asset/script path fields.
- Check prefab format/version and entity payload.

Done when:

- Basic serialization mistakes are visible from a scriptable QA pass.

---

## Milestone M23: Asset Metadata QA

### Goal

Make asset GUID sidecars auditable without opening the editor.

### Steps

#### Step 137. Validate metadata sidecars

Tasks:

- Detect missing `.meta` files for recognized imported assets.
- Check metadata version, GUID, type, source/imported paths, importer version, settings, and dependencies.
- Detect duplicate GUIDs.

Done when:

- Asset metadata consistency can be checked before release.

---

## Milestone M24: Packaging Preflight

### Goal

Detect obvious packaging blockers without launching the editor or packaged game.

### Steps

#### Step 138. Validate build outputs

Tasks:

- Check `Demo.exe`, `Engine.lib`, Lua library, SDL2, GLEW, and Assimp outputs.
- Keep debug/release DLL name variants in mind.

Done when:

- Missing runtime/build files are reported before packaging QA.

#### Step 139. Validate package/project shape

Tasks:

- Check sample project build profile and startup scene.
- Warn when package output is missing or stale.
- Check generated package files when a package exists.

Done when:

- Package readiness has a no-launch preflight.

---

## Milestone M25: Release Readiness Report

### Goal

Make release gates easy to audit before tagging or handing a build to users.

### Steps

#### Step 140. Check version and public files

Tasks:

- Compare `VERSION`, `Engine/Version.h`, and sample project `engineVersion`.
- Confirm public docs and release files exist.
- Confirm generated-output ignores are still present.

Done when:

- Version drift and missing release docs are caught automatically.

#### Step 141. Check local path regressions

Tasks:

- Scan solution and project settings for personal machine paths.
- Fail on `C:\Users\...` and `C:\Libraries\...` in build settings.

Done when:

- Public checkout settings remain portable.

---

## Milestone M26: CI Release QA

### Goal

Run the local no-launch release QA path automatically on a Windows runner.

### Steps

#### Step 142. Add a release QA workflow

Tasks:

- Add a GitHub Actions workflow that checks out the repo on Windows.
- Run `tools/qa-release.ps1 -Clean`.
- Keep the workflow no-launch so it does not require an interactive graphics session.

Done when:

- Pull requests and manual dispatches have one CI entry point for build, data validation, package preflight, and readiness checks.

---

## Milestone M27: Migration Regression Tests

### Goal

Keep compatibility gates executable instead of only documented.

### Steps

#### Step 143. Test legacy and future file handling

Tasks:

- Add automated coverage for legacy array-root scenes.
- Add automated coverage for legacy unversioned prefabs.
- Add a command-line project validation mode so legacy `.meproj` files can be loaded without launching the editor.
- Reject unsupported future scene/prefab versions clearly.

Done when:

- `Tests.exe` and the QA scripts exercise migration behavior.

---

## Milestone M28: Renderer Resource Lifetime Pass

### Goal

Reduce manual OpenGL cleanup risk before larger renderer work.

### Steps

#### Step 144. Move mesh and texture cache ownership toward RAII

Tasks:

- Make cached mesh handles move-only and self-releasing.
- Make cached texture handles move-only and self-releasing.
- Keep explicit `ResourceManager::Clear()` for deterministic shutdown while making accidental cache clear paths safe.

Done when:

- Resource cache cleanup no longer depends on every caller manually deleting each mesh buffer and texture ID.

---

## Milestone M29: GUID-Aware Asset References

### Goal

Let scene and prefab asset references survive simple asset moves or renames when metadata sidecars exist.

### Steps

#### Step 145. Persist GUID fallbacks beside asset paths

Tasks:

- Write asset GUIDs beside mesh, material texture, script, audio, animation, and runtime UI texture paths when `.meta` files are available.
- Load the stored path first for compatibility.
- If the path is missing, scan metadata sidecars for the stored GUID and use the resolved path.
- Validate serialized GUIDs against metadata sidecars during project data QA.

Done when:

- Existing path-only scenes still load, while new saves carry enough identity to recover common moved-asset cases.

---

## Milestone M30: Package Smoke And Baseline Capture

### Goal

Make release packaging and baseline collection repeatable without launching the editor.

### Steps

#### Step 146. Add package smoke and baseline tooling

Tasks:

- Add a script that builds the sample prototype package using `Demo.exe --build-prototype`.
- Re-run package preflight after the package is created.
- Add a static baseline capture that records build output sizes, package shape, and sample scene metrics.
- Chain these checks into the local release QA wrapper.

Done when:

- `tools/qa-release.ps1 -Clean` builds, validates, packages, preflights, checks release readiness, and writes a baseline report.

---

## Milestone M31: Renderer RAII Completion Pass

### Goal

Reduce remaining renderer-owned OpenGL lifetime risk before larger rendering changes.

### Steps

#### Step 147. Wrap renderer-owned GL handles

Tasks:

- Make shader programs release through `Shader::Release()` and move-only shader ownership.
- Wrap renderer framebuffers, renderbuffers, textures, vertex arrays, and buffers in move-only RAII helpers.
- Keep explicit renderer shutdown deterministic, but make repeated shutdown and early exits safe.

Done when:

- Renderer-owned OpenGL resources have a single release path and are reset after shutdown.

---

## Milestone M32: Asset Move/Rename Workflow

### Goal

Make asset renames and moves safer now that scene/prefab data carries GUID fallbacks.

### Steps

#### Step 148. Add scriptable asset move support

Tasks:

- Move an asset and its `.meta` sidecar together.
- Update metadata `sourcePath` and `importedPath`.
- Update scene and prefab asset path fields that match the moved asset path or GUID.

Done when:

- Asset moves can preserve readable serialized paths instead of relying only on load-time GUID recovery.

---

## Milestone M33: Clean-Machine Package Audit

### Goal

Catch package contents that would fail or leak development-machine assumptions before a manual clean-machine run.

### Steps

#### Step 149. Audit package output shape

Tasks:

- Check required package files and runtime DLL groups.
- Warn on development artifacts in package output.
- Fail on machine-local paths in packaged config, scene, prefab, script, and manifest files.

Done when:

- The no-launch package smoke path includes a clean-machine-oriented package audit.

---

## Milestone M34: Editor Build Topology

### Goal

Keep the editor/runtime build path separate from Tests to avoid unnecessary scheduling fragility.

### Steps

#### Step 150. Add editor-only build entry points

Tasks:

- Add a Visual Studio solution filter for Lua, Engine, and Demo.
- Add a script that builds `Demo.vcxproj` directly and never builds `Tests`.
- Document this as the default editor/engine verification path.

Done when:

- Contributors can build the editor path without involving the Tests project.

---

## Milestone M35: Runtime Telemetry

### Goal

Start collecting simple runtime/package metrics automatically.

### Steps

#### Step 151. Write runtime timing metrics

Tasks:

- Track runtime frame count, average frame time, max frame time, project load time, scene load time, and total runtime time.
- Write metrics to `Logs/runtime_metrics.json` in runtime/package mode.
- Document that static baseline capture and runtime telemetry are complementary.

Done when:

- Packaged/runtime runs leave a small metrics file that can be attached to release QA notes.

---

## Milestone M36: Machine Tuning Contract

### Goal

Make `Tests.exe` useful as a machine-local tuning service, not only a regression runner.

### Steps

#### Step 152. Add machine-tuning command mode

Tasks:

- Add `Tests.exe --machine-tune` so allocator benchmarks can run without the full regression suite.
- Write `engine.cfg` with the selected allocator, job worker count, and supporting settings.
- Write a JSON tuning report under `Build/Reports/`.
- Keep normal `Tests.exe` behavior unchanged when no command is supplied.

Done when:

- The tuning command can be launched by tools or the editor and exits with a clear status code.

---

## Milestone M37: First-Run Engine Bootstrap

### Goal

Make the first editor launch configure the machine automatically when `engine.cfg` is missing.

### Steps

#### Step 153. Add guided first-run tuning

Tasks:

- Detect missing engine configuration before allocator creation.
- Run the machine-tuning command through `Tests.exe`.
- Show an ImGui first-run progress screen instead of relying on terminal output.
- Write a safe fallback config if `Tests.exe` is unavailable.

Done when:

- A fresh machine can launch the editor, create `engine.cfg`, and continue with a selected allocator.

---

## Milestone M38: Editor Tuning UX

### Goal

Let users re-run machine tuning after hardware, driver, or build changes.

### Steps

#### Step 154. Add editor tuning panel

Tasks:

- Add a menu entry for machine tuning.
- Show the current machine profile and report location.
- Prompt that tuning rewrites `engine.cfg` and requires restart to apply.
- Restart the editor after an accepted tuning pass.

Done when:

- Machine tuning is discoverable inside the editor and does not require a terminal.

---

## Milestone M39: Tuned Config Runtime Integration

### Goal

Make tuned allocator settings explicit at startup and release handoff.

### Steps

#### Step 155. Apply and report machine profile

Tasks:

- Load the selected allocator from `engine.cfg`.
- Log the selected allocator clearly during startup.
- Keep machine tuning config/report files local generated artifacts.
- Keep packaged runtime behavior independent from developer-machine tuning unless a package explicitly includes config.

Done when:

- Startup uses the tuned profile and generated tuning artifacts are not source-controlled.

---

## Milestone M40: Tuning QA And Documentation

### Goal

Make the machine-tuning workflow maintainable for future public releases.

### Steps

#### Step 156. Document and gate tuning workflow

Tasks:

- Document first-run tuning and the editor re-tune path.
- Update release readiness to check the tuning command and docs exist.
- Keep benchmarks opt-in for normal regression testing.

Done when:

- Contributors understand when `Tests.exe` runs benchmarks and when it runs regression tests.

---

## Milestone M41: Regression Suite CLI

### Goal

Make `Tests.exe` easier to use as a focused regression tool instead of always running everything.

### Steps

#### Step 157. Add suite listing, filtering, and reports

Tasks:

- Add `--list-suites`.
- Add repeatable `--suite <name>` filters.
- Add `--report <path>` JSON output for local and CI logs.
- Keep no-argument behavior as the full regression suite.

Done when:

- Contributors can run one suite, list suite names, or write a machine-readable report from `Tests.exe`.

---

## Milestone M42: Regression Failure Diagnostics

### Goal

Keep one failing suite from hiding the rest of the regression picture.

### Steps

#### Step 158. Isolate suite failures

Tasks:

- Catch exceptions around each suite.
- Record skipped suites when filters are used.
- Record per-suite duration.
- Return non-zero only when an executed suite fails or reporting fails.

Done when:

- Regression output identifies which suite failed and still writes enough summary data to act on.

---

## Milestone M43: Machine Tuning Regression Coverage

### Goal

Protect the first-run tuning contract without running slow allocator benchmarks in every regression pass.

### Steps

#### Step 159. Add deterministic tuning tests

Tasks:

- Test allocator selection with synthetic timing rows.
- Test `engine.cfg` writing.
- Test `machine-tuning.json` writing and required fields.
- Keep real benchmark execution limited to `--machine-tune`.

Done when:

- Normal regression runs cover tuning config/report behavior without expensive benchmark loops.

---

## Milestone M44: Scriptable Regression QA

### Goal

Give contributors one clear command for regression suite build/run/report.

### Steps

#### Step 160. Add regression wrapper script

Tasks:

- Add a PowerShell wrapper that builds `Tests.vcxproj`.
- Support suite filtering and suite listing.
- Write the default regression JSON report under `Build/Reports/`.
- Update clean verification to emit the same report.

Done when:

- `tools/run-regression-suite.ps1` can build and run the suite with a JSON report.

---

## Milestone M45: Regression Release Gates

### Goal

Make the improved regression workflow part of normal release hygiene.

### Steps

#### Step 161. Document and check regression workflow

Tasks:

- Update testing, QA, build, and maintenance docs.
- Update release readiness to require the wrapper and M41-M45 roadmap entries.
- Keep generated reports ignored.

Done when:

- The regression suite workflow is discoverable and checked before release-style handoff.

---

## Milestone M46: Isolated Regression Shards

### Goal

Prevent one suite from monopolizing the full regression pass.

### Steps

#### Step 162. Run suites as separate processes

Tasks:

- Let `tools/run-regression-suite.ps1` run each selected suite in its own `Tests.exe` process.
- Preserve a combined mode for quick local runs.
- Write per-suite stdout, stderr, and JSON report files.
- Aggregate per-suite results into the top-level regression report.

Done when:

- A full wrapper run can identify exactly which suite process failed or stalled.

---

## Milestone M47: Regression Timeout Safety

### Goal

Make interrupted or stuck regression runs recoverable.

### Steps

#### Step 163. Add per-suite timeout handling

Tasks:

- Add a configurable per-suite timeout.
- Stop timed-out suite processes.
- Mark timeout failures in the aggregate report.
- Keep generated timeout logs under `Build/Reports/`.

Done when:

- A hung suite cannot leave an unbounded `Tests.exe` process behind when launched through the wrapper.

---

## Milestone M48: Regression Profiles

### Goal

Make test scope match the work being verified.

### Steps

#### Step 164. Add smoke, core, and full profiles

Tasks:

- Add a smoke profile for quick health checks.
- Add a core profile for foundation systems.
- Keep the full profile as the default.
- Allow explicit suite lists to override profiles.

Done when:

- Contributors can choose fast confidence or full coverage without remembering suite names.

---

## Milestone M49: Slow Suite Budgets

### Goal

Make slow regression behavior visible before it becomes a workflow problem.

### Steps

#### Step 165. Track slow-suite thresholds

Tasks:

- Add configurable slow-suite threshold handling.
- Flag slow suites in wrapper output and aggregate reports.
- Optionally fail when slow thresholds are exceeded.
- Document expected default behavior.

Done when:

- Slow suites show up clearly without failing normal local runs by default.

---

## Milestone M50: Regression CI Readiness

### Goal

Make the regression workflow ready to run separately from release QA.

### Steps

#### Step 166. Add CI-ready regression workflow path

Tasks:

- Add a regression workflow that calls the wrapper.
- Keep it independent from package/release QA.
- Update release readiness to check M46-M50 coverage.
- Document how CI should use smoke/core/full profiles.

Done when:

- Regression tests can be scheduled or manually triggered as their own CI job.

---

## Milestone M51: Extended Machine Tuning Probes

### Goal

Make first-run tuning measure more than allocator microbenchmarks.

### Steps

#### Step 167. Add game-relevant machine probes

Tasks:

- Keep allocator selection as the memory tuning baseline.
- Add bounded CPU probes for transform updates, visibility-style culling, and draw-batch sorting.
- Add job worker scaling probes so `engine.cfg` can choose a worker count from measured data.
- Keep the normal regression suite free of slow real benchmark loops.

Done when:

- `Tests.exe --machine-tune` writes a report containing allocator, CPU, renderer-CPU, and scheduler probe rows.

---

## Milestone M52: Tuning Report Visualization

### Goal

Make the first-run and editor retuning screens show what is being tested and what changed.

### Steps

#### Step 168. Surface benchmark phases and results

Tasks:

- Show rotating benchmark phase text while tuning is running.
- Parse the tuning report summary after the command finishes.
- Display selected allocator, selected job worker count, total benchmark time, and representative probe timings.
- Keep the first-run card usable on smaller windows.

Done when:

- Users can see meaningful tuning work instead of a generic terminal-style wait screen.

---

## Milestone M53: Tuned Worker Runtime Contract

### Goal

Make `job_worker_count` mean the number of workers actually created.

### Steps

#### Step 169. Apply worker tuning directly

Tasks:

- Remove hidden double-subtraction of reserved main-thread capacity.
- Default the job system to hardware threads minus one when no explicit worker count is provided.
- Treat tuned `engine.cfg` worker counts as exact runtime worker counts.

Done when:

- Startup applies the worker count selected by machine tuning without silently reducing it.

---

## Milestone M54: Tuning Regression And Docs Refresh

### Goal

Protect the expanded tuning contract from report/config regressions.

### Steps

#### Step 170. Update deterministic coverage and docs

Tasks:

- Extend machine-tuning regression coverage to validate job worker selection and probe summary fields.
- Update testing and performance docs for the expanded report shape.
- Update release readiness checks so M51-M55 remain visible.

Done when:

- The normal regression suite checks the expanded tuning contract without running slow real benchmarks.

---

## Milestone M55: Performance Stability Sweep

### Goal

Keep tuning useful on fast machines and survivable on modest PCs.

### Steps

#### Step 171. Bound tuning cost and memory pressure

Tasks:

- Cap worker-count candidates and benchmark memory sizes.
- Run enough real work to be visible without making first launch feel hung.
- Avoid project data writes during tuning.
- Build and run focused verification after changes.

Done when:

- The editor/runtime builds, the tuning command can run against a temporary config/report path, and generated artifacts remain local.

---

## Milestone M56: Bounded Tuning Modes

### Goal

Keep machine tuning intentional across slow laptops and fast desktops.

### Steps

#### Step 172. Add workload modes

Tasks:

- Add `quick`, `standard`, and `deep` tuning modes.
- Use `standard` for first launch and editor retuning.
- Use `quick` for smoke QA.
- Keep `deep` opt-in for deliberate profiling only.

Done when:

- `Tests.exe --machine-tune --mode quick|standard|deep` selects bounded workload sizes and records the mode in config/report output.

---

## Milestone M57: Tuning Progress Telemetry

### Goal

Let the editor show real tuning progress while `Tests.exe` runs hidden.

### Steps

#### Step 173. Write and read tuning progress

Tasks:

- Add a `--progress <path>` machine-tuning argument.
- Write a small progress JSON file with phase, step counts, ratio, and completed state.
- Poll that progress file from first-run and editor retuning UI.
- Fall back to rotating phase text when progress is unavailable.

Done when:

- The tuning UI can display the active probe phase and progress ratio without terminal output.

---

## Milestone M58: Machine Tuning Smoke QA

### Goal

Prove the real tuning command works without overwriting a user's active `engine.cfg`.

### Steps

#### Step 174. Add quick-mode smoke wrapper

Tasks:

- Add a script that builds `Tests.exe` unless skipped.
- Run quick-mode tuning against temporary config/report/progress paths under `Build/Reports/`.
- Enforce a timeout.
- Validate the config, report, selected allocator, selected worker count, probe summary, and completed progress.

Done when:

- Contributors can run one command to smoke the real tuning path safely.

---

## Milestone M59: Roadmap Status Audit

### Goal

Catch roadmap/status drift as the milestone list grows.

### Steps

#### Step 175. Add milestone documentation audit

Tasks:

- Compare roadmap table entries with detailed milestone sections through the current audited milestone.
- Check `docs/MILESTONE_STATUS.md` has matching status entries through the current audited milestone.
- Include the audit in release-style readiness checks.

Done when:

- Missing milestone docs are reported by script instead of manual review.

---

## Milestone M60: Post-Tuning Release Gate

### Goal

Make the M56-M60 layer part of release hygiene.

### Steps

#### Step 176. Gate the new tuning/status layer

Tasks:

- Update docs for tuning modes, progress telemetry, smoke QA, and roadmap audit.
- Update release readiness to require the new scripts and M56-M60 roadmap coverage.
- Run build, focused regression, tuning smoke, roadmap audit, and release readiness locally.

Done when:

- M1-M60 are documented, checked, and verified through local QA commands.

---

## Milestone M61: Machine Profile Schema

### Goal

Make machine-local `engine.cfg` files self-describing and safe to evolve.

### Steps

#### Step 177. Version the startup profile contract

Tasks:

- Add a shared engine profile contract for config/report/progress schema values.
- Write config format, schema version, engine version, and tuning schema version into tuned and fallback configs.
- Teach deterministic tuning tests to assert the schema fields.

Done when:

- New tuning configs can be distinguished from legacy or stale machine profiles.

---

## Milestone M62: Startup Profile Health

### Goal

Refresh stale or incomplete machine profiles before allocator/job startup in editor mode.

### Steps

#### Step 178. Inspect config health during startup

Tasks:

- Add machine-profile health inspection for schema, allocator, worker count, and tuned/fallback state.
- Trigger first-run tuning when the editor finds a missing, stale, fallback, or incomplete profile.
- Keep startup safe if numeric config values are malformed.

Done when:

- Bad `engine.cfg` values do not crash startup and stale profiles are clearly logged/refreshed.

---

## Milestone M63: Tuning Decision Report

### Goal

Make machine tuning explain the choices it applies at startup.

### Steps

#### Step 179. Add decision and timing metadata

Tasks:

- Add progress version, mode, elapsed time, and estimated remaining time.
- Add report engine version, config schema version, startup profile, decision summary, category totals, and recommendations.
- Surface timing/profile health in first-run and editor tuning UI.

Done when:

- The report and UI explain what was tested, what was selected, and why a restart is required.

---

## Milestone M64: Engine Config Inspector

### Goal

Let contributors validate machine profile outputs without opening the editor.

### Steps

#### Step 180. Add scriptable profile inspection

Tasks:

- Add a PowerShell inspector for `engine.cfg` and optional tuning report JSON.
- Validate schema, allocator, sizing, worker count, report shape, and fallback warnings.
- Keep generated tuning outputs under ignored local report paths.

Done when:

- A profile config/report can be checked by script as part of local QA.

---

## Milestone M65: Profile Release Gate

### Goal

Make the M61-M65 profile hardening layer part of release hygiene.

### Steps

#### Step 181. Extend roadmap and readiness gates

Tasks:

- Update milestone/status docs through M65.
- Require the config inspector in release readiness.
- Extend roadmap/status audits through M65.
- Run build, focused regression, tuning smoke, config inspection, roadmap audit, and release readiness locally.

Done when:

- M1-M65 are documented, checked, and verified through local QA commands.

---

## Milestone M66: Tuning Plan Dry Run

### Goal

Let MiniEngine explain machine tuning without executing benchmark probes.

### Steps

#### Step 182. Add a dry-run tuning path

Tasks:

- Add `Tests.exe --machine-tune --dry-run`.
- Make dry-run write a plan and exit before allocator/job/CPU probe loops run.
- Keep dry-run independent of whether `engine.cfg` already exists.

Done when:

- A contributor can see what tuning would do without running the benchmark.

---

## Milestone M67: Workload Transparency Schema

### Goal

Make the planned benchmark workload readable and machine-local.

### Steps

#### Step 183. Describe tuning phases and outputs

Tasks:

- Add a `MiniEngineMachineTuningPlan` JSON format.
- Record mode, engine version, workload sizes, pass limits, target duration, worker candidates, phases, output paths, and no-benchmark notes.
- Add deterministic regression coverage for the dry-run plan shape.

Done when:

- The dry-run plan explains what would be measured and which files real tuning would write.

---

## Milestone M68: No-Benchmark Planning Tool

### Goal

Make dry-run planning scriptable without remembering raw `Tests.exe` arguments.

### Steps

#### Step 184. Add a planning wrapper

Tasks:

- Add `tools/write-machine-tuning-plan.ps1`.
- Let it optionally build Tests, call the dry-run tuning path, and validate the plan JSON.
- Ensure it never runs real benchmark probes.

Done when:

- Contributors can generate `Build/Reports/machine-tuning-plan.json` safely.

---

## Milestone M69: Planning Docs And Workflow

### Goal

Clarify when to inspect, plan, smoke, and run real tuning.

### Steps

#### Step 185. Document the no-benchmark workflow

Tasks:

- Update README, build, testing, QA, performance, and maintenance docs.
- Explain that dry-run planning is for review and real tuning is only for measurement.
- Keep generated plan artifacts ignored under `Build/Reports/`.

Done when:

- A contributor can review the tuning workload without accidentally benchmarking.

---

## Milestone M70: Planning Release Gate

### Goal

Make the M66-M70 no-benchmark planning layer part of release hygiene.

### Steps

#### Step 186. Extend release checks through M70

Tasks:

- Update milestone/status docs through M70.
- Require the planning wrapper in release readiness.
- Extend roadmap/status audits through M70.
- Run build plus non-benchmark dry-run planning and release checks locally.

Done when:

- M1-M70 are documented, checked, and verified through non-benchmark local QA commands.

---

## Milestone M71: Alpha Readiness Ledger

### Goal

Create a source-of-truth document for public-alpha readiness.

### Steps

#### Step 187. Add alpha readiness ledger

Tasks:

- Add `docs/ALPHA_READINESS.md`.
- Split automated checks from manual checks.
- Record the current readiness estimate and remaining alpha blockers.

Done when:

- Contributors can see what is blocking public alpha without reading the whole roadmap.

---

## Milestone M72: Known Limitations Register

### Goal

Make alpha limitations explicit before they surprise users.

### Steps

#### Step 188. Add known limitations doc

Tasks:

- Add `docs/KNOWN_LIMITATIONS.md`.
- Record public-alpha limitations and beta/v1 limitations separately.
- Require the doc in release readiness.

Done when:

- Known limitations are visible, honest, and release-note friendly.

---

## Milestone M73: Alpha Readiness Reporter

### Goal

Produce a no-launch alpha readiness report from repository state.

### Steps

#### Step 189. Add alpha readiness script

Tasks:

- Add `tools/alpha-readiness.ps1`.
- Check required docs, tools, sample files, ignored generated paths, and recent optional reports.
- Write `Build/Reports/alpha-readiness.json`.

Done when:

- A contributor can generate an alpha readiness report without launching the editor or running benchmarks.

---

## Milestone M74: Manual Alpha QA Contract

### Goal

Separate manual launch/play/package checks from automated no-launch checks.

### Steps

#### Step 190. Track manual checks explicitly

Tasks:

- List editor launch, fresh project creation, sample open, play mode, package build, packaged runtime launch, logs/metrics, and clean-machine checks.
- Let the readiness script report manual checks as required follow-up.
- Avoid pretending no-launch scripts prove GUI/runtime behavior.

Done when:

- Alpha readiness output clearly distinguishes automated readiness from manual QA debt.

---

## Milestone M75: Alpha Readiness Gate

### Goal

Make the M71-M75 alpha tracking layer part of release hygiene.

### Steps

#### Step 191. Extend release checks through M75

Tasks:

- Update milestone/status docs through M75.
- Require alpha readiness docs and tooling in release readiness.
- Extend roadmap/status audits through M75.
- Run non-benchmark build/readiness checks locally.

Done when:

- M1-M75 are documented, checked, and verified through local no-launch QA commands.

---

## Milestone M76: Readiness Score Calibration

### Goal

Stop conflating practical readiness estimates with evidence-backed QA coverage.

### Steps

#### Step 192. Split readiness numbers

Tasks:

- Report public-alpha estimate separately from evidence-backed gate coverage.
- Keep automated readiness and manual evidence percentages visible.
- Preserve manual QA debt instead of hiding it in a single percentage.

Done when:

- The alpha report explains why the project can be estimated near 75% while manual evidence is still incomplete.

---

## Milestone M77: Manual QA Evidence Schema

### Goal

Let manual alpha checks be recorded in a machine-readable way.

### Steps

#### Step 193. Add stable manual QA check IDs

Tasks:

- Define IDs for editor launch, fresh project, sample open, play mode, packaging, packaged runtime, logs/metrics, clean-machine runtime, and release-note review.
- Let alpha readiness ingest `Build/Reports/alpha-manual-qa.json`.
- Count passed manual checks from evidence instead of all-or-nothing assumptions.

Done when:

- Manual QA progress can be recorded incrementally and reflected in the readiness report.

---

## Milestone M78: Manual QA Template Tool

### Goal

Make manual evidence easy to create without memorizing JSON fields.

### Steps

#### Step 194. Add template writer

Tasks:

- Add `tools/write-alpha-manual-qa-template.ps1`.
- Generate `Build/Reports/alpha-manual-qa.json` with stable check IDs and `passed` fields.
- Keep manual QA evidence generated and ignored by Git.

Done when:

- A tester can generate the manual QA evidence file in one command.

---

## Milestone M79: Readiness Calibration Docs

### Goal

Make readiness reporting understandable to future contributors.

### Steps

#### Step 195. Document score semantics

Tasks:

- Update alpha readiness docs to explain practical estimate versus evidence-backed gate coverage.
- Document how to create and fill manual QA evidence.
- Update README/QA/release checklist with the manual QA template command.

Done when:

- The alpha readiness percentage no longer appears to move backward because of stricter evidence accounting.

---

## Milestone M80: Calibrated Readiness Gate

### Goal

Make the M76-M80 readiness calibration layer part of release hygiene.

### Steps

#### Step 196. Extend release checks through M80

Tasks:

- Update milestone/status docs through M80.
- Require the manual QA template tool in release readiness.
- Extend roadmap/status audits through M80.
- Run non-benchmark readiness checks locally.

Done when:

- M1-M80 are documented, checked, and verified through local no-launch QA commands.

---

## Milestone M81: Canonical Lua Script Location

### Goal

Make editor-created Lua scripts live in the same project-relative location that runtime loading expects.

### Steps

#### Step 197. Canonicalize editor script creation

Tasks:

- Create new scripts under `Assets/Scripts`.
- Store new script component paths as `Assets/Scripts/<name>.lua`.
- Keep legacy `Scripts/<name>.lua` scene data openable through project asset resolution.
- Copy existing top-level project scripts into `Assets/Scripts` when the editor scans script assets.

Done when:

- Creating or assigning a script from the editor no longer produces a `Scripts/` versus `Assets/Scripts/` mismatch.

---

## Milestone M82: Packaged Script Layout

### Goal

Keep packaged runtime builds aligned with the canonical project script location.

### Steps

#### Step 198. Package scripts into the asset tree

Tasks:

- Ensure `copyScripts` places Lua files under packaged `Assets/Scripts` when asset copying is disabled.
- Carry legacy top-level project scripts into packaged `Assets/Scripts` for compatibility.
- Update sample project script paths to use `Assets/Scripts`.
- Refresh packaging docs so the package layout shows scripts under `Assets`.

Done when:

- A packaged scene that references `Assets/Scripts/<name>.lua` resolves the same way as the editor project.

---

## Milestone M83: Benchmarking Restore Assurance

### Goal

Keep the real machine tuning benchmark path visible and active after no-benchmark planning work.

### Steps

#### Step 199. Reassert the real benchmark path

Tasks:

- Confirm first editor launch still runs `Tests.exe --machine-tune` when `engine.cfg` is missing, stale, fallback-only, or incomplete.
- Keep editor retuning under `Tools > Machine Tuning...` as a real benchmark path with a restart prompt.
- Keep dry-run planning separate from real tuning so contributors do not confuse the two workflows.
- Document that verification should not run real tuning unless explicitly requested.

Done when:

- Benchmarking is not replaced by dry-run planning, and both workflows are documented with clear intent.

---

## Milestone M84: Script Path Inspection

### Goal

Catch broken Lua script references without launching the editor or runtime.

### Steps

#### Step 200. Add script path validation tooling

Tasks:

- Add a scriptable inspector for project scene script references.
- Fail on new top-level `Scripts/...` references unless legacy mode is explicitly allowed.
- Validate that each referenced Lua file resolves under the project asset root.
- Optionally validate that packaged runtime output contains the same referenced scripts.

Done when:

- A project or package can be checked for script path mismatches from PowerShell.

---

## Milestone M85: Script/Benchmark Release Gate

### Goal

Make the M81-M85 reliability layer part of release hygiene.

### Steps

#### Step 201. Extend release checks through M85

Tasks:

- Update milestone/status docs through M85.
- Require script path inspection in release readiness and package smoke.
- Extend roadmap/status audits through M85.
- Run script path inspection, roadmap audit, and release readiness locally without running real benchmarks.

Done when:

- M1-M85 are documented and checked, with canonical script paths and real benchmarking workflows protected by tooling.

---

## Milestone M86: Asset Move Planning

### Goal

Let contributors preview asset moves and serialized reference changes before touching project files.

### Steps

#### Step 202. Add no-write asset move plans

Tasks:

- Add `tools/plan-asset-move.ps1`.
- Resolve source/destination paths through the project and asset roots.
- Report metadata sidecar movement, GUID, destination status, and serialized scene/prefab references that would change.
- Write a JSON plan under `Build/Reports` by default.

Done when:

- An asset move can be reviewed without modifying the source asset, metadata, scenes, or prefabs.

---

## Milestone M87: Asset Move Execution Reports

### Goal

Make actual asset moves auditable after they run.

### Steps

#### Step 203. Add move reports

Tasks:

- Extend `tools/move-asset.ps1` with an optional `-ReportPath`.
- Record source/destination, old/new stored paths, GUID, metadata move state, and updated serialized files.
- Preserve the existing safe project-root path guard and PowerShell `ShouldProcess` behavior.

Done when:

- A completed asset move can be inspected from a JSON report without reading console output.

---

## Milestone M88: Asset Move Smoke QA

### Goal

Prove the asset move pipeline on a disposable project copy.

### Steps

#### Step 204. Add disposable asset move smoke

Tasks:

- Add `tools/run-asset-move-smoke.ps1`.
- Copy the sample project to `Build/Reports`.
- Plan and execute a Lua asset move in the copy.
- Verify the moved file, metadata sidecar, rewritten scene reference, script path inspection, project data validation, and asset metadata validation.

Done when:

- Asset move/reference rewrite behavior is covered by a no-launch smoke command.

---

## Milestone M89: Asset Move Workflow Docs

### Goal

Make the asset move workflow clear enough to use safely.

### Steps

#### Step 205. Document plan, move, and smoke commands

Tasks:

- Update asset pipeline docs with planning, execution reports, and smoke QA.
- Update README, QA, and release checklist references.
- Note that generated plan/report artifacts stay under ignored `Build/Reports` paths.

Done when:

- Contributors can move assets without guessing which command updates references.

---

## Milestone M90: Asset Move Release Gate

### Goal

Make the M86-M90 asset move safety layer part of release hygiene.

### Steps

#### Step 206. Extend release checks through M90

Tasks:

- Update milestone/status docs through M90.
- Require asset move plan/smoke tooling in release readiness.
- Extend roadmap/status audits through M90.
- Run asset move smoke, roadmap audit, and release readiness locally without launching the editor or running real benchmarks.

Done when:

- M1-M90 are documented and checked, with asset move planning, reporting, and smoke QA protected by tooling.

---

## Milestone M91: Alpha Candidate Criteria

### Goal

Define a single public-alpha verdict that separates automated readiness from manual release evidence.

### Steps

#### Step 207. Make alpha readiness binary when needed

Tasks:

- Keep the public-alpha estimate visible for planning.
- Treat alpha release candidacy as a stricter true/false gate.
- Require zero automated readiness errors.
- Require all manual alpha QA checks to be recorded as passed before claiming public alpha is ready.

Done when:

- The roadmap no longer implies alpha readiness from percentage estimates alone.

---

## Milestone M92: Alpha Candidate Reporter

### Goal

Generate a machine-readable public-alpha release-candidate verdict.

### Steps

#### Step 208. Add an alpha candidate report

Tasks:

- Add `tools/alpha-release-candidate.ps1`.
- Read `tools/alpha-readiness.ps1` output and manual QA evidence.
- Write `Build/Reports/alpha-release-candidate.json`.
- List blockers, warnings, manual evidence status, readiness percentages, and recent report availability.

Done when:

- A contributor can answer "is alpha ready?" from one JSON report.

---

## Milestone M93: Manual Evidence Gate

### Goal

Prevent accidental alpha certification when no GUI/package pass has been recorded.

### Steps

#### Step 209. Add strict candidate mode

Tasks:

- Add a `-RequireManual` mode to the alpha candidate reporter.
- Fail the command when any manual alpha check is missing.
- Keep normal release readiness able to generate the report without pretending manual checks have passed.

Done when:

- Public alpha can be blocked by missing manual evidence while local no-launch hygiene still remains useful.

---

## Milestone M94: End-Of-Roadmap Alpha Contract

### Goal

Clarify what the roadmap guarantees by its current endpoint.

### Steps

#### Step 210. Document the alpha end state

Tasks:

- Update alpha readiness docs to state that M95 introduces the public-alpha candidate gate.
- Explain that automated gates can pass before alpha is ready if manual checks are incomplete.
- Update README, QA, release checklist, and fast-track docs with the candidate report command.

Done when:

- The end of the roadmap promises an auditable alpha candidate, not a vague readiness claim.

---

## Milestone M95: Alpha Candidate Release Gate

### Goal

Make the M91-M95 alpha candidate layer part of release hygiene.

### Steps

#### Step 211. Extend release checks through M95

Tasks:

- Update milestone/status docs through M95.
- Require `tools/alpha-release-candidate.ps1` in release readiness.
- Extend roadmap/status audits through M95.
- Run alpha candidate reporting, roadmap audit, and release readiness locally without launching the editor or running real benchmarks.

Done when:

- M1-M95 are documented and checked, and alpha readiness has an explicit blocker list until manual release evidence is complete.

---

## Milestone M96: Manual Evidence Inspector

### Goal

Validate manual alpha QA evidence independently from the release-candidate reporter.

### Steps

#### Step 212. Add manual evidence inspection

Tasks:

- Add `tools/inspect-alpha-manual-qa.ps1`.
- Validate the manual evidence format, expected check IDs, duplicate IDs, missing checks, and boolean pass fields.
- Write `Build/Reports/alpha-manual-qa-inspection.json`.
- Support strict completion checks for release certification.

Done when:

- Manual QA evidence can be inspected directly without running the whole release candidate flow.

---

## Milestone M97: Manual Evidence Updater

### Goal

Let testers record manual alpha checks without hand-editing JSON.

### Steps

#### Step 213. Add manual evidence update workflow

Tasks:

- Add `tools/update-alpha-manual-qa.ps1`.
- Allow a known manual check to be marked passed or failed with notes, tester, machine, and build fields.
- Create a missing template on request.
- Preserve compatibility with older manual evidence files that do not yet have timestamp fields.

Done when:

- A tester can record each manual alpha check through a command and keep the evidence machine-readable.

---

## Milestone M98: Manual Evidence Tooling Smoke

### Goal

Prove the manual evidence tooling on disposable data before relying on it for release work.

### Steps

#### Step 214. Add manual evidence smoke QA

Tasks:

- Add `tools/run-alpha-manual-qa-smoke.ps1`.
- Generate a temporary manual QA template under `Build/Reports`.
- Inspect it incomplete, update every stable check ID, then inspect it with strict completion enabled.
- Write a tooling-only smoke summary that cannot be mistaken for real release evidence.

Done when:

- The manual QA template, updater, and inspector are covered by a no-launch smoke command.

---

## Milestone M99: Manual Evidence Workflow Docs

### Goal

Make the manual evidence workflow clear enough for real alpha testers.

### Steps

#### Step 215. Document record, inspect, smoke, and certify commands

Tasks:

- Update alpha readiness docs with the template, updater, inspector, tooling smoke, and strict candidate commands.
- Update README, QA docs, release checklist, and fast-track notes.
- Make clear that tooling smoke does not replace a real editor/package/clean-machine pass.

Done when:

- Contributors can follow the manual evidence workflow without editing JSON by hand.

---

## Milestone M100: Manual Evidence Release Gate

### Goal

Make the M96-M100 manual evidence layer part of release hygiene.

### Steps

#### Step 216. Extend release checks through M100

Tasks:

- Update milestone/status docs through M100.
- Require manual evidence inspect/update/smoke tooling in release readiness.
- Run manual evidence smoke before generating the alpha candidate report.
- Extend roadmap/status audits through M100.

Done when:

- M1-M100 are documented and checked, and public alpha certification has a practical, auditable manual evidence path.

---

## Milestone M101: Alpha Evidence Summary

### Goal

Summarize the current alpha release evidence in a compact, reviewable format.

### Steps

#### Step 217. Add alpha evidence summary reporting

Tasks:

- Add `tools/summarize-alpha-evidence.ps1`.
- Read the current alpha candidate report and manual evidence file when present.
- Write JSON and Markdown summaries under `Build/Reports`.
- List current blockers and next actions without pretending missing manual checks have passed.

Done when:

- A release reviewer can see the current alpha state without opening several report files.

---

## Milestone M102: Alpha Evidence Pack

### Goal

Collect current alpha release evidence into a single ignored review folder.

### Steps

#### Step 218. Add alpha evidence pack generation

Tasks:

- Add `tools/write-alpha-evidence-pack.ps1`.
- Generate a fresh alpha evidence summary.
- Copy available readiness, candidate, smoke, clean-machine, regression, performance, and script-path reports into `Build/Reports/alpha-evidence-pack`.
- Write a manifest listing which expected reports existed.

Done when:

- A release reviewer can inspect one folder for the current alpha evidence snapshot.

---

## Milestone M103: Clean-Machine Evidence Inspector

### Goal

Make clean-machine package proof explicit instead of buried inside a general manual checklist.

### Steps

#### Step 219. Add clean-machine evidence inspection

Tasks:

- Add `tools/inspect-clean-machine-evidence.ps1`.
- Check the manual QA evidence for package build, packaged runtime launch, runtime logs/metrics, and clean-machine runtime checks.
- Require notes for passed clean-machine proof.
- Keep the default mode non-strict so release readiness can report missing clean-machine proof without claiming alpha is ready.

Done when:

- Missing clean-machine evidence is visible as a focused report, and strict mode can fail certification.

---

## Milestone M104: Alpha Certification Smoke

### Goal

Prove the strict alpha certification path can pass when complete evidence is present.

### Steps

#### Step 220. Add disposable certification smoke

Tasks:

- Add `tools/run-alpha-certification-smoke.ps1`.
- Generate disposable manual evidence under `Build/Reports`.
- Mark all stable manual checks as passed with smoke-only notes.
- Run manual evidence inspection, clean-machine inspection, strict alpha candidate reporting, and evidence summary against disposable evidence.
- Mark the smoke output as tooling-only so it cannot be confused with real release evidence.

Done when:

- The strict `publicAlphaReady` path is covered by a no-launch smoke without modifying real manual evidence.

---

## Milestone M105: Certification Release Gate

### Goal

Make the M101-M105 alpha certification layer part of release hygiene.

### Steps

#### Step 221. Extend release checks through M105

Tasks:

- Update milestone/status docs through M105.
- Require evidence summary, evidence pack, clean-machine evidence, and certification smoke tooling in release readiness.
- Run clean-machine inspection, certification smoke, alpha candidate reporting, and evidence pack generation during no-launch release checks.
- Extend roadmap/status audits through M105.

Done when:

- M1-M105 are documented and checked, and public alpha has both a truthful blocker report and a smoke-tested certification path.

---

## Milestone M106: Manual Check Catalog

### Goal

Make the manual alpha checks discoverable from one command.

### Steps

#### Step 222. Add manual check listing

Tasks:

- Add `tools/list-alpha-manual-checks.ps1`.
- List stable check IDs, descriptions, how-to guidance, current pass state, notes, and timestamps.
- Write `Build/Reports/alpha-manual-checks.json`.
- Keep missing manual evidence non-fatal so contributors can see what remains.

Done when:

- A tester can run one command to see all manual alpha checks and current evidence status.

---

## Milestone M107: Manual Checklist Generator

### Goal

Generate a practical checklist that tells testers exactly what to do and how to record it.

### Steps

#### Step 223. Add manual checklist output

Tasks:

- Add `tools/write-alpha-manual-checklist.ps1`.
- Generate `Build/Reports/alpha-manual-checklist.md`.
- Include each check, how to verify it, current notes, and pass/fail recording commands.
- Include final strict certification commands.

Done when:

- Manual QA can be followed from a generated checklist instead of memorized from docs.

---

## Milestone M108: Manual QA User Guide

### Goal

Document the real manual alpha QA workflow in contributor-facing docs.

### Steps

#### Step 224. Add manual alpha QA docs

Tasks:

- Add `docs/MANUAL_ALPHA_QA.md`.
- Explain how to start evidence, list checks, generate the checklist, record pass/fail results, and certify.
- Reference the guide from README, QA docs, release checklist, and alpha readiness docs.

Done when:

- A contributor can understand the manual alpha QA process without reading scripts.

---

## Milestone M109: Manual Checklist Smoke

### Goal

Prove checklist generation and status reporting on disposable manual evidence.

### Steps

#### Step 225. Add manual checklist smoke

Tasks:

- Add `tools/run-alpha-manual-checklist-smoke.ps1`.
- Generate disposable evidence under `Build/Reports`.
- List checks, write a checklist, record one check, and verify the status report updates.
- Mark smoke output as tooling-only.

Done when:

- Manual checklist generation and status updates are covered by no-launch smoke QA.

---

## Milestone M110: Manual Checklist Release Gate

### Goal

Make the M106-M110 manual checklist layer part of release hygiene.

### Steps

#### Step 226. Extend release checks through M110

Tasks:

- Update milestone/status docs through M110.
- Require manual check listing, checklist generation, checklist smoke, and manual QA guide in release readiness.
- Run manual check listing, checklist generation, and checklist smoke during no-launch release checks.
- Extend roadmap/status audits through M110.

Done when:

- M1-M110 are documented and checked, and manual alpha QA has a clear operator workflow.

---

## Milestone M111: Manual QA Session Defaults

### Goal

Let a tester start a manual alpha QA pass once and reuse tester, machine, build, and evidence-path defaults.

### Steps

#### Step 227. Add manual QA session start

Tasks:

- Add `tools/start-alpha-manual-qa-session.ps1`.
- Write `Build/Reports/alpha-manual-qa-session.json`.
- Capture tester, machine, build, manual evidence path, and checklist path.
- Create the evidence template when needed and optionally generate the checklist.

Done when:

- A tester can start a manual QA pass with one command and avoid repeating metadata on every check.

---

## Milestone M112: Manual QA Record Helper

### Goal

Make recording a manual check concise while preserving useful notes.

### Steps

#### Step 228. Add session-aware record helper

Tasks:

- Add `tools/record-alpha-manual-check.ps1`.
- Read tester, machine, build, and evidence path from the active session when present.
- Require notes for real manual QA records.
- Delegate storage to the existing manual evidence updater.

Done when:

- A tester can record pass/fail results with a short command and useful evidence notes.

---

## Milestone M113: Manual QA Status Report

### Goal

Show manual alpha QA progress as passed, failed, and remaining work.

### Steps

#### Step 229. Add manual QA status output

Tasks:

- Add `tools/show-alpha-manual-qa-status.ps1`.
- Read the manual check catalog and current evidence.
- Write `Build/Reports/alpha-manual-qa-status.json` and `.md`.
- Report passed, failed, remaining, and the next check ID.

Done when:

- A tester can see what remains after each recorded manual check.

---

## Milestone M114: Manual QA Session Smoke

### Goal

Prove the session start, record helper, and status report on disposable evidence.

### Steps

#### Step 230. Add session workflow smoke

Tasks:

- Add `tools/run-alpha-manual-session-smoke.ps1`.
- Create a disposable session and manual evidence under `Build/Reports`.
- Record one passed check and one failed check through the record helper.
- Verify the status report shows one passed, one failed, and seven remaining checks.

Done when:

- The manual QA session workflow is covered by no-launch smoke QA.

---

## Milestone M115: Manual Session Release Gate

### Goal

Make the M111-M115 manual session layer part of release hygiene.

### Steps

#### Step 231. Extend release checks through M115

Tasks:

- Update milestone/status docs through M115.
- Require session start, record helper, status report, and session smoke tooling in release readiness.
- Run status reporting and session smoke during no-launch release checks.
- Extend roadmap/status audits through M115.

Done when:

- M1-M115 are documented and checked, and manual alpha QA has both a guided checklist and a session-aware recording workflow.

---

## Milestone M116: Alpha Manual QA Runbook

### Goal

Give testers one ordered manual alpha runbook that combines the stable check catalog, session workflow, and record commands.

### Steps

#### Step 232. Generate the alpha manual QA runbook

Tasks:

- Add `tools/write-alpha-qa-runbook.ps1`.
- Build the runbook from the same stable manual check catalog used by the checklist/status tools.
- Include setup, pass/fail record commands, strict certification commands, evidence pack generation, and beta input generation.
- Write the generated artifact under `Build/Reports`.

Done when:

- A tester can generate one ordered runbook before starting a real public-alpha manual pass.

---

## Milestone M117: Roadmap Completion Audit

### Goal

Make roadmap closeout auditable as a machine-readable report instead of a prose-only claim.

### Steps

#### Step 233. Add roadmap completion reporting

Tasks:

- Add `tools/audit-roadmap-completion.ps1`.
- Run the roadmap/status audit through M120.
- Include alpha candidate readiness, manual QA counts, remaining manual checks, warnings, and blockers in JSON.
- Keep strict public-alpha certification optional through `-RequireAlphaReady` so no-launch QA can still report manual debt honestly.

Done when:

- M1-M120 completion state and alpha evidence state can be reviewed from one JSON report.

---

## Milestone M118: Beta Roadmap Input Brief

### Goal

Prepare a clean handoff from alpha certification into beta roadmap planning.

### Steps

#### Step 234. Generate beta planning inputs

Tasks:

- Add `tools/write-beta-roadmap-input.ps1`.
- Summarize alpha readiness, manual QA counts, evidence pack paths, required beta-planning inputs, and likely beta themes.
- Add a stable `docs/BETA_ROADMAP_INPUT.md` guide for what to bring back after manual QA.
- Write generated beta input reports under `Build/Reports`.

Done when:

- After manual QA, the project can generate a concise beta-planning input report without hand-assembling the facts.

---

## Milestone M119: Roadmap Closeout Smoke

### Goal

Prove the M116-M118 closeout tools on disposable report paths.

### Steps

#### Step 235. Smoke-test closeout artifacts

Tasks:

- Add `tools/run-roadmap-closeout-smoke.ps1`.
- Generate a disposable manual QA runbook, roadmap completion report, beta roadmap JSON, and beta roadmap Markdown.
- Verify expected formats/text exist in each output.
- Keep smoke output under ignored `Build/Reports` paths.

Done when:

- The final roadmap closeout layer has a no-build smoke check.

---

## Milestone M120: Final Roadmap Release Gate

### Goal

Make the M116-M120 closeout layer part of release hygiene and confirm this roadmap endpoint is fully represented by tools and docs.

### Steps

#### Step 236. Extend release checks through M120

Tasks:

- Update milestone/status docs through M120.
- Require the manual QA runbook, completion audit, beta input generator, closeout smoke, and beta input guide in readiness checks.
- Run the new closeout tools in release readiness and no-build QA release flows.
- Extend roadmap/status audits through M120.
- Include closeout reports in the alpha evidence pack when available.

Done when:

- M1-M120 are documented and checked, and the repo has a clear manual QA to beta-roadmap handoff path.

---

# 6. Suggested Timeline

These estimates assume focused solo work. Part-time work may stretch them significantly.

## 6.1 Internal Alpha Timeline

Estimated: 3-6 months focused, 6-12 months part-time.

Must complete:

- M1 repo/build health
- M2 core safety
- M3 engine/editor separation
- M4 tests
- basic docs
- basic packaging

## 6.2 Public Alpha Timeline

Estimated: 9-15 months focused, 18-30 months part-time.

Must complete:

- editor usability alpha
- asset GUIDs/metadata
- Lua isolation
- renderer foundation
- Retro PSX profile first pass
- sample project
- release package
- docs

## 6.3 Beta Timeline

Estimated: 15-24 months focused, 30-42 months part-time.

Must complete:

- migration stability
- broad undo/redo
- stronger packaging
- sample polished
- top crashers fixed
- performance baseline

## 6.4 V1 Timeline

Estimated: 18-36 months focused, 3-5 years solo part-time.

Must complete:

- all v1 requirements
- stable public workflow
- credible sample game
- documented limitations

---

# 7. Critical Path

The fastest sensible path is this order:

1. Clean repo/build.
2. Fix ECS clear bug.
3. Add generational handles.
4. Fix scene reference remapping.
5. Fix job lifetime.
6. Decouple Engine from Demo.
7. Add tests.
8. Isolate Lua scripts.
9. Add asset GUIDs/metadata.
10. Remove immediate-mode renderer code.
11. Add renderer stats.
12. Add Retro PSX low-res render target.
13. Add retro texture filtering/fog/dither.
14. Add editor UX basics.
15. Add one-click packaging.
16. Add sample project.
17. Add documentation.
18. Release public alpha.

Do not skip steps 1-7. They are the trust foundation.

---

# 8. Immediate Next 10 Work Packages For Codex

These are the next best Codex-sized passes.

## Work Package 1: Repo Clean And Build Manifest

Goal:

- Clean build artifacts.
- Expand `.gitignore`.
- Add build docs.
- Add CMake/vcpkg or VS props.

Acceptance:

- No hardcoded local paths.
- Fresh checkout instructions exist.

## Work Package 2: ECS Correctness

Goal:

- Fix `ComponentArray<T>::Clear()`.
- Add active count/range.
- Add ECS tests.

Acceptance:

- Clear/re-add behavior works.

## Work Package 3: Generational Entities

Goal:

- Implement entity index/generation.
- Update manager and component access.
- Add stale handle tests.

Acceptance:

- Destroyed handles cannot access reused entity slots.

## Work Package 4: Scene Reference Remapping

Goal:

- Add two-pass scene load.
- Remap all entity references.
- Add serializer tests.

Acceptance:

- Save/load preserves references.

## Work Package 5: Job System Lifetime

Goal:

- Replace raw `Job*` with safe `JobHandle`.
- Add stress tests.

Acceptance:

- Wait never reads freed job memory.

## Work Package 6: Engine/Editor Decoupling

Goal:

- Remove `Engine` dependency on `Demo/ProjectManager`.
- Add `ProjectContext`/path resolver.

Acceptance:

- Engine compiles without Demo headers.

## Work Package 7: Lua Script Isolation

Goal:

- Per-script environments.
- Per-script lifecycle refs.
- Better script errors.

Acceptance:

- Multiple scripts can define `OnUpdate` safely.

## Work Package 8: Asset GUID And Metadata

Goal:

- Add GUIDs and `.meta` files/registry.
- Add missing asset validation.

Acceptance:

- Scenes can reference assets robustly.

## Work Package 9: Renderer Baseline Cleanup

Goal:

- Remove `glBegin/glEnd`.
- Add renderer stats.
- Prepare material fields.

Acceptance:

- Renderer is core-profile safe and measurable.

## Work Package 10: Retro PSX Render Profile First Pass

Goal:

- Add render profile settings.
- Add low-res framebuffer upscale.
- Add nearest filtering.
- Add fog/color banding/dithering if feasible.

Acceptance:

- Retro mode can be toggled and visibly changes the scene.

---

# 9. Risk Register

| Risk | Severity | Why It Matters | Mitigation |
|---|---:|---|---|
| Scope creep | Critical | Solo engines die by adding too much | Freeze v1 scope |
| Build unreliability | Critical | No one can use it | CMake/vcpkg/docs/CI |
| Serialization breaks | Critical | Users lose work | Versioning/tests/migrations |
| Entity stale references | Critical | Random bugs and corrupt scenes | Generational handles |
| Job lifetime bugs | High | Crashes/data races | Safe handles/stress tests |
| Renderer lacks identity | High | Hard to market | Retro PSX profile |
| Editor UX remains too rough | High | Users bounce | Undo/redo/validation/templates |
| Asset paths break in packaged builds | High | Games fail after packaging | GUIDs/project-relative paths |
| Lua errors are hard to debug | Medium | Scripting feels hostile | File/line/entity errors |
| Physics becomes too large | Medium | Time sink | Use simple scope or integrate Jolt |
| Animation scope explodes | Medium | Huge system | Static mesh first, skeletal later |
| Docs lag behind code | Medium | Users get stuck | Docs are release blocker |

---

# 10. V1 Feature Cut Line

## Must Have For V1

- Windows editor.
- Windows runtime packaging.
- Clean build docs.
- Project creation/loading.
- Scene editing.
- Scene save/load with versioning.
- ECS stable handles.
- Asset GUIDs/metadata.
- Mesh/texture/audio import.
- Lua scripting with isolated environments.
- Transform, mesh, material, light, camera, collider, audio source, script, runtime UI components.
- Basic collision and triggers.
- Input actions.
- Audio playback.
- Basic runtime UI.
- Standard renderer.
- Retro PSX render profile.
- Sample project.
- Component docs.
- Scripting docs.
- Build/package docs.

## Should Have For V1

- Undo/redo for common actions.
- One directional shadow map.
- Texture import presets.
- Asset thumbnails.
- Project health panel.
- Script hot reload.
- Runtime logging.
- Crash/fatal error logs.
- Simple character controller.
- Dialogue sample.
- Save-game Lua API.

## Could Wait Until V1.1+

- Skeletal animation.
- Advanced physics.
- Node material editor.
- Visual scripting.
- Multiplayer.
- Terrain editor.
- Particle system.
- Full navmesh.
- Mac/Linux support.
- Plugin marketplace.
- C# scripting.
- Vulkan/DirectX backend.

---

# 11. Recommended Folder Structure Eventually

```text
MiniEngine/
  CMakeLists.txt
  vcpkg.json
  README.md
  LICENSE
  CHANGELOG.md
  docs/
    BUILDING.md
    GETTING_STARTED.md
    SCRIPTING_API.md
    COMPONENTS.md
    ASSET_PIPELINE.md
    RETRO_PSX_RENDERER.md
    PACKAGING.md
    ARCHITECTURE.md
  Engine/
    Core/
    ECS/
    Math/
    Assets/
    Rendering/
    Scripting/
    Physics/
    Audio/
    Input/
    Runtime/
    Serialization/
  Editor/
    Panels/
    Tools/
    ProjectManagement/
  Launcher/
  RuntimePlayer/
  Tests/
    ECS/
    Serialization/
    Jobs/
    Scripting/
    Assets/
  Samples/
    RetroHorrorTemplate/
    Basic3DTemplate/
  ThirdParty/
    README.md
  tools/
    package_release/
    generate_docs/
```

---

# 12. Public Alpha Release Checklist

Before public alpha:

- [ ] Clean repo.
- [ ] Builds on fresh Windows machine.
- [ ] Editor launches.
- [ ] Project creation works.
- [ ] Sample project opens.
- [ ] Scene save/load works.
- [ ] Entity references remap correctly.
- [ ] Asset import works for sample content.
- [ ] Lua scripts run in isolated environments.
- [ ] Script errors show file/line/entity.
- [ ] Standard renderer works.
- [ ] Retro PSX render profile works at least with low-res, nearest filtering, fog, color banding/dither.
- [ ] Packaged runtime build works.
- [ ] Runtime logs errors.
- [ ] README is complete.
- [ ] Build docs exist.
- [ ] Getting started tutorial exists.
- [ ] Retro PSX tutorial exists.
- [ ] Known issues are documented.
- [ ] License is included.
- [ ] Release zip is tested.

---

# 13. Version 1.0 Release Checklist

Before v1.0:

- [ ] Public alpha feedback reviewed.
- [ ] Top crashers fixed.
- [ ] Serialization versioning stable.
- [ ] Asset metadata stable.
- [ ] Packaging stable.
- [ ] Undo/redo covers core editor actions.
- [ ] Project health panel catches common broken states.
- [ ] Sample game is polished enough to show publicly.
- [ ] Docs cover all v1 systems.
- [ ] Performance baseline documented.
- [ ] Changelog complete.
- [ ] License and third-party notices complete.
- [ ] Release build tested on clean machine.
- [ ] Source build tested.
- [ ] Packaged sample tested.
- [ ] Known limitations clear.

---

# 14. Final Recommendation

The best path is not to chase Unity, Godot, or Unreal feature-for-feature. The best path is to build something smaller, clearer, and more focused.

The engine should become:

- reliable enough to trust
- small enough to understand
- fast enough to enjoy
- simple enough to ship tiny games
- visually distinct enough to remember

The Retro PSX render profile is a strong strategic move because it gives MiniEngine a realistic visual niche. It is much easier than modern AAA rendering, far more marketable than a generic forward renderer, and a natural match for small C++/Lua games.

The next major objective should be:

> Stabilise the foundation, then build a Retro PSX sample game that proves the full workflow from editor to packaged runtime.

That is the shortest path from personal engine project to something other people can genuinely use.
