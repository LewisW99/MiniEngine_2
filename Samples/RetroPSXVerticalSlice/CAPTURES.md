# Retro PSX Vertical Slice Capture Notes

Use this file when preparing beta evidence for the sample.

## Required Captures

- Editor Scene view with Retro PSX preview enabled.
- Play mode near the interactable cube with the UI prompt visible.
- Interaction moment after pressing the Interact action.
- Packaged Development runtime after launch.
- Packaged Release runtime after launch.
- `Logs/runtime_metrics.json` summary after a long run.

## Notes Template

```text
Date:
Commit:
Build profile:
Machine:
GPU/driver:
Resolution:
Render profile:
Average frame:
Max frame:
Peak working set:
Package path:
Notes:
```

## Sample Loop

1. Start from `RetroPSXVerticalSlice.meproj`.
2. Enter play mode or launch the package.
3. Move to the orange interactable cube.
4. Press the Interact action.
5. Confirm the chime plays and progress is saved.
6. Quit and relaunch.
7. Confirm saved progress is loaded cleanly.
