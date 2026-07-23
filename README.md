# MiniEngine

MiniEngine is a lightweight C++17 game engine/editor for small 3D projects, Lua-driven gameplay, and an optional Retro PSX render profile. It is Windows-first today and is being hardened from a personal engine project into a public-alpha-ready foundation.

The current solution contains:

- `Engine`: runtime engine static library.
- `Demo`: editor/runtime launcher executable.
- `Tests`: regression test executable for core engine systems.
- `Engine/ThirdParty/lua`: vendored Lua project.

## Current Status

MiniEngine is in foundation hardening. The roadmap priority is:

1. Clean, reproducible Visual Studio builds.
2. ECS, scene serialization, and job-system safety.
3. Engine/editor separation.
4. Test coverage for fragile systems.
5. Editor workflow, asset pipeline, Lua error UX, renderer cleanup, Retro PSX profile, packaging, and samples.

See `Roadmap.md` and `docs/MILESTONE_STATUS.md` for the full plan.

## Requirements

- Windows 10/11.
- Visual Studio 2026 with Desktop development with C++.
- Windows SDK 10.0 or newer.
- Git.
- vcpkg with the `x64-windows` triplet, or a repo-local `vcpkg_installed/x64-windows` folder.
- ImGui docking source at `External/imgui-docking`.

Dependencies accounted for by the current build are SDL2, OpenGL, GLEW, Assimp, GLM, nlohmann/json, stb, miniaudio, Lua, and repo-provided ImGui docking/backends plus ImGuizmo.

## Build

1. Clone the repo.
2. Ensure vcpkg is installed and `VCPKG_ROOT` points to it.
3. Restore dependencies:

```powershell
vcpkg install --triplet x64-windows
```

4. Ensure `External/imgui-docking` exists. The Visual Studio projects compile ImGui docking sources directly from this folder.
5. Open `MiniEngine.sln` in Visual Studio 2026.
6. Select `Debug|x64`.
7. Set `Demo` as the startup project and build/run `Demo`.

Command-line build:

```powershell
.\tools\build-editor-x64.ps1
```

Build-only verification for Demo plus Engine, without launching executables or running tests:

```powershell
.\tools\verify-debug-x64.ps1 -DemoOnly
```

Machine tuning uses `Tests.exe` in a dedicated command mode. On the first editor launch, MiniEngine checks `engine.cfg`; if it is missing, stale, fallback-only, or incomplete, the editor runs allocator, job-worker, transform, culling, and draw-sort probes through `Tests.exe --machine-tune`, writes a schema-versioned local config, and continues with the selected allocator and worker count. You can rerun it later from `Tools > Machine Tuning...`; the editor prompts for restart because profile changes apply at startup.

Safe quick-mode machine tuning smoke:

```powershell
.\tools\run-machine-tuning-smoke.ps1
```

Preview what machine tuning would do without running benchmarks:

```powershell
.\tools\write-machine-tuning-plan.ps1 -Mode standard
```

Inspect the active machine profile:

```powershell
.\tools\inspect-engine-config.ps1 -ConfigPath .\engine.cfg
```

Inspect scene Lua references without launching the editor:

```powershell
.\tools\inspect-script-paths.ps1 -ProjectPath .\Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj
```

Reimport and audit project assets without launching the editor:

```powershell
.\tools\reimport-assets.ps1 -ProjectPath .\Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj
.\tools\audit-assets.ps1 -ProjectPath .\Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj
.\tools\repair-asset-references.ps1 -ProjectPath .\Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj
.\tools\run-asset-pipeline-smoke.ps1
```

Editor undo/recovery serialization smoke:

```powershell
.\tools\run-editor-history-smoke.ps1
```

Serialization migration and runtime boundary smokes:

```powershell
.\tools\run-migration-fixtures.ps1
.\tools\run-runtime-boundary-smoke.ps1
```

Renderer, Lua UX, and onboarding/template beta smokes:

```powershell
.\tools\run-renderer-beta-smoke.ps1
.\tools\run-lua-beta-smoke.ps1
.\tools\write-onboarding-status.ps1 -ProjectPath .\Path\To\GuidedProject\GuidedProject.meproj
.\tools\run-onboarding-template-smoke.ps1
.\tools\run-performance-beta-smoke.ps1
.\tools\run-sample-template-smoke.ps1
.\tools\run-docs-beta-smoke.ps1
.\tools\run-beta-release-ops-smoke.ps1
.\tools\run-external-beta-smoke.ps1
```

Summarize and compare packaged runtime performance captures:

```powershell
.\tools\summarize-runtime-metrics.ps1 -RuntimeMetricsPath .\Samples\RetroPSXVerticalSlice\PackagedBuild\Logs\runtime_metrics.json
.\tools\compare-performance-captures.ps1 -BaselinePath .\Build\Reports\baseline-runtime-summary.json -CandidatePath .\Build\Reports\candidate-runtime-summary.json
```

Regenerate the Lua API reference:

```powershell
.\tools\generate-lua-api-reference.ps1
```

Generate the public-alpha release-candidate verdict:

```powershell
.\tools\alpha-release-candidate.ps1
```

Record and inspect manual alpha QA evidence:

```powershell
.\tools\start-alpha-manual-qa-session.ps1 -Tester "Your name" -Machine "Windows PC" -Build "0.1.0-alpha Debug x64"
.\tools\record-alpha-manual-check.ps1 -CheckId editor_launch -Passed -Notes "Reached editor shell on Debug x64." -CreateIfMissing
.\tools\show-alpha-manual-qa-status.ps1
.\tools\inspect-alpha-manual-qa.ps1
```

Run tests after building:

```powershell
.\x64\Debug\Tests.exe
```

Focused regression wrapper with JSON reporting:

```powershell
.\tools\run-regression-suite.ps1
```

For a quick bounded check:

```powershell
.\tools\run-regression-suite.ps1 -Profile smoke
```

Roadmap/status audit:

```powershell
.\tools\audit-roadmap-status.ps1
```

Alpha readiness report:

```powershell
.\tools\alpha-readiness.ps1
```

Manual alpha QA evidence template:

```powershell
.\tools\write-alpha-manual-qa-template.ps1
```

Manual alpha QA check list and generated checklist:

```powershell
.\tools\list-alpha-manual-checks.ps1
.\tools\write-alpha-manual-checklist.ps1
.\tools\write-alpha-qa-runbook.ps1
```

Manual QA tooling smoke, using disposable evidence under `Build/Reports`:

```powershell
.\tools\run-alpha-manual-qa-smoke.ps1
.\tools\run-alpha-manual-checklist-smoke.ps1
.\tools\run-alpha-manual-session-smoke.ps1
```

Alpha certification evidence summary, pack, and smoke:

```powershell
.\tools\summarize-alpha-evidence.ps1
.\tools\write-alpha-evidence-pack.ps1
.\tools\run-alpha-certification-smoke.ps1
```

Roadmap closeout and beta handoff:

```powershell
.\tools\audit-roadmap-completion.ps1
.\tools\write-beta-roadmap-input.ps1
.\tools\run-roadmap-closeout-smoke.ps1
```

Beta release candidate and external tester evidence:

```powershell
.\tools\beta-release-candidate.ps1
.\tools\write-external-beta-evidence-template.ps1
.\tools\inspect-external-beta-evidence.ps1
.\tools\write-beta-evidence-pack.ps1
```

After a confirmed 9/9 manual alpha pass, freeze the evidence and collect diagnostics:

```powershell
.\tools\freeze-alpha-evidence.ps1 -ManualPassConfirmed
.\tools\collect-diagnostics.ps1 -ProjectPath .\Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj
.\tools\run-diagnostics-smoke.ps1
```

Fast clean build plus tests:

```powershell
.\tools\verify-debug-x64.ps1 -Clean
```

Full no-launch release QA, including package smoke and baseline capture:

```powershell
.\tools\qa-release.ps1 -Clean
```

More detail lives in `docs/BUILDING.md`, `docs/GETTING_STARTED.md`, `docs/FIRST_GAME_TUTORIAL.md`, `docs/DEPENDENCIES.md`, `docs/ASSET_PIPELINE.md`, `docs/EDITOR_SAFETY.md`, `docs/BETA_SCHEMA.md`, `docs/ONBOARDING_FLOW.md`, `docs/REACTIVE_ONBOARDING.md`, `docs/TEMPLATE_AUTHORING.md`, `docs/TROUBLESHOOTING.md`, `docs/RETRO_PSX_TUTORIAL.md`, `docs/RENDERER_BETA.md`, `docs/SCRIPTING_API.md`, `docs/LUA_API_REFERENCE.md`, `docs/LUA_BETA_UX.md`, `docs/COMPONENT_REFERENCE.md`, `docs/ARCHITECTURE.md`, `docs/ANIMATION.md`, `docs/MANUAL_ALPHA_QA.md`, `docs/PACKAGING.md`, `docs/QA.md`, `docs/V1_SCOPE.md`, `docs/PERFORMANCE_BASELINE.md`, `docs/CRASH_REPORTING.md`, `docs/BETA_ROADMAP.md`, `docs/BETA_ROADMAP_INPUT.md`, and `docs/MAINTENANCE.md`.

## Run The Editor

Build `Demo` and run:

```powershell
.\x64\Debug\Demo.exe
```

The editor can create/load projects, edit scenes, enter play mode, and build a playable project package.

Sample content lives in `Samples/RetroPSXVerticalSlice`. Open its `.meproj` file from the startup screen to inspect the current public-alpha vertical slice.

## Project Workflow

### Create Or Load A Project

Launch the editor and use the startup screen to create or open a project. Project paths are stored as project-relative paths where possible, and new projects create default settings plus `Config/input_bindings.json` for the gameplay input map.

### Import Assets

Use the editor asset/import workflow for models, textures, audio, and Lua scripts. Editor-created Lua scripts live under `Assets/Scripts`, and scenes should store script paths such as `Assets/Scripts/Player.lua`. Project scans create `.meta` sidecar files with stable GUIDs and ignored `.mini/cache/imports` artifacts; scenes and prefabs save readable project-relative paths plus GUID fallbacks where metadata exists.

For source-control-safe asset moves outside the editor, preview with `tools/plan-asset-move.ps1`, then move with `tools/move-asset.ps1 -ReportPath ...`. The smoke wrapper `tools/run-asset-move-smoke.ps1` exercises the same move/reference rewrite pipeline on a disposable project copy.

### Create A Lua Script

Create a Lua file in the project scripts/assets area and attach it with `ScriptComponent`. A minimal script:

```lua
function OnStart()
    print("MiniEngine script started")
end

function OnUpdate(dt)
    local rotation = Transform.GetRotation()
    Transform.SetRotation(rotation.x, rotation.y + dt * 45.0, rotation.z)
end
```

Lua APIs currently include engine-provided access to common systems such as Transform, Input, Physics, Entity, Material, Light, Audio, Scene, Save, Dialogue, and Runtime UI. Each loaded script receives its own environment so script globals and lifecycle functions do not collide across entities.

Use `Scripts > Script Errors` to see Lua load/runtime failures grouped by entity and script. The editor script popup includes starter templates for player movement, trigger/interactable logic, runtime UI callbacks, and save/load checkpoints. Shared source templates live under `Samples/Templates/Lua`.

The Scene creation dialog also includes a Retro PSX starter template with a simple player/camera/interactable/save loop. The Scene view Retro PSX toggle renders through a configurable low-resolution framebuffer, nearest texture sampling, color banding/dithering, fog, and optional vertex snapping.

Physics/navigation now includes AABB collider queries, Lua raycasts, waypoint graph links, agent waypoint authoring, and a lightweight wander/population component. Audio now includes listener components, spatial source controls, mixer bus foundations, Lua source controls, and audio asset preview in the asset browser.

### Enter Play Mode

Open a scene in the editor and use the play-mode controls. Play mode should use the serialized scene state and engine systems without requiring source edits.

### Build A Project

Use the editor Build Settings panel (`Ctrl+B`) to choose a build profile, startup scene, runtime resolution, render profile, asset/script copy behavior, and debug-console overlay setting, then click `Build Project` or press `Ctrl+Shift+B`.

Command-line package build:

```powershell
.\x64\Debug\Demo.exe --build-project path\to\Project.meproj
```

The package writes `Game.exe`, copied dependencies, `Config/runtime.cfg`, `Config/runtime_manifest.json`, `Config/package_validation.json`, `Logs/package_report.txt`, and `Logs/package_summary.md` under the selected output folder. Development/Release packages prefer release DLLs from `vcpkg_installed/x64-windows/bin` and fail validation if debug DLLs are included. Runtime launches then write `Logs/runtime.log`, `Logs/runtime_metrics.json`, and `Logs/diagnostic_events.jsonl`. Top-level fatal exceptions also write `Logs/fatal_error.json` for diagnostic bundles. See `docs/PACKAGING.md`.

## Known Limitations

- Windows/OpenGL/SDL/Visual Studio is the primary supported path.
- Build dependency restoration is documented but not yet CI-enforced.
- Asset GUID metadata, import cache metadata, scene/prefab GUID fallback fields, command-line reimport/repair, and first-pass editor move/rename controls exist. Drag/drop and richer importer settings are still future polish.
- Public alpha has an auditable candidate gate, but it is not certifiably ready until manual GUI/package/clean-machine evidence is recorded and `tools/alpha-release-candidate.ps1 -RequireManual` passes.
- Machine tuning is CPU-side and machine-local. It chooses allocator and worker-count settings, but GPU timing and historical charts are still future work.
- Scene, prefab, project, and asset metadata schemas are frozen for beta version 1, with migration fixture reports for legacy and warning-path coverage.
- Optional guided onboarding now has richer template metadata, startup template selection, shared Lua starter scripts, generated project onboarding state, reactive next-step reporting, an in-editor guide panel, a first-game tutorial, and no-launch validation.
- Lua script hot reload and error UX now have grouped editor diagnostics and generated API docs, but still need external beta feedback.
- Retro PSX mode has beta stats and no-launch renderer audits; affine texture warping and deeper material specialization remain follow-up work.
- Physics is still a simple custom AABB controller/query layer, not a full production physics engine.
- Audio mixer settings are runtime/session state until project-level audio settings are added.
- Packaging is usable for local Windows project builds and has static package audits, but still needs validation on actual clean machines.
- Documentation is early and will expand as milestones land.

## Contributing

Read `AGENTS.md` before changing the project. It captures the roadmap order, coding standards, build rules, serialization rules, and review checklist.
