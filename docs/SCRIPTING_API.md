# Lua Scripting API

MiniEngine Lua 2.0 loads every `ScriptComponent` into an isolated environment with an entity owner and a serializable `State` table. Runtime bindings, visual-graph eligibility, generated docs, and language-server stubs share `ScriptApiRegistry` and Phase 4 component metadata. The current API version is `2` (`Engine.ApiVersion()`).

## Lifecycle order

For a newly enabled script the order is `OnCreate`, `OnEnable`, `OnStart`, then `OnUpdate`. `OnFixedUpdate` runs on the fixed 60 Hz accumulator. `OnDisable` runs when disabled and before destruction; `OnDestroy` runs once for a created instance. Supported event callbacks are `OnCollisionEnter/Stay/Exit`, `OnTriggerEnter/Stay/Exit`, `OnInput(self, action)`, and `OnEvent(self, name, payload)`. Extra structural changes are applied at the end-of-frame safe point.

```lua
State = State or { score = 0 }

function OnCreate(self)
    State.score = State.score or 0
end

function OnUpdate(self, dt)
    Transform.Rotate(self, 0, 45 * dt, 0)
end

function OnEvent(self, name, payload)
    if name == "Pickup" then State.score = State.score + 1 end
end
```

## API families

`Transform`, `Entity`, `Physics`, `Material`, `Light`, `Audio`, `Scene`, `Save`, `Dialogue`, `Input`, `Graph`, and `Engine` are runtime-safe modules. `Graph.Publish(name, payload)` sends an event to visual graphs. Visual `PublishEvent` actions are delivered to Lua `OnEvent` with identical generational entity and string payload semantics.

Use **Scripts > Generate Lua API Docs / Stubs** to write `Generated/Lua/MiniEngine-Lua-API.md` and the EmmyLua-compatible `Generated/Lua/MiniEngine.lua` file for the active project.

## Errors and debugging

Errors disable only the failing component. Diagnostics include asset path, line, entity handle, callback, and traceback. The Script Errors panel can pause/resume, show the call stack and serializable State locals, jump to source, and host beta callback breakpoints. See `docs/SCRIPTING_SECURITY.md` for sandbox and package behavior.
