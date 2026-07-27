# Runtime Gameplay Systems

Release-candidate Phase 13 turns the existing gameplay slices into explicit runtime services. These systems live in `Engine`; editor panels configure them but are not required by games.

## Physics

`PhysicsSystem` uses a bounded fixed step (60 Hz by default), retains the previous transform for render interpolation, and caps catch-up work. The RC backend is named `MiniPhysics deterministic fallback` behind `PhysicsBackendKind`; it is deliberately replaceable rather than presented as a third-party rigid-body engine.

Supported runtime behavior:

- static, dynamic, and kinematic bodies;
- box, sphere, and capsule colliders with transform scale;
- layer and mask filtering, solid contacts, and triggers;
- force and impulse accumulation, damping, gravity, and grounded state;
- ray, sweep, overlap, and character movement queries;
- paired `PhysicsContact` and `PhysicsTrigger` events;
- deterministic teardown through entity/component ownership.

Collider metadata remains backward compatible with the legacy `isStatic` field. New content should use `bodyType`.

## Skeletal animation

Model import retains bone names, weights, inverse bind poses, hierarchy, named clips, and per-bone tracks. `AnimationSystem` evaluates transition conditions, crossfades, events, optional root motion, and a bounded 64-matrix palette used by both scene and shadow shaders.

The editor can import clips from an animation asset and preview state, root-motion, and palette status. Lua exposes `Animation.Play`, `Animation.SetParameter`, and `Animation.SetRootMotion`; registered visual nodes share the same runtime state.

## Navigation

`NavMesh` is a bounded grid implementation with obstacle inflation, diagonal-corner safety, A* search, line-of-sight smoothing, debug-cell output, and cancellable `JobSystem` builds. `NavigationSystem` supports destination changes, periodic replanning, path following, and a waypoint fallback while no baked mesh is available.

This is an RC navigation baseline, not a full polygon/recast implementation. Geometry baking is intentionally isolated behind the navmesh API so the backend can evolve without changing `NavAgentComponent`.

## Audio

The miniaudio runtime supports Master, Music, SFX, UI, Ambience, and Voice buses, including gain, mute, pause, and ducking. Streaming sources use miniaudio streaming flags. Voice limits use explicit priority and stealing, and device loss can restart the engine while retaining diagnostic counters.

## Runtime UI

`RuntimeUILayoutEngine` is independent of ImGui. It provides canvas/reference scaling, anchors, horizontal/vertical layout, deterministic keyboard/gamepad focus movement, hit testing, and texture-keyed geometry batches. The current Demo adapter may use ImGui to display authoring/runtime previews, but the layout, input selection, and batching contracts are runtime-owned.

## Streaming and scene lifecycle

`AsyncLoader` performs bounded file I/O with priorities, cancellation, main-thread completion, reference counts, progress, and memory-budget eviction. `StreamingManager` activates registered chunks deterministically by distance.

Scene transitions load into a staged registry, validate, then commit transactionally. Failed or cancelled loads preserve the active world. `HierarchySystem` prevents cycles, updates parents before children, propagates activation, safely destroys subtrees, and remaps serialized parents on load.

## Acceptance project

`Samples/RuntimeGameplayAcceptance/RuntimeGameplayAcceptance.meproj` combines two scenes, capsule physics and triggers, navigation, animation events, Lua and visual logic, streamable audio, retained HUD/menu data, hierarchy, and Modern/Retro packaging profiles.

Validate and package from a developer shell:

```powershell
.\x64\Debug\Demo.exe --validate-project .\Samples\RuntimeGameplayAcceptance\RuntimeGameplayAcceptance.meproj
.\x64\Debug\Demo.exe --build-project .\Samples\RuntimeGameplayAcceptance\RuntimeGameplayAcceptance.meproj
.\Samples\RuntimeGameplayAcceptance\PackagedBuild\Game.exe
```

Generated package output is ignored and must not be committed.
