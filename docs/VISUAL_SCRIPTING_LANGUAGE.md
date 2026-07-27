# MiniEngine Visual Graph Language 2.0

Visual graphs are versioned authoring assets compiled to `MEVGIR01` bytecode before execution. Entity-behaviour graphs own per-entity state; function graphs are reusable entry/return units. Scene/system graphs, arrays, maps, coroutines, inheritance, macros and generics are deliberately outside the RC language.

## Types and pins

Pins are either execution pins or typed data pins. Values are Bool, Int, Float, String, Vec2, Vec3, Color, EntityRef, AssetRef, or Enum. Int-to-Float is the only implicit numeric widening. All other conversions require an explicit node. Entity references carry index and generation and must be validated at use; asset references are package-relative GUID-backed values. Pure nodes cannot mutate world state; impure nodes require execution flow.

Variables declare stable names, types and defaults. Instance variables persist for the instance lifetime. Locals belong to a function/event invocation. Exposed properties are variables marked `exposed`; only explicitly serializable values may be persisted.

## Execution

Create, Start, Update, FixedUpdate, Destroy, input, collision, trigger, timer and custom events enter deterministic instruction streams. Branch and Sequence choose explicit execution links. ForRange and While require a positive compile-time `maxIterations`; every invocation also has an instruction budget. Delay stores a deterministic continuation in instance state. Gate and DoOnce are instance-local. Recursive function calls are prohibited for RC. Structural world mutation is published through safe-point host events. FixedUpdate receives the fixed scheduler delta.

The compiler migrates version 1 sequential action assets, resolves stable node type IDs, validates links/types/required inputs/runtime eligibility, rejects unbounded cycles, folds literal arithmetic, reports unreachable nodes, emits source node GUIDs, and caches by content hash. Runtime never traverses editor positions or authoring JSON.

## Diagnostics and debugging

Diagnostics have stable codes, severity, node GUID and pin GUID. Runtime failures carry the active source node. Breakpoints pause at source-mapped entries; instance variables are exposed as watches. Release cooking may strip node GUIDs only by explicit metadata policy.

## Schema

Version 2 assets contain `format`, `version`, graph `guid`, `kind`, typed `variables`, stable node/pin GUIDs, typed `links`, dependencies, comments/groups, editor position/size/collapse metadata and compile settings. Editor metadata is ignored by the compiler hash used for runtime semantics where practical.
