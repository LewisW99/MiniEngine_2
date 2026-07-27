# Visual Scripting Editor

MiniEngine visual scripts now use a dockable Blueprint-style `Visual Graph` workspace instead of a form-only inspector. Open it from **Scripts > Visual Scripting**, use `Ctrl+Alt+V`, or select an entity with a Visual Script component and press **Open Visual Scripting** in Details.

The central canvas supports middle-mouse panning, wheel zoom, draggable nodes, typed data pins, execution pins, and curved execution/data links. Drag from an output pin to a compatible input. Releasing a link on empty space opens a filtered node palette and automatically completes the compatible connection. Right-click empty canvas space to search the registry or add a comment note. Notes and nodes are selectable, draggable, copyable, pasteable, deletable, and undoable.

`Event.Create` is Begin Play, `Event.Update` is Tick, and the collision, trigger, input, timer, UI, audio, entity, scene, variable, flow and approved Lua nodes use the same registry consumed by the compiler. Branch True/False and Sequence outputs preserve their named execution-pin order. Save/Compile validates the graph and refreshes the runtime cache. Compiler diagnostics identify source node IDs and selecting a diagnostic navigates to that node. Runtime breakpoints and variable watches appear in the graph details pane.

Graph authoring files keep positions, comments and named pin links. Cooked runtime bytecode excludes editor-only layout data and remains instruction-budgeted and source mapped.
