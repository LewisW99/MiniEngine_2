# Architecture

MiniEngine is intentionally small and source-readable.

## Projects

- `Engine`: C++17 static library with ECS, renderer, scene serialization, asset services, Lua runtime support, audio, physics, navigation, jobs, and runtime systems.
- `Demo`: editor shell and current runtime launcher.
- `Tests`: regression executable for fragile foundation systems.
- `Engine/ThirdParty/lua`: vendored Lua project built as an Engine dependency.

## Boundaries

`Engine/` must not include `Demo/` headers. Editor project state is passed through engine-level services such as `ProjectContext`.

The current `Demo` executable hosts both editor and runtime launch paths. A separate runtime-player project remains a future packaging milestone.

## Data Flow

Scenes serialize entities and components to JSON with a scene format version. Entity handles are generational at runtime. Scene load performs old-ID to new-handle remapping for serialized entity references.

Asset metadata uses `.meta` sidecars with GUIDs and project-relative paths. Scene and prefab asset references remain path-readable, with GUID fallback fields for common moved-asset recovery.

## Threading

The job system exposes handle/shared-state lifetime instead of raw owning job pointers. Waiters and workers must never read freed job state.

## Rendering

Rendering is OpenGL/SDL/GLEW today. The modern path remains the default. Retro PSX is an optional render profile layered on top through settings, shaders, and a low-resolution framebuffer.
