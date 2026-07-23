# Tutorial: Import Model, Texture, Audio, And Script Assets

Goal: add common project files in the paths MiniEngine expects.

## Folder Rules

Use project-relative paths:

```text
Assets/Models/
Assets/Textures/
Assets/Audio/
Assets/Scripts/
```

Do not put gameplay scripts in a top-level `Scripts/` folder. Scene references should use `Assets/Scripts/<name>.lua`.

## Add Files

1. Copy a model to `Assets/Models`.
2. Copy a texture to `Assets/Textures`.
3. Copy a WAV/OGG/MP3/FLAC cue to `Assets/Audio`.
4. Create a Lua script under `Assets/Scripts`.
5. Refresh or reimport assets in the editor, or run:

```powershell
.\tools\reimport-assets.ps1 -ProjectPath .\Path\To\Project\Project.meproj
```

## Validate

```powershell
.\tools\audit-assets.ps1 -ProjectPath .\Path\To\Project\Project.meproj
.\tools\validate-assets.ps1 -ProjectRoots .\Path\To\Project
```

## Next

Continue with `docs/TUTORIAL_LUA_INTERACTABLE.md`.
