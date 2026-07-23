# Lua Scripting API

MiniEngine loads each `ScriptComponent` into its own Lua environment. Lifecycle functions and script globals do not collide between entities.

## Lifecycle

Supported public-alpha callbacks:

```lua
function OnStart(self)
end

function OnUpdate(self, dt)
end
```

Some systems can call named Lua functions for UI, trigger/collision, and animation-event flows when those components are configured.

## Common APIs

- `Transform`: translate, rotate, read/write transform values.
- `Input`: mapped action and axis queries from `Config/input_bindings.json`.
- `Physics`: raycast helpers for interaction checks.
- `Entity`: destroy and entity helper operations.
- `Material`: simple material setters.
- `Light`: light intensity/color helpers.
- `Audio`: source controls, one-shots, bus volume.
- `Scene`: load by name or build index.
- `Save`: small key-value save slots.
- `Dialogue`: lookup and simple dialogue helpers.
- `RuntimeUI`: callback target integration.

## Example

```lua
local used = false

function OnStart(self)
    used = Save.GetBool("sample_used", false)
end

function OnUpdate(self, dt)
    Transform.Rotate(self, 0, 45 * dt, 0)

    if not used and Input.Pressed("Interact") then
        used = true
        Save.SetBool("sample_used", true)
        Save.WriteSlot("slot1")
        print("Saved sample_used to slot1")
    end
end
```

## Error Handling

Lua errors disable only the failing `ScriptComponent`. The inspector and Project Health panel show the last script error so a broken script does not take down the whole editor session.
