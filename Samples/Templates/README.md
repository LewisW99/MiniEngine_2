# MiniEngine Project Templates

These templates are metadata-first starters for the beta onboarding flow and the startup template selector.

- `Blank3D` is the minimal project shape for a clean 3D scene.
- `LuaGameplay` is for users who want a script-first starter.
- `GuidedFirstGame` enables the optional tutorial checklist.
- `Lua` contains shared starter scripts copied by template-driven project creation.

Template metadata is expected to drive picker cards, reactive onboarding status, tutorial links, and troubleshooting links. Read `docs/TEMPLATE_AUTHORING.md` before adding a new template.

Run these before changing template metadata:

```powershell
.\tools\validate-project-templates.ps1
.\tools\run-onboarding-template-smoke.ps1
```
