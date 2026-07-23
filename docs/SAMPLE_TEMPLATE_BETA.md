# Sample And Template Beta Workflow

The beta sample is the proof that MiniEngine can make a small game-shaped project, not just a list of engine systems.

## Retro PSX Vertical Slice

The sample covers:

- Retro PSX build profile.
- Player/camera movement components.
- Runtime UI prompt.
- Lua interaction with save/load persistence.
- Audio feedback on interaction.
- A small imported OBJ mesh, PNG texture, and WAV audio cue with metadata sidecars.
- Development and Release package profile expectations in `Config/package_profiles.json`.

The objective loop is intentionally tiny:

1. Open `Samples/RetroPSXVerticalSlice/RetroPSXVerticalSlice.meproj`.
2. Enter play mode.
3. Move near the orange cube.
4. Press the Interact action.
5. Confirm the audio cue plays and `Saves/slot1.json` records progress.
6. Quit and reload the project or packaged runtime.
7. Confirm the saved flag is read on startup.

## Templates

`Samples/Templates` currently carries metadata for:

- `Blank3D`: a minimal empty 3D project.
- `LuaGameplay`: a script-first gameplay starter.
- `GuidedFirstGame`: optional onboarding with a checklist and starter scripts.

The startup screen consumes these as a lightweight first pass. A richer in-editor gallery/tutorial overlay can use the same metadata later.

The startup screen now has a lightweight template selector for new projects. Guided templates write starter scripts to `Assets/Scripts`, persist template intent in the project file, and write `Config/onboarding.json` so future UI can restore progress.

For reactive status:

```powershell
.\tools\write-onboarding-status.ps1 -ProjectPath .\Path\To\Project\Project.meproj
```

That report tells the user the next unfinished checklist step, the relevant tutorial, and the relevant troubleshooting page.

## Validation

```powershell
.\tools\run-sample-template-smoke.ps1
```

This no-launch smoke validates template metadata and audits the sample for imported model/texture/audio assets, Lua objective logic, runtime UI, audio feedback, and package profile coverage.

Template metadata should also pass:

```powershell
.\tools\validate-project-templates.ps1
.\tools\run-onboarding-template-smoke.ps1
```

## Remaining Beta Evidence

Before a beta tag, capture:

- Fresh screenshots or short clips of the editor Scene view and packaged runtime.
- One Development package validation.
- One Release package validation.
- A clean-machine run that confirms runtime logs, metrics, and diagnostics are produced outside the source tree.
