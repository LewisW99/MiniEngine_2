# Troubleshooting Hub

MiniEngine troubleshooting pages should feel like a calm support panel, not a wall of engine internals. Start with the symptom, make the safest fix obvious, then point to one command that proves the issue is gone.

## Page Pattern

Each troubleshooting page should use this order:

1. Symptoms: what the user sees in the editor, package, console, or log.
2. Likely causes: the short list of things that usually create the symptom.
3. Quick fix: the lowest-risk action first.
4. Verify: one script or manual check that confirms the fix.
5. Evidence: which log, report, or diagnostic bundle to attach if it still fails.
6. Escalate: when this should become a bug report instead of a user action.

This keeps pages professional and fast. The tone can still be friendly: tell users what to do next, avoid blame, and avoid pretending a broken project is their fault.

## Common Routes

- Missing Lua files: `docs/TROUBLESHOOTING_MISSING_SCRIPTS.md`
- Lua callbacks fail or behave oddly: `docs/TROUBLESHOOTING_SCRIPT_ERRORS.md`
- Missing models, textures, audio, or metadata: `docs/TROUBLESHOOTING_MISSING_ASSETS.md`
- Packaged game exits or cannot find files: `docs/TROUBLESHOOTING_PACKAGE_STARTUP.md`
- First-run tuning, `engine.cfg`, or restart prompts: `docs/TROUBLESHOOTING_MACHINE_TUNING.md`

## Reactive Help

The onboarding/status tooling can point directly at these pages:

```powershell
.\tools\write-onboarding-status.ps1 -ProjectPath .\Path\To\Project\Project.meproj
```

That writes `Build/Reports/onboarding-status.json` and `.md` with the next unfinished checklist step, the matching tutorial page, and the matching troubleshooting page.

## Bug Report Rule

File a bug once the page's verify command still fails after the quick fix. Attach:

- The generated report from the verify command.
- `Logs/runtime.log` or editor console output if available.
- `Logs/diagnostic_events.jsonl` for packaged runtime issues.
- A short note saying which troubleshooting page you followed.
