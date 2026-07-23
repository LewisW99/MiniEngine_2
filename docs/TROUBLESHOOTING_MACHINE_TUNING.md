# Troubleshooting: Machine Tuning

Use this page when first launch tuning, `engine.cfg`, or the restart prompt is confusing.

## Symptoms

- First launch spends time on tuning.
- The editor asks to restart after tuning.
- Startup falls back to default allocator settings.
- The tuning UI says it wrote a fallback profile.
- `inspect-engine-config.ps1` reports a stale or incomplete profile.

## What Is Happening

MiniEngine stores machine-local startup choices in `engine.cfg`. If the config is missing, stale, fallback-only, or incomplete, the editor runs machine tuning through `Tests.exe --machine-tune`.

The tuning path measures allocator candidates and bounded game-style CPU probes so the engine can pick a machine-local allocator and worker count. It is not project data, and it should not be committed or copied between PCs.

## Quick Fix

1. Let first launch finish if it is actively benchmarking.
2. Accept the restart prompt after a manual retune.
3. If tuning fails, inspect the config and report:

```powershell
.\tools\write-machine-tuning-plan.ps1 -Mode standard
.\tools\inspect-engine-config.ps1 -ConfigPath .\engine.cfg
.\tools\run-machine-tuning-smoke.ps1
```

Do not copy your `engine.cfg` into someone else's project. It is local to the PC.

## Verify

Expected result:

- `engine.cfg` has a schema version, engine version, allocator choice, worker count, and profile mode.
- The tuning report explains selected allocator, rejected candidates, worker-count decision, and restart needs.
- `run-machine-tuning-smoke.ps1` passes in quick mode.

## Evidence

If the issue remains, attach:

- `engine.cfg`
- `Build/Reports/machine-tuning.json` if present
- The `inspect-engine-config.ps1` output
- A note saying whether this happened on first launch or from `Tools > Machine Tuning...`
