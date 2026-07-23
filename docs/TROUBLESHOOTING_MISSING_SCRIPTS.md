# Troubleshooting: Missing Scripts

Use this page when MiniEngine cannot find a Lua file at all. If the file exists but the script throws an error, use `docs/TROUBLESHOOTING_SCRIPT_ERRORS.md`.

## Symptoms

- Console says `Script not found`.
- Script Errors panel shows a path under `Scripts/`.
- Play mode starts but gameplay callbacks do not run.
- A packaged build works in the editor but fails after scripts are copied.

## Likely Causes

- The script was created in top-level `Scripts/` instead of `Assets/Scripts`.
- A scene stores a stale path after the script was moved or renamed.
- The packaged build copied assets but not scripts.
- A script reference uses Windows-only separators in a place that expects project-relative generic paths.

## Quick Fix

1. Move the script under `Assets/Scripts`.
2. Update the ScriptComponent path to `Assets/Scripts/<file>.lua`.
3. Save the scene.
4. Package again if this only failed in a packaged build.

## Verify

Run:

```powershell
.\tools\inspect-script-paths.ps1 -ProjectPath .\Path\To\Project\Project.meproj
```

Expected result: zero missing references and zero top-level `Scripts/` references.

If the project was packaged, inspect the package layout:

```powershell
.\tools\package-clean-machine-audit.ps1 -ProjectPath .\Path\To\Project\Project.meproj
```

## Evidence

If the issue remains, attach:

- The `inspect-script-paths.ps1` report.
- The scene file that references the missing script.
- The actual script path on disk.
- `Logs/runtime.log` from the package if this only happens after packaging.
