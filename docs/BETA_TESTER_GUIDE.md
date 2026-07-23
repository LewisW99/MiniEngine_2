# Beta Tester Guide

Thank you for testing MiniEngine. The goal is not to find every feature request. The goal is to prove startup, project workflow, sample play, packaging, logs, metrics, and diagnostics on real Windows PCs.

## Please Try

1. Run the editor from the beta archive or source instructions.
2. Open `Samples/RetroPSXVerticalSlice`.
3. Enter play mode.
4. Move to the orange cube and press the Interact action.
5. Confirm the chime plays and progress saves.
6. Build a Development package.
7. Launch packaged `Game.exe`.
8. Quit and confirm logs/metrics exist.

## Send Back

- Windows version/build.
- GPU name and driver version.
- Whether Visual C++ redistributable was already installed.
- Any diagnostic bundle from a crash or confusing failure.
- Whether `Config/install_manifest.json` exists in the release archive.
- Whether you installed side-by-side or overwrote an older build.
- Packaged runtime `Logs/runtime.log`.
- Packaged runtime `Logs/runtime_metrics.json`.
- Notes on where docs became unclear.

## Do Not Spend Time On

- Networking.
- Console support.
- Visual scripting.
- Material graphs.
- Multi-platform export.

Those are not beta goals.
