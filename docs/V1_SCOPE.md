# MiniEngine V1 Scope

This is the frozen target for a credible first major release. Anything outside this list should move to a later milestone unless it fixes correctness, stability, data loss, build reliability, or a top crash.

## In Scope

- Visual Studio 2026 source build for `Debug|x64` and `Release|x64`.
- Working editor startup, project creation, project loading, scene save/load, play mode, and project packaging.
- Scene, prefab, and project files with explicit version fields and migration entry points.
- Asset metadata with stable GUIDs and clear missing-asset warnings.
- Isolated Lua script environments with readable script error state.
- Basic physics/collision queries, player controller, camera follow, runtime UI, save slots, and audio playback.
- Modern OpenGL renderer path plus optional Retro PSX profile.
- Retro PSX sample project that opens and packages locally.
- Public docs for build, dependencies, getting started, scripting, components, architecture, packaging, and known limitations.
- MIT license, changelog, version file, and release checklist.

## Out Of Scope For V1

- Runtime skeletal animation and skinning.
- Full PBR renderer.
- Cross-platform Linux/macOS support.
- Installer, marketplace, or plugin ecosystem.
- Full physics middleware replacement.
- Networked gameplay.
- Editor UI rewrite.
- Hardware-accurate PlayStation renderer.

## Release Gate

Before tagging v1:

- Build `Demo.vcxproj` cleanly.
- Run `tools/verify-debug-x64.ps1 -DemoOnly` when you need build-only verification.
- Run a clean solution build with `/m:1` or the documented safe build path.
- Open and package `Samples/RetroPSXVerticalSlice`.
- Launch the packaged build outside the source tree.
- Update `CHANGELOG.md`, `VERSION`, `README.md`, `docs/MILESTONE_STATUS.md`, and `docs/RELEASE_CHECKLIST.md`.
- Record known limitations rather than hiding them.
