# Troubleshooting: Missing Assets

Use this page when a mesh, texture, audio file, prefab, or metadata sidecar is missing or stale.

## Symptoms

- Mesh, texture, audio, or prefab references are missing.
- Asset audit reports a path that no longer exists.
- A scene loads with fallback visuals.
- A packaged runtime starts, but a model, texture, or sound is absent.

## Likely Causes

- The source asset was moved outside MiniEngine without using the move tooling.
- The `.meta` sidecar is missing or has an unexpected GUID.
- A scene still points to an old path even though a GUID fallback exists.
- The package profile did not copy the asset folder needed by the startup scene.

## Quick Fix

1. Confirm the source file still exists under `Assets/`.
2. Confirm the `.meta` sidecar exists.
3. Reimport assets:

```powershell
.\tools\reimport-assets.ps1 -ProjectPath .\Path\To\Project\Project.meproj
```

4. Repair references by GUID fallback:

```powershell
.\tools\repair-asset-references.ps1 -ProjectPath .\Path\To\Project\Project.meproj
```

5. Audit again:

```powershell
.\tools\audit-assets.ps1 -ProjectPath .\Path\To\Project\Project.meproj
```

Expected result: no missing files, no duplicate GUIDs, and no unresolved scene references.

## Prevent It Next Time

Preview asset moves before changing disk layout:

```powershell
.\tools\plan-asset-move.ps1 -ProjectPath .\Path\To\Project\Project.meproj -Source Assets\Models\Old.fbx -Destination Assets\Models\New.fbx
```

Then run the real move through MiniEngine tooling so metadata and references move together.

## Evidence

If the issue remains, attach:

- The `audit-assets.ps1` report.
- The `repair-asset-references.ps1` report if you ran it.
- The affected scene or prefab.
- The missing source asset path and its `.meta` file if it exists.
