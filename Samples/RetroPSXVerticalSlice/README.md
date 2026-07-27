# Retro PSX Vertical Slice

This sample is a small public-alpha project for checking MiniEngine's core workflow:

- low-poly built-in geometry
- one imported OBJ mesh
- one imported PNG texture
- one imported WAV cue
- player/camera components
- a Lua interactable
- runtime UI prompt
- save/load persistence
- audio feedback
- Retro PSX build profile

Open `RetroPSXVerticalSlice.meproj` from the MiniEngine startup screen. In the Scene view, enable Retro PSX preview to see the low-resolution, foggy, color-banded style. Enter play mode, move the player, and press the Interact action near the orange cube.

The orange cube runs `Assets/Scripts/SpinAndSave.lua`: it rotates, listens for the Interact action, saves a progress flag, and plays `Assets/Audio/sample_chime.wav`. The imported asset pillar uses `Assets/Models/sample_pillar.obj` and `Assets/Textures/sample_checker.png` to prove the model/texture path without making the sample heavy.

See `CAPTURES.md` for beta screenshot, clip, and runtime-metrics capture notes.

## Render profile

The sample build selects the packaged `psx-clean` render-profile asset. Rendering style is reproduced from that versioned asset; quality can be changed independently.
