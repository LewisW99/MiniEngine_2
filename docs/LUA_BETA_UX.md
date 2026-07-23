# Lua Beta UX Contract

Lua beta work should make script mistakes local, clear, and recoverable.

## Error UX

- `Scripts > Script Errors` shows failing ScriptComponents grouped by entity and script path.
- Console errors with script paths and line numbers remain clickable.
- Runtime/load errors disable only the failing ScriptComponent.
- Auto-reload validates the changed script first and reports an explicit reload message.
- Users can clear recent diagnostics without hiding active component errors.

## Packaged Runtime API Contract

Gameplay APIs are registered by `Engine/Scripting/ScriptSystem.cpp`, so packaged runtimes use the same Transform, Entity, Physics, Material, Light, Audio, Scene, Save, Dialogue, Input, and print helpers documented in the editor-facing API list.

Use `tools/audit-lua-beta-ux.ps1` to compare the editor docs list against the runtime registration source.

## Starter Templates

The editor script popup now includes:

- Player Movement.
- Trigger / Interactable.
- Runtime UI Prompt.
- Save / Load Point.

Shared source templates also live under `Samples/Templates/Lua` so future project templates can copy the same scripts into `Assets/Scripts`.

Use `tools/generate-lua-api-reference.ps1` to regenerate `docs/LUA_API_REFERENCE.md` from `Demo/Scripting/ScriptAPI.cpp`.
