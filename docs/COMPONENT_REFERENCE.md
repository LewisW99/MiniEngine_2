# Component Reference

This is the public-alpha component map. Field names follow scene serialization where practical.

## Core

- `TransformComponent`: position, rotation, scale.
- `TagComponent`: lightweight string tag for lookup and validation.
- `MeshComponent`: mesh path such as `builtin://cube` or a project-relative model path.
- `MaterialComponent`: base color, specular/shininess compatibility fields, albedo/normal/roughness/metallic/AO/emission/height maps, tiling, offset, tint, opacity, blend mode, two-sided rendering, and emission strength.
- `LightComponent`: directional, point, spot, area, and ambient lights with realtime/baked/mixed modes, intensity, color, range, spot angle, shadows, lightmap size, bounce count, ambient occlusion, fog contribution, and bake inclusion.
- `StaticSceneComponent`: marks entities as static, controls baked-lighting inclusion, GI contribution, receive-lightmap behavior, baked shadows, per-object lightmap size, generated atlas path, UV scale/offset, and baked color.
- `EnvironmentComponent`: ambient color, sky color/skybox path, global fog, exposure, time-of-day hook, and GI/bounce lighting defaults.

## Gameplay

- `PhysicsComponent`: enabled, mass, velocity, gravity, ground height, jump impulse, slope limit, step offset.
- `ColliderComponent`: half extents, static flag, collision mode, layer, mask.
- `PlayerControllerComponent`: move and look speed.
- `CameraFollowComponent`: target entity, distance, height, smoothness.
- `ScriptComponent`: component-based Lua or visual scripting mode, project-relative Lua/graph path, runtime enabled/error state, and event toggles for start, update, collision, trigger, input, and scene-loaded logic.
- `ScenePersistenceComponent`: persistent-across-scene flag, save/restore state flags, persistence key, and transition event hooks used by the runtime scene transition manager.

## UI And Dialogue

- `RuntimeUIComponent`: canvas/text/button/image data, anchoring, Lua callback argument, colors, visibility.
- `DialogueComponent`: simple dialogue entries and next-entry ID.

## Audio

- `AudioListenerComponent`: active listener and gain.
- `AudioSourceComponent`: audio path, loop, play-on-start, volume, pitch, spatial settings, distance range, bus.

## Lighting, Effects, And Post Processing

- `PostProcessVolumeComponent`: global or volume-based post-process overrides with priority, blend distance, bloom, exposure, contrast, saturation, vignette, chromatic aberration, color grading, LUT path/intensity, tonemapping, and depth of field. Runtime blending currently applies exposure, contrast, saturation, vignette, and chromatic aberration.
- `ParticleEffectComponent`: GPU point-sprite effect preview/play state, play-on-start, duration, looping, emission rate, start/end color, size, speed, spread, and optional texture path.

## Navigation And Showcase

- `NavWaypointComponent`: waypoint links.
- `NavAgentComponent`: waypoint list, target entity, movement mode, speed, loop, active state.
- `PopulationComponent`: lightweight idle/wander showcase behavior.

## Animation

- `AnimationComponent`: animation asset path, transform clip keys, playback state, speed, events, Lua/audio event hooks.
