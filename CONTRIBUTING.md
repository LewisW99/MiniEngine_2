# Contributing

MiniEngine is moving from personal prototype to public alpha. Keep changes small, reviewable, and aligned with `Roadmap.md`.

## Before Changing Code

- Read `AGENTS.md`.
- Prefer existing engine/editor patterns.
- Keep `Engine/` independent from `Demo/` headers.
- Avoid raw owning `new`/`delete`.
- Update docs when build, serialization, packaging, or workflow behavior changes.

## Build Check

For editor/runtime work:

```powershell
& "C:\Program Files\Microsoft Visual Studio\18\Community\MSBuild\Current\Bin\amd64\MSBuild.exe" Demo\Demo.vcxproj /p:Configuration=Debug /p:Platform=x64 /m /nodeReuse:false /v:minimal
```

For a full solution check, use `/m:1` until the solution-level parallel scheduling is simplified.

## Pull Request Checklist

- No new hardcoded local paths.
- No generated binaries or intermediates added.
- Engine still builds without Demo headers.
- Risky behavior has a focused test or smoke check.
- Scene/prefab serialization changes include notes in `docs/MIGRATIONS.md`.
- README or docs are updated for user-visible workflow changes.
