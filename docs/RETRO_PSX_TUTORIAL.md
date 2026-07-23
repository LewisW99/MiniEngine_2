# Retro PSX Tutorial

Retro PSX mode is a stylized render profile, not a hardware-accurate PlayStation emulator.

## Enable The Preview

1. Open a scene.
2. In the Scene view, enable the Retro PSX toggle.
3. Pick an internal resolution preset such as `320x240` or `426x240`.
4. Enable nearest texture filtering, color banding, ordered dithering, and fog as needed.

## Recommended Scene Setup

- Use low-poly meshes.
- Prefer flat or low-resolution textures.
- Keep materials simple and avoid glossy values.
- Use fog to hide distance and strengthen the late-90s look.
- Keep UI and editor overlays outside the retro post-process path.

## Current Features

- Modern and Retro PSX render profiles.
- Low-resolution framebuffer with nearest-neighbour upscale.
- Runtime texture filtering switch.
- Color quantization and ordered Bayer dithering hooks.
- Distance fog.
- Configurable projected vertex snapping.

## Current Limits

- Affine UV warping is scaffolded, but not yet a dedicated material shader path.
- Retro settings are preview/build-profile settings, not a complete per-project render settings asset yet.
- Use `docs/RENDERER_BETA.md` for the current capture checklist and renderer beta QA contract.
