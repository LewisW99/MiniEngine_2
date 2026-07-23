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
