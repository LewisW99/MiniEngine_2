# External Beta Missions

External beta evidence is opt-in and must never be inferred from CI. Each mission record identifies the package build ID, tester role, machine class, GPU/driver, Windows version, DPI/resolution, result, defect IDs, and whether diagnostics were explicitly consented to.

## Roles

- New user: follows public setup without repository knowledge.
- Gameplay author: builds a small Lua and visual-graph interaction.
- Technical artist: imports/reimports assets and exercises modern/retro profiles.
- Low-spec tester: validates Potato/Balanced fallbacks and memory behavior.
- Release tester: installs, repairs, updates, rolls back, and uninstalls.
- Accessibility tester: keyboard-only navigation, scaling, contrast, reduced motion, and readable diagnostics.

## Missions

1. Install the per-user editor into a path containing spaces and non-ASCII characters; create a project elsewhere; repair and uninstall; prove the project survives.
2. Open the runtime acceptance sample, edit a scene, add Lua and visual-graph behavior, enter/exit play mode repeatedly, save, reopen, and package.
3. Import and reimport a model, texture, audio clip, Lua script, and visual graph; cancel one import; verify dependency diagnostics and deterministic cooking.
4. Build Development and Shipping packages; confirm Shipping contains no loose development script or debug DLL; launch from outside the source tree.
5. Corrupt one packaged file and verify the player reports the build ID, path role, and integrity error without executing content.
6. Install a signed update, simulate interruption, verify rollback, retain the previous version, and return to it.
7. Exercise modern lighting/post-processing plus authentic and clean retro profiles at 100%, 125%, 150%, and 200% UI scale where supported.
8. Run Potato, Balanced, and High captures; record startup, load, import, package, frame, hitch, memory, draw, and resource metrics.
9. Run a prolonged play/edit/import/package session and attach only consented diagnostic bundles.

## Diagnostic consent

Diagnostic capture is off by default. The tester must see:

- what files and fields will be collected;
- whether project paths or content snippets are included;
- where the bundle will be written;
- how to inspect and redact it;
- how to cancel before upload.

No script uploads data automatically. External transfer is a human-controlled release operation.

## Evidence record

Every mission record contains:

```json
{
  "format": "MiniEngineExternalBetaMission",
  "version": 1,
  "buildId": "me-...",
  "missionId": "package-shipping",
  "testerRole": "release-tester",
  "machineClass": "balanced",
  "result": "passed|failed|blocked",
  "diagnosticConsent": false,
  "defectIds": [],
  "notes": ""
}
```

P0/P1 failures stop candidate promotion immediately. P2 failures require an explicit RC disposition. P3 issues may be deferred only when documented and user-understandable.

