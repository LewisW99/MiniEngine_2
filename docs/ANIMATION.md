# Animation Foundation

MiniEngine M13 keeps animation intentionally small and stable before any full skeletal runtime.

## Static Mesh Import

The Assimp import path now handles:

- multiple meshes in one imported scene
- per-node transforms baked into imported vertex data
- material slot indices stored per submesh
- diagnostics when skinned meshes, bones, or animation clips are detected

Current rendering still draws the combined static mesh path. Submesh/material-slot rendering is metadata-ready but not yet a full material assignment UI.

## Transform Animation

`AnimationComponent` supports:

- `animationAsset`
- `playing`
- `loop`
- `speed`
- `currentTime`
- transform keyframes for position, rotation, and scale

The inspector can add transform keys from the selected entity's current transform at the current animation time.

## Animation Events

Animation events support:

- event name
- event time
- Lua callback function
- audio path

When playback crosses an event time, MiniEngine publishes an engine event. Lua callbacks invoke the named function in that entity's isolated script environment. Audio events play through `AudioSystem::PlayOneShot`.

## Skeletal Animation Status

M13 records the scope rather than pretending skeletal animation is complete. Assimp skeletal data is detected and reported in importer diagnostics. The recommended future path is glTF-first skeleton/clip loading, followed by a small clip player before any animation graph work.
