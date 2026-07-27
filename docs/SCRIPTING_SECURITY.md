# Lua 2.0 Security And Packaging

Project Lua runs sandboxed by default. The base, coroutine, table, string, math, and UTF-8 libraries are available. `io`, `os`, `package`, `debug`, arbitrary dynamic loading, and process execution are not. Native APIs must be registered explicitly in `ScriptApiRegistry`; project data cannot name and invoke arbitrary native addresses. A developer may opt into full standard libraries for one launch with `--trusted-project-scripts` (or a host may set `ScriptSecurityPolicy::trustedProject` before initialization). The runtime logs command-line elevation, and packaged projects remain sandboxed unless the capability is supplied explicitly.

Every protected callback has an instruction budget. Exceeding it disables only the offending component, records entity/script/callback/line/trace context, and pauses the debugger when pause-on-error is enabled. Structural entity destruction requested inside callbacks is queued until `ScriptSystem::EndFrame`.

## Package modes

- Source mode is intended for Development packages and preserves readable `.lua` plus symbols.
- Bytecode mode is intended for Release packages. `MiniAssetWorker` compiles source with the vendored Lua version into a `LuaBytecode` cooked envelope. Debug symbols are preserved by default so release crash reports retain script lines; asset metadata may set `stripDebugSymbols: true` only for an explicit distribution policy.
- Bytecode is version-coupled to the bundled Lua VM and must be recooked when that VM or importer version changes. Authoring source is never modified.

`State` is the only table promised to survive a successful hot reload. Values are limited to nested string-keyed tables containing booleans, numbers, strings, and nil. Unsupported values restart predictably. A failed automatic reload leaves the previous chunk and State live.
