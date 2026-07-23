# Tutorial: Create Your First Project

Goal: create a new MiniEngine project and save a scene without touching engine source.

## Steps

1. Launch `Demo.exe`.
2. Choose `New Project` from the startup screen.
3. Pick a writable folder outside the engine source tree.
4. Name the project.
5. Choose a template:
   - `Guided First Game` for the friendliest first run.
   - `Lua Gameplay` for a script-first starter.
   - `Blank 3D` for a clean project.
6. Leave `Start guided onboarding` enabled if you want MiniEngine to write `Config/onboarding.json` and starter scripts.
7. Keep the generated folders:

```text
Assets/
  Scripts/
Config/
Scenes/
Saves/
```

8. Save the default scene as `Scenes/Main.scene`.
9. Close and reopen the project to confirm it loads.

## Validate Without Launching

```powershell
.\tools\validate-project-data.ps1 -ProjectRoots .\Path\To\YourProject
.\tools\inspect-script-paths.ps1 -ProjectPath .\Path\To\YourProject\YourProject.meproj
.\tools\write-onboarding-status.ps1 -ProjectPath .\Path\To\YourProject\YourProject.meproj
```

## Next

Continue with `docs/TUTORIAL_IMPORT_ASSETS.md`.
