# MiniEngine Release-Candidate Roadmap

**Roadmap version:** 1.0  
**Audit date:** 23 July 2026  
**Audited engine version:** `0.1.0-alpha`  
**Target milestone:** `0.9.0-rc.1`  
**Primary target:** A robust, Windows-first, general-purpose small-to-medium 3D game engine with a dedicated editor and player, Lua and visual scripting, modern and retro render profiles, scalable quality tiers, dependable packaging, and enough production discipline to build and ship a complete game.

---

## 1. Executive verdict

MiniEngine is **not a toy renderer** and it is no longer an early prototype. It already has a broad working vertical slice: an editor, project creation, ECS foundations, scene and prefab serialization, asset metadata, Lua scripting, play mode, packaging, diagnostics, templates, audio, basic physics/navigation/animation/UI, a renderer, a retro profile, tests, and release-process tooling.

The honest maturity label is:

> **Late alpha / internal-beta candidate**

It is reasonable to describe the engine as approaching beta, but it should not yet be called a public beta or release candidate.

The reason is not simply “missing features.” The larger issue is that several systems expose mature-looking settings and editor interfaces while their underlying runtime implementation is still partial or demonstrative. Examples include multiple light types, advanced material maps, post-processing options, light baking, machine profiles, streaming, and visual scripting. These are useful foundations, but some currently represent **stored intent rather than completed engine capability**.

A release candidate should be defined by dependable end-to-end workflows, not by the number of panels or component fields. By the end of this roadmap, a developer should be able to:

1. Create a clean project.
2. Import and reimport assets reliably.
3. Build scenes and prefabs without data loss.
4. Script gameplay in Lua, visual scripting, or both.
5. Use either a modern or retro rendering pipeline.
6. Configure lighting, shadows, post-processing, and LUT colour grading and see those settings correctly affect the rendered result.
7. Run acceptably on a low-end PC and scale upward on a workstation.
8. Enter and exit play mode repeatedly without corruption or leaks.
9. Package a standalone player that does not contain the editor.
10. Install, launch, update, uninstall, and recover from crashes predictably.
11. Reopen projects and packaged builds created by the supported beta format.
12. Pass current automated, visual, stress, performance, and clean-machine validation.

That is the release-candidate contract this roadmap is built around.

---

## 2. Scope and assumptions

### 2.1 What “proper fully working engine” means here

No release candidate should attempt to match Unreal Engine, Unity, or Godot feature-for-feature. That would prevent the project from ever becoming stable. For MiniEngine, “proper fully working engine” should mean:

- The advertised features work completely and predictably.
- Unsupported features are hidden, clearly marked experimental, or deferred.
- The engine can build and ship at least one complete representative game.
- The editor and runtime are sufficiently separated to support real distribution.
- Projects survive editor restarts, crashes, migrations, and packaging.
- Performance scales through explicit budgets and quality tiers.
- The engine reports errors with enough context to diagnose them.
- Tests validate actual runtime behaviour, not only the existence of files or reports.
- A new user can learn the core workflow without reading engine source code.

### 2.2 Release-candidate platform scope

The recommended RC scope is:

- **Host/editor:** Windows 10/11 x64.
- **Player:** Windows x64.
- **Graphics baseline:** OpenGL 3.3-compatible fallback path.
- **Enhanced graphics path:** Newer OpenGL capability tier where available.
- **Language:** Modern C++ with C++20 recommended for the hardened branch.
- **Scripting:** Lua plus a compiled/validated visual graph runtime.
- **Project scale:** Small and medium 3D games, including stylised, retro, low-poly, and moderately modern scenes.

Linux, macOS, consoles, Vulkan, Direct3D 12, large open worlds, multiplayer replication, and distributed rendering should not block this RC unless they become explicit product requirements.

### 2.3 Meaning of multi-PC scalability

This roadmap interprets “work on a potato all the way to a workstation rig” as **hardware scalability across different PCs**. It introduces capability detection, quality presets, dynamic budgets, and low/high rendering paths.

Networked multi-machine rendering, distributed light baking, or a build farm is valuable, but it should be a post-RC programme unless it is essential to MiniEngine’s identity. A single-machine engine must be reliable before its workloads are distributed.

### 2.4 Audit limitation

The repository contains Windows executables, Visual Studio outputs, packaged builds, reports, and test evidence. The audit environment was not a Windows runtime environment, so the supplied executables could not be independently launched here. The maturity judgment therefore combines:

- Static inspection of the source and project structure.
- Inspection of test and release evidence in the repository.
- Inspection of the packaged output and build configuration.
- The stated fact that the current project compiles and runs on the development machine.

This is enough to identify architectural readiness and implementation gaps, but RC sign-off must eventually be performed on clean Windows machines.

---

## 3. Audited baseline

## 3.1 Codebase scale

The first-party codebase is substantial enough to require production architecture discipline:

| Area | Approximate first-party lines |
|---|---:|
| Engine | 19,000 |
| Demo/editor application | 14,400 |
| Tests | 3,000 |
| **Total** | **36,500+** |

The largest files are already warning signs:

| File | Approximate size | Risk |
|---|---:|---|
| `Demo/Editor.cpp` | 8,285 lines | Most editor workflows, UI, packaging, asset operations, history, play-mode controls, and lighting tools are concentrated in one translation unit. |
| `Engine/Scripting/ScriptSystem.cpp` | 2,347 lines | Lua lifecycle, bindings, execution, and subsystem integration are highly coupled. |
| `Demo/main.cpp` | 2,087 lines | Startup, launch modes, diagnostics, editor/runtime selection, packaging behaviour, and the main loop are mixed. |
| `Engine/Renderer.cpp` | 1,599 lines | Render resources, shaders, scene traversal, lighting, material behaviour, retro behaviour, and post-processing are tightly coupled. |
| `Engine/SceneSerializer.h` | 1,299 lines | Component schema and serialization logic are monolithic and difficult to evolve safely. |
| `Engine/PrefabSerializer.h` | 884 lines | Similar migration and extension risk to scene serialization. |

The engine can continue growing only after these seams are established. Adding a node editor, advanced lighting, render graphs, multiple profiles, and a full design refresh directly into the current large files would make the project slower and less reliable with every feature.

## 3.2 Repository and package footprint

The uploaded source snapshot is around one gigabyte, but the first-party source is only a small fraction of that size. Most of the footprint comes from:

- `Build` outputs.
- `x64` outputs.
- `vcpkg_installed`.
- Copied dependencies and packaged artifacts.
- Generated files and symbols.

This is normal during local development but unsuitable for a source release or clean CI workflow. A healthy source checkout should restore dependencies and reproduce outputs rather than carrying hundreds of megabytes of machine-generated files.

## 3.3 Current strengths

The following are genuine assets and should be preserved rather than rewritten casually:

- A working editor and project workflow.
- Generational entity handles, providing a useful safety foundation.
- Component-based scene data.
- Broad scene and prefab serialization coverage.
- Asset GUIDs, metadata, hashes, import cache concepts, and thumbnails.
- Lua scripting with per-script environments and hot-reload foundations.
- A playable runtime mode and package-generation workflow.
- Crash reports, diagnostics, telemetry concepts, self-checks, and release reports.
- Custom memory allocator experiments.
- A job/threading foundation.
- Basic streaming, physics, navigation, animation, audio, particles, and UI components.
- A retro rendering profile with low-resolution rendering, snapping, quantisation/dithering, and fog concepts.
- Templates, onboarding, sample content, and a packaged vertical slice.
- A custom test harness and release-gate scripts.

This breadth is why the engine is in late alpha rather than prototype status.

## 3.4 Current release evidence

The repository contains release-gate reports that mark many process checks as passed. These are useful and should remain, but they currently prove more about the presence of manifests, documentation, expected files, and scripted validation than about all runtime systems under real load.

Two important gaps are visible in the supplied reports:

- External beta evidence is incomplete.
- Manual release-candidate smoke validation is incomplete.

The test suite also has uneven coverage. ECS, serialization, jobs, project context, assets, scripting, smoke behaviour, templates, and machine tuning receive attention. However, there is little or no meaningful automated coverage for:

- Real rendered output.
- Physics correctness.
- Navigation correctness.
- Animation playback and blending.
- Audio lifecycle and mixing.
- Packaging and launch on a clean machine.
- Editor undo/redo behaviour.
- Light and shadow correctness.
- LUT colour grading.
- Post-process effect ordering.
- Visual graph compilation and debugging.
- Repeated play-mode transitions.
- Long-running stability and resource leaks.

## 3.5 System maturity matrix

The following labels describe implementation maturity, not ambition or UI completeness.

| System | Current maturity | Assessment |
|---|---|---|
| Project/editor shell | Mid-to-late alpha | Broadly useful, but highly concentrated in `Editor.cpp`; requires decomposition and workflow hardening. |
| Build and release scripts | Alpha+ | Strong process intent, but not yet reproducible across clean machines or backed by complete runtime evidence. |
| ECS/entity safety | Alpha | Generational handles are a good base; iteration, capacity, queries, and scheduling need work. |
| Scene/prefab serialization | Alpha | Broad coverage, but monolithic, migration-sensitive, and insufficiently fuzzed. |
| Asset database/import | Alpha | Useful GUID/cache foundation; needs cooked formats, dependency tracking, robust reimport, and clean workers. |
| Lua scripting | Alpha | Capable foundation; needs API governance, sandboxing, reflection, diagnostics, and deeper tests. |
| Visual scripting | Prototype | Current JSON event/action execution is a proof of concept, not yet a visual programming language. |
| Renderer architecture | Early alpha | Working renderer and post pass, but monolithic, single-path, and lacking a render graph/resource pipeline. |
| Retro/PSX profile | Alpha vertical slice | Has a recognisable identity; needs data-driven profiles, complete feature semantics, tests, and scalability. |
| Modern materials | Prototype-to-early alpha | Material fields exist, but several maps are not consumed by the shader. |
| Runtime lighting | Prototype-to-early alpha | Light components expose multiple types, while rendering currently resolves a very limited light model. |
| Light baking | Prototype | Current bake is an approximate colour-atlas authoring tool, not geometry-aware lightmapping. |
| Post-processing | Partial alpha | Exposure/gamma/basic grading effects work conceptually; several exposed effects are persisted but not fully rendered. |
| Physics | Prototype | Useful simple AABB integration, not a robust general physics runtime. |
| Navigation | Prototype | Waypoint/BFS movement foundation, not production navmesh/pathing. |
| Animation | Prototype | Foundations exist, but production skeletal import, skinning, blending, and state control require work. |
| Audio | Early alpha | Basic miniaudio integration; needs buses, streaming, spatial policy, and voice management. |
| Runtime UI | Prototype | ImGui-based runtime UI is expedient but couples shipped games to an editor/debug UI toolkit. |
| Streaming | Prototype | Current asynchronous loader behaviour is demonstrative rather than real asynchronous file streaming. |
| Profiling/memory tuning | Prototype-to-alpha | Useful experiments; allocator selection and profiler data are not yet deeply integrated across engine subsystems. |
| Packaging | Alpha | Produces a vertical slice, but player/editor separation, dependency provenance, clean-machine launch, and update policy need hardening. |
| Automated quality | Alpha | Good intent and breadth of scripts; insufficient runtime, visual, stress, fuzz, and clean-machine depth. |

---

## 4. Principal risks to address before feature expansion

## 4.1 Monolithic ownership

Large source files make unrelated systems depend on one another and increase regression risk. The editor, renderer, serializer, startup path, and Lua integration each need explicit module boundaries before major additions.

**Release consequence:** A visually improved editor or richer renderer could become harder to maintain than the current build even if it looks more complete.

## 4.2 Advertised settings without matching runtime behaviour

The engine stores and displays options for features such as different light types, advanced material maps, LUTs, bloom, tone mapping, depth of field, shadows, and light baking. Not all of these are fully reflected in actual rendering.

**Release consequence:** Users cannot distinguish implemented, partial, and placeholder features. This damages trust and makes bugs difficult to classify.

**Rule:** Every exposed property at RC must be one of:

- Fully implemented and tested.
- Explicitly marked experimental.
- Hidden from normal projects.
- Removed until implemented.

## 4.3 Editor and player coupling

The packaged game currently derives from the same broad application path and editor-oriented dependencies. This is acceptable for alpha prototyping, but the RC needs a dedicated player target with no editor panels, asset-authoring tools, or unintended project mutation paths.

## 4.4 Renderer growth without a renderer architecture

Advanced lighting, multiple profiles, LUTs, bloom, shadows, and modern materials should not be added as more flags and embedded shader branches in `Renderer.cpp`. They need a render device, resource system, shader library, pass graph, capability model, and profile assets.

## 4.5 Visual scripting without a language design

A node canvas is not a visual programming language. Building the canvas first would create attractive UI around an unstable runtime representation. The type system, graph schema, compiler/validator, runtime IR, errors, versioning, and Lua/component binding model must be designed first.

## 4.6 False scalability signals

Selecting an allocator or worker count is not sufficient to scale an engine across low-end and high-end PCs. Real scalability must control GPU features, resolution, texture budgets, shadow budgets, visible lights, particle counts, LOD, streaming memory, and frame-time targets.

## 4.7 Prototype subsystems becoming permanent by accident

The basic custom physics, waypoint navigation, simple runtime UI, transform animation, and simulated streaming are good learning systems. They should either be deliberately scoped as the engine’s supported feature set or replaced/integrated with mature libraries before users depend on them.

---

## 5. Release-candidate product contract

A feature is considered RC-supported only when all of the following are true:

1. It has an owned module and public API boundary.
2. It has project/asset schema versioning where persistence is involved.
3. It has validation and useful error messages.
4. It works in both editor play mode and a packaged player when applicable.
5. It has automated tests at the appropriate level.
6. It survives repeated creation, destruction, reload, and project reopen cycles.
7. It is represented honestly in the editor.
8. It has documentation or an example.
9. It has a defined low-end fallback or capability requirement.
10. It is included in release smoke tests.

Anything failing this contract is experimental or post-RC.

---

## 6. Target architecture

## 6.1 Executables and libraries

The target solution should produce at least:

- `MiniEngineEditor.exe` — project browser, asset authoring, scene editing, graph editing, play-in-editor, cooking, and packaging.
- `MiniEnginePlayer.exe` — runtime-only executable for packaged games.
- `MiniAssetWorker.exe` — optional isolated importer/cooker/thumbnail worker so malformed assets cannot easily crash the editor.
- `MiniEngineTests.exe` — unit and integration tests.
- `MiniEngineBenchmark.exe` — repeatable CPU/GPU benchmark scenes and profile validation.

Recommended libraries:

- `MiniCore` — logging, IDs, results, memory utilities, jobs, profiling, file/path services.
- `MiniPlatform` — windowing, timing, input, file dialogs, process/crash/platform behaviour.
- `MiniRuntime` — world, entities, components, scene lifecycle, gameplay systems.
- `MiniRender` — render device, resources, shaders, materials, passes, profiles, lighting, post.
- `MiniAssets` — metadata, importers, cooker, dependency graph, asset registry, virtual paths.
- `MiniScripting` — shared reflected API, Lua runtime, visual graph compiler/VM.
- `MiniEditor` — panels, commands, selection, undo, gizmos, themes, authoring services.
- `MiniTools` — command-line validation, project migration, package inspection, report generation.

## 6.2 Recommended source layout

```text
/Source
  /Core
  /Platform
  /Runtime
    /World
    /ECS
    /Components
    /Physics
    /Animation
    /Navigation
    /Audio
    /UI
  /Render
    /Device
    /Resources
    /Shaders
    /Materials
    /RenderGraph
    /Lighting
    /PostProcess
    /Profiles
  /Assets
    /Registry
    /Importers
    /Cooker
    /Formats
    /DependencyGraph
  /Scripting
    /Reflection
    /Lua
    /VisualGraph
  /Editor
    /Application
    /Panels
    /Commands
    /Selection
    /Gizmos
    /Theme
    /Project
  /Tools
  /Tests
/Assets
/Samples
/ThirdParty
/Docs
```

## 6.3 Architectural rules

- Editor code may depend on runtime code; runtime code must never depend on editor code.
- The player must not link editor panels or authoring-only import logic.
- Persisted assets use stable IDs and versioned schemas, not C++ type names as long-term identity.
- Rendering must consume immutable frame submissions or snapshots rather than reaching into arbitrary editor state.
- Every background task has cancellation and shutdown behaviour.
- Resource ownership is explicit and RAII-based.
- Global singleton access should be replaced by an `EngineContext`, owned services, or narrow dependency injection.
- Engine APIs return typed results/errors for recoverable failures rather than relying on assertions.
- Assertions remain for programmer invariants, not user-project errors.
- No user project path may escape its allowed root through `..`, symlinks, or malformed metadata.
- Editor mutations go through commands so undo, redo, dirty-state tracking, autosave, and scripting hooks remain consistent.

---

## 7. Delivery strategy

This roadmap is ordered by dependency. Several visually exciting phases deliberately occur after architecture work because that is what makes them finishable.

### 7.1 Non-negotiable sequence

1. **Freeze and measure the current alpha.**
2. **Clean the repository and make builds reproducible.**
3. **Separate runtime/editor targets and break up monoliths.**
4. **Harden jobs, resources, errors, ECS iteration, profiling, and persistence.**
5. **Build shared reflection and asset infrastructure.**
6. **Refresh the editor on top of modular panel/command APIs.**
7. **Turn Lua and visual scripting into two front ends over one stable engine API.**
8. **Build the renderer foundation.**
9. **Implement modern and retro profiles through that foundation.**
10. **Implement real lighting and post-processing.**
11. **Harden gameplay/runtime systems and scalability.**
12. **Run external beta and RC stabilisation.**

### 7.2 Effort framing

For one experienced developer, this is plausibly a **12–24 month focused programme**, and longer if advanced skeletal animation, geometry-aware global illumination, a custom physics solver, or several platforms are treated as RC requirements. A small focused team can shorten elapsed time, but architecture, integration, and QA still impose a minimum sequence.

These are effort bands, not promises:

- **S:** Several focused days.
- **M:** Roughly 1–3 weeks.
- **L:** Roughly 3–8 weeks.
- **XL:** Multiple months or a continuing programme.

---

# 8. Phase roadmap

---

## Phase 0 — Baseline freeze and truth pass

**Priority:** P0  
**Effort:** S  
**Goal:** Establish one trusted alpha baseline before changing architecture.

### Work

- Tag the current known-working source as `v0.1.0-alpha-baseline`.
- Record the exact compiler, Windows SDK, vcpkg state, GPU driver, and build commands.
- Run every existing test suite in Debug and Release.
- Launch the editor and packaged sample on the current development PC.
- Capture:
  - Editor startup time.
  - Empty-project startup time.
  - Memory after startup.
  - Memory after opening the showcase.
  - Play-mode enter/exit time.
  - Package build time.
  - Frame times for representative scenes.
  - Shutdown resource counters.
- Create a defect ledger with P0/P1/P2/P3 severity definitions.
- Mark every editor-exposed feature as `Implemented`, `Partial`, `Prototype`, or `Placeholder`.
- Hide or badge features that do not affect runtime output as expected.
- Preserve the current sample package as the visual/reference baseline.

### Exit gate

- A clean baseline tag exists.
- Existing tests have a dated complete report.
- A current package runs on the development machine.
- Every exposed subsystem has an honest status.
- Known crashes, hangs, data-loss cases, and deadlocks are listed.

---

## Phase 1 — Repository, build, and dependency hygiene

**Priority:** P0  
**Effort:** M  
**Goal:** A small source checkout can reproduce editor, player, tests, and packages on a clean machine.

### Work

#### Repository cleanup

- Remove generated `Build`, `x64`, IDE user-state, dependency install trees, temporary packages, logs, caches, and symbols from source control/distribution.
- Add complete `.gitignore` and source-package exclusion rules.
- Store release binaries, symbols, reports, and packages as versioned CI artifacts rather than source files.
- Separate sample source assets from generated/cooked sample outputs.

#### Build system

- Introduce CMake with presets, or an equivalent reproducible meta-build, while preserving Visual Studio as the primary IDE.
- Recommended presets:
  - `windows-msvc-debug`
  - `windows-msvc-release`
  - `windows-clang-asan`
  - `windows-msvc-analysis`
- Move dependencies to a vcpkg manifest with pinned versions/baseline.
- Generate, rather than hand-maintain, Visual Studio solution/project details where practical.
- Upgrade the hardened branch to C++20 after compatibility checks.

#### Compiler quality

- Raise warnings to `/W4`.
- Enable `/permissive-`, conformance mode, and SDL checks.
- Treat warnings as errors in CI for first-party code after the initial warning burn-down.
- Add clang-tidy using a selected, maintainable rule set.
- Add MSVC static analysis and clang-cl AddressSanitizer jobs.
- Keep third-party warnings isolated from first-party warning policy.

#### Dependency provenance

- Generate a third-party notice and software bill of materials.
- Record licences and versions for SDL, OpenGL loader, ImGui, Lua, miniaudio, Assimp, stb, and future libraries.
- Add a dependency update policy rather than updating opportunistically before releases.

### Tests

- Build from a new checkout with no pre-existing `vcpkg_installed` or `x64` directory.
- Build in a path containing spaces.
- Build with a non-administrator account.
- Run Debug and Release tests.
- Verify the source archive remains compact and contains no private machine paths.

### Exit gate

- A clean machine can produce all targets using documented commands.
- No checked-in build products are required.
- First-party code is warning-clean under the chosen baseline.
- Dependency versions and licences are reproducible.

---

## Phase 2 — Runtime/editor separation and monolith decomposition

**Priority:** P0  
**Effort:** L  
**Goal:** Establish boundaries that can safely receive the rest of the roadmap.

### 2.1 Separate applications

- Create dedicated editor and player entry points.
- Move shared startup into `EngineBootstrap` and shared runtime loop services.
- Ensure the player cannot open editor panels, mutate source assets, or use authoring-only paths.
- Give the player a packaged virtual asset root and read-only default behaviour.
- Keep an optional debug overlay, but do not link the entire editor.

### 2.2 Break up `Editor.cpp`

Create panel classes such as:

- `SceneViewportPanel`
- `HierarchyPanel`
- `InspectorPanel`
- `AssetBrowserPanel`
- `ConsolePanel`
- `ProfilerPanel`
- `LightingPanel`
- `RenderProfilePanel`
- `ProjectSettingsPanel`
- `BuildPackagePanel`
- `ScriptEditorPanel`
- `VisualGraphPanel`
- `WelcomeProjectBrowserPanel`

Create services such as:

- `EditorSelectionService`
- `EditorCommandService`
- `EditorUndoService`
- `EditorPlayModeService`
- `EditorAssetService`
- `EditorSceneService`
- `EditorNotificationService`
- `EditorLayoutService`

No panel should directly own engine-wide lifecycle or package logic.

### 2.3 Break up startup and platform behaviour

Split `main.cpp` into:

- Command-line parsing.
- Crash/bootstrap diagnostics.
- Editor application.
- Player application.
- Package self-check.
- Telemetry/consent service.
- Main-loop/frame scheduler.

### 2.4 Break up renderer ownership

Do not yet add major graphics features. First extract:

- GL device/resource wrappers.
- Shader compilation and logs.
- Mesh submission.
- Material binding.
- Framebuffer/render-target management.
- Scene render extraction.
- Post-process pass.
- Debug drawing.

### 2.5 Command-based editor mutation

All normal scene/component/asset mutations should use commands with:

- `Execute()`
- `Undo()`
- Merge/coalesce support for continuous edits.
- Dirty-state integration.
- Selection restoration.
- Human-readable history text.

### Tests

- Editor panels can initialise and close independently.
- Player target links no editor module.
- Create/delete/duplicate/modify commands undo and redo correctly.
- Closing the editor while jobs/imports are running does not hang.
- Repeated editor/player startup and shutdown leaves no reported live GL resources.

### Exit gate

- No single editor or runtime source file remains the central owner of unrelated systems.
- Editor and player are genuinely separate outputs.
- Undoable editor mutation has one consistent path.
- New systems can be integrated without adding to the previous monoliths.

---

## Phase 3 — Core safety, jobs, ECS, memory, and profiling

**Priority:** P0  
**Effort:** L  
**Goal:** Make the engine safe under errors, concurrency, repeated lifecycle operations, and larger scenes.

### 3.1 Error model

- Introduce a typed `Result<T, EngineError>` or equivalent.
- Separate:
  - Programmer invariant failures.
  - User project/data errors.
  - Recoverable runtime errors.
  - Fatal platform/device failures.
- Include error code, message, context, asset/entity ID, source path, and nested cause.
- Display recoverable errors in the editor without terminating the process.

### 3.2 Job system hardening

Immediate correctness work:

- Guarantee job completion accounting through scope guards even if a task throws.
- Prevent waits from deadlocking when a task fails.
- Eliminate shutdown races around queue submission and stop flags.
- Define task exception propagation and reporting.
- Add cancellation tokens.
- Add a worker-assisted wait so waiting threads can execute ready work.
- Add `parallel_for`/range batching rather than one tiny task per component.
- Add priorities for frame-critical, streaming, thumbnail, and background work.
- Add a clean drain/cancel shutdown policy.

Later optimisation, only if measurement justifies it:

- Work stealing.
- Per-worker queues.
- Dependency graph/fences.
- Frame-local task allocation.

### 3.3 ECS evolution

- Remove tiny fixed runtime assumptions such as a 64-entity normal ceiling.
- Make entity capacity dynamic or configure it per world with safe growth.
- Add component views/queries so systems iterate present components rather than scanning all possible IDs.
- Add stable component type IDs independent of compiler RTTI names.
- Add component registration metadata:
  - Display name.
  - Category.
  - Serializable fields.
  - Script exposure.
  - Graph node exposure.
  - Editor factory.
  - Version/migration hook.
- Add hierarchy-safe entity destruction.
- Validate stale handles in every external API path.
- Batch transform propagation and rendering extraction.

An archetype ECS is optional. The RC requires predictable iteration and scalability, not a fashionable rewrite.

### 3.4 Memory integration

- Decide which allocators have real engine value:
  - Frame arena.
  - Render submission arena.
  - Job/task arena.
  - Asset import scratch arena.
  - Pool for stable small objects.
- Integrate those allocators into owned subsystems rather than presenting a global allocator selector that does not control most allocations.
- Keep standard containers and RAII where custom allocation provides no measured advantage.
- Add memory tags and high-water marks.
- Add leak reporting grouped by subsystem.

### 3.5 Real profiler

Add CPU profiling zones with:

- Frame timeline.
- Main/render/job threads.
- Hierarchical scopes.
- Min/average/max and percentile frame timing.
- Counters for entities, draws, triangles, visible lights, jobs, asset bytes, audio voices, and streaming requests.
- Chrome Trace Event export or an equivalent open trace format.

Add GPU timing after the render-device phase.

### Tests

- Throwing jobs always complete their counters and surface an error.
- Submit/shutdown races are stress-tested.
- Create/destroy millions of entity handles over a stress run without stale-handle reuse errors.
- Worlds with at least 10,000 lightweight entities do not scan unused entity slots.
- Allocator alignment and exhaustion behaviour are tested.
- 100 play-mode enter/exit cycles leave stable memory and thread counts.

### Exit gate

- No known job deadlock or shutdown race.
- ECS iteration cost follows actual component population.
- Core errors have structured context.
- Profiler data can explain a slow frame.
- Custom allocators are either truly integrated or removed from user-facing machine tuning.

---

## Phase 4 — Reflection, serialization, project migration, and asset cooking

**Priority:** P0  
**Effort:** L–XL  
**Goal:** Create one stable data model used by the editor, persistence, Lua, visual scripting, and tools.

### 4.1 Shared reflection/registration

Implement an explicit registration layer. It does not need unrestricted C++ reflection. Each exposed type/field should describe:

- Stable type GUID.
- Display name and category.
- Field name and stable field ID.
- Data type.
- Default value.
- Range/step/units.
- Serialization policy.
- Editor widget policy.
- Lua getter/setter or function binding.
- Visual graph pin/node eligibility.
- Version introduced/deprecated.

This metadata should replace repeated hand-maintained knowledge across serializers, inspector code, Lua bindings, and future graph nodes.

### 4.2 Serializer decomposition

- Move component serialization into registered component serializers.
- Make scene/prefab files include explicit format and component versions.
- Preserve unknown fields/components when possible, or report them clearly.
- Introduce migration functions that transform version N to N+1.
- Add deterministic ordering for diffable text assets.
- Use atomic save: write temporary, flush, validate, then rename.
- Keep timestamped recovery backups with a bounded retention policy.
- Separate human-readable authoring formats from cooked runtime formats.

### 4.3 Asset registry and dependency graph

- Give every source and generated asset a stable GUID.
- Record importer version, source hash, settings hash, dependencies, and outputs.
- Build an actual dependency graph:
  - Material -> textures/shaders.
  - Prefab -> meshes/materials/scripts.
  - Scene -> prefabs/assets.
  - Visual graph -> functions/assets/components.
- Reimport dependants only when relevant inputs change.
- Detect missing, duplicate, and cyclic dependencies.
- Support asset move/rename without breaking GUID references.

### 4.4 Cooked assets

Define versioned binary or compact runtime formats for:

- Meshes.
- Textures.
- Materials.
- Audio.
- Shader variants.
- Scenes/prefabs.
- Lua bytecode where appropriate and legally/technically safe.
- Visual graph IR/bytecode.
- Navigation data.
- Lightmaps and probes.

Cooked data should be platform/profile-specific where necessary and must not require Assimp or authoring import code in the player.

### 4.5 Isolated asset worker

- Run complex imports and thumbnails through `MiniAssetWorker`.
- Use structured IPC and progress reporting.
- Support cancellation and timeouts.
- Quarantine malformed assets and return an error rather than crashing the editor.
- Cache successful results by full input/settings/importer hash.

### Tests

- Round-trip every component and asset type.
- Golden migration tests for every supported historical schema.
- Fuzz scene, prefab, metadata, and graph parsers.
- Simulate interrupted saves and verify recovery.
- Rename/move assets and ensure references survive.
- Delete dependencies and verify useful diagnostics.
- Cook twice with identical input and compare hashes.

### Exit gate

- Scene/prefab serializers are no longer monolithic switchboards.
- A supported beta project can be migrated automatically and backed up.
- The player loads cooked assets without editor import dependencies.
- Reimport is deterministic, incremental, and recoverable.

---

## Phase 5 — Editor design refresh and workflow pass

**Priority:** P1  
**Effort:** L  
**Goal:** Replace the generic/default ImGui feeling with a coherent MiniEngine editor without sacrificing performance or stability.

The design refresh should remain ImGui-based for RC unless there is a proven reason to replace it. A carefully designed ImGui editor can look distinctive and professional. Replacing the toolkit would consume time better spent on engine quality.

### 5.1 Design system

Create:

- `EditorTheme` with named colours and semantic roles rather than scattered RGB values.
- Typography scale for title, section, body, code, muted, warning, and status text.
- Spacing and sizing tokens.
- Standard rounded panel/card treatment.
- Icon atlas and icon-button rules.
- Standard focus, hover, active, selected, disabled, warning, and error states.
- DPI-aware sizing and font scaling.
- High-contrast and reduced-animation accessibility options.

Suggested visual identity:

- Dark neutral workspace rather than default charcoal ImGui.
- One restrained accent colour.
- Strong but quiet panel headers.
- Compact professional density, with optional comfortable density.
- Clear hierarchy between editor chrome and scene content.
- Status colours used consistently, not decoratively.

### 5.2 Core layout

- Top application bar: project, active scene, build configuration, profile, save state.
- Scene toolbar: select/move/rotate/scale, local/world, pivot, snap, play/pause/step.
- Left: hierarchy or project browser.
- Centre: viewport/graph/document tabs.
- Right: inspector and contextual tools.
- Bottom: assets, console, profiler, build output, animation, graph diagnostics.
- Bottom status bar: import state, background jobs, autosave, renderer/device, frame timing, Git/project state if available.

### 5.3 Workflow improvements

#### Hierarchy

- Search and filters.
- Multi-select.
- Drag reparenting with cycle prevention.
- Visibility and lock toggles.
- Prefab/source indicators.
- Component or tag filters.
- Context menus and keyboard operations.

#### Inspector

- Consistent collapsible component cards.
- Reset-to-default and per-field revert.
- Copy/paste component.
- Add-component search with categories.
- Inline validation badges and repair actions.
- Units and useful drag speeds.
- Multi-object editing for compatible fields.

#### Asset browser

- Grid and list views.
- Type/status filters.
- Real thumbnails.
- Import progress and error badges.
- Drag/drop into scene and fields.
- Rename/move/duplicate through the asset service.
- Dependency and reference viewer.
- Reimport and reveal-in-explorer actions.

#### Viewport

- Consistent gizmos and snapping.
- Selection outline.
- Grid and origin controls.
- Camera speed modes.
- Render debug views.
- Profile and quality dropdowns.
- Safe-frame and game-view overlays.

#### Discoverability

- Command palette.
- Searchable settings.
- Keyboard shortcut editor.
- Contextual help links.
- First-project checklist.
- Empty-state guidance instead of blank panels.

### 5.4 Layout resilience

- Built-in layout presets:
  - General.
  - Scripting.
  - Visual Graph.
  - Lighting.
  - VFX.
  - UI.
  - Profiling.
- Recover from invalid/off-screen layouts.
- Persist layouts per project and allow reset.
- Never let a required button become unreachable; use scrolling and minimum-size rules.

### Tests

- Automated widget/panel smoke tests where practical.
- Golden screenshots at common DPI scales.
- Manual tests at 1280x720, 1920x1080, 2560x1440, and high-DPI scaling.
- Keyboard-only traversal of primary workflows.
- Create/open/save/build flows with default and reset layouts.

### Exit gate

- No default ImGui styling remains in the normal editor experience.
- The editor has a recognisable MiniEngine identity.
- Layouts are DPI-safe and recoverable.
- Design work has not bypassed commands, validation, or module boundaries.

---

## Phase 6 — Lua 2.0 and shared scripting API

**Priority:** P1  
**Effort:** L  
**Goal:** Make Lua dependable enough for complete game logic and use the same reflected API later exposed to visual scripting.

### Work

- Replace hand-duplicated binding knowledge with the shared registration metadata.
- Define a documented lifecycle:
  - `OnCreate`
  - `OnEnable`
  - `OnStart`
  - `OnUpdate`
  - `OnFixedUpdate`
  - `OnDisable`
  - `OnDestroy`
  - collision/trigger/input/event callbacks.
- Define ordering and whether scripts may add/remove components during callbacks.
- Queue unsafe structural changes until a safe point.
- Give each script instance clear entity/world ownership.
- Cache loaded chunks/modules; do not reparse unchanged files unnecessarily.
- Make hot reload preserve explicitly serializable state or restart predictably.
- Produce stack traces with script asset, line, entity, callback, and nested error.
- Add an editor debugger foundation:
  - Pause on error.
  - Call stack.
  - Locals/watch view.
  - Breakpoints as a beta feature if stable.
- Generate Lua API documentation and language-server stubs from reflection metadata.
- Add API versions and deprecation messages.
- Sandbox project scripts by default:
  - Restrict arbitrary file/process access.
  - Offer explicit trusted-project capability elevation.
  - Apply instruction/time budgets to editor previews and tools.
- Define package behaviour for source vs compiled Lua and debug symbols.

### Lua/visual interoperability

- Lua functions explicitly marked `GraphCallable` can become graph nodes.
- Visual graph events can publish to Lua and vice versa.
- Shared value types and entity/asset references must have identical semantics.
- Avoid permitting arbitrary native invocation from project data.

### Tests

- Lifecycle ordering.
- Entity destruction during callbacks.
- Reload success and failure.
- Script exceptions in every callback.
- Sandbox escape attempts.
- API parity between reflected metadata and available bindings.
- Packaged-player execution without editor-only functions.
- Long-running script allocation and GC behaviour.

### Exit gate

- A representative gameplay sample can be implemented entirely in Lua.
- Script errors never corrupt the editor world or hang the frame.
- Lua API docs/stubs match the running build.
- Unsafe host access is controlled and explicit.

---

## Phase 7 — Real visual programming language

**Priority:** P1  
**Effort:** XL  
**Goal:** Replace the small sequential JSON action proof of concept with a typed, versioned, debuggable visual language suitable for real gameplay.

## 7.1 Language design before canvas design

Create a written specification covering:

- Graph kinds:
  - Entity behaviour graph.
  - Reusable function graph.
  - Optional scene/system graph later.
- Value types:
  - `Bool`
  - `Int`
  - `Float`
  - `String`
  - `Vec2`
  - `Vec3`
  - `Color`
  - `EntityRef`
  - `AssetRef<T>`
  - Enums.
- Execution pins versus data pins.
- Pure versus impure nodes.
- Variables, defaults, locals, exposed properties, and persistence.
- Events, functions, return values, branches, loops, sequences, delays/timers, and event dispatch.
- Conversion rules and prohibited implicit conversions.
- Lifetime rules for entity and asset references.
- Determinism and update/fixed-update semantics.
- Error and warning model.
- Recursion policy and execution budget.

Arrays, maps, coroutines, inheritance, macros, and generics can be post-RC unless required by a representative game.

## 7.2 Versioned graph asset schema

A graph asset should include:

- Format version and graph GUID.
- Node GUIDs and stable node type IDs.
- Pin GUIDs/type IDs/defaults.
- Links.
- Variables and exposed parameters.
- Functions and event entries.
- Comments/groups.
- Editor-only position, size, colour, and collapsed state.
- Compile settings.
- Dependency list.

Runtime execution must not depend on editor positions or JSON traversal.

## 7.3 Compiler and intermediate representation

Implement a compile pipeline:

1. Parse authoring graph.
2. Resolve node types through the shared registry.
3. Validate links and types.
4. Detect missing nodes, invalid cycles, unreachable execution, unset required inputs, and forbidden runtime/editor calls.
5. Perform simple constant folding and dead-node elimination.
6. Produce compact, versioned IR/bytecode.
7. Store source-map information for diagnostics and debugging.
8. Cache by graph/dependency/compiler version hash.

Do not load and parse the source JSON every time an event fires.

## 7.4 Runtime VM

The VM needs:

- Per-instance state.
- Stack/locals or register storage.
- Event queue.
- Timer/delay continuations.
- Instruction budget and runaway-loop detection.
- Safe entity/asset reference validation.
- Structured runtime errors linked to source nodes.
- Deterministic reset/destruction.
- Debug instrumentation that can be stripped or reduced in Release packages.

## 7.5 Node library for RC

Minimum useful set:

### Events

- Create/start/update/fixed update/destroy.
- Input action pressed/released/axis.
- Collision/trigger.
- Timer.
- Custom event.

### Flow

- Branch.
- Sequence.
- For range.
- While with compile/runtime safeguards.
- Delay.
- Gate/do once.
- Select/switch.

### Data and math

- Literals and variables.
- Arithmetic/comparison/boolean operations.
- Vector operations.
- String formatting.
- Random with explicit seed/context.

### World/entity

- Self/entity references.
- Get/set transform.
- Create/destroy entity.
- Add/remove/query component through approved APIs.
- Find by tag/name with clear cost warnings.

### Gameplay systems

- Physics query/impulse/velocity.
- Audio play/stop/parameter.
- Particle control.
- Scene load.
- UI property/event.
- Animation parameter/trigger.
- Navigation destination.

### Integration

- Publish/subscribe event.
- Call approved Lua function.
- Log/warning/error.

## 7.6 Graph editor

After the compiler and schema are stable, implement:

- Infinite pan/zoom canvas.
- Pin-compatible wire creation.
- Searchable node palette.
- Context-sensitive suggestions from dragged pins.
- Copy/paste/duplicate/delete.
- Comments/groups/alignment.
- Reroute nodes.
- Undo/redo through editor commands.
- Compile status and diagnostics list.
- Double-click navigation from errors.
- Breakpoints.
- Active-node highlighting.
- Pin/variable watches.
- Step into/over/out if the VM design supports it cleanly.
- Graph diff/migration reporting.

## 7.7 Acceptance game

Build and package a small game using visual scripting only. It should include:

- Player input and movement.
- Collision/trigger logic.
- UI score/health.
- Audio.
- Scene transition.
- Spawn/despawn.
- A reusable graph function.
- At least one Lua interoperability call.
- Save/reopen and package behaviour.

### Tests

- Every node has compiler and runtime tests.
- Invalid links/types/cycles produce stable diagnostics.
- Old graph versions migrate through golden fixtures.
- Execution is deterministic under fixed inputs.
- Runaway loops are stopped safely.
- Breakpoint/source mapping remains correct after graph edits.
- Cooked graph runs without authoring JSON.

### Exit gate

- Visual scripting is a language, not a list of sequential actions.
- It can implement the acceptance game without native C++ changes.
- Graph errors identify the relevant node and cause.
- Saved graphs migrate across the supported beta range.

---

## Phase 8 — Renderer foundation and capability model

**Priority:** P0 for graphics expansion  
**Effort:** XL  
**Goal:** Create the architecture required for modern, retro, lighting, post-processing, and scalability features.

### 8.1 Render device

Create a backend-facing API even if OpenGL is the only RC backend:

- Buffers.
- Textures and samplers.
- Shaders/programs.
- Pipeline state.
- Framebuffers/render targets.
- Queries/timers.
- Resource creation/destruction.
- Debug labels and markers.
- Device capability report.

Use typed/generational resource handles or ownership wrappers. Do not expose raw GL names broadly.

### 8.2 Shader system

- Move shaders out of large embedded strings.
- Add include/preprocessor support.
- Add clear variant keys.
- Cache compiled programs.
- Validate uniforms/resources against reflected expectations.
- Support editor hot reload with fallback to the last valid shader.
- Package only needed variants.
- Produce readable compile diagnostics with file/line mapping.

### 8.3 Render extraction and submission

- Extract renderable scene data into a frame snapshot.
- Do not let render passes repeatedly scan every possible entity ID.
- Cull using real bounds and camera frusta.
- Sort opaque draws by pipeline/material/mesh.
- Sort transparent draws appropriately.
- Batch or instance compatible draws.
- Track visible objects, draw calls, state changes, triangles, and upload bytes.

### 8.4 Render graph/pass system

Implement a modest render graph rather than a complex research framework. It should:

- Declare pass inputs/outputs.
- Allocate/reuse transient render targets.
- Validate dependencies and formats.
- Resize safely.
- Support conditional passes.
- Display the active pass graph in the profiler/debug UI.

Initial passes:

- Shadow.
- Opaque.
- Transparent.
- Debug/selection.
- Post-process chain.
- UI/composite.

### 8.5 Linear HDR workflow

- Render modern scenes to a linear HDR target.
- Mark texture colour spaces correctly.
- Apply lighting in linear space.
- Apply tone mapping and colour grading before final sRGB output.
- Guarantee gamma conversion happens once.
- Keep a low-cost LDR route available for the most limited retro/low-spec profile if useful.

### 8.6 Capability tiers

At startup, capture:

- OpenGL version/extensions.
- Maximum texture size.
- Uniform/storage limits.
- MRT support.
- Float render-target support.
- Timer queries.
- Compute support if an enhanced path uses it.
- Estimated VRAM where reliably available.

Define:

- `BaselineGL33`
- `EnhancedGL43Plus` or a capability-derived equivalent.

Profiles request features; the capability resolver selects an implementation or documented fallback.

### 8.7 GPU debugging and validation

- Enable debug output in developer builds.
- Label all resources/passes.
- Surface GL errors with pass/resource context.
- Add GPU timing per pass.
- Add capture-friendly frame markers.

### Tests

- Shader compile matrix across profiles and capabilities.
- Render-target resize/minimise/restore stress.
- Resource create/destroy stress and live-count validation.
- Golden images for known scenes.
- Culling, sort, batching, and transparent-order tests.
- Fallback tests that simulate missing capabilities.

### Exit gate

- New effects are added as passes/resources, not hard-coded into one renderer function.
- Shader errors are actionable and non-destructive in the editor.
- The same profile asset resolves predictably on low and high capability tiers.
- GPU frame cost is visible by pass.

---

## Phase 9 — Modern render profile

**Priority:** P1  
**Effort:** L  
**Goal:** Deliver a credible, scalable modern profile rather than a collection of stored material fields.

### 9.1 Material model

Recommended RC model: metallic/roughness PBR with a bounded forward renderer.

Consume at minimum:

- Base colour/albedo.
- Normal.
- Metallic.
- Roughness.
- Ambient occlusion.
- Emissive.
- Opacity/cutout.
- Tiling/offset.
- Double-sided policy.

Height/parallax mapping should be implemented and tested or deferred/hidden.

### 9.2 Environment

- Skybox/environment cubemap.
- Ambient/environment contribution.
- Reflection probe foundation or a single global environment for RC.
- Configurable fog.

### 9.3 Render queues and transparency

- Opaque.
- Alpha-tested.
- Transparent.
- Overlay.
- Deterministic sort and state handling.
- Document known limitations of blended transparency.

### 9.4 Profile asset

A `RenderProfile` asset should declare:

- Pipeline family.
- Material/shading model.
- Internal resolution policy.
- Light limits.
- Shadow policy.
- Post-process chain.
- Texture filtering/mipmap policy.
- Colour/output policy.
- Fog.
- Debug and authoring overrides.

It must be versioned, editable, copyable, and validated.

### 9.5 Modern presets

Ship a restrained set:

- `Modern Low`
- `Modern Balanced`
- `Modern High`
- `Modern Ultra`

These are profile presets layered with quality budgets, not unrelated code paths.

### Tests and exit gate

- Every visible material field affects output or is hidden.
- Multiple material maps work in editor and package.
- Profile transitions/reloads do not leak resources.
- Golden scenes validate neutral materials, metals, roughness range, normals, emission, cutouts, and transparency.
- The low preset stays within its frame budget on the reference low-end PC.

---

## Phase 10 — Retro render-profile family

**Priority:** P1  
**Effort:** M–L  
**Goal:** Turn the existing PSX-style work into a first-class, data-driven strength of MiniEngine.

### 10.1 Separate profile from quality

Do not use one “retro mode” boolean. A retro render profile describes art/render behaviour. A quality preset describes hardware budget. A retro game may still run at high quality, and a modern game may require a low quality tier.

### 10.2 PSX profile semantics

Implement and define each option precisely:

- Internal low resolution.
- Integer or nearest-neighbour upscale.
- Nearest texture filtering.
- Mipmap policy.
- Texture resolution limits/import warnings.
- Vertex snapping/wobble.
- Perspective-correct interpolation toggle or a deliberate affine-warp simulation.
- Colour quantisation.
- Ordered dithering with selectable matrix.
- Distance/colour fog.
- Optional flat/unlit/vertex-lit shading.
- Shadow style policy.
- Optional polygon jitter/culling quirks only where controllable and useful.

The current `affineTextureWarping`-style setting must either have a genuine implementation or be removed/marked experimental.

### 10.3 Presets

Recommended shipped presets:

- `PSX Authentic` — stronger wobble, low resolution, strict texture/filtering limits, quantisation, dithering.
- `PSX Clean` — retro colour/resolution identity with reduced instability for readability.
- `Low-Poly Unlit` — crisp low-spec style for very weak GPUs.
- `Pixel 3D` — low internal resolution with modern stable geometry.
- `Early-3D Smooth` — vertex-lit/fogged aesthetic with somewhat cleaner sampling.

Names inspired by historic eras can be used descriptively, but avoid implying exact hardware emulation unless it is actually accurate.

### 10.4 Authoring support

- Profile preview dropdown in viewport.
- Texture/import warnings when assets exceed intended retro budgets.
- Material compatibility inspector.
- Overdraw, vertex-density, texture-resolution, and colour-band debug views.
- Camera pixel-perfect/integer scaling helpers.

### Tests

- Golden screenshots for every preset.
- Stable output across supported GPUs within tolerance.
- Resize/aspect ratio/integer scaling tests.
- Profile package/reopen tests.
- Verify editor UI remains full-resolution and unaffected by scene profile effects.

### Exit gate

- Retro profiles are deterministic assets, not scattered booleans.
- Each preset has documented visual semantics and performance cost.
- The existing retro vertical slice can be reproduced from a profile asset alone.

---

## Phase 11 — Runtime lighting, shadows, and real baking

**Priority:** P1  
**Effort:** XL  
**Goal:** Make the exposed light model real, scalable, and testable.

## 11.1 Realtime lights

Implement actual transform-aware behaviour for:

- Directional lights.
- Point lights.
- Spot lights.
- Ambient/environment light.

Area lights may use an approximation or remain experimental for RC.

Each supported light type must use:

- Position/direction from transform.
- Colour and intensity with documented units or consistent engine units.
- Range and attenuation where applicable.
- Spot inner/outer angles.
- Layer/mask policy if included.
- Enabled/static/mixed/realtime mode.

### 11.2 Light selection and culling

Baseline path:

- One main directional light.
- A quality-tier-limited list of nearby point/spot lights per object or scene tile.
- Frustum/range culling.
- Stable importance scoring.

Enhanced path, only if needed:

- Forward+ or clustered light lists using compute/SSBO capabilities.

Do not require the enhanced path for low-end machines.

### 11.3 Shadows

Recommended RC minimum:

- Directional shadow map.
- Configurable one-to-three cascades by quality tier.
- Spot-light shadows.
- Point-light shadows optional at high/ultra only.
- Shadow atlas.
- Bias and normal bias.
- PCF filtering tiers.
- Static shadow cache where beneficial.
- Per-light shadow resolution/budget validation.

Editor tools:

- Cascade view.
- Shadow atlas view.
- Light frustum/range visualisation.
- Bias preview.
- Cost warnings.

### 11.4 Replace approximate light baking

The present colour-tile bake is a valuable deterministic prototype but should not be marketed as production lightmapping.

A real RC bake path should include:

1. Static geometry collection.
2. UV2 validation and, preferably, generation using a mature atlas library such as xatlas.
3. Geometry-aware ray tests using a mature CPU tracing library or a carefully bounded internal implementation.
4. Direct baked lighting.
5. Ambient occlusion.
6. Texel dilation/padding.
7. Atlas packing.
8. Denoising/filtering.
9. Input hashing and incremental cache.
10. Progress, cancellation, and error recovery.
11. Runtime lightmap sampling and correct texture colour space.

Indirect multi-bounce GI is optional for the first RC. A robust direct-light plus AO baker is more valuable than an unreliable “full GI” label.

### 11.5 Mixed lighting

For RC, keep mixed lighting simple:

- Static objects can receive lightmaps.
- Dynamic objects receive realtime lights plus ambient/probe approximation.
- Static lights can be baked and optionally retain realtime shadowing only if clearly defined.

Light probes can start as a simple grid/interpolated ambient solution. Complex probe volumes can follow later.

### Tests

- Golden images for every light type.
- Attenuation/angle/range unit tests.
- Shadow acne/peter-panning reference scenes.
- Light limit/fallback tests on each quality tier.
- Deterministic bake hashes.
- Bake cancellation and interrupted-cache recovery.
- UV overlap/invalid mesh diagnostics.
- Packaged lightmap loading.

### Exit gate

- Supported light types visibly and correctly affect rendering.
- Shadow cost scales by preset and never silently exceeds device capability.
- The bake is geometry-aware, cacheable, cancellable, and consumed by runtime materials.
- Placeholder light modes are hidden or marked experimental.

---

## Phase 12 — Post-processing, tone mapping, and LUT workflow

**Priority:** P1  
**Effort:** L  
**Goal:** Turn post-process settings into a real, ordered, scalable pipeline.

### 12.1 Core chain

Recommended order:

1. HDR scene colour.
2. Optional SSAO contribution at the appropriate stage.
3. Bloom extraction and reconstruction.
4. Exposure.
5. Tone mapping.
6. LUT/colour grading.
7. Vignette/chromatic effects.
8. Anti-aliasing where applicable.
9. Final sRGB conversion.
10. UI/composite depending on whether UI should be graded.

The order must be explicit and testable rather than incidental shader code.

### 12.2 Tone mapping

Implement and document:

- ACES-style filmic.
- Reinhard.
- Simple linear/clamp for debugging/retro.

Any other named curve should be mathematically defined. The editor should preview exposure and show clipping warnings/histogram later if useful.

### 12.3 Bloom

- Threshold and soft knee.
- Downsample chain.
- Separable or efficient blur.
- Upsample/combine.
- Resolution tiers and pass skipping on low presets.
- HDR-safe behaviour.

### 12.4 LUT colour grading

Support a clear authoring path:

- Import `.cube` LUT files.
- Validate size/domain and unsupported syntax.
- Convert to a 3D texture or proven strip representation.
- Preview LUT thumbnails.
- Blend LUT intensity.
- Support a neutral identity LUT.
- Document the expected input/output colour space.
- Package cooked LUT data.
- Add a per-volume or profile-level LUT reference.

### 12.5 Volumes and blending

Post-process volumes need:

- Global or bounded mode.
- Priority.
- Blend radius/weight.
- Per-property override flags.
- Deterministic camera resolution.
- Debug display of active contributors.

### 12.6 Optional RC effects

- FXAA: recommended baseline.
- SSAO: useful if stable and scalable.
- Depth of field: optional high-tier feature.
- TAA and motion blur: defer unless motion vectors and ghosting controls are mature.

Do not expose an effect in the normal inspector merely because its fields serialize.

### Tests

- Identity path equals ungraded output within tolerance.
- LUT neutral and known transform fixtures.
- No double gamma.
- Bloom resize and very bright values.
- Volume priority/blending.
- Effect enable/disable does not leak targets.
- Golden images for each tone mapper and quality tier.

### Exit gate

- Every visible post-process control has a tested render implementation.
- LUTs import, preview, cook, package, and blend correctly.
- Low-end profiles skip expensive passes cleanly.

---

## Phase 13 — Runtime gameplay-system hardening

**Priority:** P1  
**Effort:** XL  
**Goal:** Ensure the engine can support a complete representative game without relying on placeholder subsystems.

## 13.1 Physics

A production collision solver is a major undertaking. The recommended route is to integrate a mature, permissively licensed library such as Jolt Physics, while preserving MiniEngine components and APIs.

RC scope:

- Fixed timestep with interpolation.
- Static/dynamic/kinematic bodies.
- Box, sphere, and capsule shapes.
- Collision layers/masks.
- Triggers.
- Raycast/sweep/overlap queries.
- Contact/trigger events.
- Velocity, force, impulse.
- Character controller.
- Debug draw.
- Safe world teardown and scene reload.

The current simple AABB system can remain as an educational/minimal backend only if clearly separated.

## 13.2 Animation

RC scope for a credible 3D engine:

- Skeletal mesh import.
- Bone weights and GPU skinning.
- Animation clip import.
- Clip playback, looping, speed, and events.
- Crossfade/blend.
- Simple state machine with parameters/transitions.
- Root-motion policy.
- Lua and graph controls.
- Preview and timeline tooling.

Blend trees, IK, retargeting, layered masks, and animation compression can be post-RC unless required by the acceptance game.

## 13.3 Navigation

Recommended route: Recast/Detour or another mature navmesh implementation.

RC scope:

- Navmesh build from marked geometry.
- Agent radius/height/slope/step settings.
- Path query and smoothing.
- Dynamic destination and repath.
- Off-mesh links if needed.
- Debug visualisation.
- Asynchronous bake with cancellation.

Keep waypoint graphs as a lightweight alternative, not the only advertised navigation system.

## 13.4 Audio

Build on miniaudio:

- Master/music/SFX/UI/voice buses.
- Volume, mute, pause, and ducking.
- Streaming for music/long audio.
- Spatial attenuation and listener policy.
- Voice limits and stealing priority.
- Looping and one-shots.
- Load/decode error handling.
- Device loss/recovery.
- Runtime and profiler counters.
- Lua/graph events and parameters.

## 13.5 Runtime UI

Create a retained runtime UI/canvas layer independent of editor ImGui:

- Canvas and anchors.
- Horizontal/vertical layout.
- Text.
- Image.
- Button/toggle/slider/basic input.
- Scaling/reference resolution.
- Keyboard/gamepad focus.
- Pointer input.
- Visibility/interactable states.
- Lua/visual events.
- Batched renderer.

An ImGui debug overlay can remain available in development builds.

## 13.6 Real streaming

Replace simulated random-delay loading with:

- Real file I/O worker(s).
- Asset state machine: unloaded/queued/loading/ready/failed/unloading.
- Main-thread/GPU upload completion queue.
- Cancellation and priority.
- Reference counting or ownership policy.
- Memory budget and eviction.
- Chunk/subscene loading.
- Progress and error reporting.
- Package-aware virtual paths.

## 13.7 Scene hierarchy and lifecycle

- Parent/child transforms with cycle prevention.
- Activation propagation.
- Deterministic create/start/destroy order.
- Persistent entities across scene transitions if supported.
- Asynchronous scene load with staged activation.
- Safe cancellation and rollback on failure.

### Acceptance sample

Create a representative game slice with:

- One player character.
- Physics and triggers.
- Skeletal animation.
- Navmesh-driven enemy.
- Audio buses and music streaming.
- Runtime HUD/menu.
- Two asynchronously loaded scenes or chunks.
- Lua and visual graph behaviours.
- Modern and retro render variants.

### Exit gate

- The acceptance slice can be edited, played, saved, reopened, and packaged.
- None of its core gameplay depends on editor-only ImGui or simulated loaders.
- Runtime systems survive repeated world teardown and reload.

---

## Phase 14 — Hardware scalability and performance profiles

**Priority:** P0 for RC promise  
**Effort:** L  
**Goal:** Make “potato to workstation” a measurable capability rather than a slogan.

## 14.1 Three independent concepts

Keep these separate:

1. **Render profile** — visual model, such as Modern or PSX.
2. **Quality preset** — budgets and effect quality, such as Low or Ultra.
3. **Hardware capability tier** — what the device can actually execute.

A resolver combines all three and records every fallback.

## 14.2 Hardware probe

Collect, with privacy-respecting local use:

- Logical/physical CPU cores where available.
- System RAM.
- GPU renderer/vendor.
- Graphics capabilities.
- Estimated VRAM when reliable.
- Display resolution/refresh.
- Storage throughput benchmark only as an optional setup test.

Never infer quality from CPU thread count alone.

## 14.3 Quality presets

Recommended starting values must be tuned against real benchmark machines.

### Potato

- Baseline GL path.
- 1280x720 target or lower internal resolution.
- Optional 30 FPS target.
- One shadowed directional light.
- Very limited local lights.
- Low shadow resolution/cascade count.
- No SSAO/DoF; bloom off or low.
- FXAA or no AA.
- Low texture and streaming budgets.
- Aggressive LOD/culling.
- Reduced particles/audio voices.

### Low

- 720p/900p or dynamic resolution.
- Limited shadows/local lights.
- Low bloom.
- Moderate texture budget.

### Balanced

- 1080p/60 target on reference mid-range hardware.
- Normal material/lighting features.
- Moderate shadows, bloom, and particles.

### High

- Higher shadow/light/texture/LOD budgets.
- Optional SSAO and higher post quality.

### Ultra

- Workstation/high-end budgets.
- Highest shadow maps, visible lights, particles, texture residency, and optional expensive effects.
- Never required for correct visuals or gameplay.

## 14.4 Dynamic systems

- Dynamic resolution with hysteresis and min/max scale.
- Frame-time target and rolling average.
- LOD groups with screen-size thresholds.
- Frustum and distance culling.
- Optional occlusion culling after correctness is proven.
- Instancing and material batching.
- Texture/mesh streaming budgets.
- Shadow atlas budgeting.
- Visible-light limits.
- Particle simulation/render budgets.
- Audio voice budgets.
- Background job budgets so import/streaming does not starve frames.

## 14.5 Benchmark suite

Create repeatable scenes:

- Draw-call/material stress.
- High entity/transform count.
- Lighting/shadow stress.
- Particle/transparent stress.
- Streaming traversal.
- Physics bodies.
- Script/graph update load.
- Combined representative scene.

Record median and 1% low frame times, memory, VRAM estimate, load time, and hitch duration.

### Reference hardware classes

At least:

- Low-end integrated or old discrete GPU PC.
- Mainstream gaming PC.
- High-end workstation/gaming PC.

The developer’s high-end machines are valuable for upper bounds but cannot represent the low preset.

### Exit gate

- Auto-detection chooses a safe preset and explains overrides/fallbacks.
- Every preset has measured CPU/GPU/memory budgets.
- Gameplay remains correct when all optional graphics features are disabled.
- Benchmark results are stored and compared in release CI/manual gates.

---

## Phase 15 — Packaging, installer, updates, and project safety

**Priority:** P0  
**Effort:** L  
**Goal:** Produce a professional standalone player and safe editor distribution.

### 15.1 Packaging pipeline

- Cook only referenced assets plus explicitly included loose assets.
- Detect missing dependencies before package creation.
- Produce a package manifest with hashes, versions, profile, platform, and build ID.
- Strip editor-only data, source importers, debug UI, unused shader variants, and development scripts as configured.
- Copy dependencies from known build artifacts, not arbitrary developer-machine paths.
- Support Development and Shipping packages.
- Generate symbols separately and archive them by build ID.

### 15.2 Runtime package

- Dedicated `MiniEnginePlayer.exe` or renamed game executable built from the player target.
- No source project mutation.
- No editor panels/importers.
- Relative/virtual paths only.
- Useful missing/corrupt package diagnostics.
- Crash report includes build ID, profile, scene, and recent logs.

### 15.3 Editor installer

- Install per-user by default unless administration is required.
- Include repair and uninstall.
- Preserve user projects and explicitly state what is removed.
- Register project file association optionally.
- Install runtime prerequisites or use an approved deployment strategy.
- Verify install on a clean Windows VM.

### 15.4 Updates

For RC, use a simple dependable model:

- Signed version manifest.
- Download full installer or delta only after full update reliability exists.
- Verify hash/signature.
- Close running processes safely.
- Preserve settings/projects.
- Roll back if installation fails.
- Allow users to remain on a known version.

### 15.5 Project trust and security

Treat downloaded projects as untrusted:

- Canonicalise and confine all paths.
- Block traversal and unexpected symlink escapes.
- Do not execute arbitrary shell commands from project metadata.
- Restrict Lua file/process/network access by default.
- Prompt before enabling trusted/native extensions.
- Validate imported/cooked lengths and counts before allocation.
- Bound decompression and parsing work.
- Never put secrets or personal paths into packages/reports.

### Tests

- Package from a path with spaces and non-ASCII project names.
- Launch package outside the source tree.
- Launch on a clean VM without Visual Studio/vcpkg.
- Corrupt/missing file tests.
- Install/update/rollback/uninstall tests.
- Ensure user projects survive uninstall/update.
- Validate package hash manifest.

### Exit gate

- A clean-machine package launches without development tools.
- Editor and player installations are reproducible and removable.
- Updates cannot silently destroy projects or leave half-installed state.
- Package composition is auditable from a manifest.

---

## Phase 16 — Test architecture, external beta, and production evidence

**Priority:** P0  
**Effort:** L and continuing  
**Goal:** Replace confidence based on “it works here” with current, repeatable evidence.

## 16.1 Test layers

### Unit

Adopt Catch2, doctest, or a similarly lightweight framework for focused unit tests while preserving useful custom integration tools.

Cover:

- Handles/IDs.
- Containers/allocators.
- Paths and virtual filesystem.
- Job state/cancellation/errors.
- Reflection.
- Serialization/migrations.
- Asset hashes/dependencies.
- Graph compiler/VM.
- Maths/culling.
- Light attenuation.
- Profile resolution.

### Integration

- World create/save/load/play/destroy.
- Lua and graph interaction.
- Asset import/reimport/cook.
- Physics/navigation/animation/audio lifecycle.
- Render pass construction.
- Package build and manifest validation.

### Render regression

- Golden images with defined tolerance.
- Modern materials.
- Each light/shadow type.
- Tone mappers/LUT/bloom.
- Every retro preset.
- UI scaling.
- Capability fallback scenes.

Use a controlled reference GPU for strict comparisons and looser perceptual/tolerance checks across vendors.

### Fuzz and malformed input

- Scene/prefab/metadata/graph parsers.
- Asset importer boundary data.
- Package manifests.
- Path handling.
- Script API invalid handles.

### Stress and soak

- Eight-hour editor idle/play/scene-switch soak.
- 100+ play-mode enter/exit cycles.
- 100+ scene load/unload cycles.
- Import/cancel/reimport loops.
- Rapid project open/close.
- Job exceptions during shutdown.
- Device minimise/restore/resize.

### Performance regression

Store thresholds for:

- Startup.
- Project load.
- Package build.
- Asset import.
- Frame CPU/GPU.
- Hitches.
- Memory high-water.
- Draws and resource counts.

## 16.2 CI matrix

Minimum release CI:

- MSVC Debug tests.
- MSVC Release tests.
- clang-cl AddressSanitizer tests.
- Static analysis.
- Shader compilation matrix.
- Cook/package test project.
- Source archive audit.
- Licence/SBOM generation.

GPU/render and installer testing may require a self-hosted Windows agent.

## 16.3 External beta

Recruit testers across:

- Low-end PC.
- Mainstream PC.
- High-end PC.
- At least one non-developer user.
- At least one programmer building a small game.

Provide a structured mission:

1. Install editor.
2. Create project from template.
3. Import supplied and personal assets.
4. Build a scene.
5. Add Lua behaviour.
6. Add visual graph behaviour.
7. Switch modern/retro profiles.
8. Configure lighting/post/LUT.
9. Package and run.
10. Reopen after update.

Collect opt-in diagnostics, exact reproduction steps, project samples, hardware, and severity.

## 16.4 Defect policy

- **P0:** Data loss, security issue, installation corruption, consistent crash on core path, package cannot launch. Zero allowed.
- **P1:** Major advertised workflow unavailable or frequent crash/hang. Zero allowed for RC.
- **P2:** Significant defect with workaround. Must be resolved or explicitly accepted/documented by release owner.
- **P3:** Minor polish/documentation issue. Can remain in known issues.

### Exit gate

- External beta evidence is complete.
- No P0/P1 defects remain.
- Full release suite is current, not assembled from old partial reports.
- Performance and soak criteria pass on all reference classes.

---

## Phase 17 — Release-candidate stabilisation and sign-off

**Priority:** P0  
**Effort:** M–L  
**Goal:** Stop adding features and prove that the product is releasable.

### 17.1 Feature freeze

- No new features after RC branch cut.
- Only defects, diagnostics, documentation, migration, performance regressions, and release engineering changes.
- Every change requires a regression test or explicit reason why one is impossible.

### 17.2 RC checklist

#### Build

- Clean source checkout builds editor, player, tools, tests, and benchmark.
- Reproducible dependency versions.
- Release warning-free.
- No debug runtime dependencies in Shipping.

#### Editor

- Create/open/save/rename/move/delete workflows.
- Undo/redo and autosave/recovery.
- Play/pause/step/stop repeated cycles.
- Layout reset and DPI checks.
- Import/reimport/cook.
- Lua and graph diagnostics.

#### Rendering

- Modern profile and all shipped retro profiles.
- Quality presets and fallback paths.
- Materials, lights, shadows, bake, post, LUT.
- Resize/fullscreen/minimise/device recovery scenarios supported by the platform layer.

#### Runtime

- Physics, animation, navigation, audio, UI, scene lifecycle, streaming.
- Acceptance game and showcase project.
- No editor dependency in player.

#### Packaging

- Clean-machine package launch.
- Development and Shipping variants.
- Installer/update/rollback/uninstall.
- Manifest and crash-symbol archive.

#### Compatibility

- Supported beta projects migrate with backup.
- Last supported beta package/project fixtures remain covered by tests.
- Unsupported versions give a safe, clear refusal rather than partial corruption.

#### Performance

- Potato, Balanced, and High targets pass on reference machines.
- No unexplained regression above agreed thresholds.
- Shutdown reports no owned-resource leaks.

#### Quality

- No P0/P1.
- P2 list reviewed and published.
- External beta mission complete.
- Manual smoke complete on at least three machine classes.
- Automated suites green from one current commit.

### 17.3 Two-candidate rule

Require two consecutive release-candidate builds to complete the full gate without a newly discovered blocker. This avoids shipping the first build that happens to pass after a late fix.

### 17.4 Version path

Recommended:

- `0.5.0-beta.1` — architecture split and reproducible build, existing feature set stabilised.
- `0.6.0-beta.1` — editor refresh, asset/reflection foundation, Lua 2.0.
- `0.7.0-beta.1` — visual scripting and renderer foundation.
- `0.8.0-beta.1` — modern/retro profiles, lighting, post/LUT, runtime system hardening.
- `0.9.0-beta.1` — scalability, packaging, acceptance game, feature complete.
- `0.9.0-rc.1` — feature freeze and RC testing.
- `1.0.0` — after RC burn-in and only when the release contract is met.

Version numbers should communicate compatibility and stability, not reward the number of features added.

---

# 9. Concrete subsystem decisions

## 9.1 Keep versus replace

| Existing area | Recommendation |
|---|---|
| Generational entity handles | Keep and strengthen. |
| Component-based scene model | Keep; add queries, metadata, dynamic capacity, and lifecycle rules. |
| Scene/prefab authoring formats | Keep concept; decompose serializers and formalise migrations. |
| ImGui editor | Keep for RC; build a MiniEngine design system and modular panels. |
| ImGui runtime UI | Replace with a retained runtime UI; keep ImGui as optional debug overlay. |
| Lua | Keep and elevate to a stable reflected API. |
| Current visual action JSON | Preserve as a migration/input prototype; replace runtime with compiler + VM. |
| OpenGL | Keep for Windows-first RC; isolate behind render device. |
| Current renderer file | Refactor heavily; do not keep adding branches. |
| Retro profile ideas | Keep and make first-class profile assets. |
| Approximate light baker | Keep only as an experimental preview/debug mode; implement real geometry-aware bake for supported lightmapping. |
| Simple custom physics | Keep as educational/minimal mode if desired; use a mature library for supported production physics. |
| Waypoint navigation | Keep as lightweight option; add navmesh for production navigation. |
| miniaudio | Keep and build engine-level buses/streaming/spatial policy around it. |
| Simulated async loader | Replace with real I/O and completion/upload states. |
| Custom test harness | Keep useful integration parts; add a standard unit framework and split tests by subsystem. |

## 9.2 Avoid these traps

- Do not build a beautiful visual graph canvas before the compiler/IR/type system.
- Do not add Vulkan or Direct3D 12 merely to appear modern before the OpenGL renderer is modular and correct.
- Do not implement an entire physics engine unless physics research is itself the product goal.
- Do not expose every experimental component by default.
- Do not call a settings group a “profile” unless it drives actual budgets and fallback behaviour.
- Do not make the editor design refresh another 8,000-line file.
- Do not use old generated reports as proof that the current commit passes.
- Do not optimise from workstation results alone.
- Do not allow package creation to copy whichever DLLs happen to exist on the developer machine.
- Do not promise project compatibility without migration fixtures and backups.

---

# 10. Recommended immediate implementation order

The first practical sequence after accepting this roadmap should be:

## Sprint A — Establish truth and reproducibility

1. Tag the working baseline.
2. Run and archive a complete current test/build/package report.
3. Remove generated output and dependency trees from the source package.
4. Add vcpkg manifest and reproducible CMake presets.
5. Add `/W4`, static analysis, and an ASan configuration.
6. Create a current defect ledger.

**Deliverable:** A clean checkout can rebuild the exact known alpha.

## Sprint B — Fix dangerous foundations

1. Make job completion exception-safe.
2. Fix submit/shutdown races and add cancellation.
3. Replace one-task-per-transform scheduling with batched ranges.
4. Raise entity capacity and add real component views/queries.
5. Add typed error results to project/asset/serialization paths.
6. Add CPU trace zones and subsystem counters.

**Deliverable:** The engine can fail and shut down safely under stress.

## Sprint C — Separate the product

1. Create Editor and Player targets.
2. Extract common bootstrap/platform loop.
3. Decompose `Editor.cpp` into the first core panels and services.
4. Introduce editor commands for entity/component changes.
5. Extract renderer resource/shader/render-target units.
6. Move package construction out of editor UI code.

**Deliverable:** Architecture ready for feature work.

## Sprint D — Data foundation

1. Introduce stable type/field registration metadata.
2. Move one component at a time from monolithic serializers.
3. Add schema migration fixtures.
4. Add asset dependencies and cooker output versioning.
5. Build the isolated asset-worker skeleton.
6. Make player consume a first cooked test project.

**Deliverable:** One shared truth for editor, persistence, Lua, and future graphs.

## Sprint E — Editor refresh foundation

1. Create theme tokens and standard widgets.
2. Apply the new shell, toolbar, status bar, and panel headers.
3. Redesign hierarchy, inspector, and asset browser.
4. Add command palette and layout presets.
5. Add DPI/golden screenshot checks.

**Deliverable:** Distinctive MiniEngine editor without architectural regression.

Only then should the team begin the visual graph and renderer feature programmes in parallel where dependencies allow.

---

# 11. Definition of beta milestones

## Beta 1 — Stable foundations

- Reproducible clean build.
- Editor/player separation.
- Monolith decomposition underway and core panels moved.
- Job/ECS/error/profiler safety fixes.
- Current tests and clean-machine package.

## Beta 2 — Authoring and scripting

- Shared reflection.
- Serializer migrations.
- Cooked asset pipeline.
- Editor visual refresh.
- Lua 2.0.
- Visual graph compiler/VM alpha.

## Beta 3 — Rendering complete

- Render device/graph/shader assets.
- Modern material profile.
- Retro profile family.
- Multiple realtime lights and shadows.
- HDR post chain, tone mapping, bloom, LUTs.
- Real direct-light/AO baking or clearly scoped alternative.

## Beta 4 — Game-production complete

- Production physics integration.
- Baseline skeletal animation.
- Navmesh.
- Audio buses/streaming.
- Runtime UI.
- Real asset/scene streaming.
- Acceptance game complete.

## Beta 5 — Scaled and packaged

- Potato/Low/Balanced/High/Ultra presets.
- Reference benchmarks.
- Installer/updater/uninstaller.
- External beta mission.
- Compatibility/migration support.

## RC

- Feature freeze.
- Full current quality evidence.
- Zero P0/P1.
- Two consecutive candidate passes.

---

# 12. RC acceptance matrix

| Area | Release-candidate acceptance |
|---|---|
| Build | Clean Windows checkout builds all outputs with pinned dependencies. |
| Source hygiene | No generated build/dependency trees required in source archive. |
| Editor/player | Separate binaries and dependencies; player contains no authoring tools. |
| Editor UX | Branded, DPI-safe, recoverable layouts and consistent commands/undo. |
| Projects | Atomic save, recovery, migration, stable GUID references. |
| Assets | Incremental deterministic import/cook with dependency graph and worker isolation. |
| ECS | Dynamic practical capacity, safe handles, component views, deterministic lifecycle. |
| Jobs | Exception-safe completion, cancellation, safe shutdown, stress-tested. |
| Lua | Documented lifecycle, reflected API, sandbox, diagnostics, package support. |
| Visual scripting | Typed graph schema, compiler, VM, debugger basics, acceptance game. |
| Rendering | Modular pass/resource architecture with capability fallback. |
| Modern profile | Complete supported material maps, environment, transparency, lighting. |
| Retro profiles | Versioned presets with deterministic semantics and golden tests. |
| Lighting | Real directional/point/spot lights, scalable culling, supported shadows. |
| Baking | Geometry-aware direct/AO bake with cache/progress/cancel, or feature removed from RC claim. |
| Post | HDR, tone mapping, bloom, LUT import/grading, volume blending, low-end bypass. |
| Physics | Mature backend with standard shapes, queries, events, character controller. |
| Animation | Skeletal import/skin/clip/blend/state baseline. |
| Navigation | Navmesh build/query/debug baseline. |
| Audio | Buses, streaming, spatial policy, voice limits, device recovery. |
| Runtime UI | Retained game UI independent of editor ImGui. |
| Streaming | Real async I/O, upload completion, cancellation, budgets. |
| Scalability | Measured quality tiers across at least three hardware classes. |
| Packaging | Cooked standalone game runs on clean PC outside source tree. |
| Distribution | Installer/update/rollback/uninstall preserve projects and settings. |
| Quality | Unit/integration/render/fuzz/stress/performance/clean-machine evidence current. |
| Defects | Zero P0/P1; accepted P2s documented. |
| Documentation | Install, first project, scripting, graph, rendering, packaging, troubleshooting. |

---

# 13. Post-RC roadmap candidates

These are valuable, but should not delay the first dependable release candidate:

- Vulkan or Direct3D backend.
- Linux/macOS editor and player.
- Console platform work.
- Plugin ABI and native marketplace-style extensions.
- Multiplayer replication and prediction.
- Large-world/world-partition tooling.
- Terrain and foliage systems.
- Advanced animation: blend trees, IK, retargeting, motion matching.
- Advanced GI/probe volumes/path-traced baking.
- Temporal AA and motion-vector effects.
- Advanced particle graph/GPU simulation.
- Cinematic sequencer.
- Live collaboration/source-control integration.
- Distributed asset cooking, light baking, or render farm.
- Headless dedicated server.
- Mobile/Web export.
- Full editor localisation.

---

# 14. Final assessment

MiniEngine has achieved the difficult first milestone: it is a broad, working engine-shaped product rather than a sequence of disconnected tutorials. The source shows real ambition and a large amount of completed work. It also shows the exact pressure point where many custom engines stall: features have grown faster than the boundaries, tests, and runtime depth needed to make them dependable.

The next step should therefore not be “add everything.” It should be:

> **Turn the existing broad alpha into a trustworthy platform, then add the visual language and graphics features through stable systems rather than directly into the current monoliths.**

The proposed design refresh, proper visual scripting, extended lighting, render profiles, modern materials, and LUT-based post-processing all make sense and fit MiniEngine’s direction. They should remain central goals. The critical change is sequencing:

- The design refresh follows editor decomposition.
- Visual scripting follows reflection, schema, and compiler design.
- Lighting and LUTs follow the render graph and HDR workflow.
- Hardware presets follow real capability and performance measurement.
- Release-candidate naming follows clean-machine, external-beta, stress, compatibility, and package evidence.

On that path, the current engine is a credible **late alpha** with a realistic route to beta. Completing this roadmap would justify calling it a genuine release candidate rather than merely a feature-rich experimental engine.
