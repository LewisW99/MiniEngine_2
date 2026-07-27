# Lua API Reference

> Lua 2.0 note: the authoritative function list is `ScriptApiRegistry` API v2. Generate an exact project-local reference and EmmyLua stub from **Scripts > Generate Lua API Docs / Stubs**. Lifecycle, sandbox, State reload, and package rules are documented in `docs/SCRIPTING_API.md` and `docs/SCRIPTING_SECURITY.md`.

Generated from `Demo/Scripting/ScriptAPI.cpp`. Regenerate with `tools/generate-lua-api-reference.ps1` after changing the editor-facing API registry.

## Transform

Entity transform operations

### Transform.GetPosition

```lua
Transform.GetPosition(self) -> x, y, z
```

Returns the entity world position.

Example:

```lua
local x, y, z = Transform.GetPosition(self)
```

### Transform.SetPosition

```lua
Transform.SetPosition(self, x, y, z)
```

Sets the entity world position.

Example:

```lua
Transform.SetPosition(self, 0, 1, 0)
```

### Transform.GetRotation

```lua
Transform.GetRotation(self) -> x, y, z
```

Returns the entity Euler rotation in degrees.

Example:

```lua
local rx, ry, rz = Transform.GetRotation(self)
```

### Transform.SetRotation

```lua
Transform.SetRotation(self, x, y, z)
```

Sets the entity Euler rotation in degrees.

Example:

```lua
Transform.SetRotation(self, 0, 90, 0)
```

### Transform.Translate

```lua
Transform.Translate(self, x, y, z)
```

Moves the entity in world space by the given offset.

Example:

```lua
Transform.Translate(self, 0, 0, 2 * dt)
```

### Transform.Rotate

```lua
Transform.Rotate(self, x, y, z)
```

Adds Euler rotation in degrees.

Example:

```lua
Transform.Rotate(self, 0, 45 * dt, 0)
```

## Entity

Entity lifetime, queries, and spawning

### Entity.Spawn

```lua
Entity.Spawn() -> entity
```

Creates a new entity with a TransformComponent and returns it.

Example:

```lua
local spawned = Entity.Spawn()
```

### Entity.Destroy

```lua
Entity.Destroy(entity)
```

Destroys an entity safely.

Example:

```lua
Entity.Destroy(self)
```

### Entity.HasComponent

```lua
Entity.HasComponent(entity, componentName) -> bool
```

Checks for common components like Transform, Mesh, Material, Light, Physics, Collider, Tag, Script, and Audio.

Example:

```lua
if Entity.HasComponent(self, "Physics") then print("physics") end
```

### Entity.GetTag

```lua
Entity.GetTag(entity) -> tag
```

Returns the runtime tag for the entity if present.

Example:

```lua
local tag = Entity.GetTag(self)
```

### Entity.SetTag

```lua
Entity.SetTag(entity, tag)
```

Creates or updates the runtime tag component.

Example:

```lua
Entity.SetTag(self, "Pickup")
```

## Physics

Physics state and motion

### Physics.SetVelocity

```lua
Physics.SetVelocity(entity, x, y, z)
```

Sets the current velocity.

Example:

```lua
Physics.SetVelocity(self, 0, 6, 0)
```

### Physics.AddImpulse

```lua
Physics.AddImpulse(entity, x, y, z)
```

Adds to the current velocity.

Example:

```lua
Physics.AddImpulse(self, 0, 3, 0)
```

### Physics.IsGrounded

```lua
Physics.IsGrounded(entity) -> bool
```

Returns whether the entity is grounded.

Example:

```lua
if Physics.IsGrounded(self) then print("grounded") end
```

### Physics.SetEnabled

```lua
Physics.SetEnabled(entity, enabled)
```

Enables or disables the PhysicsComponent if present.

Example:

```lua
Physics.SetEnabled(self, false)
```

### Physics.IsEnabled

```lua
Physics.IsEnabled(entity) -> bool
```

Returns whether physics is enabled.

Example:

```lua
local active = Physics.IsEnabled(self)
```

### Physics.IsTouchingTag

```lua
Physics.IsTouchingTag(entity, tag) -> bool
```

Returns true when the entity is currently overlapping another collider with the given tag.

Example:

```lua
if Physics.IsTouchingTag(self, "Door") then print("door") end
```

### Physics.Raycast

```lua
Physics.Raycast(x, y, z, dx, dy, dz, maxDistance, includeTriggers) -> hit, entity, distance, px, py, pz, nx, ny, nz
```

Casts against collider AABBs and returns the nearest hit.

Example:

```lua
local hit, target = Physics.Raycast(0, 1, 0, 0, 0, -1, 5, false)
```

## Material

Material values for renderable entities

### Material.GetAlbedo

```lua
Material.GetAlbedo(entity) -> r, g, b
```

Returns the current material color.

Example:

```lua
local r, g, b = Material.GetAlbedo(self)
```

### Material.SetAlbedo

```lua
Material.SetAlbedo(entity, r, g, b)
```

Sets the material color.

Example:

```lua
Material.SetAlbedo(self, 1.0, 0.5, 0.2)
```

### Material.GetSpecular

```lua
Material.GetSpecular(entity) -> value
```

Returns the current specular value.

Example:

```lua
local spec = Material.GetSpecular(self)
```

### Material.SetSpecular

```lua
Material.SetSpecular(entity, value)
```

Sets the specular value.

Example:

```lua
Material.SetSpecular(self, 0.8)
```

### Material.GetShininess

```lua
Material.GetShininess(entity) -> value
```

Returns the current shininess.

Example:

```lua
local shine = Material.GetShininess(self)
```

### Material.SetShininess

```lua
Material.SetShininess(entity, value)
```

Sets the material shininess.

Example:

```lua
Material.SetShininess(self, 64.0)
```

### Material.GetTexture

```lua
Material.GetTexture(entity) -> path
```

Returns the current albedo texture path.

Example:

```lua
local path = Material.GetTexture(self)
```

### Material.SetTexture

```lua
Material.SetTexture(entity, path)
```

Assigns an albedo texture path and enables texture sampling.

Example:

```lua
Material.SetTexture(self, "Assets/Textures/crate.png")
```

### Material.UseTexture

```lua
Material.UseTexture(entity) -> bool
```

Returns whether texture sampling is enabled.

Example:

```lua
local enabled = Material.UseTexture(self)
```

### Material.SetUseTexture

```lua
Material.SetUseTexture(entity, enabled)
```

Enables or disables texture sampling.

Example:

```lua
Material.SetUseTexture(self, true)
```

## Light

Directional light controls

### Light.GetDirection

```lua
Light.GetDirection(entity) -> x, y, z
```

Returns the light direction.

Example:

```lua
local x, y, z = Light.GetDirection(self)
```

### Light.SetDirection

```lua
Light.SetDirection(entity, x, y, z)
```

Sets the light direction.

Example:

```lua
Light.SetDirection(self, -0.4, -1.0, -0.2)
```

### Light.GetColor

```lua
Light.GetColor(entity) -> r, g, b
```

Returns the light color.

Example:

```lua
local r, g, b = Light.GetColor(self)
```

### Light.SetColor

```lua
Light.SetColor(entity, r, g, b)
```

Sets the light color.

Example:

```lua
Light.SetColor(self, 1.0, 0.8, 0.6)
```

### Light.GetIntensity

```lua
Light.GetIntensity(entity) -> value
```

Returns light intensity.

Example:

```lua
local intensity = Light.GetIntensity(self)
```

### Light.SetIntensity

```lua
Light.SetIntensity(entity, value)
```

Sets light intensity.

Example:

```lua
Light.SetIntensity(self, 2.0)
```

## Audio

Audio playback helpers

### Audio.Play

```lua
Audio.Play(entity)
```

Starts the entity's AudioSourceComponent.

Example:

```lua
Audio.Play(self)
```

### Audio.Pause

```lua
Audio.Pause(entity)
```

Pauses the entity's AudioSourceComponent.

Example:

```lua
Audio.Pause(self)
```

### Audio.Resume

```lua
Audio.Resume(entity)
```

Resumes a paused AudioSourceComponent.

Example:

```lua
Audio.Resume(self)
```

### Audio.Stop

```lua
Audio.Stop(entity)
```

Stops the entity's AudioSourceComponent.

Example:

```lua
Audio.Stop(self)
```

### Audio.SetVolume

```lua
Audio.SetVolume(entity, volume)
```

Sets the AudioSourceComponent volume.

Example:

```lua
Audio.SetVolume(self, 0.5)
```

### Audio.SetPitch

```lua
Audio.SetPitch(entity, pitch)
```

Sets playback pitch for the AudioSourceComponent.

Example:

```lua
Audio.SetPitch(self, 0.85)
```

### Audio.SetBusVolume

```lua
Audio.SetBusVolume(bus, volume)
```

Sets a global bus volume: Master, Music, SFX, UI, or Ambience.

Example:

```lua
Audio.SetBusVolume("Music", 0.6)
```

### Audio.PlayOneShot

```lua
Audio.PlayOneShot(path)
```

Plays a one-shot audio file relative to the project.

Example:

```lua
Audio.PlayOneShot("Assets/Audio/pickup.wav")
```

## Scene

Runtime scene loading helpers for menu and flow control

### Scene.LoadByBuildIndex

```lua
Scene.LoadByBuildIndex(index)
```

Queues a runtime scene change using the included build-scene index.

Example:

```lua
function OnPlayButtonClicked(self, buildIndex)
    Scene.LoadByBuildIndex(buildIndex)
end
```

### Scene.LoadByName

```lua
Scene.LoadByName(name)
```

Queues a runtime scene change using the scene asset name.

Example:

```lua
function OnPlayButtonClicked(self, sceneName)
    Scene.LoadByName(sceneName)
end
```

## Save

Small key-value save slots for gameplay flags and progress

### Save.SetBool

```lua
Save.SetBool(key, value)
```

Stores a boolean value in the current save state.

Example:

```lua
Save.SetBool("door_open", true)
```

### Save.GetBool

```lua
Save.GetBool(key, default) -> bool
```

Reads a boolean value, returning the default if it is missing.

Example:

```lua
if Save.GetBool("door_open", false) then print("open") end
```

### Save.SetNumber

```lua
Save.SetNumber(key, value)
```

Stores a numeric value.

Example:

```lua
Save.SetNumber("coins", 3)
```

### Save.GetNumber

```lua
Save.GetNumber(key, default) -> number
```

Reads a numeric value, returning the default if it is missing.

Example:

```lua
local coins = Save.GetNumber("coins", 0)
```

### Save.SetString

```lua
Save.SetString(key, value)
```

Stores a string value.

Example:

```lua
Save.SetString("checkpoint", "crypt")
```

### Save.GetString

```lua
Save.GetString(key, default) -> string
```

Reads a string value, returning the default if it is missing.

Example:

```lua
local checkpoint = Save.GetString("checkpoint", "start")
```

### Save.WriteSlot

```lua
Save.WriteSlot(slotName) -> bool
```

Writes the current save state to Saves/<slotName>.json.

Example:

```lua
Save.WriteSlot("slot1")
```

### Save.LoadSlot

```lua
Save.LoadSlot(slotName) -> bool
```

Loads a save state from Saves/<slotName>.json.

Example:

```lua
Save.LoadSlot("slot1")
```

## Dialogue

Dialogue entry lookup for authored conversations

### Dialogue.GetEntryCount

```lua
Dialogue.GetEntryCount(entity) -> count
```

Returns the number of authored dialogue entries on the entity.

Example:

```lua
local count = Dialogue.GetEntryCount(self)
```

### Dialogue.GetEntryByIndex

```lua
Dialogue.GetEntryByIndex(entity, index) -> id, text
```

Returns the stable entry id and text at the ordered index.

Example:

```lua
local id, text = Dialogue.GetEntryByIndex(self, 0)
```

### Dialogue.GetEntryText

```lua
Dialogue.GetEntryText(entity, entryId) -> text
```

Looks up a dialogue entry by its stable id.

Example:

```lua
local text = Dialogue.GetEntryText(self, 3)
```

## Input

Input polling helpers exposed to Lua

### Input.Pressed

```lua
Input.Pressed(action) -> bool
```

Returns true on the frame an action was pressed.

Example:

```lua
if Input.Pressed("Jump") then print("jump") end
```

### Input.Held

```lua
Input.Held(action) -> bool
```

Returns true while an action is held.

Example:

```lua
if Input.Held("MoveForward") then print("move") end
```

### Input.Released

```lua
Input.Released(action) -> bool
```

Returns true on the frame an action was released.

Example:

```lua
if Input.Released("Jump") then print("released") end
```

### Input.MouseDX

```lua
Input.MouseDX() -> value
```

Returns relative mouse delta X.

Example:

```lua
local dx = Input.MouseDX()
```

### Input.MouseDY

```lua
Input.MouseDY() -> value
```

Returns relative mouse delta Y.

Example:

```lua
local dy = Input.MouseDY()
```

### Input.MoveForward

```lua
Input.MoveForward() -> value
```

Returns the mapped forward/back axis.

Example:

```lua
local moveZ = Input.MoveForward()
```

### Input.MoveRight

```lua
Input.MoveRight() -> value
```

Returns the mapped right/left axis.

Example:

```lua
local moveX = Input.MoveRight()
```

### Input.JumpPressed

```lua
Input.JumpPressed() -> bool
```

Convenience helper for the Jump action.

Example:

```lua
if Input.JumpPressed() then print("jump") end
```

### Input.ToggleCameraPressed

```lua
Input.ToggleCameraPressed() -> bool
```

Convenience helper for the ToggleCamera action.

Example:

```lua
if Input.ToggleCameraPressed() then print("camera") end
```

## Debug

Debug utilities

### Debug.print

```lua
print(...)
```

Prints text to the editor console.

Example:

```lua
print("Hello from Lua")
```

