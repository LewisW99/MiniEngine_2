# MiniEngine Beta Schema Contract

MiniEngine beta keeps saved data conservative and explicit. Schema bumps must be rare, documented in `docs/MIGRATIONS.md`, and covered by fixture reports before a beta candidate is tagged.

## Frozen Versions

- Project files: `MiniEngineProject`, version `1`.
- Scene files: `MiniEngineScene`, version `2`.
- Prefab files: `MiniEnginePrefab`, version `2`.
- Asset metadata sidecars: metadata version `1`, importer version `1`, cache version `1`.
- Runtime manifests: `MiniEngineRuntimeManifest`, version `2`.
- Package validation reports: `MiniEnginePackageValidation`, version `2`.

## Compatibility Rules

- Legacy unversioned project, scene, and prefab files may load with warnings when the missing data can be defaulted.
- Legacy array-root scenes are treated as a version `0` migration source and wrapped as `MiniEngineScene` version `1`.
- Unsupported future versions must fail clearly rather than silently loading.
- Unknown component payloads should warn and be ignored unless a migration maps them.
- Missing entity references should become invalid runtime handles with clear warnings.
- Asset references remain path-first with GUID fallback while asset metadata is still additive.
- Version 2 scene/prefab data adds professional editor components for static lighting, environment settings, post-process volumes, particle effects, scene persistence, expanded materials, expanded lights, and visual-script metadata. Version 1 files load through defaults.

## Fixture Coverage

Run:

```powershell
.\tools\run-migration-fixtures.ps1
```

The fixture command writes `Build/Reports/migration-fixtures/migration-fixtures-report.json` and a Markdown summary. It covers legacy scene roots, unversioned projects/scenes/prefabs, GUID asset fallback, old-ID entity references, missing references, and unknown component warnings. The engine regression suite also includes a version-2 scene serialization check for lighting/material/VFX/post-process/environment/script persistence fields.
