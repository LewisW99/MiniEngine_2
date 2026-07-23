# Manual Alpha QA

Use this workflow when you are ready to prove a public-alpha build by hand. These checks are intentionally manual because they cover GUI, play mode, package launch, and clean-machine behavior that no-launch scripts cannot honestly certify.

## Start

Start a manual QA session. This creates the evidence file if needed and stores tester, machine, and build defaults:

```powershell
.\tools\start-alpha-manual-qa-session.ps1 -Tester "Your name" -Machine "Windows 11 desktop" -Build "0.1.0-alpha Debug x64"
```

List the current checks and status:

```powershell
.\tools\list-alpha-manual-checks.ps1
```

Generate a checklist with exact record commands:

```powershell
.\tools\write-alpha-manual-checklist.ps1
```

The checklist is written to `Build/Reports/alpha-manual-checklist.md`.

Generate the ordered runbook for the full pass:

```powershell
.\tools\write-alpha-qa-runbook.ps1
```

The runbook is written to `Build/Reports/alpha-manual-qa-runbook.md`.

## Record A Check

After doing a check, record a pass:

```powershell
.\tools\record-alpha-manual-check.ps1 -CheckId editor_launch -Passed -Notes "Reached editor shell on Debug x64." -CreateIfMissing
```

Record a failure instead when a check exposes a blocker:

```powershell
.\tools\record-alpha-manual-check.ps1 -CheckId editor_launch -Failed -Notes "Describe the blocker." -CreateIfMissing
```

Use the stable check IDs shown by `tools/list-alpha-manual-checks.ps1`.

Show progress at any time:

```powershell
.\tools\show-alpha-manual-qa-status.ps1
```

## The Nine Checks

- `editor_launch`: launch `x64/Debug/Demo.exe` and reach the editor shell.
- `fresh_project`: create a new project from the startup workflow.
- `sample_open`: open `Samples/RetroPSXVerticalSlice/RetroPSXVerticalSlice.meproj`.
- `play_mode`: enter play mode and verify player, camera, Lua, audio, UI, and Retro PSX basics.
- `prototype_package`: build a playable project package from the editor or package script. The stable UI label is Build Project; this legacy evidence ID is kept for compatibility with existing alpha records.
- `packaged_runtime_launch`: launch packaged `Game.exe` outside the source tree.
- `runtime_logs_metrics`: confirm `Logs/runtime.log` and `Logs/runtime_metrics.json` are generated.
- `clean_machine_runtime`: run the package on a clean Windows PC or VM without developer DLLs on PATH.
- `release_notes_review`: review `CHANGELOG.md`, `docs/KNOWN_LIMITATIONS.md`, and the release checklist.

## Certify

After all checks are recorded:

```powershell
.\tools\inspect-alpha-manual-qa.ps1 -RequireComplete
.\tools\inspect-clean-machine-evidence.ps1 -RequireComplete
.\tools\alpha-release-candidate.ps1 -RequireManual
.\tools\write-alpha-evidence-pack.ps1
.\tools\write-beta-roadmap-input.ps1
```

Public alpha is certifiable only when the strict candidate command reports `publicAlphaReady: true`.

After certification, use `docs/BETA_ROADMAP_INPUT.md` and `Build/Reports/beta-roadmap-input.json` to prepare the beta roadmap from real QA evidence.
