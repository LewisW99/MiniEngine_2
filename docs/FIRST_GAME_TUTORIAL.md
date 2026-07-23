# First Game Tutorial

This is the beta-facing path for a new MiniEngine user making a tiny Lua-driven 3D game.

## Goal

Create a project, move a player, trigger one interactable, show one UI prompt, save progress, and package a Development build.

## Steps

1. Create a project from `Guided First Game` on the startup screen and leave `Start guided onboarding` enabled.
2. Keep scripts under `Assets/Scripts`.
3. Add a player entity with Transform, Collider, optional Physics, Tag `Player`, and a ScriptComponent using `Assets/Scripts/PlayerController.lua`.
4. Add an interactable entity with Transform, Collider marked as trigger, Tag `Interactable`, and a ScriptComponent using `Assets/Scripts/TriggerInteractable.lua`.
5. Add a Runtime UI prompt or button entity and attach `Assets/Scripts/RuntimeUIPrompt.lua` for callback examples.
6. Add a checkpoint/save entity and attach `Assets/Scripts/SaveLoadPoint.lua`.
7. Enter play mode, move, interact, and check the `Script Errors` panel.
8. Save the scene, close and reopen the project, then enter play mode again.
9. Open Build Settings, choose `Development`, save settings, and build the project package.
10. Launch the package during manual beta QA and attach logs/metrics to the evidence pass.

## Reactive Check

Generate the current guide status at any point:

```powershell
.\tools\write-onboarding-status.ps1 -ProjectPath .\Path\To\Project\Project.meproj
```

The Markdown report tells you which checklist item is next and which tutorial or troubleshooting page to open.

## Troubleshooting

- If a script is missing, confirm the path starts with `Assets/Scripts/` and read `docs/TROUBLESHOOTING_MISSING_SCRIPTS.md`.
- If a script fails to load, open `Scripts > Script Errors` and read `docs/TROUBLESHOOTING_SCRIPT_ERRORS.md`.
- If a button callback does nothing, confirm the Runtime UI component points at a Lua function that exists in the assigned script.
- If saving fails, confirm the project has a writable `Saves` folder and the slot name does not contain path separators.
