# Migration Notes

Track scene, prefab, save-game, and project format changes here.

## Scene Format Version 1

Introduced during the M2 core safety pass.

### Saved Fields

Scene files now include:

```json
{
  "format": "MiniEngineScene",
  "version": 1,
  "entities": []
}
```

Each saved entity also includes:

```json
{
  "id": 0,
  "generation": 1
}
```

### Compatibility

Legacy scenes without a `version` field still load. During load, MiniEngine logs that the file is legacy and builds an old integer ID to new generational `Entity` map.

### Reference Remapping

The scene loader remaps serialized entity references through the old-id map for:

- `CameraFollowComponent::target`
- `NavWaypointComponent::links`
- `NavAgentComponent::waypointEntities`
- `NavAgentComponent::targetEntity`

Missing references become invalid entity handles and emit a warning.

### Notes For Future Changes

When changing serialized component fields:

1. Bump the scene version if old files need special handling.
2. Keep old field names readable where practical.
3. Add a migration note here.
4. Add or update a test in `Tests/AllocatorTests.cpp` or the future serialization test suite.

### Optional M11/M12 Component Fields

M11/M12 added optional fields to scene and prefab component payloads without bumping the scene version because old files continue to load through defaults:

- `physics.velocity`, `physics.useGravity`, `physics.groundHeight`, `physics.jumpImpulse`, `physics.slopeLimitDegrees`, and `physics.stepOffset`
- `audioSource.pitch`, `audioSource.minDistance`, `audioSource.maxDistance`, and `audioSource.bus`
- `audioListener.active` and `audioListener.gain`
- `population.active`, `population.behavior`, `population.moveSpeed`, `population.wanderRadius`, `population.retargetSeconds`, and `population.despawnDistance`

Older scenes missing these fields use component defaults.

### Optional M13 Animation Fields

M13 added optional animation payload fields to scene, prefab, and save-game data without bumping the scene version because older files continue to load through defaults:

- `animation.animationAsset` and legacy alias `animation.asset`
- `animation.speed`
- `animation.events[]` with `name`, `time`, `luaFunction`, and `audioPath`

Saved animation events reset their runtime `fired` state on load. Older scenes missing these fields use an empty animation asset, speed `1.0`, and no events.

### Optional M14 Project Build Profile

Project files may now include `buildProfile`:

```json
{
  "buildProfile": {
    "profile": "Development",
    "windowWidth": 1280,
    "windowHeight": 720,
    "fullscreen": false,
    "renderProfile": "Modern",
    "copyAssets": true,
    "copyScripts": true,
    "includeDebugConsole": true
  }
}
```

Older `.meproj` files load with the defaults above. Packaged builds also write `Config/runtime.cfg` and `Config/runtime_manifest.json` from this profile.

### M18 Explicit Migration Entry Points

M18 added explicit migration gates for scene, prefab, and project files:

- Scene loaders now accept object roots and legacy array roots, stamp migrated data as `MiniEngineScene` version `1`, and reject newer unsupported versions with a warning.
- Prefab saves now write `format: MiniEnginePrefab` and `version: 1`; prefab loads warn on legacy unversioned files and reject newer unsupported versions.
- Project saves now write `format: MiniEngineProject` and `version: 1`; project loads warn on legacy unversioned `.meproj` files and reject newer unsupported versions.
- Entity reference remapping now validates serialized IDs before remapping so malformed reference lists warn and skip invalid entries instead of throwing through `json.hpp`.

These are migration entry points rather than schema bumps. The persisted scene schema remains version `1`.

### M29 Asset GUID Reference Fallbacks

M29 added optional GUID fields beside existing asset path fields without bumping the scene or prefab version. Existing path-only data still loads.

Scene fields that may now include GUID fallbacks:

- `mesh.guid`
- `material.albedoTextureGuid`
- `script.guid`
- `audioSource.guid`
- `animation.animationAssetGuid`
- `runtimeUI.textureGuid`

Prefab fields that may now include GUID fallbacks:

- `mesh.guid`
- `material.albedoTextureGuid`
- `script.guid`
- `audioSource.guid`
- `animation.animationAssetGuid`

Load order is path-first for compatibility. If a stored path is missing and the GUID exists, MiniEngine scans project `.meta` sidecars and uses the matching `importedPath` or `sourcePath`.

### Professional Editor Feature Schema Version 2

The lighting/materials/VFX/post-processing editor upgrade bumps scene and prefab files to version `2`. Version 2 remains backward-compatible with version `1` files: missing fields use component defaults, legacy path fields remain readable, and unknown future versions are still rejected clearly.

New serializable component payloads:

- `staticScene`: static-lighting inclusion, lightmap size, GI contribution, baked shadow flags, generated lightmap atlas path, UV scale/offset, and baked color.
- `environment`: ambient/sky color, optional skybox path, fog settings, exposure, time of day, GI bounce controls.
- `postProcessVolume`: global/volume override flags, bloom, exposure, contrast, saturation, vignette, chromatic aberration, color grading, LUT path, tonemapping, and depth-of-field settings.
- `particleEffect`: preview/play state, duration, looping, emission rate, color, size, speed/spread, and optional texture path.
- `scenePersistence`: persistent object flags, persistence key, save/restore hooks, and scene transition callbacks.

Expanded component payloads:

- `material`: normal, roughness, metallic, ambient occlusion, emission, height maps, map toggles, tiling, offset, tint, opacity, blend mode, two-sided rendering, and emission strength.
- `light`: light type, realtime/baked/mixed mode, range, spot angle, area dimensions, shadow mode, bake inclusion, lightmap size, bounce count, ambient occlusion, fog contribution, and generated lightmap path.
- `script`: Lua/visual logic mode, visual graph path, and event toggles for start, update, collision, trigger, input, and scene-loaded callbacks.

The runtime/editor component registry was extended for the new components. Old scenes and prefabs do not require migration beyond the existing version gate; newly saved files will carry `version: 2`.

### Package Validation Version 2

Package validation reports now use `MiniEnginePackageValidation` version `2`. Version 2 adds package size and dependency-policy evidence:

- `dependencyPolicy`
- `packageBytes`
- `dynamicLibraryBytes`
- `copiedDllCount`
- `skippedDebugDllCount`
- `debugDynamicLibraries`

Development and Release packages should report `dependencyPolicy: release-only` and an empty `debugDynamicLibraries` array. DebugGame packages remain debug-permissive for local development.

## Pending Migration Work

- Prefab entity references need the same explicit remap behavior as scenes if prefab references expand beyond a single entity.
- Save-game references need an audit once save slots persist entity handles or scene object links.
- Asset GUID references are additive in version `1`; a future schema bump can make GUIDs primary once editor asset moves are GUID-aware.

## Beta Schema Freeze

B5 freezes the beta-facing schema contract in `docs/BETA_SCHEMA.md`:

- Project and asset metadata versions remain `1`.
- Scene and prefab versions are `2` after the professional editor feature schema upgrade.
- Runtime manifest version remains `2`.
- Package validation version remains `2`.
- Future versions should fail clearly until an explicit migration is written.

`tools/run-migration-fixtures.ps1` writes the current migration fixture report and covers legacy array-root scenes, unversioned project/scene/prefab roots, asset GUID fallback, old-ID entity reference validation, missing reference warnings, and unknown component warnings.

## RC Phase 4 Registration, Serialization, And Cooking

Scene and prefab authoring formats remain at version `2`, but version `2` now carries a `componentVersions` object. Loads use explicit `0 -> 1 -> 2` migrations; unsupported steps and future versions fail with a diagnostic. Transform and Tag serialization now run through the shared registered serializer layer. Unknown entity fields are reported rather than silently accepted.

Scene and prefab saves use a temporary file, flush and parse validation, replacement rename, and at most three timestamped `.recovery.*` backups. These are authoring files. They are distinct from runtime cooked data.

Asset metadata advances from version `1` to version `2`. The editor migrates sidecars during scan and adds:

- `settingsHash`
- `outputs`
- deterministic string-only `dependencies`

Existing GUIDs are retained. Invalid dependency/output entries are reported and removed during migration. Source hash, settings hash, importer version, and cache existence determine whether import artifacts are regenerated.

Cooked packages use `MiniEngineCookedAssetManifest` version `1` and `MECOOKED` envelope version `1`. A cooked manifest records platform/profile, GUID, source/settings/output hashes, importer version, dependencies, and package-relative output paths. `MiniEnginePlayer` rejects newer versions, malformed records, missing/cyclic dependencies, invalid payload lengths, and paths escaping the package root.

## RC Phase 6 Optional Script Fields

Scene and prefab version `2` add optional `ScriptComponent` fields without a format bump: package mode, `OnCreate`, `OnEnable`, `OnFixedUpdate`, `OnDisable`, `OnDestroy`, `OnEvent`, and `preserveStateOnReload`. Version-2 files without them use safe Lua 2.0 defaults. Runtime references, environments, debugger state, and lifecycle flags remain runtime-only. Cooked Lua payloads are real Lua bytecode and retain symbols unless metadata explicitly requests stripping.


## RC Phases 11–12 Component Fields

Scene/prefab format remains version `2`. `componentVersions.LightComponent` and `componentVersions.PostProcessVolumeComponent` advance to `2`; the additions are optional and old files use defaults.

`LightComponent` version 2 adds spot inner angle, layer mask, shadow bias/normal bias, requested shadow resolution, and static-shadow-cache policy. `PostProcessVolumeComponent` version 2 adds per-property override bits, bloom threshold/soft knee, and FXAA. Existing `spotAngle` remains the outer cone. Existing LUT paths remain valid and may now reference `.cube` assets.

Lightmap manifests advance to `MiniEngineLightmapBake` version `2` with input hash, linear colour-space declaration, geometry/AO/padding policy, generated-chart diagnostics, and atomic cache recovery. Version-1 atlas paths remain readable as ordinary texture references, but rebaking is recommended to gain deterministic cache validation.


## RC Phase 13 Runtime Gameplay Fields

Scene/prefab format remains version `2`. `componentVersions.AnimationComponent` advances to `3`; missing Phase 13 fields retain their runtime defaults.

Animation version 3 adds named states, transitions, typed parameters, animation events, root-motion policy, skeletal hierarchy, per-bone tracks, and runtime palette inputs. Existing single-clip transform animation remains readable. Runtime palette matrices, transition timers, imported-resource handles, and preview state are not persisted.

Phase 13 also adds optional backward-compatible fields for collider body/shape data, navigation agent dimensions/replanning, audio bus/priority/streaming, retained UI layout/focus/value state, and hierarchy parent/activation. Serialized hierarchy parents use old entity IDs and are remapped to generational handles during load. Missing or stale parents become roots with a warning; cycles are rejected.

## Phase 15 Package And Crash Evidence Schemas

Project buildProfile accepts optional cookReferencedOnly and explicitLooseAssets values. Older projects retain compatible defaults. Development and Shipping packages write MiniEnginePackageManifest version 1; package identity changes whenever a covered payload hash or policy field changes.

Fatal reports now use MiniEngineFatalError version 3. Version 3 changes diagnostic path fields to package-relative or redacted values. Crash reports are evidence artifacts rather than project save data, so old reports remain readable and are not rewritten.

## Prefab schema 2 to 3 (Post-RC Phase 25)

Prefab schema 3 adds explicit `nested` and `overrides` arrays. Each nested entry records a project-relative source and JSON-pointer target; each override records a stable ID, JSON-pointer path, explicit state and deterministic order. Schema 2 documents migrate by adding empty tables, retaining all payload/component data, and writing the original to `<name>.prefab.v2.bak` before atomically publishing version 3. Future versions, dependency cycles, missing sources, conflicted overrides, and invalid targets are rejected before an instance is mutated.

## Animation component version 3 to 4 (Post-RC Phase 28)

Scene and prefab container versions do not change. `componentVersions.AnimationComponent` advances to `4`.

Animation version 4 adds optional state `trimStart`/`trimEnd` and transition `priority`/`canInterrupt` fields. Version-3 documents load with full-duration clips, priority `0`, and interruption enabled, preserving previous playback and first-valid-transition behavior. Newly saved documents persist the authoring fields. Runtime playback bounds, active-transition state, cross-fade timers, preview selection, imported-resource handles, and skinning budget diagnostics remain transient and are reconstructed from the active state.

# Dialogue component schema 1 to 2

Phase 30 adds optional speaker, localizationKey, nextEntryId, eventName, luaFunction, and visualGraphEvent fields to dialogue rows. Schema-1 scenes and prefabs remain valid: missing fields load as empty values and nextEntryId loads as zero (end of branch). Saving writes schema 2.
