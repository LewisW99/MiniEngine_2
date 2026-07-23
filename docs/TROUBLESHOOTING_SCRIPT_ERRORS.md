# Troubleshooting: Script Errors

Use this page when a Lua file exists, but gameplay callbacks do not run, play mode logs Lua errors, or the Script Errors panel shows grouped failures.

## Symptoms

- `Scripts > Script Errors` lists load or runtime errors.
- `OnStart`, `OnUpdate`, trigger callbacks, or UI callbacks do not fire.
- The same Lua file works on one entity but fails on another.
- Play mode continues, but the entity does not move, rotate, save, or respond to input.

## Likely Causes

- The script path is correct, but the file contains a Lua syntax error.
- The script calls an API that is not registered in the current runtime path.
- The entity is missing a required component, such as `Physics`, `Collider`, or `RuntimeUI`.
- The script assumes an input action exists, but `Config/input_bindings.json` does not define it.
- The script was moved outside `Assets/Scripts`, so packaging or inspection no longer agrees with the editor.

## Quick Fix

1. Open `Scripts > Script Errors` and read the first grouped error.
2. Confirm the script is under `Assets/Scripts`.
3. Confirm the scene stores a project-relative path such as `Assets/Scripts/PlayerController.lua`.
4. Check the entity has the components the script expects.
5. Save the scene and re-enter play mode.

## Verify

Run the script path inspection first:

```powershell
.\tools\inspect-script-paths.ps1 -ProjectPath .\Path\To\Project\Project.meproj
```

Then regenerate the Lua API reference if you are checking whether an API exists:

```powershell
.\tools\generate-lua-api-reference.ps1
```

The expected result is zero missing scripts, zero top-level `Scripts/` references, and a Lua API reference that contains the function your script calls.

## Evidence

If the issue remains, attach:

- The `inspect-script-paths.ps1` report.
- A screenshot or copied text from `Scripts > Script Errors`.
- The script file and the entity/component setup that uses it.
- `Logs/runtime.log` if this only happens in a packaged build.
