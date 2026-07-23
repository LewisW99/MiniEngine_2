# Project Template Authoring

MiniEngine templates should be small, inspectable starters. A good template gives a user a useful first scene, a few readable scripts, and a clear next step. It should not hide the engine behind a giant generated project.

## Template Goals

- Open fast on ordinary Windows PCs.
- Use project-relative paths.
- Put Lua files under `Assets/Scripts`.
- Keep starter scripts short enough to learn from.
- Link to tutorials and troubleshooting pages.
- Avoid asset or package assumptions that only work on one machine.

## Required Metadata

Each `template.json` should include:

```json
{
  "format": "MiniEngineProjectTemplate",
  "version": 1,
  "id": "guided-first-game",
  "name": "Guided First Game",
  "templateVersion": 2,
  "summary": "A tiny first-game path with movement, interaction, UI, saving, and packaging.",
  "category": "Tutorial",
  "difficulty": "Beginner",
  "estimatedMinutes": 35,
  "accentColor": "#f0c43c",
  "tags": ["first-run", "lua"],
  "scene": "Scenes/Main.scene",
  "starterScripts": ["../Lua/PlayerController.lua"],
  "reactiveStatus": {
    "tool": "tools/write-onboarding-status.ps1",
    "stateFile": "Config/onboarding.json",
    "reportFile": "Build/Reports/onboarding-status.json"
  }
}
```

## Checklist Steps

Checklist items should be reactive. Include:

- `id`: stable slug used by reports.
- `title`: short action label.
- `howTo`: one sentence the user can act on.
- `targetPath`: a project-relative file/folder the status tool can check.
- `successSignal`: what completion looks like.
- `docs`: the tutorial page for this action.
- `troubleshooting`: the page to open when it fails.

## Adding A Template

1. Create `Samples/Templates/<TemplateName>/template.json`.
2. Reuse shared Lua files from `Samples/Templates/Lua` when possible.
3. Add docs links and checklist steps.
4. Run:

```powershell
.\tools\validate-project-templates.ps1
.\tools\run-onboarding-template-smoke.ps1
```

5. Update `Samples/Templates/README.md` and `docs/SAMPLE_TEMPLATE_BETA.md`.

## Quality Bar

A template is beta-worthy when a tester can create it, open the scene, understand what to edit, enter play mode, and know exactly what evidence to send back if it breaks.
