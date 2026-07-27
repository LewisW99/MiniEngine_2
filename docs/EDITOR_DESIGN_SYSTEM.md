# MiniEngine Editor Design System

Phase 5 keeps the editor on ImGui while giving it one MiniEngine-owned visual and layout contract.

## Theme

`Engine/Editor/Design/EditorTheme` owns semantic colours, typography scale, spacing, rounding, state colours, compact/comfortable density, DPI scaling, high contrast, reduced animation, and the semantic icon fallback atlas. Normal editor code should request a semantic role instead of introducing local RGB constants.

Project preferences are stored at `Config/editor_preferences.json`. UI scale is clamped to a safe range and is reapplied without restarting.

## Layouts

The built-in presets are General, Scripting, Visual Graph, Lighting, VFX, UI, and Profiling. Layout state is project-local at `.miniengine/editor-layout.ini`. Invalid or implausible files are renamed to `.invalid` and the General layout is rebuilt. The status bar is always attached to the main viewport and the central dock region reserves its height.

## Workflows

- `Ctrl+Shift+P` opens the command palette. Commands call existing validated editor operations.
- Hierarchy search covers names and editor tags. Ctrl-click supports additive selection. Visibility and lock state are explicit. Drag reparenting rejects self-parenting and ancestor cycles.
- The asset browser supports type filters, grid/list density, thumbnails, dependency and reverse-reference inspection, reimport, repair, and asset-service moves.
- Script diagnostics include pause/resume, call stack, serializable State locals, watch foundation, and beta callback breakpoints.

Keyboard navigation continues to use ImGui navigation. Required actions remain available from menus and the command palette at small window sizes.
