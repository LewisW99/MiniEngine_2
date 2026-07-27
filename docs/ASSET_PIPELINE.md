# Asset Pipeline

MiniEngine now has a beta asset metadata and import-cache foundation. The contract is:

- Source assets live in the project `Assets/` tree and remain human-readable/editable.
- `.meta` sidecars carry stable GUIDs and import state and should be committed with assets.
- Imported runtime/cache artifacts live under ignored `.mini/cache/imports/`.
- Scenes and prefabs store readable project-relative paths plus GUID fallbacks where available.
- Move, repair, and reimport workflows must update metadata and serialized references together.

## Metadata Files

When the editor scans a project, recognized assets receive a sidecar file:

```text
Assets/Textures/wall.png
Assets/Textures/wall.png.meta
```

Metadata currently includes:

- `version`
- `guid`
- `type`
- `sourcePath`
- `importedPath`
- `lastWriteTime`
- `importerVersion`
- `sourceHash`
- `importCachePath`
- `cacheVersion`
- `lastImportWarnings`
- `importSettings`
- `dependencies`

The GUID is generated once and then preserved by the `.meta` file. Commit `.meta` files with project assets.

`importCachePath` points into `.mini/cache/imports/<guid>/...`, which is ignored by source control. Delete `.mini/cache` at any time; the editor scan or reimport command can regenerate it.

## Reimporting And Auditing

Regenerate metadata and ignored import-cache artifacts:

```powershell
.\tools\reimport-assets.ps1 -ProjectPath path\to\Project.meproj
.\tools\reimport-assets.ps1 -ProjectPath path\to\Project.meproj -AssetPath Assets\Textures\wall.png
```

Run one asset audit for sidecars, cache fields, scene/prefab references, and Lua script paths:

```powershell
.\tools\audit-assets.ps1 -ProjectPath path\to\Project.meproj
```

Repair missing serialized paths when their GUID fallback still resolves to a `.meta` file:

```powershell
.\tools\repair-asset-references.ps1 -ProjectPath path\to\Project.meproj
```

## Moving Assets

Use the scriptable move workflow when renaming or moving imported assets outside the editor:

Preview the move first:

```powershell
.\tools\plan-asset-move.ps1 -ProjectPath path\to\Project.meproj -SourcePath Assets\Textures\old.png -DestinationPath Assets\Textures\new.png
```

Execute the move and write an audit report:

```powershell
.\tools\move-asset.ps1 -ProjectPath path\to\Project.meproj -SourcePath Assets\Textures\old.png -DestinationPath Assets\Textures\new.png -ReportPath .\Build\Reports\asset-move-report.json
```

The script moves the asset and `.meta` sidecar together, updates metadata paths, and rewrites scene/prefab asset path fields that match either the old path or the serialized GUID fallback.

The editor Assets panel exposes the same flow: select an asset, set a destination path, run `Plan Move`, then `Apply Move`. The panel also exposes `Reimport` and `Repair Missing References`.

For a disposable smoke check of the move pipeline:

```powershell
.\tools\run-asset-move-smoke.ps1 -ProjectPath .\Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj
.\tools\run-asset-pipeline-smoke.ps1
```

Generated plans, reports, and smoke copies are written under ignored `Build/Reports` paths.

## Current Limits

Scenes and prefabs still store project-relative paths as the primary readable value, and new saves also write GUID fallback fields when a `.meta` sidecar exists. Loads remain path-first, then resolve missing paths by scanning metadata GUIDs.

The editor Project Health panel reports duplicate GUIDs, missing asset files, missing scripts, and invalid entity handles.

## RC Cooked Asset Boundary

`MiniAssetWorker.exe` accepts a versioned JSON request and writes structured progress and response JSON. It cooks source assets to versioned `MECOOKED` envelopes under `Cooked/Data`, then atomically publishes `Cooked/cooked_assets.json`. Full source/settings/importer/dependency hashes are used for deterministic cache reuse. Malformed metadata is quarantined and reported; requests support a cancellation marker and timeout.

The in-memory asset database now builds GUID and reverse-dependency lookups, reports missing/duplicate/cyclic relationships, and leaves unchanged cache artifacts untouched. Metadata version `2` adds `settingsHash` and `outputs`.
