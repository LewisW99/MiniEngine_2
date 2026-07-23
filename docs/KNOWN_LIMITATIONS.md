# Known Limitations

MiniEngine is still an alpha-bound engine/editor. These limitations should be visible in release notes rather than hidden.

## Public Alpha Limitations

- Windows is the only supported target.
- Visual Studio 2026 is the supported source-build path.
- Clean-machine package/runtime launch still needs repeated validation before a public binary.
- The editor UI is functional but not fully polished; undo/redo coverage is not complete.
- Asset import coverage is basic, though the bundled sample now includes small repo-owned model, texture, and audio assets.
- Machine tuning is local to each PC; generated `engine.cfg` and tuning reports should not be shared as project data.
- Retro PSX rendering is an optional profile, not a hardware-accurate PlayStation renderer.
- Scene-view GPU timing is optional and driver-dependent; runtime memory telemetry exists on Windows, but long-run stability captures still need real beta evidence.
- Guided onboarding has startup template selection, metadata, scripts, validation, generated onboarding state, reactive status reports, and an in-editor guide panel, but it still needs screenshot-backed external user validation.
- CI coverage exists in shape, but hosted Windows dependency restore and clean package execution still need real runner validation.
- Lighting, materials, post-processing, VFX, and visual scripting now have editor/runtime data contracts and polished authoring panels. Baked lighting writes a deterministic lightmap atlas/manifest, particles render as GPU point sprites, asset thumbnails write cache images, runtime post volumes blend supported settings, visual scripts execute simple event/action JSON graphs, and scene transitions preserve tagged persistent objects.

## Beta/V1 Limitations To Resolve

- Broader editor workflow QA: create, load, save, play, package, relaunch.
- More migration regression fixtures for old project/scene/prefab data.
- More realistic imported asset sample coverage beyond the tiny repo-owned beta assets.
- Public docs need screenshots or short walkthrough captures before a polished release page.
- Production-grade GI quality, UV unwrapping, shadow maps, thumbnail UI image presentation, textured particle materials, full post-process ping-pong in the editor viewport, a node-canvas visual script editor, and broad scene-transition coverage remain beta/V1 work.
