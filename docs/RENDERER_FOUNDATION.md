# Renderer Foundation

Phase 8 introduces generational typed render-resource handles, a capability-derived GL 3.3/4.3 tier resolver, a validated pass graph, population-based frame extraction, deterministic opaque/transparent sorting, shader include/variant preprocessing, reflected uniform validation, and last-valid hot-reload fallback.

The active graph is Shadow, Opaque, Transparent, DebugSelection, PostProcess and UiComposite. Modern rendering uses a linear RGBA16F scene target and performs tone mapping plus one gamma conversion in the post-process pass. Retro uses its low-cost LDR path and applies its output conversion directly.

Developer builds enable KHR_debug where available and label primary programs, buffers and render targets. Capability fallbacks are reported at startup. Render snapshots expose visible objects, estimated draws/state changes and upload bytes; pass names and capability reports are available through `Renderer`.
