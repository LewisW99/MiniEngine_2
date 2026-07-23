# MiniEngine Agent Guide

This guide applies to the whole repository. It turns `Roadmap.md` into day-to-day working rules for agents and contributors.

## Project Direction

MiniEngine is a C++17, Visual Studio 2026, Windows-first game engine/editor with an `Engine` static library, `Demo` editor/runtime executable, `Tests` executable, and vendored Lua. The target is a focused, lightweight C++/Lua 3D engine with a clear editor loop and an optional Retro PSX render profile.

Do not try to turn MiniEngine into Unity, Unreal, or Godot. Prioritize reliability, readable internals, stable serialization, repeatable builds, and editor/runtime stability over large new feature work.

## Milestone Discipline

Work through the roadmap in order unless the user explicitly redirects.

- M0: product direction and roadmap.
- M1: repo/build health and build docs.
- M2: core safety for ECS, scene references, jobs, and ownership.
- M3: engine/editor separation.
- M4: test harness.
- M5+: editor usability, asset pipeline, scripting, renderer, Retro PSX, packaging, samples, and public docs.

Before starting a later milestone, check whether earlier milestone acceptance criteria are still true. If a later feature is present but an earlier foundation is incomplete, finish the foundation first.

## Build And Dependency Rules

- Keep `MiniEngine.sln` buildable with Visual Studio 2026.
- Keep C++ language mode at C++17 unless a roadmap decision changes it.
- Keep `Engine`, `Demo`, `Tests`, and Lua projects using repo-relative settings.
- Use `Build/MiniEngine.Dependencies.props` for shared VS dependency paths and compiler settings.
- Do not add absolute paths like `C:\Users\...`, `C:\Libraries\...`, or machine-local vcpkg paths.
- Prefer `VCPKG_ROOT` or repo-local `vcpkg_installed/<triplet>` for vcpkg dependencies.
- `External/imgui-docking` is the expected ImGui docking source tree used by the current VS projects.
- Do not commit generated outputs: `x64/`, `Debug/`, `Release/`, object files, pdbs, tlogs, exes, dlls, libs, local config, or benchmark CSVs.

## Architecture Boundaries

- `Engine/` must not include headers from `Demo/`.
- Editor/demo code may depend on `Engine/`; engine code must not depend on editor project management.
- Use engine-level services such as `ProjectContext` for project roots and asset path resolution.
- Runtime/game code should not rely on editor-only ImGui panels or editor project state.

## C++ Standards

- Prefer RAII, value types, `std::unique_ptr`, and `std::shared_ptr` when shared lifetime is required.
- Avoid raw owning `new`/`delete`.
- Raw pointers are allowed as non-owning observers when the owner is obvious.
- Keep APIs explicit and testable.
- Add small comments only where they clarify non-obvious lifetime, threading, serialization, or renderer behavior.
- Do not rewrite broad systems unless the roadmap task requires it.

## ECS And Serialization Rules

- Use generational `Entity` handles. Never key runtime ownership by entity index alone.
- Stale entity handles must not access newly reused entity slots.
- Components that store entity references must serialize old IDs and remap through a load-time old-id to new-handle map.
- Missing references must become invalid handles and log clear warnings.
- Scene files must carry version metadata. When changing scene/prefab format, update migration notes in `docs/MIGRATIONS.md`.
- Preserve old scene compatibility where practical.

## Job And Threading Rules

- Do not expose raw owning job pointers.
- `JobHandle`/shared job state must stay valid until waiters and workers are done.
- `Wait()` must never read freed memory.
- Parent/child counters must remain valid until all children finish.
- Stress tests are required for job lifetime changes.

## Testing Rules

- Add or update tests for M1-M4 foundation work whenever possible.
- Keep tests runnable from `x64/Debug/Tests.exe` after a Debug x64 build.
- Avoid slow allocator benchmarks by default. Use `MINIENGINE_RUN_ALLOCATOR_BENCHMARKS=1` only for explicit benchmark runs.
- Before finishing risky engine work, build `MiniEngine.sln` Debug x64 and run `Tests.exe` when tools are available.
- Prefer `tools/verify-debug-x64.ps1 -Clean` for a repeatable local build plus test pass.

## Renderer Direction

- Keep the existing modern OpenGL path working.
- Move renderer code toward OpenGL 3.3 core-profile-safe VAO/VBO rendering.
- Add renderer stats before large renderer changes.
- Add Retro PSX as an optional render profile, not a replacement renderer.
- Retro features should be modular and configurable: low-res target, nearest filtering, fog, color banding/dither, vertex snap, affine UV hooks.
- Do not apply retro warping/effects to UI, gizmos, editor overlays, or debug drawing unless explicitly designed.

## Editor And Workflow Direction

- Preserve current editor behavior unless fixing a bug.
- Prefer small UX improvements that make workflows safer: clear errors, validation, project-relative paths, predictable save/load.
- Public-alpha workflow should eventually cover project creation, asset import, Lua scripting, play mode, packaging, sample opening, and readable errors.

## Documentation Rules

- Keep `README.md` aligned with current build and workflow reality.
- Put detailed setup in `docs/BUILDING.md` and dependency notes in `docs/DEPENDENCIES.md`.
- Put milestone completion notes in `docs/MILESTONE_STATUS.md`.
- Put scene/entity serialization migration notes in `docs/MIGRATIONS.md`.
- Update docs in the same change when build, dependency, serialization, packaging, or public workflow behavior changes.

## Review Checklist

Before declaring work done:

- No new hardcoded local paths.
- No generated artifacts intentionally added.
- `Engine/` has no `Demo/` includes.
- Entity references are generational or remapped safely.
- Scene format changes have migration notes.
- Raw ownership has not increased.
- Tests cover the risky behavior touched.
- Build/test status is reported honestly.
