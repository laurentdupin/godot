# HTML/CSS Renderer Integration Notes

## Renderer selection

Initialize the renderer from the Godot root and build a Windows editor with

```sh
git submodule update --init --recursive thirdparty/hcsr_newest
python -m SCons platform=windows target=editor arch=x86_64 module_html_css_renderer=hcsr_newest
```

| `module_html_css_renderer` | Linkage | Supported targets |
| --- | --- | --- |
| `hcsr_newest` (default) | Static | Windows x86_64, Linux and macOS x86_64/ARM64, Android ARMv7 and ARM64 |
| `hcsr_newest_dll` | Dynamic | Windows x86_64, Linux x86_64/ARM64 |
| `none` | No HCSR | Raw CPU frame receiver only |

Use matching renderer settings for the editor and export templates. Build Linux
and macOS bundles on the target OS. On Unix and Android,
`module_html_css_hcsr_auto_build=no` requires a current bundle.

### Newest HCSR on Metal (macOS ARM64)

`hcsr_newest` uses the packet-based native renderer in `thirdparty/hcsr_newest`.
On macOS ARM64, `BACKEND_AUTO` and `BACKEND_GPU_AUTO` select Metal when Godot is
running its Metal driver. `BACKEND_METAL` selects it explicitly; `BACKEND_CPU`
remains available. This requires a build with `metal=yes`; Godot currently
disables its Metal driver for x86_64 builds.

```sh
scons platform=macos target=editor arch=arm64 metal=yes module_mono_enabled=yes module_html_css_renderer=hcsr_newest extra_suffix=hcsr_newest generate_bundle=yes -j8
bin/godot.macos.editor.arm64.hcsr_newest.mono --rendering-method mobile --rendering-driver metal --path /path/to/project
```

For a Finder launch, the suffixed command above produces
`bin/godot_macos_editor_hcsr_newest_mono.app`. To update the regular
`bin/godot_macos_editor_mono.app`, use the build helper with your saved macOS
ARM64/Mono/editor settings:

```sh
python3 build_script/build.py --non-interactive --renderer hcsr_newest --suffix ''
```

The helper also generates matching managed assemblies before packaging the app.
Restart an already-running editor to use the new build.

The first build creates the macOS NativeAOT bundle, including the native Metal
renderer. It requires the .NET 10 SDK, CMake, Xcode tools, and llvm-objcopy. SDK
runtime packs are resolved from the exact published version, whether installed
through NuGet or bundled with the SDK. Homebrew SDKs use Homebrew's static Brotli
archives; `HCSR_BROTLI_LIB_DIR` can select another matching-architecture directory.
For deployment to older macOS versions, these archives must also match your
minimum OS version. The Homebrew archives used in local testing target macOS 15;
this build has not been validated on older systems.

Godot supplies the device, textures and command submission. Empty scenes,
solid paint, text and images all use the same RenderingDevice submission path
on Metal, Vulkan and D3D12, including partial uploads and output mipmaps.
Secondary outputs share prepared scene data and own only presentation targets.
A preparation failure is reported; it does not switch to a separate packet
renderer with different painting behavior.

`get_frame_scheduler_diagnostics().frame_synchronization.renderer` reports
`metal`, `vulkan`, `d3d12`, or `cpu`. `render_path` identifies `rendering_device`
or `cpu_reference`; `gpu_recordings` counts recorded RenderingDevice scenes,
not GPU completions.

Run the Metal integration smoke with any project directory and the absolute path
to `modules/html_css/tests/hcsr_newest_metal_smoke.gd`, using `--script` and the
Metal launch flags above. Set `MTL_DEBUG_LAYER=1 MTL_SHADER_VALIDATION=1` for Metal
validation. The test checks empty-scene clearing, text/image uploads, orientation,
canvas sampling, multiple outputs and resize. Also run `hcsr_newest_image_atlas_smoke.gd`,
`hcsr_newest_direct_paint_smoke.gd`, `hcsr_newest_secondary_output_smoke.gd`, and
`hcsr_newest_3d_mipmap_smoke.gd` with the same flags. The 3D test covers explicit
residency of shared Metal texture views under the default barrier synchronization
mode. These GPU tests require a display session; `--headless` disables GPU rendering.

### Android ARMv7 and ARM64

For Android ARMv7 and ARM64 with `hcsr_newest`, run SCons on Windows with `platform=android arch=arm32 module_html_css_renderer=hcsr_newest` or substitute `arch=arm64`. Set `ANDROID_HOME` to the Android SDK directory with Godot's pinned NDK installed. The build uses CMake, Ninja, .NET 10, and the matching `linux-bionic-arm` or `linux-bionic-arm64` NativeAOT runtime pack. To build just the renderer bundle:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File thirdparty/hcsr_newest/tools/build-hcsr-bundle-android.ps1 -AndroidNdkRoot C:/Android/ndk/29.0.14206865
```

Use `target=template_release generate_apk=yes` to package the Godot template. Enable only the built ABI (`armeabi-v7a` or `arm64-v8a`) in the Android export preset for this template.

Set `JAVA_HOME` and run the helper from Windows to build the debug template
and export the example. Add `-Install -Launch -DeviceSerial <serial>` to deploy.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File modules/html_css/tools/build_html_ui_android.ps1 -ExportBackdrop
```

## Size-optimized HTML UI release

`build_profiles/html_ui_release.build` keeps the HTML/CSS module, GDScript,
fallback text rendering, Godot's runtime shader compiler, 2D and 3D rendering,
while removing unused physics, navigation, XR, deprecated compatibility code,
and modules that are not explicit dependencies. The build script supplies the
module-selection flags because SCons resolves modules before applying
feature-profile options. FreeType, MSDF generation, and SVG font support are
retained for ordinary Godot UI. Vulkan and D3D12 remain available, while the
unused OpenGL compatibility backend is disabled.

Build the size-optimized statically linked HCSR template with:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File modules\html_css\tools\build_html_ui_release.ps1
```

Add `-ExportBackdrop` to also create a runnable backdrop gallery under
`modules/html_css/examples/backdrop_2d/build-size-optimized`.

## Exporting source assets

HCSR reads HTML and CSS through Godot's file APIs in editor and exported
builds. Include `*.html,*.css` and any other source assets loaded by path in
the export preset. Keep relative paths intact. See the backdrop gallery's
`export_presets.cfg`. The serialized `HTMLDocument.package_file` field remains
for compatibility. Compiled packages are no longer produced or consumed.

## Frame lifecycle notifications

`HTMLView` and `HTMLRenderTarget` expose `frame_queued(generation)` and
`frame_activated(generation)`. Queued means that the immutable logical frame
has been submitted to the selected backend. Activated means that Godot has
atomically selected that generation's sampled texture, frame metadata, and
hit-test snapshot. `HTMLRenderTarget.rendered` is a compatibility alias for
activation; successful DOM mutation setters schedule work on an engine frame
and do not emit it early.

HCSR prepares the scene for the current host frame. The render thread records
GPU work on Godot's rendering device. When a canvas backdrop is needed, the
canvas preparation callback draws it in order with the surrounding canvas
items. Keep this work on the current frame so input, hit testing and visible
output stay aligned. Use `tests/hcsr_same_frame_appearance_smoke.gd` to check
the first visible frame after a change.

## Atlas packing diagnostics

Set `HCSR_DUMP_ATLAS_DIR` to an absolute directory before launching Godot to
dump each HCSR newest view's live atlas allocations. The variable is read once;
unset or empty disables all dump work. Dumps run on the render thread from the
existing CPU pixels, without GPU readback. PNG encoding and file I/O are
deliberately synchronous debug work; do not benchmark with this flag enabled.

Each changed atlas revision produces
`<document-stem>-<process-id>-<surface-instance-id>-page<N>-rev<R>` files and
overwrites the matching `-latest` set: a checkerboard-composited PNG, an
`-overlay.png` with glyphs green, surfaces orange and images blue, and JSON.
Page zero (the permanent sampling pixel) is excluded. PNGs retain the full
physical page width (initially 1024, growing to 4096) and crop to the highest live allocation. The JSON includes
allocation rectangles, identities, packed area, packing efficiency and the ten
tallest entries. Surface identities include current owning element/object IDs
and packet shape kinds (`raster`/`raster_slice`); original CSS painter shape
types are not exposed by the ABI. Mask-only surfaces can have no draw owner.

Dumps are throttled to once per 500 ms per view. While a changed revision waits
for that interval, debug-only frame requests keep preparation reachable so a
final idle revision is also saved. No dump timers or frame requests run when
the flag is unset. Empty appearance pages use a one-row PNG with `used_rows: 0`;
older revision files remain historical snapshots.

`get_frame_scheduler_diagnostics().frame_synchronization.image_atlas` also
reports `atlas_used_rows` (sum over appearance pages), `atlas_used_rows_by_page`
(page 1 onward), `atlas_packed_area_pixels`, and `atlas_largest_entry`
(`w`, `h`, `kind`, largest by area). These statistics describe live packed
rectangles, including their sampling padding, rather than CPU buffer capacity.

Appearance pages start at 1024 square and grow to 2048/4096 without moving
allocations. `atlas_page_sizes` reports their actual physical extents (page 1
onward); the legacy `page_size` statistic remains the maximum 4096 address space.
The 4096 CPU row stride and mask-plane page encoding are logical addresses,
independent of GPU texture dimensions. RenderingDevice backends copy existing
pixels on the GPU when growing, then upload new allocation patches. OpenGL 3
recreates its array and restores only live bounds, using no newer copy-image API.
Initial page creation also uploads only live bounds; empty space is GPU-cleared.

Atlas asset retirement consumes `hcsr_draw_packet_get_resource_liveness()` from
HCSR's canonical publication. It includes image sources, glyph identities and
all raster/mask/backdrop surfaces, and is shared by placement-only frames.
Interactive and Godot consume the same live-dependency product; hosts retain
ownership of atlas slots, pending raster upgrades and GPU release timing.
Raster-level/fallback selection uses the shared `hcsr_atlas_*` policy helpers.
The renderer does not independently infer appearance lifetime from paint styles.

## Backdrop input for canvas and world-space HTML

Backdrop filtering must use an explicit Godot render-graph input. The HTML
renderer must not capture the window or reach back into `RenderingServer` on
its own. For a canvas `HTMLView`, Godot supplies the resolved canvas or camera
color immediately before the HTML pass. For an `HTMLSurface3D`, the scene
supplies a camera, viewport, portal, or application texture representing what
is behind the panel from the intended viewpoint.

The host-owned GPU request should carry the color image/view or D3D12 resource,
its generation, physical size, format and color space, UV-to-backdrop transform,
current layout/resource state, and synchronization token. HCSR copies only
conservative filter regions, applies blur and color operations, clips them to
the CSS shape, and composites into the same host-owned HTML target. Godot remains
responsible for capture timing, HDR policy, MSAA resolve, depth/occlusion, mip
generation, and mapping a 3D ray hit's UV back to HTML pixel coordinates.

This keeps the HTML paint contract identical for 2D and 3D. Only the source of
the backdrop texture and the coordinate transform differ. If a world-space
panel has no meaningful scene-color source, backdrop filtering should be
disabled or use an explicitly assigned texture instead of silently sampling the
screen-space viewport.

For canvas UI, the default mapping is one scene-color texel per viewport pixel.
For a flat 3D panel, prefer a panel-local camera/portal texture; alternatively,
pass a 3x3 projective mapping from HTML pixel coordinates to the active camera
texture. Curved panels require a host-generated UV map or a panel-local
reprojection because one projective transform cannot describe them.

The scene-color capture must happen before the HTML panel is drawn, and HCSR
must copy each conservative filter region before applying blur or color passes.
Sampling the destination texture in place would create undefined GPU feedback;
capturing after the panel draw would create a recursive previous-frame image.
Panels may share a camera-color capture, while portal/reprojected textures are
normally panel-specific. Pointer interaction remains independent: Godot raycasts
the panel, converts hit UV to HTML pixels, and sends the same pointer input used
by a canvas `HTMLView`.

## Element geometry queries

The newest renderer exposes `HTMLView.get_element_html_rect(id)` in HTML layout
coordinates and `get_element_rect(id)` in local Control coordinates, the inverse
of `local_to_html_position()`. Control position/scale in its parent are not
included; use `get_global_transform_with_canvas()` if a global point is needed.
All viewport sizing modes use the same conversion as input dispatch.
`HTMLRenderTarget` exposes both methods too; its local units are its layout units.

Queries return the transformed, axis-aligned border box, including scrolling,
without clipping it to ancestors or testing occlusion/pointer eligibility. They
generate no pointer events, hover changes, frame requests, or paint work.
Missing IDs, elements without a rendered box (including `display:none` ancestors),
and documents without a completed layout return `Rect2()`. A box with a zero
layout width or height keeps its position and remaining extent when untransformed.
Use `has_area()` to check whether the returned rectangle has positive area.
Hiding the source Godot Control does not hide the HTML document from these queries.

Geometry is from the last completed scene step. Mutations are queued: a query
immediately after a mutation still sees the previous committed layout. Wait for
the next frame's `RenderingServer.frame_post_draw` before querying the update.
The query does not synchronously flush writes or advance animation time.
Fractional coordinates are preserved. Pointer/action payload `bounds` now also
use `Rect2` (previously integer-rounded `Rect2i`) to report the same HTML box.

Run `tests/hcsr_element_geometry_smoke.gd` in an empty project to validate sizing
modes, scaled controls, action clicks, hidden/occluded boxes, mutation timing,
fractional geometry and render-target parity.

## Per-view memory and hidden panels

For the newest renderer, `HTMLView.release_targets_when_hidden` is opt-in
(default `false`). When enabled,
visibility changes release the main view's output/mipmap textures, its compositing
scratch targets, and its backdrop mask on the rendering thread. The document,
layout, font references, raster appearances and atlas remain warm. Showing the
view requests a new host frame and recreates the presentation resources.
`HTMLViewOutput` targets are independent consumers: they remain live and continue
to render even when their source Control is hidden. This preserves 3D/XR use.

Under `OS.low_processor_usage_mode`, newest-renderer views wake RenderingServer
while a frame request, animation, or output completion is pending. Hidden views
and secondary-output producers request the draw directly because a hidden
CanvasItem's `queue_redraw()` does not mark the rendering server changed. Once
the surface is idle, internal processing stops and no draw is requested.
`tests/hcsr_hidden_output_low_processor_smoke.gd` verifies hidden text mutations,
secondary-output resizing, finite animations/transitions, ancestor visibility,
visible-view updates, and zero draws after settling. Copy it into an otherwise
empty Godot project and run it with `--script res://hcsr_hidden_output_low_processor_smoke.gd`
and a real rendering driver (not `--headless`). It counts process-loop iterations
instead of waiting for draw signals, which would hide the starvation being tested.

Base system fonts and explicit `@font-face` files are shared across HCSR views.
Variation instances, fallback-stack construction and shaping scratch remain local.
Explicit assets still use the document asset provider; sharing uses the resolved
path/package and file modification time. The last view using a shared base font
releases the pool's reference. Godot's separate implicit system-fallback cache
already shares font-file bytes process-wide and has its own engine lifetime.
TTC collections still use Godot's full-file loader; no face extraction is attempted.

`HTMLView.get_frame_scheduler_diagnostics().memory` reports:

- `scene_objects`, computed/cascaded property counts, `scene_raster_bytes` and
  raster-entry count: scene-owned content, excluding allocator/object overhead.
- `cached_native_packet_payload_bytes`: requested unmanaged bytes for the cached
  publication, counting shared definitions once. Excludes old in-flight packets,
  pinned managed pixels and allocator overhead.
- Cached managed draw/surface counts; these are counts, not heap-size estimates.
- CPU atlas pixel bytes and shared base-font byte counts. Shared font bytes are
  references to process resources and must not be summed across views. Implicit
  TextServer fallback fonts are outside these font-pool counters.
- `process_managed_heap_bytes`: non-collecting `GC.GetTotalMemory(false)` across
  all HCSR views, including uncollected garbage. GC committed/heap/fragmentation
  figures describe the last GC, not the current view. Before the first GC those
  last-GC counters can be zero. `process_server_gc` identifies the active policy.

The memory snapshot is collected only when diagnostics are requested. It does not
force GC, impose a process heap limit, or add per-frame allocation tracing. It is
not a full private-RAM census: engine allocations, native font/shader/driver
allocations, runtime metadata and allocator slack require process profiling.

Regression: `modules/html_css/tests/hcsr_view_memory_smoke.gd` tests repeated
hide/show pixel equality, target retirement, surviving independent outputs and
shared-font lifetime on RenderingDevice and OpenGL backends. An optional
`res://memory-font.ttf` fixture also exercises shared authored fonts.

`apply_element_mutations` also accepts `{"operation":"move_element",
"id":"existing-row", "name":"destination-parent", "index":0}`. This moves
the existing live subtree before the element child at `index` (negative appends),
preserving node identities, form values, focus and text selection. Indices are
evaluated in command order against the current child list. Moving an ancestor
into its own subtree or moving the document element is rejected.

### Malformed mutation fragments

`set_element_inner_html`, `set_body_inner_html` and `apply_element_mutations` (`set_inner_html` and
`insert_html`) validate fragment syntax before accepting work, including before
the first frame creates the scene. A malformed fragment rejects the whole
submitted batch without queuing any of its commands. Previously accepted batches
remain queued. Rejection leaves the completed texture and scene usable; it does
not become a terminal preparation error. Later valid mutations can render normally.

HCSR's strict fragment parser rejects incomplete/mismatched tags, duplicate
attributes, a bare `<`, and TMP-only markup such as `<space=-3em>`. Use text
mutations for literal labels or escape text embedded in markup (`&lt;`). Native
callers receive `HCSR_INVALID_ARGUMENT` and a syntax diagnostic through
`hcsr_last_error`; Godot callers receive a non-OK `Error`. Fragments accepted by
the scene ABI carry their parsed tokens until application rather than being parsed
again at the frame boundary. The pre-scene Godot queue validates independently
and reparses when replayed against the newly created scene.

Regression: `modules/html_css/tests/hcsr_invalid_fragment_smoke.gd` checks startup
and live rejection, batch atomicity, retained transparent output pixels, and
recovery with valid markup.

### System-font mappings and detailed memory counters

TextServerAdvanced maps immutable local system fallback font files read-only on
Windows and Unix platforms, keeping them alive until cached fallback faces are
freed. If mapping fails, ordinary FileAccess byte loading is used. Authored font
assets retain their existing path. `GODOT_SYSTEM_FONT_DATA_MODE=copy`, set before
startup, selects the byte-copy path for controlled comparisons.

`HCSR_MEMORY_CENSUS=1` enables `frame_synchronization.memory.census` when scheduler
diagnostics are requested. Entries report identity-deduplicated container/item
counts, capacities and `known_payload_bytes`. `payload_measured=false` means the
size is unmeasured, not zero. Payloads exclude managed headers/allocator overhead;
shared references across views are not exclusive allocations and must not be
summed. Compiler/source caches and some component-owned collections are outside
this initial census. Inspection allocates temporary sets; keep it disabled during
memory/performance A/B runs and collect it separately. Rendering does not invoke
this walk.

`modules/html_css/tests/hcsr_font_mapping_probe.gd` measures script fallback
loads, warm shaping, cache clear/reload, multilingual HTML pixels and idle frame
timings. `HCSR_FONT_PROBE_DIR` optionally saves its screenshot for exact A/B image
comparison. Windows private-memory sampling uses PowerShell; those child-process
calls are excluded from shaping/frame timing.

`HTMLView.trim_process_managed_memory()` and the same method on `HTMLRenderTarget`
perform one explicit blocking full compacting collection of the shared HCSR heap.
The returned dictionary includes `elapsed_ms`, `managed_before/after` and
`committed_before/after`; unsupported backends return an empty dictionary. This
can pause every HCSR view. It is never called automatically during rendering,
hide/show or diagnostics; it does not release font, atlas or GPU resources.

The memory census now also includes compiler-owned rule/selector/declaration
lists, inline inputs, cascade combinations, unresolved maps and element attributes
(categories 23–30). Compiler strings/values use the same identity deduplication.
Dictionary entry sizes, some compiler indexes/keyframes and native host resources
remain outside exact byte accounting. Offline CLR field-graph inspection is
available through HCSR's reference host; it is not run by the NativeAOT renderer.

### Shared newest-renderer atlas

GPU HTMLViews now lease slots from one atlas per RenderingDevice generation (or
Godot OpenGL share group). The backing owner owns CPU pixels and GPU textures;
views keep their asset provider, raster-demand policy and descriptor bindings.
Glyph slots are shared by font-face RID/generation, glyph and raster size;
images and scene surfaces keep independent view leases. Relative asset paths
are never used as cross-document identity. Upload acknowledgement belongs to the
backing owner, and texture replacement invalidates each view's bindings lazily.
Last-borrower release destroys the backing owner on the render thread.

Small allocations prefer low-coordinate physical extents, so a temporary large
surface need not permanently enlarge a shared page. GPU extents may shrink from
live bounds without relocating slots. RasterAtlas's fixed CPU stride is unchanged.
The eight appearance-page budget now applies to the shared context, not per view.

`image_atlas.atlas_pool_id` identifies shared accounting. Deduplicate
`shared_atlas_gpu_bytes` and `shared_atlas_cpu_pixel_bytes` by this ID when adding
views. `atlas_cpu_pixel_bytes` is view-exclusive CPU residency (zero for GPU
pooled views). `owned_gpu_pixel_and_buffer_bytes` excludes shared textures.
`gpu_atlas_bytes` remains a compatibility alias for borrowed texture residency,
as does `gpu_atlas_borrowed_bytes`; do not sum it across views.
`gpu_atlas_retired_pages` is now the context owner's retirement count.
These diagnostics describe the last prepared frame, not an asynchronous live scan.

`tests/hcsr_shared_atlas_smoke.gd` covers sharing, provider isolation, growth and
shrink, resolution changes, hide/show and borrower destruction/recreation. Pass
`-- --groups` to include masks, foreground blur and group opacity.
`tests/hcsr_shared_atlas_interaction_probe.gd` uses two views, 200 deterministic
random positions, ten settling frames and a click at every position.
