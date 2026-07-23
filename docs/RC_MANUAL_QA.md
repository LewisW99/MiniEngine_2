# RC Manual QA Order

Use this order after a candidate build/package exists. Record results with the existing manual QA tools and attach diagnostics for any crash or confusing failure.

Before starting, create the RC manual evidence file:

```powershell
.\tools\write-rc-smoke-plan.ps1
.\tools\write-rc-manual-smoke-evidence-template.ps1
```

## 1. Install The Candidate

1. Extract the RC archive to a new side-by-side folder.
2. Confirm `VERSION`, `README.md`, `LICENSE`, `CHANGELOG.md`, `docs/`, `tools/`, and `Config/install_manifest.json` exist.
3. Run:

```powershell
.\tools\verify-rc-install-update.ps1 -PackageRoot .\PackagedBuild -Strict
```

Expected: validation report passes with no hash errors.

## 2. First Launch

1. Start `Demo.exe`.
2. If machine tuning appears, let it finish.
3. Confirm `engine.cfg` is created only as machine-local config.
4. Confirm no fatal dialog appears.
5. Record the check:

```powershell
.\tools\record-rc-manual-smoke.ps1 -CheckId rc9_editor_launch -Passed -Notes "Reached editor shell."
```

## 3. Crash Reporter Check

From a source/debug candidate, run:

```powershell
.\x64\Debug\Demo.exe --simulate-crash-report
```

Expected:

- `x64/Debug/Logs/fatal_error.json`
- `x64/Debug/Logs/CrashReports/*.json`
- Diagnostic bundle collection succeeds with `tools/collect-diagnostics.ps1`.

## 4. Fresh Project

1. Create a blank 3D project.
2. Save the scene.
3. Close and reopen the project.
4. Confirm scene entities, camera, and project settings persisted.
5. Record `rc9_fresh_project`.

## 5. Template And Onboarding

1. Create the guided first-game template.
2. Confirm onboarding is visible when enabled.
3. Follow the first tutorial step.
4. Disable/re-enable onboarding if the UI exposes it.
5. Record `rc9_guided_template`.

## 6. Editor Core Workflow

1. Add primitives from the searchable Add Entity modal.
2. Add player, camera, trigger, audio source, particle effect, post-process volume, and lights.
3. Edit Transform, Mesh, Material, Collider, Audio, Script, Particle, Environment, and Post Process components.
4. Confirm text does not overlap and controls remain readable.

## 7. Lighting

1. Add Directional, Point, Spot, Area, and Ambient lights.
2. Use the light color swatch/wheel.
3. Apply warm, cool, neon, and warning presets.
4. Adjust intensity, range, spot angle, shadows, lightmap size, bounce count, ambient occlusion, and fog contribution.
5. Mark geometry static and run Bake Lighting.
6. Confirm `Assets/Generated/Lightmaps` contains atlas and manifest output.

## 8. Assets, Materials, VFX, And SFX

1. Import model, texture, audio, and material assets.
2. Confirm thumbnails/cache metadata appear.
3. Assign material maps and verify missing-map warnings are understandable.
4. Play particle preview in the viewport.
5. Preview audio and test spatial settings.

## 9. Scripting

1. Create a Lua script under `Assets/Scripts`.
2. Attach it as a Script component and enter play mode.
3. Create a visual starter graph.
4. Add the move action and confirm it executes.
5. Trigger a script error intentionally and confirm the error is readable.

## 10. Scene Persistence

1. Create two scenes.
2. Mark a player or manager entity persistent.
3. Switch scenes through runtime/load events.
4. Confirm persistent state survives and non-persistent scene objects unload.

## 11. Packaging

1. Package a Development build.
2. Confirm required runtime files and release DLL policy.
3. Generate install/update metadata for the package.
4. Verify package metadata with `verify-rc-install-update.ps1`.
5. Run `tools\run-rc-build-project-smoke.ps1` from the source tree to confirm the Build Project CLI path and RC metadata still agree.

## 12. Packaged Runtime

1. Launch the packaged `Game.exe`.
2. Confirm startup scene loads.
3. Confirm gameplay/scripts/audio/VFX work.
4. Confirm `Logs/runtime.log`, `Logs/runtime_metrics.json`, and `Logs/diagnostic_events.jsonl` are written.
5. Record `rc9_packaged_runtime`.

## 13. Clean-Machine Runtime

1. Copy the package folder to a Windows machine or VM without the source tree.
2. Launch `Game.exe`.
3. Confirm startup scene, logs, metrics, and diagnostic events still work.
4. Record `rc9_clean_machine`.

## 14. Diagnostics

For any failure:

```powershell
.\tools\collect-diagnostics.ps1 -ProjectPath .\Path\To\Project.meproj -PackageRoot .\Path\To\Package -Label "rc-manual-qa"
```

Send the whole generated diagnostics folder with notes describing the exact action before the failure.

## 15. RC10 Signoff

From the source tree after smoke evidence is recorded:

```powershell
.\tools\write-rc-smoke-plan.ps1
.\tools\rc10-candidate.ps1 -RequireManualSmoke
```

Expected: `Build/Reports/rc10-candidate.json` reports `rcReady: true` with no blockers.
