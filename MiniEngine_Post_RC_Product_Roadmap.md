# MiniEngine Post-RC Product Roadmap

Status: Phases 19-21 implemented and validated; Phase 18 external certification remains pending  
Scope: deepen, connect, and polish existing systems without turning MiniEngine into a general-purpose Unreal/Unity clone  
Starting point: `MiniEngine_Release_Candidate_Roadmap.md` Phases 1–17

## 1. Product Contract

MiniEngine should become the fastest understandable path from a Windows C++/Lua project to a reliable small 3D game. Every workflow should favor:

- immediate feedback;
- keyboard-first use with discoverable mouse paths;
- safe defaults and reversible changes;
- package-relative data and reproducible builds;
- one clear source of truth for metadata, scripting APIs, and asset identity;
- measured quality tiers that scale from low-end integrated graphics to high-end PCs;
- readable diagnostics rather than silent fallback;
- bounded work, memory, parsing, and background concurrency;
- editor/runtime separation;
- migration and compatibility tests before schema changes.

The roadmap deliberately develops existing systems. It does not propose a second renderer, a second editor framework, a second ECS, or broad engine rewrites without measured evidence.

## 2. Audit Basis

The Phase 17 audit scanned the first-party engine, editor, tests, tooling, project files, packaging, and release evidence.

Current strengths:

- Visual Studio x64 Debug and Release build with C++20, `/W4`, `/permissive-`, SDL checks, first-party warnings as errors, Release optimization, and debug symbols.
- CMake MSVC Debug and Release presets configure and build with manifest-mode vcpkg.
- Runtime boundary audit reports no Engine-to-Demo dependency.
- Source archive audit reports no generated-binary or machine-path violation in its release archive set.
- Release package has deterministic SHA-256 identity, release-only DLL policy, package-relative runtime data, isolated cooked-asset player, separate symbols, and repair/update tooling.
- ECS, jobs, serialization, assets, visual graph VM/compiler, renderer profiles, runtime systems, scalability, and packaging have focused automated coverage.
- Full legacy release-readiness automation passes after updating stale profile and shared-script-registry checks.

Concentrated maintainability risks:

- `Demo/Editor.cpp` is approximately 8,700 lines and is the largest ownership and iteration hotspot.
- `Tests/AllocatorTests.cpp` is approximately 3,300 lines and mixes many unrelated suites.
- `Engine/Scripting/ScriptSystem.cpp` is approximately 2,700 lines.
- Scene and prefab serializers are large header implementations, increasing compile coupling and object size.
- `Renderer.cpp`, `PrototypeBuilder.cpp`, `AssetDatabase.cpp`, and `ProjectManager.cpp` each own several responsibilities.
- Visual Studio and CMake currently share `x64` output folders. Alternating build systems can change binary hashes and must not happen between package creation and evidence capture.
- Shipping still includes debug shader files because the current renderer initializes that shader path unconditionally. The debug UI is stripped, but shader reachability should become data-driven.
- Some generated CMake material is historically tracked under `Build/`; archive tooling excludes it, but repository cleanup needs a separately reviewed migration.
- Hardware, GPU-vendor, clean-VM, production-signing, long-soak, and external-beta certification remains external work.

Optimization conclusion:

- The audited Release configuration preserves optimization and `/Zi`.
- No source-level scan can prove that all code is optimal. Optimization work must be driven by repeatable CPU/GPU traces, memory high-water data, package composition, and representative hardware.
- Broad rewrites merely to shrink `.obj` or `.lib` files are prohibited. Hotspots move only when ownership, compile time, runtime profile, or defect evidence justifies the change.

## 3. Definition Of Done For Every Phase

Every implementation phase must:

1. Preserve all existing uncommitted work and use a dedicated branch.
2. State its user workflow and performance budget before editing.
3. Keep Runtime independent of Editor and Tools.
4. Avoid new absolute paths, source duplication, compiler RTTI names, and circular static-library dependencies.
5. Add focused unit/integration tests for risky behavior.
6. Keep old project/scene/prefab compatibility or add an explicit migration and fixture.
7. Build the entire solution x64 Debug and x64 Release.
8. Run all applicable `Tests.exe` suites in both configurations.
9. Run CMake Debug/Release presets when build-system files change.
10. Report build, package, and performance-size deltas against a stored baseline.
11. Demonstrate keyboard, mouse, DPI, and reduced-motion behavior for editor UI work.
12. Record known limitations and external evidence honestly.

## 4. Delivery Order

Phases are ordered by dependency. A phase may be split into independently buildable increments, but later phases cannot bypass an unmet exit gate.

---

## Phase 18 — External Certification And RC Closure

Goal: turn the automated Phase 17 candidate into a genuinely certified candidate.

Deliverables:

- Run clean-checkout builds on a clean Windows VM with no Visual Studio/vcpkg runtime assumptions.
- Exercise installer install, repair, update, rollback, retained-version selection, and uninstall.
- Sign the update manifest and production payload with protected production keys.
- Run manual editor/package smoke on low-end, mainstream, and high-end PCs.
- Capture strict render goldens on the declared NVIDIA reference GPU and tolerant passes on AMD and Intel.
- Complete the eight-hour soak, 100-cycle play/scene runs, import cancellation, shutdown race, and restore/resize/fullscreen missions.
- Complete the non-developer and programmer beta missions.
- Bind evidence to the exact package build ID.
- Close or explicitly accept every P2; allow no P0/P1.
- Produce two consecutive fully gated candidates.

Exit gate:

- `tools/run-rc-signoff.ps1` passes without `-AllowBlocked`.
- The two-candidate rule passes using distinct build IDs.
- No evidence is copied from an older binary or synthetic smoke fixture.

---

## Phase 19 — Editor Ownership Decomposition

Goal: make editor changes safer and faster before adding more UX.

Deliverables:

- Split `Editor.cpp` by panel and service ownership without copying sources:
  - scene viewport;
  - hierarchy;
  - inspector;
  - asset browser;
  - visual scripting;
  - script editor/docs;
  - build/package;
  - diagnostics/profiling;
  - play-mode toolbar.
- Keep one small editor coordinator for lifecycle and shared selection state.
- Introduce explicit panel contexts rather than hidden global/static state.
- Move editor commands into a typed command registry used by menus, shortcuts, and search.
- Split the monolithic test translation unit by suite while preserving one executable.
- Move scene/prefab implementation-heavy code from public headers where ABI and measurement permit.
- Add include-cost and compile-time reports to CI.

Acceptance:

- No panel translation unit exceeds the agreed line/compile-time budget without an exception note.
- Opening/closing/resetting every panel is covered.
- Editor layout and command IDs remain backward compatible.
- Runtime/library boundaries remain unchanged.

---

## Phase 20 — Universal Search And Keyboard Flow

Goal: make every creation and navigation action immediately searchable.

Deliverables:

- One fuzzy-search service for command palette, assets, entities, components, script API, visual nodes, settings, and documentation.
- Weighted matching for exact prefix, acronym, token, recent use, favorites, and current context.
- Virtualized results for large projects with cancellable background indexing.
- When a context menu opens by right-click, keyboard focus starts in search automatically.
- When dragging from a visual pin, releasing on empty space opens search with keyboard focus automatically.
- Typed characters entered during menu animation are buffered and applied rather than lost.
- Arrow keys navigate; Enter accepts; Tab previews/details; Escape returns focus predictably.
- Search never steals text input from another active editor.
- Result reasons are visible: “compatible type,” “recent,” “same component,” or “recommended.”
- Index updates are incremental after import, rename, metadata change, and project switch.

Performance budgets:

- First result within 50 ms for 10,000 indexed items on the low-end reference PC.
- No frame hitch above the current editor hitch budget.
- Search memory has a measured upper bound and releases project-owned entries on close.

Acceptance:

- Automated focus, IME/non-ASCII query, ranking, cancellation, and stale-index tests pass.
- Mouse-only and keyboard-only missions can create the same entity/component/node workflow.

---

## Phase 21 — Blueprint-Style Visual Scripting Interaction

Goal: make the existing compiler/VM feel like a coherent pinboard rather than a JSON graph editor.

Deliverables:

- Smooth pan/zoom, minimap, frame selection, breadcrumbs, and graph tabs.
- Typed data pins and visually distinct execution pins with consistent input/output direction.
- Dragging an execution pin shows only valid execution continuations first.
- Dragging a data pin ranks exact types, safe conversions, getters/setters, variables, and context-producing nodes.
- Recommended nodes consider:
  - source pin type;
  - execution position;
  - owning component/entity;
  - nearby nodes;
  - graph event;
  - current selection;
  - recently used nodes.
- Choosing a result creates the node, connects the best pin, places it cleanly, and keeps keyboard navigation active.
- Dragging from empty pin space can create reroute nodes without opening search.
- Right-click creates searchable nodes, comments/notes, reroutes, variables, events, and collapsed graph groups.
- Box selection, alignment, distribution, straightening, duplicate, copy/paste, replace-node, reconnect, and safe delete.
- Begin Play, Tick, Fixed Tick, collision, trigger, input, scene, UI, animation, dialogue, and custom events are first-class event nodes.
- Notes support color, title, resize, markdown-like plain text, and group movement.
- Wire highlighting, execution pulse, breakpoints, watches, current instruction, and error navigation.
- Undo/redo is transaction-based for every graph mutation.
- Large graphs use view culling and cached layout; rendering work is proportional to visible nodes.

Acceptance:

- Every editor action compiles to the existing versioned IR; the editor never becomes a second execution path.
- Invalid connections cannot be persisted.
- Copy/paste remaps stable IDs and preserves external references explicitly.
- A keyboard-only user can create `BeginPlay -> SetPosition` and `Tick -> Rotate`.
- A 2,000-node stress graph remains inside declared interaction budgets.

---

## Phase 22 — Visual Graph Semantics And Lua Translation

Goal: make visual logic inspectable, refactorable, and portable to text.

Deliverables:

- Graph-wide symbol index for events, variables, functions, component fields, asset references, and cross-graph calls.
- Rename/find-references with preview and one undo transaction.
- Extract selection to function/macro with typed boundary pins.
- Inline function/macro with stable-ID remapping.
- Dead path, impossible branch, missing event, uninitialized value, cycle, and budget diagnostics.
- Deterministic one-way “Generate Lua” command:
  - stable formatting;
  - explicit lifecycle functions;
  - local variables with collision-free names;
  - structured branches/loops where possible;
  - helper functions for graph-only control constructs;
  - comments carrying graph/node IDs;
  - source map from generated Lua line to node/pin;
  - warnings for nodes without a faithful Lua representation.
- Side-by-side preview and diff before writing.
- Generated Lua is written as a new project-relative asset; the graph is never silently replaced.
- No promise of lossless Lua-to-graph round-tripping.
- Optional “detach generated script” workflow after user confirmation.
- Compiler and Lua translator share the same scripting metadata registry.

Acceptance:

- Graph IR and generated Lua produce equivalent results for a versioned conformance corpus.
- Output is byte-for-byte deterministic for unchanged input.
- Unsupported semantics block export or emit explicit, test-covered compatibility shims.
- Source-map navigation works from a Lua runtime error back to the graph node.

---

## Phase 23 — Lua Authoring And Debugging Workspace

Goal: make text scripting as approachable and observable as visual scripting.

Deliverables:

- Project-aware Lua editor with metadata-generated completion, signature help, hover docs, diagnostics, outline, and find references.
- Automatic focus in API search when invoked from an incomplete member expression.
- Breakpoints, conditional breakpoints, watches, locals, call stack, pause/step/continue, and entity context.
- Hot reload preview showing state preserved, reset, or rejected.
- Side-by-side graph/Lua event and data contract inspector.
- Safe refactors for API renames and asset paths.
- Formatting and linting configured repository-locally.
- Sandboxed script capability view explaining file/process/network restrictions.

Acceptance:

- Diagnostics refer to project-relative paths and current script versions.
- Debugger operations respect instruction budgets and shutdown.
- A script error can navigate to file/line and, when generated, to graph node.

---

## Phase 24 — Scene, Hierarchy, Selection, And Inspector Flow

Goal: reduce the steps and uncertainty in everyday scene editing.

Deliverables:

- Instant hierarchy search with type/tag/component filters and saved queries.
- Multi-select inspector with mixed values and atomic edits.
- Drag-to-parent preview, cycle rejection, keep-world/local transform choice, and undo.
- Selection history, lock, isolate, hide, frame, focus, and reveal-in-hierarchy commands.
- Component add search opens focused and ranks recently/common/current-workflow components.
- Inspector field metadata drives validation, units, ranges, asset pickers, tooltips, reset, copy/paste, and animation/script exposure.
- Conflict-safe transform editing and local/world mode clarity.
- Batch rename and component operations with preview.
- Scene validation panel groups errors by entity and supports fix/reveal.

Acceptance:

- All destructive actions show scope and are undoable when technically possible.
- Hierarchies with 100,000 entries remain virtualized and searchable within budget.
- Stale handles never select a reused entity.

---

## Phase 25 — Prefab, Variant, And Reusable-Content Workflow

Goal: make reuse safe without hiding ownership.

Deliverables:

- Clear prefab instance, source, override, added, removed, and conflicted states.
- Nested prefabs with cycle detection and deterministic override order.
- Variants with a visible inheritance chain.
- Apply/revert individual field, component, entity, or whole-instance changes.
- Compare prefab source/instance/variant.
- Unpack with confirmation and stable reference repair.
- Migration preview and backups for schema changes.

Acceptance:

- Every override round-trips through fixtures.
- Nested changes cannot produce circular dependencies.
- Broken source references fail clearly without partial mutation.

---

## Phase 26 — Asset Browser, Import, And Dependency Experience

Goal: make assets discoverable and import outcomes predictable.

Deliverables:

- Virtualized asset browser with immediate focused search, facets, tags, favorites, recents, and saved collections.
- Thumbnail generation queue with cancellation and memory/GPU budgets.
- Drag/drop import preview listing files, types, settings, duplicates, dependencies, and destination.
- Reimport diff showing changed source/settings/dependencies/cooked outputs.
- Dependency and reverse-dependency graph with “why included in package.”
- Safe move/rename with reference update preview and rollback.
- Import errors link to source asset and actionable setting.
- Quarantine and retry UI for failed worker jobs.
- Bulk import settings with dry run.

Acceptance:

- 100,000 metadata records remain responsive on the low-end class.
- Rename/move/reimport is transactional and interruption-safe.
- Dependency cycles and missing dependencies are visible before cooking.

---

## Phase 27 — Renderer, Material, Lighting, And Post Workflow

Goal: expose the existing renderer’s power without requiring engine knowledge.

Deliverables:

- Material inspector with live sphere/scene preview and color-space labels.
- Profile-aware controls hide unsupported settings and explain fallbacks.
- Shader variant reachability derived from material/profile/package usage.
- Remove the unconditional Shipping dependency on debug shaders after measured validation.
- Lighting mode presets, budget visualization, shadow-atlas inspector, and per-light cost.
- Lightmap bake preflight, estimate, progress, cancellation, stale-result explanation, and compare view.
- Post-process stack preview with contribution breakdown.
- LUT import/preview and before/after split view.
- Modern/retro profile comparison and per-setting cost hints.

Acceptance:

- Shipping strips unused shader variants and debug shaders without runtime regression.
- Every fallback is visible in diagnostics and captured in package metadata.
- Golden images cover all shipped profiles on the reference pipeline.

---

## Phase 28 — Animation Authoring And Runtime Inspection

Goal: connect imported animation data to a usable gameplay workflow.

Deliverables:

- Clip preview, trim, speed, loop, event markers, root-motion visualization, and retarget diagnostics.
- State-machine graph with the same search/focus/pin interaction rules as visual scripting.
- Blend-tree authoring with live parameter controls.
- Transition interruption and priority visualization.
- Runtime state, blend weights, events, and root motion inspector.
- Lua/visual graph event insertion from animation markers.

Acceptance:

- Reimport preserves user-authored state-machine data.
- Runtime and preview evaluate the same animation contract.
- CPU/GPU skinning budgets scale by quality tier.

---

## Phase 29 — Physics And Navigation Authoring

Goal: make collision and movement debuggable before replacing backends.

Deliverables:

- Collider handles, layer/mask editor, contact/trigger visualization, and query debugger.
- Physics material assets and reusable character-controller presets.
- Fixed-step timing and interpolation inspector.
- Navmesh bake bounds, source inclusion, invalid-region diagnostics, and tile visualization.
- Path query preview, agent radius/height overlays, and blocked-link explanations.
- Backend capability interface remains stable for future optional production backends.

Acceptance:

- Editor previews cannot mutate play state accidentally.
- Deterministic fallback backend tests remain green.
- Heavy debug overlays are editor-only and absent from Shipping.

---

## Phase 30 — Audio, Dialogue, And Runtime UI Workflow

Goal: turn runtime subsystems into coherent authoring tools.

Deliverables:

- Audio mixer with buses, meters, voice limits, streaming state, and platform fallback.
- Spatial audio preview and attenuation handles.
- Dialogue graph/table editor with localization keys, validation, preview, and Lua/visual events.
- Runtime UI hierarchy, anchors/layout guides, style assets, navigation, and safe-area preview.
- Shared event picker across audio, dialogue, UI, Lua, and visual graphs.

Acceptance:

- Authoring panels depend on Runtime contracts, not the reverse.
- Headless tests cover lifecycle and serialization.
- Low-end audio/UI budgets are enforced and visible.

---

## Phase 31 — World Streaming And Large-Project Scale

Goal: make large scenes and projects predictable on constrained PCs.

Deliverables:

- Spatial chunk editor, dependency preview, streaming bounds, and priority visualization.
- Memory budget per chunk and asset group.
- Async load/cancel/retry state in the editor and runtime profiler.
- Deterministic persistent-entity handoff across scenes/chunks.
- Background work scheduler budgets tied to active hardware profile.
- Origin-rebasing decision only after measured precision evidence.

Acceptance:

- Large-world fixture runs bounded open/play/transition loops.
- Cancellation cannot publish partial state.
- High-water memory returns within the declared post-unload envelope.

---

## Phase 32 — Play Mode, Debugging, Replay, And Recovery

Goal: shorten the edit-test-debug loop without weakening isolation.

Deliverables:

- Clear Edit, Playing, Paused, Stepping, Stopping, and Recovering states.
- Configurable keep/discard/apply-play-changes workflow with diff preview.
- Frame step, fixed-step step, timescale, and event pause.
- Entity/component change timeline linked to CPU profiler and scripts.
- Deterministic input/event recording for bounded replay.
- Crash/restart recovery offers the last autosave and never silently overwrites.
- Repeated play-mode lifecycle remains leak/race tested.

Acceptance:

- 100-cycle certification passes on reference machines.
- Apply-play-changes cannot cross project/prefab boundaries silently.
- Replay files are versioned, bounded, and project-relative.

---

## Phase 33 — Project Creation, Templates, Samples, And Learning

Goal: let a new user reach a packaged game without external coaching.

Deliverables:

- Guided project creation with writable-path, dependency, and hardware checks.
- Small templates for Lua, visual scripting, modern 3D, retro 3D, dialogue, and runtime UI.
- In-editor task checklist tied to real project state.
- Searchable contextual help and “show me” navigation.
- Samples are versioned fixtures and package in CI.
- Recovery paths for missing SDK, vcpkg, GPU capability, or corrupt template.

Acceptance:

- A non-developer beta mission reaches package launch without undocumented steps.
- Templates contain no machine-specific paths or generated output.
- Every tutorial is verified against current UI command IDs.

---

## Phase 34 — Cooking, Packaging, And Release Manager UX

Goal: make release composition understandable from inside the editor.

Deliverables:

- Build Profiles panel for Development/Shipping content policy.
- Package preflight with missing/cycle/error navigation.
- “Why included?” and “why excluded?” for every file.
- Package diff by build ID: files, hashes, sizes, roles, shader variants, cooked versions, and DLLs.
- Separate symbol publication status.
- Installer/update channel UI with signature status and rollback history.
- Reproducible command preview and copyable CI invocation.
- Package launch from a temporary external path for local smoke.

Acceptance:

- Editor UI and command-line tools use the same manifest model.
- Package results are deterministic and do not depend on editor session state.
- Shipping cannot publish with debug DLLs or an invalid signature policy.

---

## Phase 35 — Automatic Scalability And Performance Guidance

Goal: scale cleanly across PCs while keeping user control.

Deliverables:

- Calibrated low-end, balanced, high, and custom budgets backed by reference evidence.
- First-run tuning is bounded, explainable, and reversible.
- Live budget panel for CPU, GPU, memory, VRAM estimate, draws, resources, audio voices, streaming, and jobs.
- “What changed?” explanation when dynamic resolution or a fallback activates.
- Per-scene performance capture and regression comparison.
- Actionable recommendations ranked by measured cost, not generic advice.
- Quality settings remain independent of visual style.

Acceptance:

- No hardware probing identifier is uploaded without explicit opt-in.
- Tuning cannot select a setting unsupported by capabilities.
- Performance thresholds run in CI where deterministic and on reference hardware where required.

---

## Phase 36 — Unified Profiling, Diagnostics, And Support

Goal: make production problems reproducible without leaking personal data.

Deliverables:

- One timeline joining CPU zones, jobs, scene events, scripts/graphs, asset work, and renderer passes.
- Searchable counters and percentile views.
- Chrome trace export remains deterministic and bounded.
- Build-aware crash viewer resolves symbols by build ID.
- Diagnostic bundle preview shows every included file and redaction.
- Opt-in collection with explicit consent, retention, and deletion policy.
- Automatic path/secret scanner for reports and bundles.

Acceptance:

- Crash reports and bundles contain package-relative/redacted paths.
- Symbol mismatch is detected before symbolication.
- Diagnostic capture has bounded disk and memory use.

---

## Phase 37 — Extension And Plugin Contract

Goal: allow focused extension without exposing editor internals.

Deliverables:

- Versioned C++ extension ABI decision only after feasibility study.
- Prefer data, Lua modules, import workers, custom component metadata, graph nodes, and editor commands over arbitrary in-process native code.
- Capability/trust manifest and explicit user approval for native extensions.
- Extension load isolation where practical and clear failure quarantine.
- Compatibility and migration policy.

Acceptance:

- Runtime extensions do not create Runtime→Editor dependencies.
- Untrusted project metadata cannot execute extensions or shell commands.
- Version mismatch fails safely with a useful message.

---

## Phase 38 — Source Control And Team Change Safety

Goal: make project changes reviewable and mergeable.

Deliverables:

- Stable deterministic serialization formatting.
- Scene/prefab/graph semantic diff viewer.
- Conflict detection before save and recovery copies.
- Source-control status badges through a provider-neutral command boundary.
- Asset locks are advisory and optional.
- Multi-user collaboration is deferred until file-based workflows are proven.

Acceptance:

- No provider command is built from untrusted project metadata.
- Diff/merge never rewrites unknown fields silently.
- Large binary assets are reported clearly rather than merged incorrectly.

---

## Phase 39 — Accessibility, Localization, And Input Completeness

Goal: ensure editor and games are usable beyond one display/input setup.

Deliverables:

- Full keyboard navigation and shortcut conflict editor.
- High contrast, scalable text, reduced motion, color-blind-safe graph wires, and screen-reader feasibility audit.
- IME and non-ASCII text through project, search, scripts, dialogue, and packaging.
- Localizable editor strings and runtime text keys.
- Gamepad navigation for runtime UI and remappable action prompts.
- DPI/multi-monitor layout tests.

Acceptance:

- Search focus behavior works with IME composition.
- No asset or project path is narrowed through an ANSI code page.
- UI scaling golden coverage includes supported scale factors.

---

## Phase 40 — Compatibility, Reliability, And Hardware Matrix

Goal: turn “works here” into a maintained compatibility contract.

Deliverables:

- Supported Windows versions, GPU feature tiers, driver policy, and runtime prerequisites.
- Automated MSVC Debug/Release, clang-cl ASan, static analysis, shaders, cooking/package, archive, licences, and SBOM.
- Self-hosted GPU matrix for declared NVIDIA/AMD/Intel classes.
- Clean-VM installer and update jobs.
- Versioned old-project and old-package fixtures.
- Long-running scheduled soak and stress lanes.
- Quarantine policy for flaky tests with owner and expiry.

Acceptance:

- Main release gate cannot silently skip a required lane.
- External/hardware evidence is tied to source revision and build ID.
- Unsupported capability paths fail clearly or select a documented fallback.

---

## Phase 41 — 1.0 Usability Gate And Sustainable Delivery

Goal: ship only when a new user can build a small game and maintain it.

Deliverables:

- Repeat the structured non-developer and programmer missions on the final candidate.
- Complete first-run, project, asset, script/graph, scene, play, debug, package, install, update, rollback, and reopen journeys.
- Publish known limitations, migration policy, support bundle instructions, third-party notices, and SBOM.
- Establish patch, minor, deprecation, and security-response policy.
- Freeze the next roadmap from observed user pain and performance data, not feature count.

Exit gate:

- Two consecutive candidates pass automated and external gates.
- No P0/P1 and accepted P2 list is public.
- The acceptance project and every shipped template package on clean machines.
- Low-end, mainstream, and high-end reference targets meet their published budgets.
- Documentation and UI describe the product that actually ships.

## 5. Immediate Recommended Sequence

After Phase 17 review:

1. Complete Phase 18 external evidence; do not add features to the RC candidate.
2. Start Phase 19 on a post-RC development branch.
3. Deliver Phase 20 search/focus infrastructure before changing visual scripting interaction.
4. Deliver Phase 21 pinboard UX on the existing compiler/VM.
5. Add Phase 22 deterministic graph-to-Lua generation only after graph semantics and source mapping are stable.
6. Run short user missions after every UX phase and feed measured friction into the next phase.

This order gives the requested fast drag-off/right-click workflow early while protecting the stable runtime, compiler, serialization, packaging, and scalability foundations already built.
