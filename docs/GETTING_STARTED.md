# Getting Started

This tutorial is the shortest path from a fresh checkout to a moving object.

## Build And Launch

1. Restore dependencies with `vcpkg install --triplet x64-windows`.
2. Open `MiniEngine.sln` in Visual Studio 2026.
3. Select `Debug|x64`.
4. Set `Demo` as the startup project.
5. Build and run `Demo`.

Command-line equivalent:

```powershell
.\tools\build-editor-x64.ps1
.\x64\Debug\Demo.exe
```

## Create A Project

Use the startup screen to create a project. Choose `Guided First Game` for a friendly first run, `Lua Gameplay` for a script-first starter, or `Blank 3D` for a clean project. A new project contains:

- `Scenes/Main.scene`
- `Assets/Scripts/`
- `Config/game.cfg`
- `Config/settings.json`
- `Config/input_bindings.json`
- `Config/onboarding.json` when onboarding is enabled

To see the next recommended action without launching the editor again:

```powershell
.\tools\write-onboarding-status.ps1 -ProjectPath .\Path\To\Project\Project.meproj
```

## Add A Moving Script

Create `Assets/Scripts/SpinCube.lua`:

```lua
local speed = 60.0

function OnUpdate(self, dt)
    Transform.Rotate(self, 0, speed * dt, 0)
end
```

Create a cube entity, add `ScriptComponent`, and set the script path to `Assets/Scripts/SpinCube.lua`.

## Play And Package

Enter play mode from the editor toolbar or press `F5`. Press `F1` for the Onboarding Guide, `Ctrl+B` for Build Settings, and `Ctrl+Shift+B` to build the project package after saving build settings.

When the scene behaves correctly, open Build Settings, choose a startup scene and build profile, then use Build Project. Use `Development` for tester builds and `Release` for release-candidate packages.

The generated package contains `Game.exe`, copied runtime DLLs, config, scene data, scripts, and logs. `Logs/package_summary.md` and `Config/package_validation.json` show package size, DLL size, skipped debug DLL count, and whether the package passed validation.

See `docs/EDITOR_SHORTCUTS.md` for shortcut details and `docs/PACKAGING.md` for package size troubleshooting.
