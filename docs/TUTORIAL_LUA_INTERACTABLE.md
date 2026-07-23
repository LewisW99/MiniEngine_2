# Tutorial: Make A Lua Interactable

Goal: make one object that reacts to input, plays audio, and saves progress.

## Entity Setup

Create an entity named `Interactable`.

Add:

- Transform.
- Mesh.
- Material.
- Collider set as a trigger if you want proximity behavior.
- AudioSource with a cue under `Assets/Audio`.
- ScriptComponent using `Assets/Scripts/Interactable.lua`.

## Script

```lua
local used = false

function OnStart(self)
    used = Save.GetBool("interactable_used", false)
end

function OnUpdate(self, dt)
    Transform.Rotate(self, 0, 35 * dt, 0)

    if used then
        return
    end

    if Input.Pressed("Interact") then
        used = true
        Save.SetBool("interactable_used", true)
        Save.WriteSlot("slot1")
        Audio.Play(self)
        print("Interactable used and saved")
    end
end
```

## Debug

Open `Scripts > Script Errors` if play mode reports a Lua problem. Fix the path first, then the line error.

## Next

Continue with `docs/TUTORIAL_PACKAGE_DEVELOPMENT.md`.
