# Renderer Beta Contract

MiniEngine beta renderer work is about stability and visibility, not renderer sprawl.

## Current Contract

- GL handles owned by `Renderer`, `Shader`, `Mesh`, and `ResourceManager` use move-only RAII wrappers.
- The scene view reports draw calls, visible/submitted meshes, triangles, texture binds, material switches, render target size, and GPU frame timing when the driver supports timer queries.
- GPU timing is optional. If timer queries are unavailable or a result is not ready, the renderer reports safe fallback values instead of blocking the frame.
- Retro PSX remains a project/build-profile choice through `buildProfile.renderProfile`.
- In editor texture rendering, Retro PSX scene color is upscaled before editor debug overlays are drawn, so grid/debug/light gizmo overlays are not part of the retro post effect.

## Retro PSX Capture Checklist

Before claiming a Retro PSX sample pass:

1. Open `Samples/RetroPSXVerticalSlice/RetroPSXVerticalSlice.meproj`.
2. Enable Retro PSX preview in the Scene view.
3. Confirm the scene uses low-resolution nearest upscale, color banding/dither, and optional fog/vertex snap settings.
4. Confirm runtime UI and editor overlays remain readable.
5. Enter play mode and interact with the sample.
6. Build Development and Release packages during manual beta QA.
7. Capture draw calls, mesh counts, triangle counts, texture binds, material switches, render target size, and average frame timing.
8. Attach runtime logs, `runtime_metrics.json`, and diagnostics if the packaged runtime behaves differently.

## Performance Targets

These are beta sanity targets for the sample, not hard promises:

- Low-end Windows PC: Development package opens, average frame time stays under 33 ms at 1280x720, and no repeated GL resource growth is observed.
- Mid-range Windows PC: Development package stays near 16.7 ms at 1280x720 with Retro PSX enabled and logs useful metrics.
- Editor: Scene view remains interactive while showing renderer stats and script/project health panels.

Use `tools/audit-renderer-beta.ps1` and `tools/run-renderer-beta-smoke.ps1` for no-launch renderer contract checks.
