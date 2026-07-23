# Reactive Onboarding

Reactive onboarding means the guide responds to project state instead of showing a static tutorial forever. MiniEngine should feel helpful and alive: it notices that the starter scripts exist, sees which checklist step is next, and points to the right tutorial or troubleshooting page.

## Current Contract

Template metadata lives under `Samples/Templates/*/template.json`. A template can declare:

- Picker fields: `name`, `summary`, `category`, `difficulty`, `estimatedMinutes`, `accentColor`, and `tags`.
- Starter content: `scene`, `starterScripts`, and linked `docs`.
- Reactive status settings: `reactiveStatus.tool`, `reactiveStatus.stateFile`, and `reactiveStatus.reportFile`.
- Checklist steps: `id`, `title`, `howTo`, `targetPath`, `successSignal`, `docs`, and `troubleshooting`.

Run this to generate the current status for a project:

```powershell
.\tools\write-onboarding-status.ps1 -ProjectPath .\Path\To\Project\Project.meproj
```

The tool writes:

- `Build/Reports/onboarding-status.json` for editor/UI consumption.
- `Build/Reports/onboarding-status.md` for humans.

## Editor Behavior

The in-editor guide is compact and optional:

- Show the current template, progress, and next action.
- Offer `Open tutorial`, `Open troubleshooting`, `Mark Step Done`, `Hide At Startup`, and `Reset Progress`.
- Never block scene editing, play mode, or packaging.
- Persist state in `Config/onboarding.json`, not global editor state.

Remaining polish: add screenshot-backed UX validation, consider a small collapsed badge, and connect Project Health findings to matching checklist steps where possible.

## Professional But Fun

The guide should sound like a good teammate:

- Use action text: "Open the starter scene", "Edit one Lua interaction".
- Use short success feedback: "Nice, scripts are in place."
- Avoid loud celebration for routine actions.
- Offer a next useful command instead of generic advice.

## Performance Notes

Reactive checks should stay cheap:

- Prefer direct file existence and JSON state checks.
- Avoid launching the editor, runtime, Tests.exe, or benchmarks.
- Write reports under `Build/Reports` so generated output stays ignored.
- Keep checks project-relative and deterministic.

## Release Gate

Before claiming onboarding polish, run:

```powershell
.\tools\validate-project-templates.ps1
.\tools\run-onboarding-template-smoke.ps1
```

The smoke creates disposable project evidence and verifies that template metadata, docs links, starter scripts, and onboarding status reporting still agree.
