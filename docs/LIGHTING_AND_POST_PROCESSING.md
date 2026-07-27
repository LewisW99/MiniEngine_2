# Runtime Lighting, Baking, And Post-Processing

## Realtime lighting contract

MiniEngine uses one world unit as one metre for light range, shadow projection, and attenuation. Light colour is linear RGB. Intensity is a non-negative engine radiance multiplier rather than lumens or lux; this deliberately keeps existing scenes compatible. Directional, spot, and area-approximation directions start from `LightComponent::direction` and are rotated by the entity transform. Point and spot positions come from the transform.

The baseline OpenGL 3.3 path selects one highest-priority directional light first, then nearby point and spot lights by a stable score based on type, luminance, intensity, range attenuation, and entity ID. The active render profile caps the list at 16 shader lights. Baked lights do not enter the realtime list; mixed lights do. Ambient-light entities and the first environment contribute to the ambient term. Area lights are explicitly experimental and use a bounded point-area approximation.

Directional and spot lights support hard or 3x3 PCF shadows. Directional lights use one to three stabilised cascades according to the active profile. Atlas tile size, atlas extent, and slice count are bounded by profile and measured `GL_MAX_TEXTURE_SIZE`. Bias, normal bias, and requested resolution are validated. Static mixed/baked spot shadows reuse a tile only while atlas layout, projection, and all caster transforms/meshes are unchanged. Point shadows are intentionally disabled on the RC baseline path.

The Environment panel reports considered/selected/culled lights, allocated slices, warnings, cascade rows, and a live depth-atlas preview. Scene light gizmos remain full-resolution editor overlays.

## Geometry-aware light baking

The RC baker collects static receivers and separate shadow casters. Imported mesh bounds or deterministic built-in bounds form a bounded CPU ray-test representation. Each receiver gets a planar atlas chart when no dedicated UV2 channel is available. Direct directional/point/spot lighting and deterministic hemisphere AO are traced against the collected geometry. Charts receive configurable padding and edge dilation.

Bake inputs include scene name, atlas/AO settings, geometry bounds, receiver state, light type/mode/transform/cone/range/colour/intensity, and environment ambient. The hash controls incremental reuse. Atlas and manifest publication is temporary-file-first; invalid/interrupted caches rebuild. Cancellation never publishes a partial manifest. Runtime static materials sample the linear PPM atlas using the serialized per-object scale and offset. Dynamic objects continue to use realtime lights and ambient/environment lighting.

This bounded AABB tracing path is deterministic and geometry-aware, but it is not a triangle-accurate multi-bounce production GI solver. The RC contract is direct light plus AO; multi-bounce GI and xatlas-quality UV2 generation remain future enhancements.

## Ordered post-process chain

The explicit order is:

1. linear RGBA16F scene colour;
2. quality-gated bloom mip downsampling and filtered reconstruction;
3. exposure;
4. selected tone mapper;
5. LUT colour grading;
6. vignette and chromatic aberration;
7. FXAA;
8. one final display-gamma conversion.

The supported curves are linear clamp, `c / (1 + c)` Reinhard, the documented Uncharted-style filmic approximation in `PostProcessPipeline::ToneMap`, and the ACES-style fitted curve `(c*(2.51*c+0.03))/(c*(2.43*c+0.59)+0.14)`. Low and retro profiles skip bloom; Balanced, High, and Ultra use three, four, and five mip levels.

Volumes may be global or transform-bounded boxes. Priority and entity ID establish deterministic order. Blend radius and weight determine contribution. Each property has an override bit, so an exposure-only volume cannot accidentally replace LUT, bloom, or tone-map state. The editor reports active contributors and the compiled pass list. Depth of field remains hidden because it has no depth-aware RC implementation.

## LUT workflow and colour space

`.cube` files support `TITLE`, `LUT_3D_SIZE` from 2 through 64, and `DOMAIN_MIN`/`DOMAIN_MAX`. Unsupported LUT directives, malformed rows, invalid domains, and sample-count mismatches return recoverable asset errors. Input and output values are linear RGB. Runtime upload uses an RGB16F strip and trilinear interpolation across blue slices; volume intensity blends between ungraded and graded colour.

The asset database classifies LUTs separately and creates deterministic gradient thumbnails. `MiniAssetWorker` validates them and writes a versioned `ColorLut` cooked payload recorded in `cooked_assets.json`. `Engine/Luts/neutral.cube` is the shipped identity fixture.
