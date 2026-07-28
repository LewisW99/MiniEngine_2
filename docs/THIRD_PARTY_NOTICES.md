# Third-Party Notices

Generated from `vcpkg.json` by `tools/generate-third-party-notices.ps1`.
The vcpkg builtin baseline pins the registry revision used to resolve these ports.

## vcpkg dependencies

- `assimp` — see the installed port's `share/assimp/copyright` file for the authoritative license text.
- `glew` — see the installed port's `share/glew/copyright` file for the authoritative license text.
- `glm` — see the installed port's `share/glm/copyright` file for the authoritative license text.
- `miniaudio` — see the installed port's `share/miniaudio/copyright` file for the authoritative license text.
- `nlohmann-json` — see the installed port's `share/nlohmann-json/copyright` file for the authoritative license text.
- `sdl2` — see the installed port's `share/sdl2/copyright` file for the authoritative license text.
- `stb` — see the installed port's `share/stb/copyright` file for the authoritative license text.

## Vendored dependencies

- Lua — `Engine/ThirdParty/lua`; license text is distributed with the Lua source.
- Dear ImGui docking branch — `External/imgui-docking`; license text is distributed with that source tree.
- ImGuizmo — `Engine/ImGuizmo.*`; license text is distributed with the source/header provenance.

## Update policy

Dependency updates require a deliberate manifest/baseline change, license review, Debug and Release build verification, and a package smoke pass.
