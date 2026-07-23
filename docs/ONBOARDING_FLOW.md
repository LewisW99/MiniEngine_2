# Optional Guided Onboarding

The beta onboarding flow should be optional, project-template-backed, and easy to dismiss. It should help a new user make a tiny game without turning the editor into a tutorial prison.

## First Template

`Guided First Game` is the proposed starter template:

- Small 3D scene with one controllable entity, one interactable, one UI prompt, one sound, and one save/load moment.
- Lua script examples stored under `Assets/Scripts`.
- A visible project checklist stored as project data, not hardcoded editor state.
- A toggle to hide or restore the guide from the Help or Project menu.
- The guide should never block editing. It should highlight the next useful action, then get out of the way.
- Reactive status reports should point to the next tutorial and troubleshooting page instead of asking users to guess.

## Flow

1. Create project from `Guided First Game`.
2. Open the starter scene.
3. Move the player.
4. Change one material or texture.
5. Add or edit one Lua interaction.
6. Enter play mode.
7. Save, quit, reload.
8. Package a Development build.

## Template Set

Beta template metadata now lives under `Samples/Templates`:

- `GuidedFirstGame`: the tutorial-first project template.
- `Blank3D`: a clean starter with no checklist.
- `LuaGameplay`: a gameplay-focused template using the shared Lua starter scripts.
- `Lua`: shared script template files for player movement, trigger interactables, UI callbacks, and save/load checkpoints.

The startup screen now exposes a lightweight template selector for new projects. Guided and Lua templates record template/onboarding metadata in the project, write `Config/onboarding.json`, and create starter Lua scripts under `Assets/Scripts`. The editor Help menu exposes an `Onboarding Guide` panel that reads that state, shows progress, links tutorials/fix pages, and lets users mark, reset, hide, or restore checklist progress.

## Editor Behavior Target

The project picker should continue moving toward richer template cards: template name, category, summary, difficulty, estimated time, accent color, tags, and whether onboarding starts enabled. When a guided template is selected, MiniEngine copies starter scripts to `Assets/Scripts`, creates the starter scene, and persists checklist progress in project data. The Help menu lets users hide, reset, or reopen the guide.

The in-editor guide reads `Config/onboarding.json` directly and reacts to project target files. The remaining polish target is screenshot-backed UX validation, short walkthrough captures, and tighter links between Project Health findings and the relevant onboarding step.

## Data Shape

Template metadata can live beside future template content:

```json
{
  "format": "MiniEngineProjectTemplate",
  "version": 1,
  "id": "guided-first-game",
  "name": "Guided First Game",
  "onboarding": {
    "enabledByDefault": true,
    "checklist": []
  }
}
```

Use `tools/validate-project-templates.ps1` and `tools/run-onboarding-template-smoke.ps1` to verify that the metadata, checklist, shared Lua scripts, and first-game tutorial stay aligned.

To generate a reactive status report for a project:

```powershell
.\tools\write-onboarding-status.ps1 -ProjectPath .\Path\To\Project\Project.meproj
```

See `docs/REACTIVE_ONBOARDING.md` for the status contract and `docs/TEMPLATE_AUTHORING.md` before adding or changing templates.
