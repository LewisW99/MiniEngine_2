# Dependencies

MiniEngine currently uses a Visual Studio solution plus shared `.props` file. vcpkg is the preferred dependency source for third-party libraries except vendored Lua, the currently vendored ImGui docking source tree, and the local ImGuizmo source files.

## vcpkg Manifest

The repository includes `vcpkg.json` with:

- SDL2
- GLEW
- GLM
- Assimp
- nlohmann-json
- miniaudio
- stb

Restore with:

```powershell
vcpkg install --triplet x64-windows
```

## Path Resolution

`Build/MiniEngine.Dependencies.props` resolves dependencies in this order:

1. `VCPKG_ROOT/installed/x64-windows`
2. `vcpkg_installed/x64-windows` inside the repo

Do not commit `vcpkg_installed`.

## ImGui Docking

The current Visual Studio projects compile these sources directly:

```text
External/imgui-docking/imgui.cpp
External/imgui-docking/imgui_demo.cpp
External/imgui-docking/imgui_draw.cpp
External/imgui-docking/imgui_tables.cpp
External/imgui-docking/imgui_widgets.cpp
External/imgui-docking/backends/imgui_impl_sdl2.cpp
External/imgui-docking/backends/imgui_impl_opengl3.cpp
```

This keeps the editor path independent from vcpkg auto-linking and avoids duplicate `imgui.lib`/`imguid.lib` symbols. `Engine/ImGuizmo.cpp` and `Engine/ImGuizmo.h` are also compiled from the repo instead of restored through vcpkg.

## Lua

Lua is vendored under:

```text
Engine/ThirdParty/lua
```

The Lua project builds into `x64/Debug/lua.lib` or the matching configuration output.

## Runtime DLLs

SDL2, GLEW, Assimp, and any other dynamic dependencies must be available next to the executable or on the system DLL path.

For packaged games:

- `DebugGame` may copy debug DLLs from the local build output for developer-only debugging.
- `Development` and `Release` packages copy release DLLs from `vcpkg_installed/x64-windows/bin`.
- If the release DLLs are missing, restore dependencies with `vcpkg install --triplet x64-windows`.
- Do not ship Microsoft debug CRT DLLs or vcpkg debug DLLs to testers.

For MSVC runtime libraries, prefer the latest supported Visual C++ Redistributable for the target architecture rather than copying debug runtime DLLs into the package.

## Adding Dependencies

When adding a dependency:

1. Prefer vcpkg manifest entries.
2. Keep include/library paths in `Build/MiniEngine.Dependencies.props`.
3. Avoid local absolute paths.
4. Document runtime DLL copy requirements here.
5. Update `README.md` if setup steps change.
