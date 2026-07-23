# Editor Safety

MiniEngine uses a scene snapshot history for beta undo/redo. The goal is broad recovery for normal editing mistakes without making every component author write a bespoke command object yet.

## Undo Contract

- `Ctrl+Z` restores the previous serialized scene snapshot.
- `Ctrl+Y` restores the next serialized scene snapshot.
- Entity add, duplicate, delete, asset-created entities, transform gizmo edits, runtime UI drags, common component toggles, and inspector field edits create history entries.
- Snapshots are written under `.mini/cache/editor/undo/` and are ignored by source control.
- The history is scene-local and resets when a scene is loaded or play mode exits.

## Dirty State

- Unsaved scene edits show an `Unsaved scene` marker in the editor.
- Loading/reloading/opening another scene or exiting prompts to save, discard, or cancel.
- Build settings show an unsaved marker and packaging is blocked until the settings are saved.

## Recovery

- Dirty scenes write autosave snapshots under `.mini/recovery/`.
- The editor writes one more recovery snapshot on shutdown if the scene is still dirty.
- Recovery snapshots are normal MiniEngine scene JSON files and can be inspected or copied manually if needed.

## Smoke

The no-launch smoke for serialized history/recovery shape is:

```powershell
.\tools\run-editor-history-smoke.ps1
```

This does not replace manual editor testing, but it proves the snapshot/recovery files remain valid JSON scene artifacts.
