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
- Lighting, materials, post-processing, VFX, and visual scripting now have editor/runtime data contracts and polished authoring panels. Baked lighting writes a deterministic lightmap atlas/manifest, particles render as GPU point sprites, asset thumbnails write cache images, runtime post volumes blend supported settings, visual scripts compile versioned typed node graphs to the existing VM, and scene transitions preserve tagged persistent objects.

## Beta/V1 Limitations To Resolve

- Broader editor workflow QA: create, load, save, play, package, relaunch.
- More migration regression fixtures for old project/scene/prefab data.
- More realistic imported asset sample coverage beyond the tiny repo-owned beta assets.
- Public docs need screenshots or short walkthrough captures before a polished release page.
- Production-grade GI quality, UV unwrapping, shadow maps, thumbnail UI image presentation, textured particle materials, full post-process ping-pong in the editor viewport, and broad scene-transition coverage remain beta/V1 work.

## Phase 17 Certification Boundaries

- External clean-VM, production-signing, GPU-vendor, reference-PC, long-soak, device restore/resize/fullscreen, and external-beta evidence remains pending.
- Shipping currently includes debug shader source files because the renderer initializes that shader path unconditionally; debug UI and debug DLLs are stripped. Data-driven shader reachability is planned after RC.
- Visual Studio and CMake share x64 output folders. Rebuild the authoritative Visual Studio solution and recreate the package after switching build systems, because executable byte hashes can change.
- The deterministic render fixtures are comparator infrastructure, not proof of identical rendering on NVIDIA, AMD, and Intel hardware.


## Post-RC editor/search/visual graph boundaries

- `SceneSerializer.h` and `PrefabSerializer.h` remain large measured header-only compatibility surfaces. Phase 19 extracted the visual graph model implementation and records explicit serializer exceptions; a later serializer extraction must preserve fixture/migration behavior and measure ABI/compile impact first.
- Automated tests cover graph-model transactions, indexing, IR compilation, and 2,000-node culling. Actual ImGui drag feel, IME composition, DPI scaling, reduced-motion presentation, and GPU-backed execution-pulse rendering still require the documented manual desktop mission.
- Incremental search publication is frame-budgeted and cancellable. It is not a separate worker thread; the bounded queue prevents partial-index exposure and frame-scale work, while future profiling may justify a worker-owned immutable index build.
