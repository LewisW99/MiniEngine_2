# Beta Roadmap Input

Use this after the public-alpha manual QA pass. The beta roadmap should be based on real release evidence, not guesses. The current full beta plan lives in `docs/BETA_ROADMAP.md`.

## Generate The Report

```powershell
.\tools\write-beta-roadmap-input.ps1
```

The generated JSON and Markdown reports are written under `Build/Reports`.

After the 9/9 manual pass is confirmed, freeze the alpha evidence first:

```powershell
.\tools\freeze-alpha-evidence.ps1 -ManualPassConfirmed
```

## Bring Back Before Beta Planning

- `Build/Reports/alpha-release-candidate.json` after strict manual certification.
- `Build/Reports/alpha-manual-qa-status.json` after all manual checks are recorded.
- `Build/Reports/alpha-evidence-freeze.json`.
- `Build/Reports/alpha-evidence-pack/alpha-evidence-pack-manifest.json`.
- `Build/Reports/diagnostics/alpha-freeze/diagnostic-bundle.json`.
- Failed-check notes and reproduction steps.
- Clean-machine OS, CPU, GPU, RAM, and driver notes.
- Packaged runtime `Logs/runtime.log` and `Logs/runtime_metrics.json`.
- Startup, tuning, FPS, memory, and editor workflow observations from low-end and mid-range PCs.
- Any crash dialogs, callstacks, screenshots, or confusing user-facing errors.
- The top workflow pain points from project creation, sample opening, play mode, packaging, and packaged runtime launch.

## Likely Beta Themes

- Clean-machine CI and package validation.
- Crash reporting and diagnostic bundles.
- Undo/redo and editor workflow safety.
- Renderer and resource lifetime stability.
- Scene, prefab, and project migration hardening.
- Lua scripting error UX and hot reload.
- Asset move/rename editor UI.
- Performance baselines on representative hardware.

## Planning Rule

Prioritize beta work by release risk and tester pain. A small blocker found during manual alpha QA should outrank a large feature that nobody needed to complete the public-alpha workflow.
