# Render Profiles

Render profiles are versioned `.renderprofile` assets. They select rendering style independently from the Low, Balanced, High or Ultra machine budget. The viewport Profile dropdown previews a style; the separate Quality control layers resource limits without replacing that style. **Tools > Render Profiles** opens the full editor for cloning, editing, validating, applying and saving project-local copies.

## Modern family

Modern Low, Balanced, High and Ultra share one bounded metallic/roughness PBR path. Materials consume base colour, tint, normal, metallic, roughness, ambient occlusion, emission, opacity/cutout, tiling/offset and two-sided state. Base-colour and emission textures use sRGB sampling; data maps remain linear. Height/parallax is hidden until a validated implementation exists.

A scene Environment supplies sky colour, ambient light, exposure and fog. Its optional Skybox/LUT texture is treated as an equirectangular global environment texture for reflection contribution. Opaque and cutout items sort front-to-back by stable pipeline/material keys; transparent and overlay items sort deterministically with overlays last. Transparency is conventional alpha blending and therefore does not provide order-independent transparency or perfect intersecting-surface composition.

Modern Low renders at 0.75 internal scale with a small light/shadow budget. Balanced uses native scale and medium budgets. High and Ultra raise the declared light/shadow limits while retaining the same renderer and material model. Full multi-light/shadow enforcement belongs to the Phase 11 lighting implementation; the profile fields already provide its stable budget contract.

## Retro family

The shipped data assets are PSX Authentic, PSX Clean, Low-Poly Unlit, Pixel 3D and Early-3D Smooth. Each declares exact internal resolution, nearest/integer upscale behavior, mipmap/filtering policy, texture budget, vertex snap strength, shading style, colour levels, dither matrix, fog and cost. These are descriptive aesthetics, not claims of cycle-accurate hardware emulation.

PSX Authentic uses 320x240, strong vertex snapping, a 256px texture budget, 24 colour levels, 4x4 ordered dithering and distance fog. PSX Clean uses 426x240, gentler snapping and a 512px budget. Low-Poly Unlit uses 640x360 unlit flat shading. Pixel 3D combines 320x180 with stable PBR geometry. Early-3D Smooth uses 640x480 vertex lighting, smoother geometry and fog.

Affine UV warp is an opt-in experimental screen-space quantization approximation and emits a validation warning. Source textures are never destructively resized: the compatibility inspector lists imported textures exceeding the active budget. Overdraw, vertex-density, texture-resolution and colour-band views are authoring-only shader views and never lower the editor UI resolution. Integer scaling letterboxes the scene target while ImGui remains full resolution.

Build Settings stores a stable profile asset ID. Packaging copies the built-in `RenderProfiles` directory, and runtime retains migration compatibility with the old `Modern` and `RetroPSX` values. The Retro PSX vertical slice selects `psx-clean`, so its style is reproduced by the packaged profile asset rather than direct renderer booleans.
