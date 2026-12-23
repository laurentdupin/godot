# HCSR review progress

[Review and finding index](HCSR_CODE_REVIEW.md) · Parts 1–25 recorded · Next ID **HCSR-578**

**80,819 of 215,650 lines in 370 files received full source review (37.48%).** The other 134,831 lines in 855 files received automated static checks with targeted inspection. All 1,225 non-vendored text files are inventoried. The manual line-by-line review remains incomplete.

## Coverage method

Parts 22 and 23 share a single coverage update. All 145,429 remaining lines were scanned sequentially from pinned Git objects for readback and wait sites, frame delays, allocations and copies, known limitations, comparison thresholds, expensive paint features and live states. The full-read table adds 50 files inspected in detail, including Godot C++ code, the native codecs, Metal and selected tests and comparison tools. Standard repeated license banners were filtered from some source displays. The separate table below retains the backlog for a full manual read. Targeted excerpts in that table do not earn full-read credit.

**Additional checks** — Parsed 27 JSON/build documents, 66 XML-family documents, 29 Python/SCsub syntax trees and 142 HTML fixtures. Checked row widths in 18 CSVs. Both CSS inventories contain 927 distinct property names. The newer inventory lists 331 PATH_FOUND and 58 PARTIAL entries, which describe historical source coverage only. Checked literal local HTML references against tracked assets, including binary assets by name. The unmatched missing.png in the ImageAtlas example is a deliberate missing-image case. Dynamic URLs and CSS dependencies remain outside this reference check.

Verified all 26 Vulkan manifest digests after newline normalization. Walked instruction boundaries in all 13 SPIR-V word arrays, checking headers, entry point counts and balanced function counts. All 30 generated shader strings have balanced brace counts. Part 24 also compared the 14 generated source outputs byte for byte with in-memory generator output from the pinned inputs. The 3,863-line generated header remains in the automated table to avoid conflating exact equivalence with a separate manual read. These checks do not prove source-to-binary equivalence or pixel accuracy. No build, shader compilation, application run, benchmark or editor interaction was performed.

**Manual follow-up order** — Start with the native smoke tests, NativeInteractiveProgram.cs, the other test and benchmark drivers, examples and historical records. Keep IDs stable and count a file only once.

## Scope and verification

- Godot `605edc73599da4b38b08f1baa020bdfa84e04194` under `modules/html_css/`.

- HCSR `cb8b96f8b4c72fe166723214105b634e2cf18172` under `thirdparty/hcsr_newest/`, excluding `native/third_party/` within that repository.

- Tracked text includes tests, examples, tools and documentation. Binary files are outside the line count. The original 474,719 lines included 259,069 vendored lines.

- Parts 1–11 were reconstructed from their installment ledgers. All 370 completed paths and line counts match the pinned Git blobs. Counts include blank lines and any final unterminated line. A complete entry records the earlier review, not a second review or a fix.

## Installments

| Part | Files | Lines | Cumulative lines | New IDs |
|---:|---:|---:|---:|---|
| [1](HCSR_CODE_REVIEW.md#part-1) | 10 | 1,795 | 1,795 | 001–015 |
| [2](HCSR_CODE_REVIEW.md#part-2) | 17 | 4,410 | 6,205 | 016–029 |
| [3](HCSR_CODE_REVIEW.md#part-3) | 18 | 3,479 | 9,684 | 030–043 |
| [4](HCSR_CODE_REVIEW.md#part-4) | 16 | 4,797 | 14,481 | 044–058 |
| [5](HCSR_CODE_REVIEW.md#part-5) | 9 | 2,744 | 17,225 | 059–071 |
| [6](HCSR_CODE_REVIEW.md#part-6) | 5 | 1,108 | 18,333 | 072–080 |
| [7](HCSR_CODE_REVIEW.md#part-7) | 1 | 1,995 | 20,328 | 081–094 |
| [8](HCSR_CODE_REVIEW.md#part-8) | 1 | 1,821 | 22,149 | 095–105 |
| [9](HCSR_CODE_REVIEW.md#part-9) | 15 | 1,783 | 23,932 | 106–119 |
| [10](HCSR_CODE_REVIEW.md#part-10) | 9 | 1,410 | 25,342 | 120–134 |
| [11](HCSR_CODE_REVIEW.md#part-11) | 7 | 1,475 | 26,817 | 135–149 |
| [12](HCSR_CODE_REVIEW.md#part-12) | 0 complete, 1 partial | 3,355 | 30,172 | 150–176 |
| [13](HCSR_CODE_REVIEW.md#part-13) | 7 completed | 4,375 | 34,547 | 177–214 |
| [14](HCSR_CODE_REVIEW.md#part-14) | 13 | 3,577 | 38,124 | 215–256 |
| [15](HCSR_CODE_REVIEW.md#part-15) | 3 complete, 1 partial | 4,115 | 42,239 | 257–300 |
| [16](HCSR_CODE_REVIEW.md#part-16) | 17 completed | 5,263 | 47,502 | 301–345 |
| [17](HCSR_CODE_REVIEW.md#part-17) | 34 completed | 4,198 | 51,700 | 346–394 |
| [18](HCSR_CODE_REVIEW.md#part-18) | 21 completed | 4,267 | 55,967 | 395–443 |
| [19](HCSR_CODE_REVIEW.md#part-19) | 33 completed | 4,952 | 60,919 | 444–477 |
| [20](HCSR_CODE_REVIEW.md#part-20) | 30 completed | 4,496 | 65,415 | 478–512 |
| [21](HCSR_CODE_REVIEW.md#part-21) | 41 completed | 4,806 | 70,221 | 513–540 |
| [22](HCSR_CODE_REVIEW.md#part-22) and [23](HCSR_CODE_REVIEW.md#part-23) | 50 completed | 8,033 | 78,254 | 541–573 |
| [24](HCSR_CODE_REVIEW.md#part-24) | 2 completed | 1,491 | 79,745 | 574 |
| [25](HCSR_CODE_REVIEW.md#part-25) | 11 completed | 1,074 | 80,819 | 575–577 |

Part 12 covered SceneLayoutSystem.cs lines 1–3,355. Part 13 covered lines 3,356–7,231 and six complete helpers. The completed-file ledger counts the layout file once.

Parts 15 and 16 covered SceneDocumentCompiler.cs lines 1–3,700 and 3,701–5,883 respectively. The completed-file ledger counts the compiler once.

## Completed files

| Part | Path | Lines reviewed |
|---:|---|---:|
| 1 | [modules/html_css/backend/hcsr_newest_raster_resources.h](modules/html_css/backend/hcsr_newest_raster_resources.h) | 1–163 |
| 1 | [modules/html_css/backend/hcsr_newest_raster_resources.cpp](modules/html_css/backend/hcsr_newest_raster_resources.cpp) | 1–575 |
| 1 | [modules/html_css/backend/hcsr_newest_atlas_pool.cpp](modules/html_css/backend/hcsr_newest_atlas_pool.cpp) | 1–195 |
| 1 | [modules/html_css/backend/hcsr_newest_atlas_debug.cpp](modules/html_css/backend/hcsr_newest_atlas_debug.cpp) | 1–199 |
| 1 | [thirdparty/hcsr_newest/src/Renderer.Scene/RasterAtlas.cs](thirdparty/hcsr_newest/src/Renderer.Scene/RasterAtlas.cs) | 1–207 |
| 1 | [thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.RasterAtlas.cs](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.RasterAtlas.cs) | 1–93 |
| 1 | [thirdparty/hcsr_newest/native/include/hcsr_atlas.h](thirdparty/hcsr_newest/native/include/hcsr_atlas.h) | 1–41 |
| 1 | [modules/html_css/tests/hcsr_atlas_asset_lifetime_smoke.gd](modules/html_css/tests/hcsr_atlas_asset_lifetime_smoke.gd) | 1–79 |
| 1 | [modules/html_css/tests/hcsr_newest_text_atlas_smoke.gd](modules/html_css/tests/hcsr_newest_text_atlas_smoke.gd) | 1–100 |
| 1 | [modules/html_css/tests/hcsr_newest_image_atlas_smoke.gd](modules/html_css/tests/hcsr_newest_image_atlas_smoke.gd) | 1–143 |
| 2 | [modules/html_css/backend/hcsr_newest_scene_renderer.h](modules/html_css/backend/hcsr_newest_scene_renderer.h) | 1–166 |
| 2 | [modules/html_css/backend/hcsr_newest_scene_renderer.cpp](modules/html_css/backend/hcsr_newest_scene_renderer.cpp) | 1–1,781 |
| 2 | [modules/html_css/backend/hcsr_newest_scene_renderer_gl.cpp](modules/html_css/backend/hcsr_newest_scene_renderer_gl.cpp) | 1–761 |
| 2 | [modules/html_css/backend/hcsr_newest_backdrop.h](modules/html_css/backend/hcsr_newest_backdrop.h) | 1–30 |
| 2 | [modules/html_css/backend/hcsr_newest_backdrop.cpp](modules/html_css/backend/hcsr_newest_backdrop.cpp) | 1–284 |
| 2 | [thirdparty/hcsr_newest/native/include/hcsr_backdrop_submission.h](thirdparty/hcsr_newest/native/include/hcsr_backdrop_submission.h) | 1–68 |
| 2 | [thirdparty/hcsr_newest/native/include/hcsr_scene_submission.h](thirdparty/hcsr_newest/native/include/hcsr_scene_submission.h) | 1–87 |
| 2 | [thirdparty/hcsr_newest/native/include/hcsr_compositing.h](thirdparty/hcsr_newest/native/include/hcsr_compositing.h) | 1–360 |
| 2 | [thirdparty/hcsr_newest/native/include/hcsr_gpu_packet.h](thirdparty/hcsr_newest/native/include/hcsr_gpu_packet.h) | 1–121 |
| 2 | [thirdparty/hcsr_newest/native/include/hcsr_scene_clip.inc](thirdparty/hcsr_newest/native/include/hcsr_scene_clip.inc) | 1–30 |
| 2 | [thirdparty/hcsr_newest/native/include/hcsr_paint_shader.inc](thirdparty/hcsr_newest/native/include/hcsr_paint_shader.inc) | 1–260 |
| 2 | [thirdparty/hcsr_newest/native/renderers/common/shaders/godot.vert](thirdparty/hcsr_newest/native/renderers/common/shaders/godot.vert) | 1–92 |
| 2 | [thirdparty/hcsr_newest/native/renderers/common/shaders/opengl.vert](thirdparty/hcsr_newest/native/renderers/common/shaders/opengl.vert) | 1–69 |
| 2 | [modules/html_css/tests/hcsr_same_frame_appearance_smoke.gd](modules/html_css/tests/hcsr_same_frame_appearance_smoke.gd) | 1–53 |
| 2 | [modules/html_css/tests/hcsr_newest_backdrop_mask_smoke.gd](modules/html_css/tests/hcsr_newest_backdrop_mask_smoke.gd) | 1–66 |
| 2 | [modules/html_css/tests/hcsr_newest_backdrop_fusion_smoke.gd](modules/html_css/tests/hcsr_newest_backdrop_fusion_smoke.gd) | 1–72 |
| 2 | [modules/html_css/tests/hcsr_gpu_group_coverage_smoke.gd](modules/html_css/tests/hcsr_gpu_group_coverage_smoke.gd) | 1–110 |
| 3 | [modules/html_css/backend/html_surface_hcsr_newest_backend.h](modules/html_css/backend/html_surface_hcsr_newest_backend.h) | 1–113 |
| 3 | [modules/html_css/backend/html_surface_hcsr_newest_backend.cpp](modules/html_css/backend/html_surface_hcsr_newest_backend.cpp) | 1–1,726 |
| 3 | [modules/html_css/html_texture.h](modules/html_css/html_texture.h) | 1–72 |
| 3 | [modules/html_css/html_texture.cpp](modules/html_css/html_texture.cpp) | 1–243 |
| 3 | [modules/html_css/html_view_output.h](modules/html_css/html_view_output.h) | 1–40 |
| 3 | [modules/html_css/html_view_output.cpp](modules/html_css/html_view_output.cpp) | 1–107 |
| 3 | [modules/html_css/doc_classes/HTMLViewOutput.xml](modules/html_css/doc_classes/HTMLViewOutput.xml) | 1–56 |
| 3 | [thirdparty/hcsr_newest/native/include/hcsr_scene_hierarchy.h](thirdparty/hcsr_newest/native/include/hcsr_scene_hierarchy.h) | 1–178 |
| 3 | [thirdparty/hcsr_newest/native/include/hcsr_scene_hierarchy.inc](thirdparty/hcsr_newest/native/include/hcsr_scene_hierarchy.inc) | 1–34 |
| 3 | [thirdparty/hcsr_newest/native/include/hcsr_scene_opacity.h](thirdparty/hcsr_newest/native/include/hcsr_scene_opacity.h) | 1–19 |
| 3 | [thirdparty/hcsr_newest/native/include/hcsr_submission_contract.h](thirdparty/hcsr_newest/native/include/hcsr_submission_contract.h) | 1–21 |
| 3 | [modules/html_css/tests/hcsr_render_recovery_smoke.gd](modules/html_css/tests/hcsr_render_recovery_smoke.gd) | 1–40 |
| 3 | [modules/html_css/tests/hcsr_runtime_v9_multi_output_atomic_probe.gd](modules/html_css/tests/hcsr_runtime_v9_multi_output_atomic_probe.gd) | 1–63 |
| 3 | [modules/html_css/tests/hcsr_runtime_v9_multi_output_resize_probe.gd](modules/html_css/tests/hcsr_runtime_v9_multi_output_resize_probe.gd) | 1–46 |
| 3 | [modules/html_css/tests/hcsr_newest_secondary_output_smoke.gd](modules/html_css/tests/hcsr_newest_secondary_output_smoke.gd) | 1–88 |
| 3 | [modules/html_css/tests/hcsr_hidden_output_low_processor_smoke.gd](modules/html_css/tests/hcsr_hidden_output_low_processor_smoke.gd) | 1–125 |
| 3 | [modules/html_css/tests/hcsr_multi_output_smoke.gd](modules/html_css/tests/hcsr_multi_output_smoke.gd) | 1–387 |
| 3 | [modules/html_css/tests/hcsr_retained_transition_multi_output_smoke.gd](modules/html_css/tests/hcsr_retained_transition_multi_output_smoke.gd) | 1–121 |
| 4 | [modules/html_css/html_render_surface.cpp](modules/html_css/html_render_surface.cpp) | 1–806 |
| 4 | [modules/html_css/html_render_surface.h](modules/html_css/html_render_surface.h) | 1–176 |
| 4 | [modules/html_css/html_view.cpp](modules/html_css/html_view.cpp) | 1–2,336 |
| 4 | [modules/html_css/html_view.h](modules/html_css/html_view.h) | 1–292 |
| 4 | [modules/html_css/backend/html_surface_backend.h](modules/html_css/backend/html_surface_backend.h) | 1–175 |
| 4 | [modules/html_css/backend/html_surface_backend_factory.h](modules/html_css/backend/html_surface_backend_factory.h) | 1–27 |
| 4 | [modules/html_css/backend/html_surface_hcsr_newest_factory.cpp](modules/html_css/backend/html_surface_hcsr_newest_factory.cpp) | 1–87 |
| 4 | [modules/html_css/bridge/html_activation_engine.cpp](modules/html_css/bridge/html_activation_engine.cpp) | 1–64 |
| 4 | [modules/html_css/bridge/html_activation_engine.h](modules/html_css/bridge/html_activation_engine.h) | 1–49 |
| 4 | [modules/html_css/tests/hcsr_first_frame_smoke.gd](modules/html_css/tests/hcsr_first_frame_smoke.gd) | 1–171 |
| 4 | [modules/html_css/tests/hcsr_newest_startup_mutations_smoke.gd](modules/html_css/tests/hcsr_newest_startup_mutations_smoke.gd) | 1–147 |
| 4 | [modules/html_css/tests/hcsr_pointer_phase_smoke.gd](modules/html_css/tests/hcsr_pointer_phase_smoke.gd) | 1–104 |
| 4 | [modules/html_css/tests/hcsr_newest_pointer_leave_smoke.gd](modules/html_css/tests/hcsr_newest_pointer_leave_smoke.gd) | 1–58 |
| 4 | [modules/html_css/tests/hcsr_pointer_cancel_target_smoke.gd](modules/html_css/tests/hcsr_pointer_cancel_target_smoke.gd) | 1–87 |
| 4 | [modules/html_css/tests/hcsr_viewport_size_modes_smoke.gd](modules/html_css/tests/hcsr_viewport_size_modes_smoke.gd) | 1–106 |
| 4 | [modules/html_css/tests/hcsr_frame_budget_smoke.gd](modules/html_css/tests/hcsr_frame_budget_smoke.gd) | 1–112 |
| 5 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneRuntime.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneRuntime.cs) | 1–87 |
| 5 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneInvalidation.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInvalidation.cs) | 1–529 |
| 5 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneMutationSystem.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneMutationSystem.cs) | 1–942 |
| 5 | [thirdparty/hcsr_newest/src/Renderer.Scene/ScenePublicationState.cs](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePublicationState.cs) | 1–83 |
| 5 | [thirdparty/hcsr_newest/src/Renderer.Scene/ScenePublicationWork.cs](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePublicationWork.cs) | 1–53 |
| 5 | [thirdparty/hcsr_newest/src/Renderer.Scene/ScenePublicationPages.cs](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePublicationPages.cs) | 1–168 |
| 5 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneStructuralStyles.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneStructuralStyles.cs) | 1–214 |
| 5 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneIncrementalStyles.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneIncrementalStyles.cs) | 1–460 |
| 5 | [thirdparty/hcsr_newest/src/Hcsr.Scene.Native/HostImageResolver.cs](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/HostImageResolver.cs) | 1–208 |
| 6 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneGpuHierarchy.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGpuHierarchy.cs) | 1–228 |
| 6 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneGpuPacket.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGpuPacket.cs) | 1–469 |
| 6 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneGpuAppearanceBindings.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGpuAppearanceBindings.cs) | 1–200 |
| 6 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneSurfaceBindingRebase.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneSurfaceBindingRebase.cs) | 1–144 |
| 6 | [thirdparty/hcsr_newest/src/Hcsr.Scene.Native/HierarchyStorage.cs](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/HierarchyStorage.cs) | 1–67 |
| 7 | [thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs) | 1–1,995 |
| 8 | [thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.cs](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.cs) | 1–1,821 |
| 9 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneRasterResources.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneRasterResources.cs) | 1–218 |
| 9 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneRasterImage.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneRasterImage.cs) | 1–77 |
| 9 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneResourceLiveness.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneResourceLiveness.cs) | 1–70 |
| 9 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneBoxAppearance.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneBoxAppearance.cs) | 1–150 |
| 9 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneBoxSurfacePaint.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneBoxSurfacePaint.cs) | 1–154 |
| 9 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneBoxPaintGeometry.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneBoxPaintGeometry.cs) | 1–278 |
| 9 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneLocalRasterizer.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLocalRasterizer.cs) | 1–69 |
| 9 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneRasterTilePaint.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneRasterTilePaint.cs) | 1–36 |
| 9 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneShadowPaint.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneShadowPaint.cs) | 1–155 |
| 9 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneAttachedBackground.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAttachedBackground.cs) | 1–92 |
| 9 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneImageSourceMetadata.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneImageSourceMetadata.cs) | 1–38 |
| 9 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneBackgroundImagePaint.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneBackgroundImagePaint.cs) | 1–285 |
| 9 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneImageTileSampler.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneImageTileSampler.cs) | 1–67 |
| 9 | [thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintWorkspace.cs](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintWorkspace.cs) | 1–29 |
| 9 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneImageSampling.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneImageSampling.cs) | 1–65 |
| 10 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneGradientPaint.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGradientPaint.cs) | 1–325 |
| 10 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneGradientGrammar.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGradientGrammar.cs) | 1–71 |
| 10 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneMaskPaint.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneMaskPaint.cs) | 1–360 |
| 10 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneNineSlicePaint.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneNineSlicePaint.cs) | 1–162 |
| 10 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneBorderImagePaint.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneBorderImagePaint.cs) | 1–91 |
| 10 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneClipPathPaint.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneClipPathPaint.cs) | 1–52 |
| 10 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneColorBlend.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneColorBlend.cs) | 1–93 |
| 10 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneNativeControlPaint.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneNativeControlPaint.cs) | 1–112 |
| 10 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextDecorationPaint.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextDecorationPaint.cs) | 1–144 |
| 11 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextShapingSystem.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextShapingSystem.cs) | 1–701 |
| 11 | [thirdparty/hcsr_newest/src/Hcsr.Scene.Native/HostTextShaper.cs](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/HostTextShaper.cs) | 1–189 |
| 11 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneEditableVisualLine.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneEditableVisualLine.cs) | 1–114 |
| 11 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneGraphemeCarets.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGraphemeCarets.cs) | 1–81 |
| 11 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextOverflow.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextOverflow.cs) | 1–179 |
| 11 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextControlGeometry.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextControlGeometry.cs) | 1–144 |
| 11 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextAnnotation.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextAnnotation.cs) | 1–67 |
| 12–13 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs) | 1–7,231 |
| 13 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneFormattingAxes.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneFormattingAxes.cs) | 1–24 |
| 13 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneGridLines.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGridLines.cs) | 1–53 |
| 13 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneGridSyntax.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGridSyntax.cs) | 1–96 |
| 13 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneGridTrackExpansion.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGridTrackExpansion.cs) | 1–56 |
| 13 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutReplay.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutReplay.cs) | 1–147 |
| 13 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneLengthResolver.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLengthResolver.cs) | 1–123 |
| 14 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneViewportSystem.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneViewportSystem.cs) | 1–908 |
| 14 | [thirdparty/hcsr_newest/src/Renderer.Scene/ScenePositioningSystem.cs](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePositioningSystem.cs) | 1–436 |
| 14 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneScrollAnchoring.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneScrollAnchoring.cs) | 1–71 |
| 14 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneScrollMetrics.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneScrollMetrics.cs) | 1–63 |
| 14 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneScrollSnapSystem.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneScrollSnapSystem.cs) | 1–72 |
| 14 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneScrollbarSystem.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneScrollbarSystem.cs) | 1–192 |
| 14 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneContainment.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneContainment.cs) | 1–100 |
| 14 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneContentVisibilitySystem.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneContentVisibilitySystem.cs) | 1–94 |
| 14 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneConditionalStateSystem.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneConditionalStateSystem.cs) | 1–12 |
| 14 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneProjectedGeometry.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneProjectedGeometry.cs) | 1–177 |
| 14 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneMeshClipping.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneMeshClipping.cs) | 1–154 |
| 14 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs) | 1–953 |
| 14 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneEventSystem.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneEventSystem.cs) | 1–345 |
| 15 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneMotionPath.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneMotionPath.cs) | 1–223 |
| 15 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneGeometrySnapshot.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGeometrySnapshot.cs) | 1–153 |
| 15 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneFragmentPaintGeometry.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneFragmentPaintGeometry.cs) | 1–39 |
| 15–16 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs) | 1–5,883 |
| 16 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneAttributeStyles.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAttributeStyles.cs) | 1–130 |
| 16 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneCompiledSelector.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneCompiledSelector.cs) | 1–124 |
| 16 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneSelectorSyntax.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneSelectorSyntax.cs) | 1–180 |
| 16 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneSelectorValidation.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneSelectorValidation.cs) | 1–145 |
| 16 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneSelectorIdentifiers.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneSelectorIdentifiers.cs) | 1–153 |
| 16 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneHtmlSelectorState.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneHtmlSelectorState.cs) | 1–93 |
| 16 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneColorContextSystem.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneColorContextSystem.cs) | 1–93 |
| 16 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneStyleResolver.InlinePreparation.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneStyleResolver.InlinePreparation.cs) | 1–30 |
| 16 | [thirdparty/hcsr_newest/src/Renderer.Scene/CssCustomPropertyResolver.cs](thirdparty/hcsr_newest/src/Renderer.Scene/CssCustomPropertyResolver.cs) | 1–130 |
| 16 | [thirdparty/hcsr_newest/src/Renderer.Scene/CssPropertyMap.cs](thirdparty/hcsr_newest/src/Renderer.Scene/CssPropertyMap.cs) | 1–231 |
| 16 | [thirdparty/hcsr_newest/src/Renderer.Scene/CssValues.cs](thirdparty/hcsr_newest/src/Renderer.Scene/CssValues.cs) | 1–206 |
| 16 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneStyleShorthands.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneStyleShorthands.cs) | 1–460 |
| 16 | [thirdparty/hcsr_newest/src/Renderer.Scene/CssLengthExpressionParser.cs](thirdparty/hcsr_newest/src/Renderer.Scene/CssLengthExpressionParser.cs) | 1–454 |
| 16 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneDeclarationValidation.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDeclarationValidation.cs) | 1–315 |
| 16 | [thirdparty/hcsr_newest/src/Renderer.Scene/CssValueList.cs](thirdparty/hcsr_newest/src/Renderer.Scene/CssValueList.cs) | 1–47 |
| 16 | [thirdparty/hcsr_newest/src/Renderer.Scene/CssValueNames.cs](thirdparty/hcsr_newest/src/Renderer.Scene/CssValueNames.cs) | 1–289 |
| 17 | [thirdparty/hcsr_newest/src/Renderer.Scene/CssValueSyntax.cs](thirdparty/hcsr_newest/src/Renderer.Scene/CssValueSyntax.cs) | 1–379 |
| 17 | [thirdparty/hcsr_newest/src/Renderer.Scene/CssValueMath.cs](thirdparty/hcsr_newest/src/Renderer.Scene/CssValueMath.cs) | 1–85 |
| 17 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneStyleSheetPreparation.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneStyleSheetPreparation.cs) | 1–223 |
| 17 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneCssRuleSyntax.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneCssRuleSyntax.cs) | 1–61 |
| 17 | [thirdparty/hcsr_newest/src/Renderer.Scene/CssDeclarationSyntax.cs](thirdparty/hcsr_newest/src/Renderer.Scene/CssDeclarationSyntax.cs) | 1–61 |
| 17 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneCascadeLayers.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneCascadeLayers.cs) | 1–132 |
| 17 | [thirdparty/hcsr_newest/src/Renderer.Scene/CssMediaQuery.cs](thirdparty/hcsr_newest/src/Renderer.Scene/CssMediaQuery.cs) | 1–165 |
| 17 | [thirdparty/hcsr_newest/src/Renderer.Scene/CssContainerCondition.cs](thirdparty/hcsr_newest/src/Renderer.Scene/CssContainerCondition.cs) | 1–119 |
| 17 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneEnvironmentInputs.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneEnvironmentInputs.cs) | 1–80 |
| 17 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneGeneratedContentGrammar.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGeneratedContentGrammar.cs) | 1–57 |
| 17 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneCssColor.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneCssColor.cs) | 1–213 |
| 17 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneColorInterpolation.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneColorInterpolation.cs) | 1–221 |
| 17 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneFunctionalColors.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneFunctionalColors.cs) | 1–19 |
| 17 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneFilterColor.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneFilterColor.cs) | 1–33 |
| 17 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationValues.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationValues.cs) | 1–152 |
| 17 | [thirdparty/hcsr_newest/src/Renderer.Scene/CssAnimationOverrides.cs](thirdparty/hcsr_newest/src/Renderer.Scene/CssAnimationOverrides.cs) | 1–59 |
| 17 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneProgressTimeline.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneProgressTimeline.cs) | 1–111 |
| 17 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationSystem.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationSystem.cs) | 1–733 |
| 17 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneImageOrientation.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneImageOrientation.cs) | 1–24 |
| 17 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneImagePlacement.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneImagePlacement.cs) | 1–24 |
| 17 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneImagePosition.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneImagePosition.cs) | 1–76 |
| 17 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneImageReferences.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneImageReferences.cs) | 1–12 |
| 17 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneImageSelection.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneImageSelection.cs) | 1–59 |
| 17 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneShapeAlphaContour.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneShapeAlphaContour.cs) | 1–57 |
| 17 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneFontFeatures.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneFontFeatures.cs) | 1–25 |
| 17 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneFontStyle.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneFontStyle.cs) | 1–42 |
| 17 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneFontVariations.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneFontVariations.cs) | 1–22 |
| 17 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneUnicodeText.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneUnicodeText.cs) | 1–93 |
| 17 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneWhitespaceSystem.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneWhitespaceSystem.cs) | 1–109 |
| 17 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextSemanticsSystem.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextSemanticsSystem.cs) | 1–266 |
| 17 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneHyphenation.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneHyphenation.cs) | 1–110 |
| 17 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextEmphasis.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextEmphasis.cs) | 1–32 |
| 17 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextPaintEffects.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextPaintEffects.cs) | 1–34 |
| 17 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextEditingSystem.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextEditingSystem.cs) | 1–310 |
| 18 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneHtmlElementBehaviorSystem.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneHtmlElementBehaviorSystem.cs) | 1–340 |
| 18 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneSelectPopupSystem.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneSelectPopupSystem.cs) | 1–191 |
| 18 | [thirdparty/hcsr_newest/src/Renderer.Scene/BrowserStateComponents.cs](thirdparty/hcsr_newest/src/Renderer.Scene/BrowserStateComponents.cs) | 1–871 |
| 18 | [thirdparty/hcsr_newest/src/Renderer.Scene/HtmlTokenizer.cs](thirdparty/hcsr_newest/src/Renderer.Scene/HtmlTokenizer.cs) | 1–276 |
| 18 | [thirdparty/hcsr_newest/src/Renderer.Scene/HtmlOmittedTags.cs](thirdparty/hcsr_newest/src/Renderer.Scene/HtmlOmittedTags.cs) | 1–128 |
| 18 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneHtmlFragment.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneHtmlFragment.cs) | 1–35 |
| 18 | [thirdparty/hcsr_newest/src/Renderer.Scene/UserAgentStyleProfile.cs](thirdparty/hcsr_newest/src/Renderer.Scene/UserAgentStyleProfile.cs) | 1–112 |
| 18 | [thirdparty/hcsr_newest/src/Renderer.Scene/ScenePagePreload.cs](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePagePreload.cs) | 1–43 |
| 18 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneFieldsetGeometry.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneFieldsetGeometry.cs) | 1–57 |
| 18 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneRangePaint.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneRangePaint.cs) | 1–84 |
| 18 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneTableCellContent.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTableCellContent.cs) | 1–40 |
| 18 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneColumnRulePaint.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneColumnRulePaint.cs) | 1–57 |
| 18 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneBackdropEffect.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneBackdropEffect.cs) | 1–95 |
| 18 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneRasterDensity.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneRasterDensity.cs) | 1–41 |
| 18 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneResourceLifecycle.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneResourceLifecycle.cs) | 1–23 |
| 18 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneCounters.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneCounters.cs) | 1–144 |
| 18 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneCounterStyles.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneCounterStyles.cs) | 1–446 |
| 18 | [thirdparty/hcsr_newest/src/Renderer.Scene/ScenePredefinedCounterStyles.cs](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePredefinedCounterStyles.cs) | 1–96 |
| 18 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneModel.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneModel.cs) | 1–650 |
| 18 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneStyleInstances.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneStyleInstances.cs) | 1–82 |
| 18 | [thirdparty/hcsr_newest/src/Renderer.Scene/ExtendedLayoutComponents.cs](thirdparty/hcsr_newest/src/Renderer.Scene/ExtendedLayoutComponents.cs) | 1–456 |
| 19 | [thirdparty/hcsr_newest/src/Hcsr.Scene.Native/AppearanceRecord.cs](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/AppearanceRecord.cs) | 1–91 |
| 19 | [thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.HeapCapture.cs](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.HeapCapture.cs) | 1–206 |
| 19 | [thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.Memory.cs](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.Memory.cs) | 1–142 |
| 19 | [thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Hcsr.Scene.Native.csproj](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Hcsr.Scene.Native.csproj) | 1–17 |
| 19 | [thirdparty/hcsr_newest/src/Hcsr.Scene.Native/HostStyleSheetResolver.cs](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/HostStyleSheetResolver.cs) | 1–62 |
| 19 | [thirdparty/hcsr_newest/src/Hcsr.Scene.Native/QueuedRadioGroups.cs](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/QueuedRadioGroups.cs) | 1–122 |
| 19 | [thirdparty/hcsr_newest/src/Hcsr.Scene.Native/SubmissionInputs.cs](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/SubmissionInputs.cs) | 1–88 |
| 19 | [thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveImageResources.cs](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveImageResources.cs) | 1–152 |
| 19 | [thirdparty/hcsr_newest/src/Renderer.Interactive/InteractivePaintAtlas.cs](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractivePaintAtlas.cs) | 1–413 |
| 19 | [thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneImageMetadataLoader.cs](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneImageMetadataLoader.cs) | 1–89 |
| 19 | [thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneTextShaper.cs](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneTextShaper.cs) | 1–509 |
| 19 | [thirdparty/hcsr_newest/src/Renderer.Interactive/ReferenceGroupFilters.cs](thirdparty/hcsr_newest/src/Renderer.Interactive/ReferenceGroupFilters.cs) | 1–111 |
| 19 | [thirdparty/hcsr_newest/src/Renderer.Interactive/SceneAreaRenderer.cs](thirdparty/hcsr_newest/src/Renderer.Interactive/SceneAreaRenderer.cs) | 1–15 |
| 19 | [thirdparty/hcsr_newest/src/Renderer.Scene/AssemblyInfo.cs](thirdparty/hcsr_newest/src/Renderer.Scene/AssemblyInfo.cs) | 1–4 |
| 19 | [thirdparty/hcsr_newest/src/Renderer.Scene/Compatibility/IsExternalInit.cs](thirdparty/hcsr_newest/src/Renderer.Scene/Compatibility/IsExternalInit.cs) | 1–3 |
| 19 | [thirdparty/hcsr_newest/src/Renderer.Scene/CssPropertyIds.g.cs](thirdparty/hcsr_newest/src/Renderer.Scene/CssPropertyIds.g.cs) | 1–635 |
| 19 | [thirdparty/hcsr_newest/src/Renderer.Scene/CssPropertyNames.txt](thirdparty/hcsr_newest/src/Renderer.Scene/CssPropertyNames.txt) | 1–311 |
| 19 | [thirdparty/hcsr_newest/src/Renderer.Scene/Hyphenation/SOURCES.txt](thirdparty/hcsr_newest/src/Renderer.Scene/Hyphenation/SOURCES.txt) | 1–5 |
| 19 | [thirdparty/hcsr_newest/src/Renderer.Scene/LayoutComponents.cs](thirdparty/hcsr_newest/src/Renderer.Scene/LayoutComponents.cs) | 1–667 |
| 19 | [thirdparty/hcsr_newest/src/Renderer.Scene/PresentationComponents.cs](thirdparty/hcsr_newest/src/Renderer.Scene/PresentationComponents.cs) | 1–209 |
| 19 | [thirdparty/hcsr_newest/src/Renderer.Scene/Renderer.Scene.csproj](thirdparty/hcsr_newest/src/Renderer.Scene/Renderer.Scene.csproj) | 1–6 |
| 19 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneAllocationProfiling.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAllocationProfiling.cs) | 1–181 |
| 19 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneMemoryCensus.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneMemoryCensus.cs) | 1–160 |
| 19 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneMemoryDiagnostics.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneMemoryDiagnostics.cs) | 1–20 |
| 19 | [thirdparty/hcsr_newest/src/Renderer.Scene/ScenePacketProfiling.cs](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePacketProfiling.cs) | 1–70 |
| 19 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneStyleMemoryInspection.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneStyleMemoryInspection.cs) | 1–76 |
| 19 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneStyleProfileComponent.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneStyleProfileComponent.cs) | 1–36 |
| 19 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneSubmissionPlan.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneSubmissionPlan.cs) | 1–82 |
| 19 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneSurfaceVertices.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneSurfaceVertices.cs) | 1–45 |
| 19 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneTransitionProfileComponent.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTransitionProfileComponent.cs) | 1–85 |
| 19 | [thirdparty/hcsr_newest/src/Renderer.Scene/SceneVerticalOrientation.g.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneVerticalOrientation.g.cs) | 1–114 |
| 19 | [thirdparty/hcsr_newest/src/Renderer.Scene/StyleSchema.cs](thirdparty/hcsr_newest/src/Renderer.Scene/StyleSchema.cs) | 1–160 |
| 19 | [thirdparty/hcsr_newest/src/Renderer.Scene/TrackedPaintBufferList.cs](thirdparty/hcsr_newest/src/Renderer.Scene/TrackedPaintBufferList.cs) | 1–66 |
| 20 | [thirdparty/hcsr_newest/native/renderers/common/hcsr_atlas_updates.hpp](thirdparty/hcsr_newest/native/renderers/common/hcsr_atlas_updates.hpp) | 1–75 |
| 20 | [thirdparty/hcsr_newest/native/renderers/common/hcsr_render_common.cpp](thirdparty/hcsr_newest/native/renderers/common/hcsr_render_common.cpp) | 1–142 |
| 20 | [thirdparty/hcsr_newest/native/renderers/common/hcsr_render_common.hpp](thirdparty/hcsr_newest/native/renderers/common/hcsr_render_common.hpp) | 1–86 |
| 20 | [thirdparty/hcsr_newest/native/renderers/common/hcsr_scene_frame.hpp](thirdparty/hcsr_newest/native/renderers/common/hcsr_scene_frame.hpp) | 1–405 |
| 20 | [thirdparty/hcsr_newest/src/Renderer.Interactive/AtlasAssetLifetimeTests.cs](thirdparty/hcsr_newest/src/Renderer.Interactive/AtlasAssetLifetimeTests.cs) | 1–92 |
| 20 | [thirdparty/hcsr_newest/src/Renderer.Interactive/CompositingUpdateProfile.cs](thirdparty/hcsr_newest/src/Renderer.Interactive/CompositingUpdateProfile.cs) | 1–123 |
| 20 | [thirdparty/hcsr_newest/src/Renderer.Interactive/CompositingUpdateTests.cs](thirdparty/hcsr_newest/src/Renderer.Interactive/CompositingUpdateTests.cs) | 1–133 |
| 20 | [thirdparty/hcsr_newest/src/Renderer.Interactive/FontLayoutParityTests.cs](thirdparty/hcsr_newest/src/Renderer.Interactive/FontLayoutParityTests.cs) | 1–123 |
| 20 | [thirdparty/hcsr_newest/src/Renderer.Interactive/FontStyleParityTests.cs](thirdparty/hcsr_newest/src/Renderer.Interactive/FontStyleParityTests.cs) | 1–117 |
| 20 | [thirdparty/hcsr_newest/src/Renderer.Interactive/GlyphPacketRegressionTests.cs](thirdparty/hcsr_newest/src/Renderer.Interactive/GlyphPacketRegressionTests.cs) | 1–42 |
| 20 | [thirdparty/hcsr_newest/src/Renderer.Interactive/GlyphQualityTests.cs](thirdparty/hcsr_newest/src/Renderer.Interactive/GlyphQualityTests.cs) | 1–101 |
| 20 | [thirdparty/hcsr_newest/src/Renderer.Interactive/GroupEffectMutationTests.cs](thirdparty/hcsr_newest/src/Renderer.Interactive/GroupEffectMutationTests.cs) | 1–78 |
| 20 | [thirdparty/hcsr_newest/src/Renderer.Interactive/GroupOpacityTests.cs](thirdparty/hcsr_newest/src/Renderer.Interactive/GroupOpacityTests.cs) | 1–38 |
| 20 | [thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveAuthorFontSources.cs](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveAuthorFontSources.cs) | 1–106 |
| 20 | [thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveGpuSceneTests.cs](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveGpuSceneTests.cs) | 1–395 |
| 20 | [thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveImageAtlasTests.cs](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveImageAtlasTests.cs) | 1–80 |
| 20 | [thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderDemoCatalog.cs](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderDemoCatalog.cs) | 1–118 |
| 20 | [thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderForm.cs](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderForm.cs) | 1–188 |
| 20 | [thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderView.cs](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderView.cs) | 1–542 |
| 20 | [thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveSystemFontCatalog.cs](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveSystemFontCatalog.cs) | 1–322 |
| 20 | [thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveTextAtlasTests.cs](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveTextAtlasTests.cs) | 1–112 |
| 20 | [thirdparty/hcsr_newest/src/Renderer.Interactive/MaskPaintTests.cs](thirdparty/hcsr_newest/src/Renderer.Interactive/MaskPaintTests.cs) | 1–96 |
| 20 | [thirdparty/hcsr_newest/src/Renderer.Interactive/NativeBackdropTests.cs](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeBackdropTests.cs) | 1–47 |
| 20 | [thirdparty/hcsr_newest/src/Renderer.Interactive/NativeCursorBenchmark.cs](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeCursorBenchmark.cs) | 1–83 |
| 20 | [thirdparty/hcsr_newest/src/Renderer.Interactive/NativeGpuPresenters.cs](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeGpuPresenters.cs) | 1–613 |
| 20 | [thirdparty/hcsr_newest/src/Renderer.Interactive/NativeMarshallingTests.cs](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeMarshallingTests.cs) | 1–37 |
| 20 | [thirdparty/hcsr_newest/src/Renderer.Interactive/Renderer.Interactive.csproj](thirdparty/hcsr_newest/src/Renderer.Interactive/Renderer.Interactive.csproj) | 1–32 |
| 20 | [thirdparty/hcsr_newest/src/Renderer.Interactive/ShadowAtlasParityTests.cs](thirdparty/hcsr_newest/src/Renderer.Interactive/ShadowAtlasParityTests.cs) | 1–29 |
| 20 | [thirdparty/hcsr_newest/src/Renderer.Interactive/SharedAtlasPackingTests.cs](thirdparty/hcsr_newest/src/Renderer.Interactive/SharedAtlasPackingTests.cs) | 1–25 |
| 20 | [thirdparty/hcsr_newest/src/Renderer.Interactive/WindowsFontFallback.cs](thirdparty/hcsr_newest/src/Renderer.Interactive/WindowsFontFallback.cs) | 1–116 |
| 21 | [thirdparty/hcsr_newest/native/include/hcsr.h](thirdparty/hcsr_newest/native/include/hcsr.h) | 1–5 |
| 21 | [thirdparty/hcsr_newest/native/include/hcsr_document_input_shader.h](thirdparty/hcsr_newest/native/include/hcsr_document_input_shader.h) | 1–45 |
| 21 | [thirdparty/hcsr_newest/native/include/hcsr_gpu_coverage.h](thirdparty/hcsr_newest/native/include/hcsr_gpu_coverage.h) | 1–111 |
| 21 | [thirdparty/hcsr_newest/native/include/hcsr_group_effects_shader.inc](thirdparty/hcsr_newest/native/include/hcsr_group_effects_shader.inc) | 1–70 |
| 21 | [thirdparty/hcsr_newest/native/include/hcsr_prepared_drawing.h](thirdparty/hcsr_newest/native/include/hcsr_prepared_drawing.h) | 1–39 |
| 21 | [thirdparty/hcsr_newest/native/include/hcsr_render.h](thirdparty/hcsr_newest/native/include/hcsr_render.h) | 1–156 |
| 21 | [thirdparty/hcsr_newest/native/include/hcsr_render_d3d12.h](thirdparty/hcsr_newest/native/include/hcsr_render_d3d12.h) | 1–92 |
| 21 | [thirdparty/hcsr_newest/native/include/hcsr_render_vulkan.h](thirdparty/hcsr_newest/native/include/hcsr_render_vulkan.h) | 1–115 |
| 21 | [thirdparty/hcsr_newest/native/include/hcsr_scene_coverage.inc](thirdparty/hcsr_newest/native/include/hcsr_scene_coverage.inc) | 1–63 |
| 21 | [thirdparty/hcsr_newest/native/include/hcsr_scene_region.inc](thirdparty/hcsr_newest/native/include/hcsr_scene_region.inc) | 1–12 |
| 21 | [thirdparty/hcsr_newest/native/include/hcsr_scene_region_pixels.inc](thirdparty/hcsr_newest/native/include/hcsr_scene_region_pixels.inc) | 1–8 |
| 21 | [thirdparty/hcsr_newest/native/include/hcsr_scene_region_vertex.inc](thirdparty/hcsr_newest/native/include/hcsr_scene_region_vertex.inc) | 1–6 |
| 21 | [thirdparty/hcsr_newest/native/include/hcsr_scene_snapshot.inc](thirdparty/hcsr_newest/native/include/hcsr_scene_snapshot.inc) | 1–6 |
| 21 | [thirdparty/hcsr_newest/native/include/hcsr_scene_vertex.inc](thirdparty/hcsr_newest/native/include/hcsr_scene_vertex.inc) | 1–51 |
| 21 | [thirdparty/hcsr_newest/native/renderers/common/shaders/backdrop_region.glsl](thirdparty/hcsr_newest/native/renderers/common/shaders/backdrop_region.glsl) | 1–36 |
| 21 | [thirdparty/hcsr_newest/native/renderers/common/shaders/d3d12.prefix](thirdparty/hcsr_newest/native/renderers/common/shaders/d3d12.prefix) | 1–58 |
| 21 | [thirdparty/hcsr_newest/native/renderers/common/shaders/document_region.comp](thirdparty/hcsr_newest/native/renderers/common/shaders/document_region.comp) | 1–52 |
| 21 | [thirdparty/hcsr_newest/native/renderers/common/shaders/metal.prefix](thirdparty/hcsr_newest/native/renderers/common/shaders/metal.prefix) | 1–32 |
| 21 | [thirdparty/hcsr_newest/native/renderers/common/shaders/metal.suffix](thirdparty/hcsr_newest/native/renderers/common/shaders/metal.suffix) | 1–9 |
| 21 | [thirdparty/hcsr_newest/native/renderers/common/shaders/native_scene.glsl](thirdparty/hcsr_newest/native/renderers/common/shaders/native_scene.glsl) | 1–17 |
| 21 | [thirdparty/hcsr_newest/native/renderers/common/shaders/opengl_clear.frag](thirdparty/hcsr_newest/native/renderers/common/shaders/opengl_clear.frag) | 1–2 |
| 21 | [thirdparty/hcsr_newest/native/renderers/common/shaders/opengl_coverage.frag](thirdparty/hcsr_newest/native/renderers/common/shaders/opengl_coverage.frag) | 1–42 |
| 21 | [thirdparty/hcsr_newest/native/renderers/common/shaders/opengl_data.glsl](thirdparty/hcsr_newest/native/renderers/common/shaders/opengl_data.glsl) | 1–8 |
| 21 | [thirdparty/hcsr_newest/native/renderers/common/shaders/opengl_document.frag](thirdparty/hcsr_newest/native/renderers/common/shaders/opengl_document.frag) | 1–22 |
| 21 | [thirdparty/hcsr_newest/native/renderers/common/shaders/opengl_hierarchy.frag](thirdparty/hcsr_newest/native/renderers/common/shaders/opengl_hierarchy.frag) | 1–27 |
| 21 | [thirdparty/hcsr_newest/native/renderers/common/shaders/opengl_region.glsl](thirdparty/hcsr_newest/native/renderers/common/shaders/opengl_region.glsl) | 1–15 |
| 21 | [thirdparty/hcsr_newest/native/renderers/d3d12/hcsr_render_d3d12.cpp](thirdparty/hcsr_newest/native/renderers/d3d12/hcsr_render_d3d12.cpp) | 1–961 |
| 21 | [thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp) | 1–1,494 |
| 21 | [thirdparty/hcsr_newest/native/renderers/vulkan/shaders/coverage.comp](thirdparty/hcsr_newest/native/renderers/vulkan/shaders/coverage.comp) | 1–98 |
| 21 | [thirdparty/hcsr_newest/native/renderers/vulkan/shaders/grayscale.frag](thirdparty/hcsr_newest/native/renderers/vulkan/shaders/grayscale.frag) | 1–426 |
| 21 | [thirdparty/hcsr_newest/native/renderers/vulkan/shaders/grayscale.vert](thirdparty/hcsr_newest/native/renderers/vulkan/shaders/grayscale.vert) | 1–123 |
| 21 | [thirdparty/hcsr_newest/native/renderers/vulkan/shaders/grayscale_texture.frag](thirdparty/hcsr_newest/native/renderers/vulkan/shaders/grayscale_texture.frag) | 1–427 |
| 21 | [thirdparty/hcsr_newest/native/renderers/vulkan/shaders/hierarchy.comp](thirdparty/hcsr_newest/native/renderers/vulkan/shaders/hierarchy.comp) | 1–53 |
| 21 | [thirdparty/hcsr_newest/native/renderers/vulkan/shaders/region.comp](thirdparty/hcsr_newest/native/renderers/vulkan/shaders/region.comp) | 1–31 |
| 21 | [thirdparty/hcsr_newest/native/renderers/vulkan/shaders/region_clear.comp](thirdparty/hcsr_newest/native/renderers/vulkan/shaders/region_clear.comp) | 1–20 |
| 21 | [thirdparty/hcsr_newest/native/renderers/vulkan/shaders/region_copy.comp](thirdparty/hcsr_newest/native/renderers/vulkan/shaders/region_copy.comp) | 1–21 |
| 21 | [thirdparty/hcsr_newest/native/renderers/vulkan/shaders/region_quad.frag](thirdparty/hcsr_newest/native/renderers/vulkan/shaders/region_quad.frag) | 1–3 |
| 21 | [thirdparty/hcsr_newest/native/renderers/vulkan/shaders/region_quad.vert](thirdparty/hcsr_newest/native/renderers/vulkan/shaders/region_quad.vert) | 1–13 |
| 21 | [thirdparty/hcsr_newest/native/renderers/vulkan/shaders/resolve.frag](thirdparty/hcsr_newest/native/renderers/vulkan/shaders/resolve.frag) | 1–4 |
| 21 | [thirdparty/hcsr_newest/native/renderers/vulkan/shaders/resolve.vert](thirdparty/hcsr_newest/native/renderers/vulkan/shaders/resolve.vert) | 1–2 |
| 21 | [thirdparty/hcsr_newest/native/renderers/vulkan/shaders/snapshot.comp](thirdparty/hcsr_newest/native/renderers/vulkan/shaders/snapshot.comp) | 1–31 |
| 22 | [modules/html_css/backend/hcsr_newest_canvas_input_probe.h](modules/html_css/backend/hcsr_newest_canvas_input_probe.h) | 1–106 |
| 22 | [modules/html_css/backend/hcsr_newest_performance_monitor.cpp](modules/html_css/backend/hcsr_newest_performance_monitor.cpp) | 1–117 |
| 22 | [modules/html_css/backend/hcsr_newest_performance_monitor.h](modules/html_css/backend/hcsr_newest_performance_monitor.h) | 1–57 |
| 22 | [modules/html_css/backend/hcsr_newest_text.cpp](modules/html_css/backend/hcsr_newest_text.cpp) | 1–542 |
| 22 | [modules/html_css/backend/hcsr_newest_text.h](modules/html_css/backend/hcsr_newest_text.h) | 1–51 |
| 22 | [modules/html_css/backend/html_surface_cpu_backend.cpp](modules/html_css/backend/html_surface_cpu_backend.cpp) | 1–178 |
| 22 | [modules/html_css/backend/html_surface_cpu_backend.h](modules/html_css/backend/html_surface_cpu_backend.h) | 1–63 |
| 22 | [modules/html_css/backend/html_surface_no_renderer_factory.cpp](modules/html_css/backend/html_surface_no_renderer_factory.cpp) | 1–49 |
| 22 | [modules/html_css/backend/html_surface_unsupported_backend.cpp](modules/html_css/backend/html_surface_unsupported_backend.cpp) | 1–45 |
| 22 | [modules/html_css/backend/html_surface_unsupported_backend.h](modules/html_css/backend/html_surface_unsupported_backend.h) | 1–43 |
| 22 | [modules/html_css/bridge/html_asset_provider.cpp](modules/html_css/bridge/html_asset_provider.cpp) | 1–246 |
| 22 | [modules/html_css/bridge/html_asset_provider.h](modules/html_css/bridge/html_asset_provider.h) | 1–47 |
| 22 | [modules/html_css/bridge/html_frame_types.h](modules/html_css/bridge/html_frame_types.h) | 1–301 |
| 22 | [modules/html_css/bridge/html_source_validator.cpp](modules/html_css/bridge/html_source_validator.cpp) | 1–152 |
| 22 | [modules/html_css/bridge/html_source_validator.h](modules/html_css/bridge/html_source_validator.h) | 1–41 |
| 22 | [modules/html_css/editor/html_css_syntax_highlighters.cpp](modules/html_css/editor/html_css_syntax_highlighters.cpp) | 1–633 |
| 22 | [modules/html_css/editor/html_css_syntax_highlighters.h](modules/html_css/editor/html_css_syntax_highlighters.h) | 1–128 |
| 22 | [modules/html_css/html_document.cpp](modules/html_css/html_document.cpp) | 1–276 |
| 22 | [modules/html_css/html_document.h](modules/html_css/html_document.h) | 1–89 |
| 22 | [modules/html_css/html_render_target.cpp](modules/html_css/html_render_target.cpp) | 1–398 |
| 22 | [modules/html_css/html_render_target.h](modules/html_css/html_render_target.h) | 1–100 |
| 22 | [modules/html_css/html_surface_3d.cpp](modules/html_css/html_surface_3d.cpp) | 1–138 |
| 22 | [modules/html_css/html_surface_3d.h](modules/html_css/html_surface_3d.h) | 1–72 |
| 22 | [modules/html_css/html_text_files.cpp](modules/html_css/html_text_files.cpp) | 1–128 |
| 22 | [modules/html_css/html_text_files.h](modules/html_css/html_text_files.h) | 1–84 |
| 22 | [modules/html_css/register_types.cpp](modules/html_css/register_types.cpp) | 1–121 |
| 22 | [modules/html_css/register_types.h](modules/html_css/register_types.h) | 1–36 |
| 23 | [modules/html_css/tests/hcsr_static_idle_smoke.gd](modules/html_css/tests/hcsr_static_idle_smoke.gd) | 1–73 |
| 23 | [modules/html_css/tests/test_html_document.h](modules/html_css/tests/test_html_document.h) | 1–64 |
| 23 | [modules/html_css/tests/test_html_surface_cpu_backend.h](modules/html_css/tests/test_html_surface_cpu_backend.h) | 1–64 |
| 22 | [thirdparty/hcsr_newest/native/codecs/hcsr_font_engine.cpp](thirdparty/hcsr_newest/native/codecs/hcsr_font_engine.cpp) | 1–1,188 |
| 22 | [thirdparty/hcsr_newest/native/codecs/hcsr_image_codec.c](thirdparty/hcsr_newest/native/codecs/hcsr_image_codec.c) | 1–186 |
| 22 | [thirdparty/hcsr_newest/native/codecs/hcsr_svg_codec.cpp](thirdparty/hcsr_newest/native/codecs/hcsr_svg_codec.cpp) | 1–296 |
| 22 | [thirdparty/hcsr_newest/native/include/hcsr_font_engine.h](thirdparty/hcsr_newest/native/include/hcsr_font_engine.h) | 1–207 |
| 22 | [thirdparty/hcsr_newest/native/include/hcsr_image_codec.h](thirdparty/hcsr_newest/native/include/hcsr_image_codec.h) | 1–116 |
| 22 | [thirdparty/hcsr_newest/native/include/hcsr_render_metal.h](thirdparty/hcsr_newest/native/include/hcsr_render_metal.h) | 1–125 |
| 22 | [thirdparty/hcsr_newest/native/renderers/metal/hcsr_render_metal.mm](thirdparty/hcsr_newest/native/renderers/metal/hcsr_render_metal.mm) | 1–549 |
| 22 | [thirdparty/hcsr_newest/native/renderers/metal/hcsr_render_metal_stub.cpp](thirdparty/hcsr_newest/native/renderers/metal/hcsr_render_metal_stub.cpp) | 1–47 |
| 23 | [thirdparty/hcsr_newest/tools/benchmark-example-baseline.gd](thirdparty/hcsr_newest/tools/benchmark-example-baseline.gd) | 1–84 |
| 23 | [thirdparty/hcsr_newest/tools/build-interactive-shaders.py](thirdparty/hcsr_newest/tools/build-interactive-shaders.py) | 1–25 |
| 23 | [thirdparty/hcsr_newest/tools/compare-chromium-scene.ps1](thirdparty/hcsr_newest/tools/compare-chromium-scene.ps1) | 1–134 |
| 23 | [thirdparty/hcsr_newest/tools/compare-cursor-states.py](thirdparty/hcsr_newest/tools/compare-cursor-states.py) | 1–36 |
| 23 | [thirdparty/hcsr_newest/tools/compare-native-cursor-benchmark.py](thirdparty/hcsr_newest/tools/compare-native-cursor-benchmark.py) | 1–90 |
| 23 | [thirdparty/hcsr_newest/tools/compare-paint-catalog.py](thirdparty/hcsr_newest/tools/compare-paint-catalog.py) | 1–39 |
| 23 | [thirdparty/hcsr_newest/tools/cursor-benchmark-pass.gd](thirdparty/hcsr_newest/tools/cursor-benchmark-pass.gd) | 1–87 |
| 23 | [thirdparty/hcsr_newest/tools/summarize-cursor-benchmarks.py](thirdparty/hcsr_newest/tools/summarize-cursor-benchmarks.py) | 1–82 |
| 23 | [thirdparty/hcsr_newest/tools/summarize-example-baseline.py](thirdparty/hcsr_newest/tools/summarize-example-baseline.py) | 1–129 |
| 23 | [thirdparty/hcsr_newest/tools/verify-godot-region-resize.gd](thirdparty/hcsr_newest/tools/verify-godot-region-resize.gd) | 1–56 |
| 23 | [thirdparty/hcsr_newest/tools/verify-godot-surface-seams.gd](thirdparty/hcsr_newest/tools/verify-godot-surface-seams.gd) | 1–52 |
| 23 | [thirdparty/hcsr_newest/tools/verify-godot-transformed-blur.gd](thirdparty/hcsr_newest/tools/verify-godot-transformed-blur.gd) | 1–63 |
| 24 | [thirdparty/hcsr_newest/native/include/hcsr_scene.h](thirdparty/hcsr_newest/native/include/hcsr_scene.h) | 1–1,021 |
| 24 | [thirdparty/hcsr_newest/tools/generate-paint-shaders.py](thirdparty/hcsr_newest/tools/generate-paint-shaders.py) | 1–470 |
| 25 | [thirdparty/hcsr_newest/native/renderers/tests/atlas_updates_test.cpp](thirdparty/hcsr_newest/native/renderers/tests/atlas_updates_test.cpp) | 1–49 |
| 25 | [thirdparty/hcsr_newest/native/renderers/tests/backdrop_fixture.h](thirdparty/hcsr_newest/native/renderers/tests/backdrop_fixture.h) | 1–53 |
| 25 | [thirdparty/hcsr_newest/native/renderers/tests/coverage_contract_test.cpp](thirdparty/hcsr_newest/native/renderers/tests/coverage_contract_test.cpp) | 1–167 |
| 25 | [thirdparty/hcsr_newest/native/renderers/tests/gpu_fixture.h](thirdparty/hcsr_newest/native/renderers/tests/gpu_fixture.h) | 1–43 |
| 25 | [thirdparty/hcsr_newest/native/renderers/tests/group_fixture.h](thirdparty/hcsr_newest/native/renderers/tests/group_fixture.h) | 1–174 |
| 25 | [thirdparty/hcsr_newest/native/renderers/tests/hierarchy_contract_test.cpp](thirdparty/hcsr_newest/native/renderers/tests/hierarchy_contract_test.cpp) | 1–130 |
| 25 | [thirdparty/hcsr_newest/native/renderers/tests/hierarchy_fixture.h](thirdparty/hcsr_newest/native/renderers/tests/hierarchy_fixture.h) | 1–44 |
| 25 | [thirdparty/hcsr_newest/native/renderers/tests/submission_headers_test.cpp](thirdparty/hcsr_newest/native/renderers/tests/submission_headers_test.cpp) | 1–64 |
| 25 | [thirdparty/hcsr_newest/native/renderers/tests/vulkan_failure_test.cpp](thirdparty/hcsr_newest/native/renderers/tests/vulkan_failure_test.cpp) | 1–78 |
| 25 | [thirdparty/hcsr_newest/tools/gpu-region-validation.gd](thirdparty/hcsr_newest/tools/gpu-region-validation.gd) | 1–162 |
| 25 | [thirdparty/hcsr_newest/tools/verify-gpu-coverage.gd](thirdparty/hcsr_newest/tools/verify-gpu-coverage.gd) | 1–110 |

## Automated checks and targeted inspection only

Counts are lines matching a category, including comments and negative assertions. A line can match multiple categories. Zero means no matching spelling. These are navigation aids, not defect counts. The extra check column identifies a parser or structural check. Paths are relative to the Godot root.

| Path | Lines | Extra check | Wait or readback | Delayed observation | Copy or allocation | Limitations | Comparison | Paint | Live states |
|---|---:|---|---:|---:|---:|---:|---:|---:|---:|
| `modules/html_css/IMAGE_ATLAS.md` | 13 | — | 0 | 0 | 0 | 1 | 0 | 0 | 0 |
| `modules/html_css/README.md` | 408 | — | 1 | 1 | 0 | 3 | 6 | 1 | 0 |
| `modules/html_css/SCsub` | 285 | AST | 0 | 0 | 1 | 1 | 1 | 0 | 0 |
| `modules/html_css/build_profiles/html_ui_release.build` | 10 | JSON | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/config.py` | 40 | AST | 0 | 0 | 0 | 1 | 0 | 0 | 0 |
| `modules/html_css/doc_classes/CSSFile.xml` | 26 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/doc_classes/HTMLDocument.xml` | 80 | XML | 0 | 0 | 0 | 3 | 0 | 0 | 0 |
| `modules/html_css/doc_classes/HTMLFile.xml` | 26 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/doc_classes/HTMLRenderTarget.xml` | 215 | XML | 0 | 0 | 0 | 2 | 0 | 0 | 0 |
| `modules/html_css/doc_classes/HTMLSurface3D.xml` | 35 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/doc_classes/HTMLTexture2D.xml` | 28 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/doc_classes/HTMLView.xml` | 451 | XML | 0 | 0 | 0 | 8 | 0 | 0 | 0 |
| `modules/html_css/examples/backdrop_2d/.gitignore` | 5 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/examples/backdrop_2d/README.md` | 70 | — | 0 | 0 | 0 | 2 | 0 | 0 | 0 |
| `modules/html_css/examples/backdrop_2d/benchmark.gd` | 70 | — | 1 | 8 | 0 | 0 | 0 | 3 | 0 |
| `modules/html_css/examples/backdrop_2d/benchmark.gd.uid` | 1 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/examples/backdrop_2d/export_presets.cfg` | 39 | — | 0 | 0 | 0 | 0 | 2 | 0 | 0 |
| `modules/html_css/examples/backdrop_2d/gallery.css` | 69 | — | 0 | 0 | 0 | 0 | 0 | 8 | 0 |
| `modules/html_css/examples/backdrop_2d/gallery.html` | 18 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/examples/backdrop_2d/main.gd` | 83 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/examples/backdrop_2d/main.gd.uid` | 1 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/examples/backdrop_2d/main.tscn` | 7 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/examples/backdrop_2d/project.godot` | 31 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/examples/hcsr_interaction_mutation_profiler/.gitignore` | 1 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/examples/hcsr_interaction_mutation_profiler/README.md` | 77 | — | 0 | 1 | 0 | 0 | 2 | 0 | 0 |
| `modules/html_css/examples/hcsr_interaction_mutation_profiler/main.gd` | 1,286 | — | 1 | 24 | 18 | 0 | 2 | 11 | 8 |
| `modules/html_css/examples/hcsr_interaction_mutation_profiler/main.gd.uid` | 1 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/examples/hcsr_interaction_mutation_profiler/main.tscn` | 12 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/examples/hcsr_interaction_mutation_profiler/project.godot` | 34 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/examples/hcsr_slider_text_repaint/.gitignore` | 1 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/examples/hcsr_slider_text_repaint/README.md` | 19 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/examples/hcsr_slider_text_repaint/main.gd` | 295 | — | 1 | 9 | 0 | 1 | 0 | 0 | 0 |
| `modules/html_css/examples/hcsr_slider_text_repaint/main.gd.uid` | 1 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/examples/hcsr_slider_text_repaint/main.tscn` | 12 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/examples/hcsr_slider_text_repaint/project.godot` | 33 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/examples/synchronized_3d_overlay/FRAME_CONTRACT.md` | 99 | — | 3 | 0 | 0 | 4 | 1 | 0 | 0 |
| `modules/html_css/examples/synchronized_3d_overlay/README.md` | 67 | — | 1 | 0 | 0 | 1 | 1 | 0 | 0 |
| `modules/html_css/examples/synchronized_3d_overlay/frame_contract.gd` | 142 | — | 1 | 1 | 1 | 1 | 0 | 0 | 0 |
| `modules/html_css/examples/synchronized_3d_overlay/frame_contract.gd.uid` | 1 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/examples/synchronized_3d_overlay/frame_contract.tscn` | 6 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/examples/synchronized_3d_overlay/frame_cutoff_smoke.gd` | 139 | — | 1 | 6 | 1 | 0 | 0 | 0 | 0 |
| `modules/html_css/examples/synchronized_3d_overlay/frame_cutoff_smoke.gd.uid` | 1 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/examples/synchronized_3d_overlay/frame_cutoff_smoke.tscn` | 6 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/examples/synchronized_3d_overlay/main.gd` | 228 | — | 4 | 6 | 1 | 0 | 0 | 0 | 0 |
| `modules/html_css/examples/synchronized_3d_overlay/main.gd.uid` | 1 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/examples/synchronized_3d_overlay/main.tscn` | 6 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/examples/synchronized_3d_overlay/page_preload.gd` | 59 | — | 0 | 5 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/examples/synchronized_3d_overlay/page_preload.gd.uid` | 1 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/examples/synchronized_3d_overlay/pending_submission_teardown.gd` | 21 | — | 0 | 2 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/examples/synchronized_3d_overlay/pending_submission_teardown.gd.uid` | 1 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/examples/synchronized_3d_overlay/project.godot` | 31 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/hcsr_platform.py` | 67 | AST | 0 | 0 | 0 | 1 | 0 | 0 | 0 |
| `modules/html_css/icons/CSSFile.svg` | 1 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/icons/HTMLFile.svg` | 1 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/PackedFont.css` | 17 | — | 0 | 0 | 0 | 0 | 0 | 1 | 0 |
| `modules/html_css/tests/PackedFont.html` | 8 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/android_svg/export_presets.cfg` | 34 | — | 0 | 0 | 0 | 0 | 1 | 0 | 0 |
| `modules/html_css/tests/android_svg/hcsr_android_svg_fixture.html` | 10 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/android_svg/hcsr_android_svg_fixture.svg` | 16 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/android_svg/hcsr_android_svg_smoke.gd` | 68 | — | 1 | 4 | 2 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/android_svg/hcsr_android_svg_smoke.tscn` | 6 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/android_svg/project.godot` | 11 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/export_presets.cfg` | 14 | — | 0 | 0 | 0 | 0 | 1 | 0 | 0 |
| `modules/html_css/tests/hcsr_atlas_dump_smoke.gd` | 85 | — | 0 | 5 | 1 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_atlas_growth_smoke.gd` | 54 | — | 3 | 7 | 1 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_atlas_residency_smoke.gd` | 110 | — | 6 | 11 | 6 | 1 | 1 | 0 | 0 |
| `modules/html_css/tests/hcsr_backdrop_canvas_smoke.gd` | 50 | — | 1 | 4 | 1 | 0 | 0 | 1 | 0 |
| `modules/html_css/tests/hcsr_backdrop_smoke.gd` | 106 | — | 0 | 6 | 0 | 2 | 0 | 2 | 0 |
| `modules/html_css/tests/hcsr_buffer_growth_smoke.gd` | 30 | — | 2 | 6 | 2 | 0 | 0 | 1 | 0 |
| `modules/html_css/tests/hcsr_component_memory_probe.gd` | 55 | — | 1 | 5 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_control_groups_smoke.gd` | 76 | — | 0 | 4 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_css_geometry_smoke.gd` | 120 | — | 3 | 7 | 5 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_d3d12_mutation_smoke.gd` | 95 | — | 1 | 3 | 3 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_d3d12_shared_surface_stress.gd` | 144 | — | 3 | 9 | 2 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_data_uri_image_smoke.gd` | 47 | — | 1 | 2 | 1 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_decoded_ownership_smoke.gd` | 85 | — | 5 | 11 | 5 | 0 | 0 | 3 | 0 |
| `modules/html_css/tests/hcsr_document_lifetime_smoke.gd` | 120 | — | 3 | 8 | 1 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_dom_mutation_journal_smoke.gd` | 158 | — | 8 | 2 | 1 | 0 | 0 | 1 | 0 |
| `modules/html_css/tests/hcsr_element_geometry_smoke.gd` | 145 | — | 0 | 13 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_fixed_viewport_device_scale_smoke.gd` | 61 | — | 0 | 2 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_font_mapping_probe.gd` | 80 | — | 2 | 6 | 1 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_form_state_smoke.gd` | 49 | — | 0 | 2 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_fragment_control_state_smoke.gd` | 75 | — | 0 | 13 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_frame_alignment_smoke.gd` | 96 | — | 3 | 5 | 3 | 0 | 0 | 0 | 1 |
| `modules/html_css/tests/hcsr_frame_generation_signal_smoke.gd` | 108 | — | 1 | 2 | 1 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_generated_control_hover_smoke.gd` | 128 | — | 2 | 6 | 6 | 0 | 0 | 0 | 2 |
| `modules/html_css/tests/hcsr_generation_hit_test_smoke.gd` | 99 | — | 1 | 4 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_generation_numbering_smoke.gd` | 77 | — | 0 | 9 | 0 | 0 | 0 | 0 | 1 |
| `modules/html_css/tests/hcsr_glyph_fallback_smoke.gd` | 70 | — | 2 | 3 | 1 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_gpu_backdrop_prefix_smoke.gd` | 99 | — | 8 | 10 | 9 | 0 | 0 | 4 | 0 |
| `modules/html_css/tests/hcsr_gpu_follow_up_frame_smoke.gd` | 90 | — | 2 | 4 | 1 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_gpu_nested_groups_smoke.gd` | 85 | — | 8 | 10 | 8 | 0 | 0 | 4 | 0 |
| `modules/html_css/tests/hcsr_hidden_positioned_subtree_smoke.gd` | 77 | — | 2 | 12 | 3 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_host_frame_evidence_smoke.gd` | 76 | — | 0 | 4 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_hover_animation_cadence_smoke.gd` | 210 | — | 8 | 7 | 5 | 0 | 0 | 1 | 1 |
| `modules/html_css/tests/hcsr_hover_sweep_smoke.gd` | 110 | — | 2 | 5 | 2 | 0 | 0 | 0 | 1 |
| `modules/html_css/tests/hcsr_html_view_generation_composition_smoke.gd` | 129 | — | 3 | 4 | 3 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_incremental_hover_smoke.gd` | 156 | — | 1 | 12 | 0 | 0 | 0 | 0 | 3 |
| `modules/html_css/tests/hcsr_invalid_fragment_smoke.gd` | 70 | — | 5 | 8 | 5 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_localized_appearance_smoke.gd` | 79 | — | 2 | 10 | 1 | 0 | 0 | 1 | 0 |
| `modules/html_css/tests/hcsr_long_text_memory_smoke.gd` | 54 | — | 2 | 5 | 2 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_native_select_rebuild_smoke.gd` | 115 | — | 2 | 7 | 2 | 1 | 0 | 1 | 1 |
| `modules/html_css/tests/hcsr_nested_scroll_smoke.gd` | 109 | — | 1 | 7 | 1 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_newest_3d_mipmap_smoke.gd` | 59 | — | 1 | 5 | 1 | 1 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_newest_backdrop_gallery_smoke.gd` | 34 | — | 1 | 3 | 1 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_newest_backdrop_sampling_smoke.gd` | 58 | — | 1 | 6 | 2 | 0 | 0 | 2 | 0 |
| `modules/html_css/tests/hcsr_newest_browser_defaults_smoke.gd` | 57 | — | 2 | 6 | 2 | 1 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_newest_deepdesktop_quickstart_smoke.gd` | 76 | — | 0 | 6 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_newest_definite_size_smoke.gd` | 48 | — | 2 | 7 | 4 | 1 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_newest_direct_paint_smoke.gd` | 64 | — | 5 | 10 | 8 | 0 | 0 | 1 | 0 |
| `modules/html_css/tests/hcsr_newest_document_defaults_smoke.gd` | 53 | — | 2 | 8 | 3 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_newest_document_region_smoke.gd` | 84 | — | 3 | 6 | 2 | 1 | 0 | 9 | 0 |
| `modules/html_css/tests/hcsr_newest_editable_metrics_smoke.gd` | 76 | — | 1 | 8 | 1 | 0 | 0 | 1 | 0 |
| `modules/html_css/tests/hcsr_newest_font_resource_reuse_smoke.gd` | 78 | — | 5 | 11 | 1 | 0 | 2 | 1 | 0 |
| `modules/html_css/tests/hcsr_newest_font_weight_smoke.gd` | 83 | — | 2 | 6 | 1 | 2 | 0 | 1 | 0 |
| `modules/html_css/tests/hcsr_newest_gpu_geometry_smoke.gd` | 88 | — | 4 | 10 | 10 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_newest_group_opacity_smoke.gd` | 78 | — | 4 | 10 | 7 | 0 | 0 | 3 | 0 |
| `modules/html_css/tests/hcsr_newest_host_hover_smoke.gd` | 54 | — | 0 | 4 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_newest_interaction_smoke.gd` | 113 | — | 0 | 22 | 0 | 0 | 0 | 1 | 1 |
| `modules/html_css/tests/hcsr_newest_layout_features_smoke.gd` | 66 | — | 2 | 6 | 2 | 0 | 0 | 1 | 0 |
| `modules/html_css/tests/hcsr_newest_metal_smoke.gd` | 106 | — | 5 | 10 | 7 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_newest_motion_path_smoke.gd` | 52 | — | 3 | 8 | 4 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_newest_normal_line_metrics_smoke.gd` | 53 | — | 1 | 7 | 1 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_newest_opengl_backdrop_smoke.gd` | 75 | — | 3 | 6 | 2 | 1 | 1 | 3 | 0 |
| `modules/html_css/tests/hcsr_newest_opengl_smoke.gd` | 84 | — | 4 | 12 | 5 | 0 | 0 | 2 | 0 |
| `modules/html_css/tests/hcsr_newest_paint_accuracy_smoke.gd` | 71 | — | 4 | 9 | 7 | 1 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_newest_raster_surface_smoke.gd` | 63 | — | 5 | 10 | 6 | 0 | 0 | 1 | 0 |
| `modules/html_css/tests/hcsr_newest_scroll_alignment_smoke.gd` | 52 | — | 1 | 8 | 1 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_newest_scrollbar_input_order_smoke.gd` | 63 | — | 1 | 12 | 1 | 1 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_newest_select_metrics_smoke.gd` | 44 | — | 1 | 6 | 1 | 0 | 0 | 1 | 0 |
| `modules/html_css/tests/hcsr_newest_shader_sampling_smoke.gd` | 62 | — | 2 | 7 | 6 | 0 | 0 | 2 | 0 |
| `modules/html_css/tests/hcsr_newest_submission_smoke.gd` | 53 | — | 1 | 6 | 2 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_newest_subviewport_click_smoke.gd` | 116 | — | 0 | 5 | 1 | 0 | 0 | 2 | 3 |
| `modules/html_css/tests/hcsr_newest_svg_opacity_smoke.gd` | 31 | — | 0 | 0 | 0 | 1 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_newest_vertical_history_smoke.gd` | 57 | — | 2 | 6 | 2 | 0 | 0 | 1 | 0 |
| `modules/html_css/tests/hcsr_newest_vulkan_orientation_smoke.gd` | 78 | — | 2 | 3 | 4 | 0 | 1 | 0 | 0 |
| `modules/html_css/tests/hcsr_non_scrollable_wheel_smoke.gd` | 72 | — | 2 | 2 | 1 | 0 | 0 | 1 | 0 |
| `modules/html_css/tests/hcsr_packed_font_resource_smoke.gd` | 55 | — | 2 | 1 | 2 | 0 | 0 | 3 | 0 |
| `modules/html_css/tests/hcsr_page_replacement_smoke.gd` | 74 | — | 1 | 7 | 1 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_pan_gesture_scroll_smoke.gd` | 92 | — | 0 | 6 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_physical_adjusted_resize_state_smoke.gd` | 195 | — | 5 | 6 | 3 | 1 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_pointer_events_smoke.gd` | 111 | — | 0 | 8 | 0 | 1 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_property_tree_smoke.gd` | 55 | — | 1 | 1 | 2 | 0 | 0 | 1 | 0 |
| `modules/html_css/tests/hcsr_resize_presentation_smoke.gd` | 132 | — | 1 | 6 | 1 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_resolution_lifetime_smoke.gd` | 44 | — | 1 | 6 | 1 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_retained_transform_layer_smoke.gd` | 83 | — | 2 | 4 | 2 | 0 | 0 | 1 | 1 |
| `modules/html_css/tests/hcsr_runtime_inner_html_bootstrap_smoke.gd` | 126 | — | 3 | 6 | 3 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_runtime_v9_primary_probe.gd` | 23 | — | 0 | 2 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_scroll_element_into_view_smoke.gd` | 212 | — | 14 | 5 | 9 | 1 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_scrollbar_drag_smoke.gd` | 85 | — | 0 | 5 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_select_value_repaint_smoke.gd` | 85 | — | 3 | 3 | 1 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_shared_atlas_interaction_probe.gd` | 59 | — | 0 | 8 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_shared_atlas_smoke.gd` | 127 | — | 6 | 17 | 3 | 0 | 0 | 1 | 0 |
| `modules/html_css/tests/hcsr_sibling_scroll_smoke.gd` | 62 | — | 2 | 8 | 2 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_static_smoke.gd` | 87 | — | 5 | 5 | 3 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_svg_dense_stroke_smoke.gd` | 50 | — | 1 | 3 | 1 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_svg_non_scaling_stroke_smoke.gd` | 109 | — | 2 | 3 | 2 | 0 | 0 | 1 | 2 |
| `modules/html_css/tests/hcsr_texture_3d_sampling_smoke.gd` | 131 | — | 4 | 9 | 2 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/hcsr_view_memory_smoke.gd` | 98 | — | 4 | 16 | 2 | 0 | 0 | 2 | 0 |
| `modules/html_css/tests/hcsr_xr_desktop_hover_smoke.gd` | 163 | — | 2 | 9 | 0 | 0 | 0 | 2 | 3 |
| `modules/html_css/tests/native_stylebox_alpha_smoke.gd` | 87 | — | 1 | 3 | 2 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/project.godot` | 9 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/rendering_screen_composition_smoke.gd` | 101 | — | 0 | 2 | 1 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/run_html_css_assets_test.py` | 162 | AST | 0 | 3 | 0 | 0 | 0 | 0 | 2 |
| `modules/html_css/tests/run_html_package_export_smoke.ps1` | 81 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/tests/test_hcsr_platform.py` | 159 | AST | 0 | 0 | 2 | 0 | 2 | 0 | 0 |
| `modules/html_css/tests/verify_external_pack_entries.gd` | 16 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/tools/build_html_ui_android.ps1` | 148 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `modules/html_css/tools/build_html_ui_release.ps1` | 97 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/.editorconfig` | 59 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/.gitattributes` | 3 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/.gitignore` | 409 | — | 0 | 0 | 0 | 0 | 2 | 0 | 0 |
| `thirdparty/hcsr_newest/AGENTS.md` | 36 | — | 0 | 0 | 0 | 2 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Directory.Build.props` | 11 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/AbiImageGallery/AbiImageGallery.css` | 182 | — | 0 | 0 | 0 | 0 | 0 | 1 | 0 |
| `thirdparty/hcsr_newest/Examples/AbiImageGallery/AbiImageGallery.html` | 1,037 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/AbiImageGallery/gallery-00.svg` | 8 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/AbiImageGallery/gallery-01.svg` | 8 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/AbiImageGallery/gallery-02.svg` | 8 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/AbiImageGallery/gallery-03.svg` | 8 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/AbiImageGallery/gallery-04.svg` | 8 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/AbiImageGallery/gallery-05.svg` | 8 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/AbiImageGallery/gallery-06.svg` | 8 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/AbiImageGallery/gallery-07.svg` | 8 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/AbiLiveDashboard/AbiLiveDashboard.css` | 199 | — | 0 | 0 | 0 | 0 | 0 | 2 | 0 |
| `thirdparty/hcsr_newest/Examples/AbiLiveDashboard/AbiLiveDashboard.html` | 7,049 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/AbiLiveDashboard/status-amber.svg` | 4 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/AbiLiveDashboard/status-green.svg` | 4 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/AbiLiveDashboard/status-red.svg` | 4 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/AbiPointerGrid/AbiPointerGrid.css` | 127 | — | 0 | 0 | 0 | 0 | 0 | 3 | 3 |
| `thirdparty/hcsr_newest/Examples/AbiPointerGrid/AbiPointerGrid.html` | 1,268 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/AbiPointerGrid/signal-active.svg` | 4 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/AbiPointerGrid/signal.svg` | 4 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/AbiVirtualizedFeed/AbiVirtualizedFeed.css` | 154 | — | 0 | 0 | 0 | 0 | 0 | 1 | 0 |
| `thirdparty/hcsr_newest/Examples/AbiVirtualizedFeed/AbiVirtualizedFeed.html` | 891 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/AbiVirtualizedFeed/thumb-a.svg` | 5 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/AbiVirtualizedFeed/thumb-b.svg` | 5 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/AbiVirtualizedFeed/thumb-c.svg` | 5 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/Acid2FeatureDiscovery/Acid2FeatureDiscovery.css` | 1 | — | 0 | 0 | 0 | 0 | 0 | 0 | 1 |
| `thirdparty/hcsr_newest/Examples/Acid2FeatureDiscovery/Acid2FeatureDiscovery.html` | 11 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/AdvancedTextFlow/index.html` | 37 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/AlignSelfPlayground/AlignSelfPlayground.css` | 99 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/AlignSelfPlayground/AlignSelfPlayground.html` | 35 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/AlignmentPositioningAudit/AlignmentPositioningAudit.css` | 53 | — | 0 | 0 | 0 | 0 | 0 | 3 | 0 |
| `thirdparty/hcsr_newest/Examples/AlignmentPositioningAudit/AlignmentPositioningAudit.html` | 73 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/AnimatedPropertiesMatrix/AnimatedPropertiesMatrix.css` | 38 | — | 0 | 0 | 0 | 0 | 0 | 4 | 19 |
| `thirdparty/hcsr_newest/Examples/AnimatedPropertiesMatrix/AnimatedPropertiesMatrix.html` | 27 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/AnimationPlayground/AnimationPlayground.css` | 236 | — | 0 | 0 | 0 | 0 | 0 | 5 | 14 |
| `thirdparty/hcsr_newest/Examples/AnimationPlayground/AnimationPlayground.html` | 69 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/AnimationTimingMatrix/AnimationTimingMatrix.css` | 35 | — | 0 | 0 | 0 | 0 | 0 | 2 | 7 |
| `thirdparty/hcsr_newest/Examples/AnimationTimingMatrix/AnimationTimingMatrix.html` | 47 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/BackdropSurfaceCoverage/README.md` | 7 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/BackdropSurfaceCoverage/index.html` | 22 | HTML | 0 | 0 | 0 | 0 | 0 | 4 | 0 |
| `thirdparty/hcsr_newest/Examples/BackgroundBlending/index.html` | 30 | HTML | 0 | 0 | 0 | 0 | 0 | 16 | 1 |
| `thirdparty/hcsr_newest/Examples/BackgroundLayers/index.html` | 26 | HTML | 0 | 0 | 0 | 0 | 0 | 2 | 2 |
| `thirdparty/hcsr_newest/Examples/BackofficeHeavy/BackofficeHeavy.css` | 146 | — | 0 | 0 | 0 | 0 | 0 | 1 | 0 |
| `thirdparty/hcsr_newest/Examples/BackofficeHeavy/BackofficeHeavy.html` | 179 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/BouncingBall/BouncingBall.css` | 161 | — | 0 | 0 | 0 | 0 | 0 | 1 | 2 |
| `thirdparty/hcsr_newest/Examples/BouncingBall/BouncingBall.html` | 26 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/CalcPlayground/CalcPlayground.css` | 151 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/CalcPlayground/CalcPlayground.html` | 72 | HTML | 0 | 0 | 0 | 1 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/CallbackMenuPlayground/CallbackMenuPlayground.css` | 260 | — | 0 | 0 | 0 | 0 | 0 | 1 | 3 |
| `thirdparty/hcsr_newest/Examples/CallbackMenuPlayground/CallbackMenuPlayground.html` | 66 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/ColorInterpolationCompletion/ColorInterpolationCompletion.html` | 62 | HTML | 0 | 0 | 0 | 0 | 0 | 1 | 1 |
| `thirdparty/hcsr_newest/Examples/ColorInterpolationCompletion/cases.json` | 272 | JSON | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/CommerceHeavy/CommerceHeavy.css` | 193 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/CommerceHeavy/CommerceHeavy.html` | 264 | HTML | 0 | 0 | 0 | 0 | 3 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/CompositingPlayground/CompositingPlayground.css` | 156 | — | 0 | 0 | 0 | 0 | 0 | 5 | 0 |
| `thirdparty/hcsr_newest/Examples/CompositingPlayground/CompositingPlayground.html` | 68 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/ConicGradientLayers/index.html` | 16 | HTML | 0 | 0 | 0 | 0 | 0 | 2 | 1 |
| `thirdparty/hcsr_newest/Examples/ContainmentEnvironmentCompletion/ContainmentEnvironmentCompletion.html` | 30 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/ControlCenterHeavy/ControlCenterHeavy.css` | 154 | — | 0 | 0 | 0 | 0 | 0 | 1 | 0 |
| `thirdparty/hcsr_newest/Examples/ControlCenterHeavy/ControlCenterHeavy.html` | 180 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/ControlsPlayground/ControlsPlayground.css` | 137 | — | 0 | 0 | 0 | 0 | 0 | 0 | 13 |
| `thirdparty/hcsr_newest/Examples/ControlsPlayground/ControlsPlayground.html` | 108 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/CssAnimationDiscovery/CssAnimationDiscovery.css` | 8 | — | 0 | 0 | 0 | 0 | 0 | 4 | 8 |
| `thirdparty/hcsr_newest/Examples/CssAnimationDiscovery/CssAnimationDiscovery.html` | 10 | HTML | 0 | 0 | 0 | 1 | 1 | 2 | 0 |
| `thirdparty/hcsr_newest/Examples/CssCascadeValuesDiscovery/CssCascadeValuesDiscovery.css` | 2 | — | 0 | 0 | 0 | 0 | 0 | 0 | 1 |
| `thirdparty/hcsr_newest/Examples/CssCascadeValuesDiscovery/CssCascadeValuesDiscovery.html` | 10 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/CssContainmentQueriesDiscovery/CssContainmentQueriesDiscovery.css` | 1 | — | 0 | 0 | 0 | 0 | 0 | 0 | 1 |
| `thirdparty/hcsr_newest/Examples/CssContainmentQueriesDiscovery/CssContainmentQueriesDiscovery.html` | 10 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/CssCoverageMatrix/CssCoverageMatrix.css` | 36 | — | 0 | 0 | 0 | 0 | 0 | 5 | 2 |
| `thirdparty/hcsr_newest/Examples/CssCoverageMatrix/CssCoverageMatrix.html` | 58 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/CssFontsTextDiscovery/CssFontsTextDiscovery.css` | 1 | — | 0 | 0 | 0 | 0 | 1 | 1 | 0 |
| `thirdparty/hcsr_newest/Examples/CssFontsTextDiscovery/CssFontsTextDiscovery.html` | 15 | HTML | 0 | 0 | 0 | 0 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/CssGridFlexDeepDiscovery/CssGridFlexDeepDiscovery.css` | 1 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/CssGridFlexDeepDiscovery/CssGridFlexDeepDiscovery.html` | 14 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/CssKeywordValuesDiscovery/CssKeywordValuesDiscovery.css` | 3 | — | 0 | 0 | 0 | 0 | 0 | 1 | 1 |
| `thirdparty/hcsr_newest/Examples/CssKeywordValuesDiscovery/CssKeywordValuesDiscovery.html` | 32 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/CssKeywordValuesDiscovery/ObjectFitSource.svg` | 5 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/CssLayoutDiscovery/CssLayoutDiscovery.css` | 1 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/CssLayoutDiscovery/CssLayoutDiscovery.html` | 10 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/CssListsShapesDiscovery/CssListsShapesDiscovery.css` | 1 | — | 0 | 0 | 0 | 0 | 1 | 1 | 0 |
| `thirdparty/hcsr_newest/Examples/CssListsShapesDiscovery/CssListsShapesDiscovery.html` | 10 | HTML | 0 | 0 | 0 | 0 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/CssScrollUiDiscovery/CssScrollUiDiscovery.css` | 1 | — | 0 | 0 | 0 | 0 | 0 | 0 | 1 |
| `thirdparty/hcsr_newest/Examples/CssScrollUiDiscovery/CssScrollUiDiscovery.html` | 10 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/CssSelectorsDiscovery/CssSelectorsDiscovery.css` | 1 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/CssSelectorsDiscovery/CssSelectorsDiscovery.html` | 41 | HTML | 0 | 0 | 0 | 2 | 2 | 1 | 2 |
| `thirdparty/hcsr_newest/Examples/CssTransformsPositionDiscovery/CssTransformsPositionDiscovery.css` | 1 | — | 0 | 0 | 0 | 0 | 0 | 1 | 0 |
| `thirdparty/hcsr_newest/Examples/CssTransformsPositionDiscovery/CssTransformsPositionDiscovery.html` | 10 | HTML | 0 | 0 | 0 | 1 | 0 | 2 | 0 |
| `thirdparty/hcsr_newest/Examples/CssTransitionDiscovery/CssTransitionDiscovery.css` | 29 | — | 0 | 0 | 0 | 0 | 0 | 5 | 15 |
| `thirdparty/hcsr_newest/Examples/CssTransitionDiscovery/CssTransitionDiscovery.html` | 23 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/CssVisualDiscovery/CssVisualDiscovery.css` | 1 | — | 0 | 0 | 0 | 0 | 0 | 1 | 0 |
| `thirdparty/hcsr_newest/Examples/CssVisualDiscovery/CssVisualDiscovery.html` | 11 | HTML | 0 | 0 | 0 | 0 | 0 | 1 | 0 |
| `thirdparty/hcsr_newest/Examples/CssVisualDiscovery/CssVisualDiscovery.mix-blend.css` | 15 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/CustomPropertiesPlayground/CustomPropertiesPlayground.css` | 94 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/CustomPropertiesPlayground/CustomPropertiesPlayground.html` | 39 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DashboardHeavy/DashboardHeavy.css` | 246 | — | 0 | 0 | 0 | 0 | 0 | 1 | 0 |
| `thirdparty/hcsr_newest/Examples/DashboardHeavy/DashboardHeavy.html` | 208 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopModels/DeepDesktop.css` | 1,272 | — | 0 | 0 | 0 | 0 | 0 | 22 | 82 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopModels/DeepDesktopModels.html` | 11 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopOptions/OptionsInitial.fragment.html` | 1 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopOptions/OptionsLocalized.fragment.html` | 1 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopQuickStart/DeepDesktop.css` | 1,654 | — | 0 | 0 | 0 | 0 | 0 | 22 | 87 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopQuickStart/DeepDesktopFonts.css` | 5 | — | 0 | 0 | 0 | 0 | 0 | 1 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopQuickStart/DeepDesktopQuickStart.html` | 80 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktop.css` | 3,357 | — | 0 | 0 | 0 | 0 | 0 | 41 | 34 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/anaglyph.svg` | 28 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/anaglyph.svg.import` | 44 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/capture_image.svg` | 9 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/capture_image.svg.import` | 44 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/capture_monitor.svg` | 9 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/capture_monitor.svg.import` | 44 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/capture_splat.svg` | 23 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/capture_splat.svg.import` | 44 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/capture_video.svg` | 11 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/capture_video.svg.import` | 44 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/capture_window.svg` | 10 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/capture_window.svg.import` | 44 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/content_filters.svg` | 20 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/content_filters.svg.import` | 44 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/content_screen.svg` | 20 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/content_screen.svg.import` | 44 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/display_2d.svg` | 20 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/display_2d.svg.import` | 44 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/display_language_globe.svg` | 7 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/display_language_globe.svg.import` | 44 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/file_browser_drive.svg` | 7 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/file_browser_drive.svg.import` | 44 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/file_browser_filter.svg` | 5 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/file_browser_filter.svg.import` | 44 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/file_browser_home.svg` | 6 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/file_browser_home.svg.import` | 44 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/file_browser_pin.svg` | 6 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/file_browser_pin.svg.import` | 44 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/sbs.svg` | 19 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/sbs.svg.import` | 44 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/setup_advanced.svg` | 16 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/setup_advanced.svg.import` | 44 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/setup_background.svg` | 17 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/setup_background.svg.import` | 44 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/setup_directory.svg` | 16 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/setup_directory.svg.import` | 44 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/setup_gpu.svg` | 31 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/setup_gpu.svg.import` | 44 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/setup_harness.svg` | 21 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/setup_harness.svg.import` | 44 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/setup_weights.svg` | 17 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/setup_weights.svg.import` | 44 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/vr.svg` | 23 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopAssets/vr.svg.import` | 44 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/DeepDesktopUI.html` | 40 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/RetainedUI.css` | 1,794 | — | 0 | 0 | 0 | 0 | 0 | 22 | 87 |
| `thirdparty/hcsr_newest/Examples/DeepDesktopUI/RetainedUIFonts.css` | 16 | — | 0 | 0 | 0 | 0 | 0 | 3 | 0 |
| `thirdparty/hcsr_newest/Examples/DirectPaint/index.html` | 13 | HTML | 0 | 0 | 0 | 0 | 0 | 1 | 0 |
| `thirdparty/hcsr_newest/Examples/DiscoveryFeatureCells.json` | 428 | JSON | 0 | 0 | 0 | 5 | 4 | 4 | 2 |
| `thirdparty/hcsr_newest/Examples/DiscoveryFeatureCells.schema.json` | 391 | JSON | 0 | 0 | 0 | 1 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/DocsHeavy/DocsHeavy.css` | 138 | — | 0 | 0 | 0 | 0 | 0 | 1 | 0 |
| `thirdparty/hcsr_newest/Examples/DocsHeavy/DocsHeavy.html` | 175 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/EditorialHeavy/EditorialHeavy.css` | 201 | — | 0 | 0 | 0 | 0 | 0 | 3 | 0 |
| `thirdparty/hcsr_newest/Examples/EditorialHeavy/EditorialHeavy.html` | 148 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/ElementBlending/color-modes.html` | 1 | HTML | 0 | 0 | 0 | 0 | 0 | 1 | 0 |
| `thirdparty/hcsr_newest/Examples/ElementBlending/index.html` | 28 | HTML | 0 | 0 | 0 | 0 | 0 | 20 | 2 |
| `thirdparty/hcsr_newest/Examples/ExampleCatalog.json` | 280 | JSON | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/Examples.css` | 24 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/FeatureShowcase/FeatureShowcase.css` | 50 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/FeatureShowcase/FeatureShowcase.html` | 27 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/FlexAlgorithmRegression/FlexAlgorithmRegression.html` | 24 | HTML | 0 | 0 | 0 | 1 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/FlexPlayground/FlexPlayground.css` | 86 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/FlexPlayground/FlexPlayground.html` | 31 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/FlexSizingPlayground/FlexSizingPlayground.css` | 148 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/FlexSizingPlayground/FlexSizingPlayground.html` | 61 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/FontStyle/index.html` | 4 | HTML | 0 | 0 | 0 | 0 | 0 | 1 | 1 |
| `thirdparty/hcsr_newest/Examples/ForegroundFilters/blur-chains.html` | 1 | HTML | 0 | 0 | 0 | 0 | 0 | 1 | 0 |
| `thirdparty/hcsr_newest/Examples/ForegroundFilters/colors.html` | 1 | HTML | 0 | 0 | 0 | 0 | 0 | 1 | 0 |
| `thirdparty/hcsr_newest/Examples/ForegroundFilters/index.html` | 25 | HTML | 0 | 0 | 0 | 0 | 0 | 7 | 2 |
| `thirdparty/hcsr_newest/Examples/ForegroundFilters/shadow-chains.html` | 1 | HTML | 0 | 0 | 0 | 0 | 0 | 1 | 0 |
| `thirdparty/hcsr_newest/Examples/GameUiBaseline/FourCardHover.html` | 44 | HTML | 0 | 0 | 0 | 0 | 0 | 1 | 2 |
| `thirdparty/hcsr_newest/Examples/GameUiBaseline/HelloWorld.html` | 19 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/GeneratedFragmentationCompletion/GeneratedFragmentationCompletion.css` | 22 | — | 0 | 0 | 0 | 0 | 0 | 1 | 1 |
| `thirdparty/hcsr_newest/Examples/GeneratedFragmentationCompletion/GeneratedFragmentationCompletion.html` | 62 | HTML | 0 | 0 | 0 | 0 | 0 | 2 | 0 |
| `thirdparty/hcsr_newest/Examples/GeneratedFragmentationCompletion/marker-dense.svg` | 1 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/GeneratedFragmentationCompletion/marker.svg` | 1 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/GpuClipPlacement/index.html` | 28 | HTML | 0 | 0 | 0 | 0 | 0 | 7 | 0 |
| `thirdparty/hcsr_newest/Examples/GradientRasterDensity/index.html` | 16 | HTML | 0 | 0 | 0 | 0 | 0 | 1 | 1 |
| `thirdparty/hcsr_newest/Examples/GridAlignmentCompletion/GridAlignmentCompletion.html` | 26 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 1 |
| `thirdparty/hcsr_newest/Examples/GridPlayground/GridPlayground.css` | 319 | — | 0 | 0 | 0 | 0 | 0 | 1 | 0 |
| `thirdparty/hcsr_newest/Examples/GridPlayground/GridPlayground.html` | 156 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/GroupOpacity/index.html` | 12 | HTML | 0 | 0 | 0 | 0 | 0 | 2 | 0 |
| `thirdparty/hcsr_newest/Examples/HeavyAssets/city-route.svg` | 26 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/HeavyAssets/status-orbit.svg` | 14 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/HeavyExamples.css` | 378 | — | 0 | 0 | 0 | 0 | 0 | 5 | 0 |
| `thirdparty/hcsr_newest/Examples/HtmlBehaviorPlayground/HtmlBehaviorPlayground.css` | 6 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/HtmlBehaviorPlayground/HtmlBehaviorPlayground.html` | 30 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/HtmlElementsMatrix/HtmlElementsMatrix.css` | 37 | — | 0 | 0 | 0 | 0 | 0 | 1 | 0 |
| `thirdparty/hcsr_newest/Examples/HtmlElementsMatrix/HtmlElementsMatrix.html` | 75 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/HtmlModernDiscovery/HtmlModernDiscovery.css` | 1 | — | 0 | 0 | 0 | 0 | 0 | 0 | 1 |
| `thirdparty/hcsr_newest/Examples/HtmlModernDiscovery/HtmlModernDiscovery.html` | 10 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/HtmlPlatformDiscovery/HtmlPlatformDiscovery.css` | 1 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/HtmlPlatformDiscovery/HtmlPlatformDiscovery.html` | 37 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/ImageAtlas/index.html` | 18 | HTML | 0 | 0 | 0 | 0 | 0 | 1 | 0 |
| `thirdparty/hcsr_newest/Examples/ImageAtlas/vector.svg` | 1 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/ImageFormatsPlayground/ImageFormatsPlayground.css` | 130 | — | 0 | 0 | 0 | 0 | 0 | 1 | 0 |
| `thirdparty/hcsr_newest/Examples/ImageFormatsPlayground/ImageFormatsPlayground.html` | 64 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/ImagePlacementCompletion/ImagePlacementCompletion.html` | 36 | HTML | 0 | 0 | 0 | 0 | 1 | 11 | 1 |
| `thirdparty/hcsr_newest/Examples/ImagePlacementCompletion/cases.json` | 177 | JSON | 0 | 0 | 0 | 0 | 2 | 10 | 0 |
| `thirdparty/hcsr_newest/Examples/ImagePlacementCompletion/mask-definitions.svg` | 6 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/ImageShapeExclusions/index.html` | 22 | HTML | 0 | 0 | 0 | 0 | 4 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/ImageShapeExclusions/step.svg` | 1 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/ImageShowcase/ImageShowcase.css` | 52 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/ImageShowcase/ImageShowcase.html` | 31 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/Index.html` | 151 | HTML | 0 | 0 | 0 | 0 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/InlinePlacementCompletion/index.html` | 54 | HTML | 0 | 0 | 0 | 0 | 2 | 1 | 0 |
| `thirdparty/hcsr_newest/Examples/InteractionPlayground/InteractionPlayground.css` | 21 | — | 0 | 0 | 0 | 0 | 0 | 2 | 3 |
| `thirdparty/hcsr_newest/Examples/InteractionPlayground/InteractionPlayground.html` | 12 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/IntrinsicSizingPlayground/IntrinsicSizingPlayground.css` | 216 | — | 0 | 0 | 0 | 0 | 0 | 1 | 0 |
| `thirdparty/hcsr_newest/Examples/IntrinsicSizingPlayground/IntrinsicSizingPlayground.html` | 56 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/MarketingHeavy/MarketingHeavy.css` | 241 | — | 0 | 0 | 0 | 0 | 0 | 2 | 0 |
| `thirdparty/hcsr_newest/Examples/MarketingHeavy/MarketingHeavy.html` | 177 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/MaskLayers/index.html` | 21 | HTML | 0 | 0 | 0 | 0 | 3 | 9 | 1 |
| `thirdparty/hcsr_newest/Examples/MaskRasterDensity/index.html` | 15 | HTML | 0 | 0 | 0 | 0 | 2 | 5 | 1 |
| `thirdparty/hcsr_newest/Examples/MaskSubpixelEdges/index.html` | 11 | HTML | 0 | 0 | 0 | 0 | 0 | 1 | 0 |
| `thirdparty/hcsr_newest/Examples/MaskSubpixelEdges/nested-basis.html` | 7 | HTML | 0 | 0 | 0 | 0 | 0 | 3 | 0 |
| `thirdparty/hcsr_newest/Examples/MaskSubpixelEdges/raster-basis.html` | 59 | HTML | 0 | 0 | 0 | 0 | 0 | 36 | 0 |
| `thirdparty/hcsr_newest/Examples/MaskSubpixelEdges/translated.html` | 13 | HTML | 0 | 0 | 0 | 0 | 0 | 2 | 0 |
| `thirdparty/hcsr_newest/Examples/MediaQueryPlayground/MediaQueryPlayground.css` | 204 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/MediaQueryPlayground/MediaQueryPlayground.html` | 51 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/MixedBackgroundDensity/density.html` | 9 | HTML | 0 | 0 | 0 | 0 | 0 | 5 | 1 |
| `thirdparty/hcsr_newest/Examples/MixedBackgroundDensity/index.html` | 24 | HTML | 0 | 0 | 0 | 0 | 0 | 5 | 1 |
| `thirdparty/hcsr_newest/Examples/ModernPlatformCoverage.json` | 52 | JSON | 0 | 0 | 0 | 0 | 2 | 1 | 0 |
| `thirdparty/hcsr_newest/Examples/MutationSnakeLoop/MutationSnakeLoop.html` | 203 | HTML | 0 | 0 | 0 | 0 | 0 | 1 | 0 |
| `thirdparty/hcsr_newest/Examples/NativeControlSurfaces/index.html` | 32 | HTML | 0 | 0 | 0 | 0 | 0 | 2 | 0 |
| `thirdparty/hcsr_newest/Examples/NestedStackingPlayground/NestedStackingPlayground.css` | 159 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/NestedStackingPlayground/NestedStackingPlayground.html` | 69 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/NewspaperHeavy/NewspaperHeavy.css` | 118 | — | 0 | 0 | 0 | 0 | 0 | 1 | 0 |
| `thirdparty/hcsr_newest/Examples/NewspaperHeavy/NewspaperHeavy.html` | 123 | HTML | 0 | 1 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/OpacitySurfaceLifecycle/OpacitySurfaceLifecycle.html` | 22 | HTML | 0 | 0 | 0 | 0 | 0 | 7 | 2 |
| `thirdparty/hcsr_newest/Examples/OpacitySurfaceLifecycle/README.md` | 11 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/OrderedBackdropRoots/document-input.html` | 16 | HTML | 0 | 0 | 0 | 0 | 0 | 2 | 0 |
| `thirdparty/hcsr_newest/Examples/OrderedBackdropRoots/index.html` | 24 | HTML | 0 | 0 | 0 | 0 | 0 | 10 | 0 |
| `thirdparty/hcsr_newest/Examples/OrderedBackdropRoots/intervening-alpha.html` | 18 | HTML | 0 | 0 | 0 | 0 | 0 | 2 | 0 |
| `thirdparty/hcsr_newest/Examples/OrderedBackdropRoots/intervening.html` | 16 | HTML | 0 | 0 | 0 | 0 | 0 | 2 | 0 |
| `thirdparty/hcsr_newest/Examples/OrderedBackdropRoots/native-document.html` | 1 | HTML | 0 | 0 | 0 | 0 | 0 | 1 | 0 |
| `thirdparty/hcsr_newest/Examples/OrderedBackdropRoots/nested-blur.html` | 7 | HTML | 0 | 0 | 0 | 0 | 0 | 3 | 0 |
| `thirdparty/hcsr_newest/Examples/OrderedBackdropRoots/scaled-nested-blur.html` | 8 | HTML | 0 | 0 | 0 | 0 | 0 | 4 | 0 |
| `thirdparty/hcsr_newest/Examples/OrderedBackdropRoots/transformed-blur.html` | 1 | HTML | 0 | 0 | 0 | 0 | 0 | 1 | 0 |
| `thirdparty/hcsr_newest/Examples/OverflowPlayground/OverflowPlayground.css` | 86 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/OverflowPlayground/OverflowPlayground.html` | 37 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/PaintControls/index.html` | 9 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/PaintDecorations/index.html` | 8 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/PercentageHeightFlexPlayground/PercentageHeightFlexPlayground.css` | 82 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/PercentageHeightFlexPlayground/PercentageHeightFlexPlayground.html` | 28 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/PositionedContextOrder/README.md` | 8 | — | 0 | 0 | 0 | 0 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/PositionedContextOrder/index.html` | 26 | HTML | 0 | 0 | 0 | 0 | 0 | 3 | 1 |
| `thirdparty/hcsr_newest/Examples/PositioningPlayground/PositioningPlayground.css` | 118 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/PositioningPlayground/PositioningPlayground.html` | 53 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/ReplacementBaseline/SynchronizedOverlay.html` | 11 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/SceneCameraScrolling/SceneCameraScrolling.css` | 7 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/SceneCameraScrolling/SceneCameraScrolling.html` | 22 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/SceneInputPlayground/SceneInputPlayground.css` | 44 | — | 0 | 0 | 0 | 0 | 0 | 0 | 4 |
| `thirdparty/hcsr_newest/Examples/SceneInputPlayground/SceneInputPlayground.html` | 22 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/SceneSizingCatalog/SceneSizingCatalog.css` | 35 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/SceneSizingCatalog/SceneSizingCatalog.html` | 34 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/ScrollBehaviorCompletion/ScrollBehaviorCompletion.css` | 3 | — | 0 | 0 | 0 | 0 | 1 | 2 | 2 |
| `thirdparty/hcsr_newest/Examples/ScrollBehaviorCompletion/ScrollBehaviorCompletion.html` | 14 | HTML | 0 | 0 | 0 | 0 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/SelectPlayground/SelectPlayground.css` | 62 | — | 0 | 0 | 0 | 0 | 0 | 0 | 2 |
| `thirdparty/hcsr_newest/Examples/SelectPlayground/SelectPlayground.html` | 27 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/SelectorStateParity/index.html` | 35 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/SemanticScrollPlayground/SemanticScrollPlayground.css` | 7 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/SemanticScrollPlayground/SemanticScrollPlayground.html` | 25 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/ShadowAtlasPacking/ShadowAtlasPacking.html` | 8 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/StackingPlayground/StackingPlayground.css` | 123 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/StackingPlayground/StackingPlayground.html` | 45 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/StyleConsumerCoverage/index.html` | 19 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 1 |
| `thirdparty/hcsr_newest/Examples/SurfaceAppearanceTiles/index.html` | 32 | HTML | 0 | 0 | 0 | 0 | 1 | 1 | 0 |
| `thirdparty/hcsr_newest/Examples/SvgOpacity/glow.svg` | 5 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/SvgOpacity/index.html` | 9 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/TablePlayground/TablePlayground.css` | 186 | — | 0 | 0 | 0 | 0 | 0 | 1 | 0 |
| `thirdparty/hcsr_newest/Examples/TablePlayground/TablePlayground.html` | 212 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/TextAndShadowPlayground/TextAndShadowPlayground.css` | 179 | — | 0 | 0 | 0 | 0 | 0 | 1 | 0 |
| `thirdparty/hcsr_newest/Examples/TextAndShadowPlayground/TextAndShadowPlayground.html` | 90 | HTML | 0 | 0 | 0 | 0 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/TextAtlas/index.html` | 8 | HTML | 0 | 0 | 0 | 0 | 0 | 2 | 0 |
| `thirdparty/hcsr_newest/Examples/TextEditingPlayground/TextEditingPlayground.css` | 7 | — | 0 | 0 | 0 | 0 | 0 | 0 | 1 |
| `thirdparty/hcsr_newest/Examples/TextEditingPlayground/TextEditingPlayground.html` | 17 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/TextMetricsPlayground/TextMetricsPlayground.css` | 67 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/TextMetricsPlayground/TextMetricsPlayground.html` | 34 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/TransformPlayground/TransformPlayground.css` | 191 | — | 0 | 0 | 0 | 0 | 0 | 13 | 4 |
| `thirdparty/hcsr_newest/Examples/TransformPlayground/TransformPlayground.html` | 71 | HTML | 0 | 0 | 0 | 0 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/TransitionPlayground/TransitionPlayground.css` | 185 | — | 0 | 0 | 0 | 0 | 0 | 5 | 13 |
| `thirdparty/hcsr_newest/Examples/TransitionPlayground/TransitionPlayground.html` | 73 | HTML | 0 | 0 | 0 | 0 | 0 | 2 | 0 |
| `thirdparty/hcsr_newest/Examples/TypographyCompletion/index.html` | 59 | HTML | 0 | 0 | 0 | 0 | 0 | 1 | 1 |
| `thirdparty/hcsr_newest/Examples/TypographyPlayground/TypographyPlayground.css` | 62 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/TypographyPlayground/TypographyPlayground.html` | 26 | HTML | 0 | 0 | 0 | 0 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/VerticalBlocks/index.html` | 23 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 1 |
| `thirdparty/hcsr_newest/Examples/VerticalFormatting/index.html` | 49 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/VerticalHistory/index.html` | 11 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/Examples/VerticalText/index.html` | 40 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 1 |
| `thirdparty/hcsr_newest/Examples/ViewportPositioningPlayground/ViewportPositioningPlayground.css` | 115 | — | 0 | 0 | 0 | 0 | 0 | 1 | 0 |
| `thirdparty/hcsr_newest/Examples/ViewportPositioningPlayground/ViewportPositioningPlayground.html` | 38 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/HtmlCssRenderer.sln` | 108 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/README.md` | 75 | — | 0 | 0 | 0 | 1 | 2 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/ACCURACY_GAPS_2026-09-14.md` | 154 | — | 0 | 4 | 0 | 4 | 7 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/ALLOCATION_TYPES_2026-09-13.md` | 170 | — | 0 | 5 | 0 | 1 | 4 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/ALLOCATION_TYPES_2026-09-14.md` | 152 | — | 0 | 11 | 0 | 0 | 2 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/ALLOCATION_TYPES_REMEASURE_2026-09-14.md` | 138 | — | 0 | 10 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/ALLOCATION_TYPES_TYPED_2026-09-13.md` | 145 | — | 0 | 9 | 0 | 0 | 2 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/APPEARANCE_SURFACE_MIGRATION_2026-10-02.md` | 110 | — | 0 | 0 | 0 | 0 | 2 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/ARCHITECTURE_CONSOLIDATION_2026-09-12.md` | 48 | — | 0 | 1 | 0 | 1 | 1 | 2 | 0 |
| `thirdparty/hcsr_newest/docs/ARCHITECTURE_DIRECTION_REVIEW_2026-09-12.md` | 154 | — | 0 | 0 | 0 | 4 | 3 | 1 | 0 |
| `thirdparty/hcsr_newest/docs/ARCHITECTURE_DIRECTION_REVIEW_2026-09-12_COVERAGE.csv` | 347 | CSV | 0 | 0 | 0 | 0 | 3 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/ATLAS_RESIDENCY_2026-10-03.md` | 98 | — | 0 | 0 | 0 | 5 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/BACKDROP_MASKS.md` | 49 | — | 1 | 0 | 0 | 2 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/BACKDROP_PLACEMENT_2026-10-01.md` | 121 | — | 1 | 2 | 0 | 2 | 6 | 1 | 0 |
| `thirdparty/hcsr_newest/docs/BUFFER_ALLOCATION_DETAIL_2026-09-14.md` | 209 | — | 0 | 6 | 1 | 0 | 5 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/CACHED_BACKDROP_SURFACES_2026-10-02.md` | 47 | — | 0 | 0 | 0 | 1 | 2 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/CARD_ANIMATION_2026-09-13.md` | 45 | — | 1 | 1 | 0 | 1 | 2 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/CHROMIUM_CURSOR_PARITY_2026_09.md` | 132 | — | 0 | 0 | 0 | 4 | 7 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/CHROMIUM_DOCUMENT_DEFAULTS_2026-09-12.md` | 81 | — | 0 | 0 | 0 | 4 | 3 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/CHROMIUM_EDITABLE_GEOMETRY_2026-09-12.md` | 81 | — | 0 | 0 | 0 | 4 | 2 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/CHROMIUM_LEGEND_RTL_FONTS_2026-09-12.md` | 96 | — | 0 | 0 | 0 | 1 | 5 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/CHROMIUM_METRICS_AND_QUOTES_2026-09-12.md` | 61 | — | 0 | 0 | 0 | 2 | 2 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/CHROMIUM_PARITY_2026-09-12.md` | 43 | — | 1 | 0 | 0 | 2 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/CODE_REVIEW_2026_09.md` | 118 | — | 0 | 0 | 0 | 4 | 2 | 0 | 1 |
| `thirdparty/hcsr_newest/docs/COMPACT_SURFACE_INSTANCES_2026-10-03.md` | 81 | — | 0 | 0 | 0 | 1 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/COMPOSITING_FOLLOWUP_2026-09-13.md` | 164 | — | 2 | 1 | 0 | 5 | 2 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/COMPOSITING_OPACITY_MIGRATION_2026-10-02.md` | 100 | — | 0 | 1 | 0 | 6 | 2 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/COMPOSITING_UPDATE_PROFILE_2026-10-02.md` | 112 | — | 0 | 2 | 0 | 3 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/CONTINUOUS_POINTER_COST_2026_09.md` | 81 | — | 0 | 0 | 0 | 1 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/CSS_IMPLEMENTATION_GAPS_2026-10-09.md` | 923 | — | 0 | 0 | 0 | 6 | 13 | 13 | 0 |
| `thirdparty/hcsr_newest/docs/CSS_IMPLEMENTATION_PROGRESS_2026-10-09.md` | 874 | — | 0 | 2 | 0 | 62 | 30 | 1 | 0 |
| `thirdparty/hcsr_newest/docs/CSS_PROPERTY_IDS_2026-09-13.md` | 127 | — | 1 | 3 | 0 | 1 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/CSS_PROPERTY_INVENTORY_2026-10-09.csv` | 928 | CSV | 0 | 0 | 0 | 22 | 12 | 13 | 0 |
| `thirdparty/hcsr_newest/docs/CSS_PROPERTY_INVENTORY_BASELINE_2026-10-09.csv` | 928 | CSV | 0 | 0 | 0 | 3 | 12 | 13 | 0 |
| `thirdparty/hcsr_newest/docs/CURSOR_PERFORMANCE_AUDIT.md` | 168 | — | 1 | 2 | 0 | 1 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/DECODED_IMAGE_OWNERSHIP_2026-10-03.md` | 41 | — | 0 | 0 | 0 | 2 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/DIRECT_BOX_PAINT.md` | 88 | — | 1 | 0 | 0 | 1 | 2 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/DIRECT_RECTANGLE_APPEND_2026-09-14.md` | 56 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/DOCUMENT_BACKDROP_INTEGRATION_GATE_2026-10-02.md` | 77 | — | 0 | 0 | 0 | 0 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/EXAMPLE_BENCHMARK_2026-09-12.md` | 246 | — | 0 | 1 | 0 | 1 | 11 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/FONT_LAYOUT_PARITY_2026-09-14.md` | 123 | — | 0 | 3 | 0 | 3 | 5 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/FONT_STYLE_PARITY_2026-09-14.md` | 128 | — | 0 | 0 | 0 | 5 | 4 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/FRACTIONAL_RASTER_EDGES_2026-10-01.md` | 90 | — | 0 | 2 | 0 | 5 | 3 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/GODOT_BACKDROP_BATCHING_2026-10-03.md` | 257 | — | 2 | 3 | 0 | 5 | 5 | 3 | 0 |
| `thirdparty/hcsr_newest/docs/GODOT_BACKDROP_GALLERY_COST_2026-10-03.md` | 81 | — | 0 | 1 | 0 | 1 | 2 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/GODOT_CANVAS_INPUT_HANDOFF_2026-10-02.md` | 101 | — | 3 | 0 | 0 | 1 | 3 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/GODOT_DECODED_IMAGE_OWNERSHIP_2026-10-03.md` | 63 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/GODOT_DOCUMENT_INPUT_VALIDATION_2026-10-02.md` | 88 | — | 0 | 0 | 0 | 1 | 4 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/GODOT_OPENGL_BACKDROPS_2026-10-05.md` | 98 | — | 0 | 1 | 0 | 2 | 3 | 1 | 0 |
| `thirdparty/hcsr_newest/docs/GODOT_OPENGL_FIRST_PASS_2026-10-05.md` | 104 | — | 1 | 0 | 0 | 2 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/GPU_ATLAS_RESIDENCY_2026-10-03.md` | 152 | — | 0 | 0 | 0 | 6 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/GPU_BACKDROP_PREFIX_2026-10-03.md` | 67 | — | 1 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/GPU_BLEND_REGION_COPY_2026-10-03.md` | 72 | — | 1 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/GPU_CLIP_PLACEMENT_2026-10-02.md` | 110 | — | 0 | 0 | 0 | 1 | 4 | 1 | 0 |
| `thirdparty/hcsr_newest/docs/GPU_COMPOSITING_REGIONS_2026-10-02.md` | 708 | — | 5 | 3 | 0 | 10 | 9 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/GPU_GROUP_COVERAGE_2026-10-03.md` | 69 | — | 1 | 0 | 0 | 1 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/GPU_HIERARCHY_KERNEL_2026-10-02.md` | 137 | — | 2 | 0 | 0 | 0 | 5 | 7 | 0 |
| `thirdparty/hcsr_newest/docs/GPU_NESTED_GROUP_SCHEDULING_2026-10-03.md` | 66 | — | 0 | 0 | 0 | 1 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/GPU_SCENE_GEOMETRY_2026-09-13.md` | 209 | — | 0 | 0 | 0 | 5 | 4 | 1 | 0 |
| `thirdparty/hcsr_newest/docs/GPU_SURFACE_RECORDS_2026-10-03.md` | 228 | — | 0 | 0 | 0 | 5 | 0 | 3 | 0 |
| `thirdparty/hcsr_newest/docs/GPU_VISIBILITY_2026-10-02.md` | 36 | — | 0 | 0 | 0 | 3 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/GROUP_OPACITY_2026-09-13.md` | 118 | — | 1 | 0 | 0 | 6 | 2 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/HOVER_HIT_TEST_PROFILE_2026-09-12.md` | 119 | — | 0 | 0 | 0 | 3 | 6 | 2 | 0 |
| `thirdparty/hcsr_newest/docs/HOVER_TRANSFORM_DIAGNOSIS.md` | 43 | — | 0 | 0 | 0 | 3 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/IMMUTABLE_NATIVE_CLIP_TABLES_2026-10-02.md` | 55 | — | 2 | 0 | 0 | 1 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/INITIAL_GPU_PLACEMENT_2026-10-03.md` | 87 | — | 0 | 0 | 0 | 2 | 1 | 1 | 0 |
| `thirdparty/hcsr_newest/docs/INTEGER_SURFACE_DENSITY_2026-10-02.md` | 75 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/INTERACTIVE_GPU_PARITY_2026-09-14.md` | 116 | — | 0 | 0 | 0 | 2 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/INTERACTIVE_IMAGE_ATLAS.md` | 53 | — | 0 | 0 | 0 | 1 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/INTERACTIVE_RESOURCE_TEARDOWN_2026-10-03.md` | 49 | — | 0 | 0 | 0 | 1 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/INTERACTIVE_TEXT_ATLAS.md` | 64 | — | 1 | 0 | 0 | 2 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/INTERVENING_BACKDROP_GROUPS_2026-10-02.md` | 93 | — | 0 | 0 | 0 | 2 | 2 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/INVALIDATION_AUDIT.md` | 42 | — | 0 | 1 | 0 | 6 | 0 | 0 | 1 |
| `thirdparty/hcsr_newest/docs/LAYOUT_FEATURES_2026-10-09.md` | 32 | — | 0 | 0 | 0 | 1 | 2 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/LOCALIZED_UPDATES_2026-12-23.md` | 62 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/LOCAL_BOX_APPEARANCES_2026-10-03.md` | 140 | — | 0 | 0 | 0 | 2 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/LOCAL_HIERARCHY_ABI_2026-10-02.md` | 330 | — | 2 | 1 | 0 | 2 | 6 | 3 | 0 |
| `thirdparty/hcsr_newest/docs/LOCAL_STYLE_DEPENDENCIES_2026-10-02.md` | 145 | — | 0 | 2 | 0 | 5 | 8 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/MANAGED_NATIVE_CLIP_MARSHALLING_2026-10-02.md` | 67 | — | 0 | 1 | 0 | 0 | 4 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/MASK_RASTER_DENSITY_2026-10-02.md` | 96 | — | 0 | 0 | 0 | 1 | 4 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/MESH_CLIPPING_PERFORMANCE.md` | 77 | — | 0 | 1 | 0 | 0 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/MIXED_BACKGROUND_DENSITY_2026-10-02.md` | 89 | — | 0 | 0 | 0 | 0 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/MOTION_PATH_PARITY_2026-09-14.md` | 101 | — | 0 | 1 | 0 | 1 | 4 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/NATIVE_ATLAS_RESIDENCY_2026-10-03.md` | 77 | — | 0 | 1 | 0 | 1 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/NATIVE_CONTROL_SURFACES_2026-10-02.md` | 74 | — | 0 | 0 | 0 | 0 | 2 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/NATIVE_COVERAGE_CONSUMERS_2026-10-03.md` | 70 | — | 0 | 0 | 0 | 3 | 2 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/NATIVE_D3D12_SAMPLED_GROUPS_2026-10-04.md` | 99 | — | 0 | 1 | 0 | 4 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/NATIVE_GPU_BLEND_SNAPSHOTS_2026-10-04.md` | 207 | — | 0 | 0 | 0 | 2 | 2 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/NATIVE_GPU_GROUP_REGIONS_2026-10-03.md` | 127 | — | 2 | 2 | 0 | 5 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/NATIVE_ORDERED_BACKDROP_SAMPLING_2026-10-04.md` | 130 | — | 0 | 1 | 0 | 1 | 3 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/NATIVE_ORDERED_BACKDROP_VALIDATION_2026-10-02.md` | 95 | — | 2 | 2 | 0 | 4 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/NATIVE_VULKAN_SAMPLED_GROUPS_2026-10-04.md` | 132 | — | 0 | 1 | 0 | 7 | 4 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/ORDERED_BACKDROP_FOUNDATION_VALIDATION_2026-10-02.md` | 103 | — | 0 | 0 | 0 | 6 | 2 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/ORDERED_BACKDROP_GPU_VALIDATION_2026-10-02.md` | 82 | — | 0 | 0 | 0 | 5 | 1 | 2 | 0 |
| `thirdparty/hcsr_newest/docs/ORDERED_BACKDROP_MIGRATION_NOTES_2026-10-02.md` | 83 | — | 0 | 0 | 0 | 2 | 4 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/PACKET_GEOMETRY_COST_2026_09.md` | 145 | — | 0 | 0 | 0 | 2 | 4 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/PAGES_AND_CONTROLS_2026-12-23.md` | 52 | — | 0 | 0 | 0 | 1 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/PAINT_BUILDER_REUSE_2026-09-14.md` | 106 | — | 0 | 0 | 0 | 2 | 4 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/PAINT_ORDER_ZERO_PHASE_2026-10-03.md` | 89 | — | 0 | 0 | 0 | 2 | 4 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/PAINT_PARITY_AUDIT.md` | 144 | — | 1 | 1 | 0 | 5 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/PARTIAL_UPDATE_AUDIT.md` | 48 | — | 0 | 0 | 0 | 3 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/POPUP_PLACEMENT_2026-10-01.md` | 98 | — | 0 | 1 | 0 | 4 | 4 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/PROPOSED_SCENE_ABI.md` | 677 | — | 1 | 0 | 0 | 1 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/RASTER_GROUP_EFFECTS_2026-10-01.md` | 137 | — | 0 | 1 | 0 | 1 | 10 | 2 | 0 |
| `thirdparty/hcsr_newest/docs/RASTER_OWNER_LIFETIME_2026-10-02.md` | 75 | — | 0 | 0 | 0 | 0 | 5 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/RASTER_SURFACE_MIGRATION_2026-09-13.md` | 255 | — | 0 | 12 | 0 | 1 | 2 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/REPORTED_PAINT_PARITY_2026-10-02.md` | 21 | — | 0 | 0 | 0 | 1 | 2 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/RETIRED_COLOR_PATCH_CONTRACT_2026-10-02.md` | 87 | — | 0 | 0 | 0 | 3 | 2 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/SCENE_COMPONENT_SCHEMA.md` | 191 | — | 0 | 0 | 0 | 2 | 2 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/SCENE_STORAGE_REUSE_2026-09-14.md` | 127 | — | 1 | 6 | 0 | 0 | 4 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/SCROLL_PLACEMENT_2026-10-01.md` | 84 | — | 0 | 1 | 0 | 2 | 4 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/SETUP_POPUP_MUTATIONS_2026-09-13.md` | 66 | — | 0 | 0 | 0 | 3 | 2 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/SHARED_DRAW_RECORDS_2026-09-14.md` | 88 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/SHARED_PAINT_SHADERS_2026-09-12.md` | 65 | — | 0 | 0 | 0 | 4 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/STABLE_NATIVE_INSTANCE_TABLES_2026-10-02.md` | 25 | — | 1 | 0 | 0 | 1 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/STRING_ALLOCATION_FIXES_2026-09-14.md` | 115 | — | 1 | 2 | 0 | 0 | 5 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/STRING_ALLOCATION_SITES_2026-09-14.md` | 126 | — | 0 | 0 | 0 | 0 | 5 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/STYLE_ALLOCATION_CLEANUP_2026-09-14.md` | 127 | — | 0 | 3 | 0 | 1 | 4 | 0 | 1 |
| `thirdparty/hcsr_newest/docs/STYLE_SEMANTICS_INVALIDATION_2026-10-02.md` | 35 | — | 0 | 0 | 0 | 1 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/STYLE_STORAGE_2026-09-13.md` | 159 | — | 0 | 8 | 0 | 1 | 4 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/SUBMISSION_LIFETIME_2026-10-03.md` | 88 | — | 0 | 0 | 0 | 0 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/SUBMISSION_PLAN_2026-10-03.md` | 88 | — | 0 | 1 | 0 | 0 | 5 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/SUBPIXEL_FILTERING_2026-09-17.md` | 57 | — | 0 | 2 | 0 | 0 | 2 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/SURFACE_ABI_2026-10-03.md` | 124 | — | 0 | 0 | 0 | 1 | 3 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/SURFACE_REFERENCE_TABLES_2026-10-03.md` | 87 | — | 0 | 1 | 0 | 0 | 2 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/SURFACE_SEAM_FIX_2026-09-17.md` | 31 | — | 0 | 0 | 0 | 1 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/SYNCHRONOUS_REPLACEMENT_PROFILE.md` | 55 | — | 0 | 1 | 0 | 1 | 2 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/TEXT_GLYPH_ATLAS.md` | 51 | — | 0 | 2 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/TEXT_PLACEMENT_CONSOLIDATION_2026-10-02.md` | 76 | — | 0 | 0 | 0 | 2 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/TOPOLOGY_QUERY_CONSOLIDATION_2026-10-02.md` | 87 | — | 0 | 3 | 0 | 1 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/TRANSFORMED_BACKDROP_BLUR_2026-10-02.md` | 76 | — | 0 | 0 | 0 | 2 | 2 | 1 | 0 |
| `thirdparty/hcsr_newest/docs/TRANSFORM_OVERFLOW_PARITY_2026-09-14.md` | 84 | — | 0 | 1 | 0 | 1 | 3 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/TYPED_CSS_PIPELINE_2026-09-13.md` | 63 | — | 1 | 2 | 0 | 3 | 3 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/TYPED_CSS_VALUES_2026-09-13.md` | 62 | — | 1 | 0 | 0 | 3 | 2 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/TYPED_MIGRATION_REVIEW_2026-09-14.md` | 135 | — | 0 | 3 | 0 | 6 | 5 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/VERTICAL_TEXT_PARITY_2026-09-14.md` | 137 | — | 0 | 3 | 0 | 1 | 5 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/ZERO_OPACITY_SUBMISSION_2026-10-03.md` | 86 | — | 0 | 1 | 0 | 2 | 4 | 1 | 0 |
| `thirdparty/hcsr_newest/docs/architecture/cache-ownership.md` | 70 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/architecture/memory-census.md` | 97 | — | 0 | 0 | 0 | 0 | 4 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/architecture/memory-reduction-plan.md` | 41 | — | 0 | 0 | 0 | 1 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/architecture/memory-work-handoff-2026-11-06.md` | 147 | — | 0 | 1 | 0 | 3 | 3 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/architecture/shared-atlas-ownership.md` | 112 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/audits/CSS_CLASSIFICATION_REVIEW_2026-10-10.json` | 934 | JSON | 0 | 0 | 0 | 0 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/audits/update_css_inventory_2026-10-10.py` | 213 | AST | 0 | 0 | 0 | 8 | 2 | 1 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/allocation-sampled-sizes-2026-09-14.csv` | 919 | CSV | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/allocation-types-2026-09-13.csv` | 1,032 | CSV | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/allocation-types-2026-09-14.csv` | 919 | CSV | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/allocation-types-2026-09-14.json` | 8,703 | JSON | 0 | 3 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/allocation-types-remeasure-2026-09-14.csv` | 37 | CSV | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/allocation-types-remeasure-2026-09-14.json` | 853 | JSON | 0 | 1 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/allocation-types-remeasure-2026-09-14.sampled.csv` | 877 | CSV | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/allocation-types-typed-2026-09-13.csv` | 1,080 | CSV | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/allocation-types-typed-2026-09-13.json` | 579 | JSON | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/buffer-allocation-detail-2026-09-14.csv` | 37 | CSV | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/buffer-allocation-detail-2026-09-14.json` | 857 | JSON | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/buffer-allocation-detail-2026-09-14.sampled.csv` | 918 | CSV | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/cache-consolidation-2026-10-29.md` | 153 | — | 0 | 0 | 0 | 1 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/component-memory-followup-2026-11-06.md` | 135 | — | 0 | 0 | 0 | 3 | 3 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/css-property-ids-2026-09-13.json` | 1,316 | JSON | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/direct-rectangle-append-2026-09-14.json` | 81 | JSON | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/font-mapping-memory-2026-11-05.md` | 134 | — | 0 | 0 | 0 | 0 | 2 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/history-construction-2026-10-28.md` | 206 | — | 0 | 0 | 0 | 4 | 3 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/history-transitions-2026-10-28.md` | 210 | — | 0 | 1 | 0 | 4 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/malformed-fragments-2026-10-29.md` | 51 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/memory-sequential-followup-2026-11-06.md` | 170 | — | 0 | 0 | 0 | 4 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/nativeaot-heap-census-2026-11-06.md` | 120 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/paint-builder-reuse-2026-09-14.json` | 1,014 | JSON | 0 | 1 | 0 | 0 | 21 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/scene-storage-reuse-2026-09-14.csv` | 37 | CSV | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/scene-storage-reuse-2026-09-14.json` | 853 | JSON | 0 | 1 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/scene-storage-reuse-2026-09-14.sampled.csv` | 879 | CSV | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/scene-storage-reuse-timing-2026-09-14.json` | 200 | JSON | 0 | 0 | 0 | 0 | 24 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/shared-draw-records-2026-09-14.json` | 59 | JSON | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/shared-gpu-atlas-2026-11-06.md` | 63 | — | 0 | 0 | 0 | 4 | 2 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/string-allocation-fixes-2026-09-14.csv` | 37 | CSV | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/string-allocation-fixes-2026-09-14.json` | 853 | JSON | 0 | 1 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/string-allocation-fixes-2026-09-14.sampled.csv` | 855 | CSV | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/string-allocation-fixes-timing-2026-09-14.json` | 200 | JSON | 0 | 0 | 0 | 0 | 24 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/string-allocation-sites-2026-09-14.json` | 182 | JSON | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/style-allocation-cleanup-2026-09-14.csv` | 37 | CSV | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/style-allocation-cleanup-2026-09-14.json` | 853 | JSON | 0 | 1 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/style-allocation-cleanup-2026-09-14.sampled.csv` | 854 | CSV | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/style-allocation-cleanup-timing-2026-09-14.json` | 200 | JSON | 0 | 0 | 0 | 0 | 24 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/style-instances-2026-10-29.md` | 142 | — | 0 | 0 | 0 | 1 | 2 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/style-storage-2026-09-13.json` | 1,225 | JSON | 0 | 1 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/style-storage-types-2026-09-13.csv` | 772 | CSV | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/typed-css-pipeline-2026-09-13.json` | 644 | JSON | 1 | 4 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/benchmarks/typed-css-values-2026-09-13.json` | 326 | JSON | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/diagnostics/PartialUpdateAudit.cs` | 45 | — | 0 | 0 | 1 | 1 | 0 | 3 | 3 |
| `thirdparty/hcsr_newest/docs/godot-platforms.md` | 54 | — | 0 | 0 | 0 | 2 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/docs/per-view-memory-2026-10-16.md` | 129 | — | 0 | 1 | 0 | 1 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/native/codecs/CMakeLists.txt` | 126 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/native/codecs/tests/font_engine_tests.c` | 442 | — | 0 | 0 | 0 | 1 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/native/codecs/tests/image_codec_tests.c` | 272 | — | 0 | 0 | 0 | 6 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/native/hcsr_linux_exports.map` | 5 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/native/include/hcsr_shader_sources.h` | 3,863 | Generator match | 4 | 0 | 0 | 0 | 0 | 5 | 0 |
| `thirdparty/hcsr_newest/native/renderers/CMakeLists.txt` | 242 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/native/renderers/tests/d3d12_engine_smoke.cpp` | 425 | — | 20 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/native/renderers/tests/metal_engine_smoke.mm` | 410 | — | 27 | 0 | 0 | 0 | 5 | 0 | 0 |
| `thirdparty/hcsr_newest/native/renderers/tests/prepared_drawing_test.cpp` | 470 | — | 0 | 0 | 2 | 1 | 11 | 0 | 0 |
| `thirdparty/hcsr_newest/native/renderers/tests/vulkan_engine_smoke.cpp` | 416 | — | 34 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/native/renderers/vulkan/shaders/artifacts.sha256` | 26 | hashes | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/native/renderers/vulkan/shaders/coverage_comp.inc` | 391 | SPIR-V | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/native/renderers/vulkan/shaders/grayscale_frag.inc` | 2,526 | SPIR-V | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/native/renderers/vulkan/shaders/grayscale_texture_frag.inc` | 2,515 | SPIR-V | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/native/renderers/vulkan/shaders/grayscale_vert.inc` | 527 | SPIR-V | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/native/renderers/vulkan/shaders/hierarchy_comp.inc` | 341 | SPIR-V | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/native/renderers/vulkan/shaders/region_clear_comp.inc` | 70 | SPIR-V | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/native/renderers/vulkan/shaders/region_comp.inc` | 172 | SPIR-V | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/native/renderers/vulkan/shaders/region_copy_comp.inc` | 76 | SPIR-V | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/native/renderers/vulkan/shaders/region_quad_frag.inc` | 13 | SPIR-V | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/native/renderers/vulkan/shaders/region_quad_vert.inc` | 96 | SPIR-V | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/native/renderers/vulkan/shaders/resolve_frag.inc` | 24 | SPIR-V | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/native/renderers/vulkan/shaders/resolve_vert.inc` | 38 | SPIR-V | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/native/renderers/vulkan/shaders/snapshot_comp.inc` | 109 | SPIR-V | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/native/scene/CMakeLists.txt` | 37 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/native/scene/PRELOADING.md` | 75 | — | 0 | 0 | 0 | 2 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/native/scene/tests/atlas_abi_smoke.c` | 45 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/native/scene/tests/hierarchy_abi_smoke.c` | 158 | — | 0 | 0 | 0 | 0 | 0 | 3 | 0 |
| `thirdparty/hcsr_newest/native/scene/tests/scene_abi_smoke.c` | 1,701 | — | 0 | 0 | 14 | 0 | 0 | 12 | 6 |
| `thirdparty/hcsr_newest/native/scene/tests/submission_abi_smoke.c` | 88 | — | 0 | 0 | 1 | 0 | 0 | 2 | 0 |
| `thirdparty/hcsr_newest/native/scene/tests/unix_bundle_smoke.c` | 30 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/src/Hcsr.Render.D3D12/Hcsr.Render.D3D12.csproj` | 24 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/src/Hcsr.Render.Metal/Hcsr.Render.Metal.csproj` | 29 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/src/Hcsr.Render.Vulkan/Hcsr.Render.Vulkan.csproj` | 30 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/AppearancePublicationTests.cs` | 553 | — | 0 | 0 | 47 | 1 | 1 | 9 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/BackdropOrderTests.cs` | 80 | — | 0 | 0 | 6 | 1 | 0 | 15 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/BackdropPlacementTests.cs` | 108 | — | 0 | 0 | 4 | 0 | 0 | 6 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/BackgroundBlendPaintTests.cs` | 104 | — | 0 | 0 | 8 | 1 | 1 | 10 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/BackgroundImagePaintTests.cs` | 107 | — | 0 | 0 | 5 | 0 | 1 | 6 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/BackgroundPaintTests.cs` | 146 | — | 0 | 0 | 11 | 0 | 0 | 2 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/BlendPaintTests.cs` | 24 | — | 0 | 0 | 2 | 0 | 1 | 2 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/BoxSurfaceTests.cs` | 185 | — | 0 | 0 | 14 | 0 | 0 | 6 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/BoxTileSurfaceTests.cs` | 45 | — | 0 | 0 | 5 | 0 | 0 | 1 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/CascadeCompletionTests.cs` | 154 | — | 0 | 0 | 10 | 1 | 1 | 5 | 8 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/ColorInterpolationCompletionTests.cs` | 106 | — | 0 | 0 | 5 | 0 | 1 | 0 | 1 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/CompactComponentTests.cs` | 55 | — | 0 | 0 | 2 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/ContainerQueryParityTests.cs` | 68 | — | 0 | 0 | 3 | 0 | 1 | 0 | 1 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/ContainmentEnvironmentCompletionTests.cs` | 147 | — | 0 | 0 | 8 | 0 | 1 | 0 | 1 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/ControlPartSurfaceTests.cs` | 46 | — | 0 | 0 | 5 | 0 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/CurrentColorTests.cs` | 73 | — | 0 | 0 | 3 | 0 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/DenseHistoryTransitionBenchmark.cs` | 163 | — | 0 | 0 | 4 | 1 | 0 | 0 | 1 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/DirectPaintTests.cs` | 264 | — | 0 | 0 | 25 | 4 | 0 | 4 | 2 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/DocumentMemoryGraph.cs` | 223 | — | 0 | 0 | 8 | 0 | 4 | 0 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/DocumentMemoryGraphTests.cs` | 35 | — | 0 | 0 | 0 | 1 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/DormantDocumentExperiment.cs` | 92 | — | 0 | 0 | 5 | 0 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/ForegroundColorPaintTests.cs` | 61 | — | 0 | 0 | 7 | 0 | 1 | 3 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/GeneratedFragmentationCompletionTests.cs` | 207 | — | 0 | 0 | 5 | 1 | 1 | 1 | 1 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/GridAlignmentCompletionTests.cs` | 175 | — | 0 | 0 | 16 | 0 | 1 | 0 | 1 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/ImagePlacementCompletionTests.cs` | 95 | — | 0 | 0 | 6 | 6 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/InlinePlacementCompletionTests.cs` | 124 | — | 0 | 2 | 8 | 0 | 1 | 2 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/InlineStyleDependencyTests.cs` | 162 | — | 0 | 0 | 11 | 0 | 1 | 19 | 13 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/InputTopologyTests.cs` | 157 | — | 0 | 0 | 3 | 1 | 0 | 0 | 2 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/InvalidationAuditTests.cs` | 168 | — | 0 | 0 | 4 | 0 | 9 | 4 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/LayoutFeatureTests.cs` | 283 | — | 0 | 0 | 16 | 0 | 2 | 4 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/LocalizedUpdateProfile.cs` | 65 | — | 0 | 0 | 1 | 0 | 0 | 1 | 2 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/LocalizedUpdateTests.cs` | 360 | — | 0 | 2 | 10 | 0 | 3 | 3 | 3 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/LongTextWorkExperiment.cs` | 98 | — | 0 | 0 | 4 | 0 | 3 | 0 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/MemoryCensusTests.cs` | 73 | — | 0 | 0 | 3 | 1 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/MemoryStorageExperiment.cs` | 78 | — | 0 | 0 | 5 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/MeshClippingTests.cs` | 85 | — | 0 | 0 | 3 | 0 | 2 | 0 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/NativeControlSurfaceTests.cs` | 71 | — | 0 | 0 | 4 | 0 | 0 | 2 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/NativeInteractiveProgram.cs` | 2,292 | — | 2 | 11 | 61 | 0 | 1 | 8 | 21 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/PageAndControlTests.cs` | 207 | — | 0 | 0 | 6 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/PaintCatalogCapture.cs` | 39 | — | 0 | 0 | 1 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/PaintDecorationTests.cs` | 88 | — | 0 | 0 | 20 | 1 | 1 | 3 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/PartialUpdateRegressionTests.cs` | 85 | — | 0 | 0 | 1 | 0 | 0 | 5 | 6 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/PlacementStyleTests.cs` | 54 | — | 0 | 0 | 2 | 0 | 0 | 2 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/PopupPlacementTests.cs` | 96 | — | 0 | 0 | 4 | 0 | 0 | 2 | 1 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/PublicationOwnershipTests.cs` | 63 | — | 0 | 0 | 5 | 0 | 0 | 3 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/RecentMutationReviewTests.cs` | 78 | — | 0 | 0 | 1 | 0 | 0 | 0 | 1 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/SceneConstructionTests.cs` | 107 | — | 0 | 0 | 4 | 0 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/SceneHierarchyTests.cs` | 175 | — | 0 | 0 | 8 | 1 | 0 | 8 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/SceneReplacementBenchmark.cs` | 709 | — | 0 | 1 | 42 | 3 | 1 | 1 | 6 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/ScrollBehaviorCompletionTests.cs` | 110 | — | 0 | 0 | 7 | 0 | 1 | 1 | 2 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/SelectPopupPaintTests.cs` | 134 | — | 0 | 0 | 5 | 3 | 0 | 0 | 4 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/SiblingScrollTests.cs` | 63 | — | 0 | 0 | 2 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/StyleInstanceTests.cs` | 67 | — | 0 | 0 | 3 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/TextDecorationSurfaceTests.cs` | 44 | — | 0 | 0 | 4 | 1 | 1 | 1 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/TypographyFeatureTests.cs` | 141 | — | 0 | 0 | 8 | 0 | 1 | 4 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Interactive/VerticalTextTests.cs` | 185 | — | 0 | 0 | 12 | 0 | 1 | 3 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Scene/Hyphenation/LGPL-2.1.txt` | 501 | — | 0 | 0 | 0 | 0 | 3 | 0 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Scene/Hyphenation/LPPL-1.3c.txt` | 416 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Scene/Hyphenation/de-license.txt` | 42 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Scene/Hyphenation/en-GB-license.txt` | 198 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Scene/Hyphenation/en-US-license.txt` | 59 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/src/Renderer.Scene/Hyphenation/fr-license.txt` | 87 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/BufferAllocationAudit/BufferAllocationAudit.csproj` | 7 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/BufferAllocationAudit/Program.cs` | 49 | — | 0 | 0 | 3 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/CURSOR_BENCHMARKS.md` | 94 | — | 0 | 1 | 0 | 3 | 6 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/NativeAotMemoryCapture/Analyzer.cs` | 393 | — | 0 | 0 | 8 | 0 | 2 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/NativeAotMemoryCapture/HeapSnapshot.cs` | 128 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/NativeAotMemoryCapture/NativeAotMemoryCapture.csproj` | 13 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/NativeAotMemoryCapture/Program.cs` | 156 | — | 1 | 0 | 2 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/NativeAotMemoryCapture/SelfTest.cs` | 105 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/StyleRecalculationAudit/AccuracyGapAudit.cs` | 119 | — | 0 | 0 | 10 | 0 | 1 | 1 | 3 |
| `thirdparty/hcsr_newest/tools/StyleRecalculationAudit/ArchitectureInvariants.cs` | 96 | — | 0 | 0 | 8 | 0 | 1 | 1 | 0 |
| `thirdparty/hcsr_newest/tools/StyleRecalculationAudit/BoxAppearanceAudit.cs` | 147 | — | 0 | 1 | 6 | 1 | 1 | 4 | 0 |
| `thirdparty/hcsr_newest/tools/StyleRecalculationAudit/BrowserDefaultsAudit.cs` | 85 | — | 0 | 0 | 4 | 1 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/StyleRecalculationAudit/CardAnimationAudit.cs` | 84 | — | 0 | 0 | 1 | 0 | 0 | 3 | 4 |
| `thirdparty/hcsr_newest/tools/StyleRecalculationAudit/ContainerQueryAudit.cs` | 36 | — | 0 | 0 | 2 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/StyleRecalculationAudit/DefiniteSizeAudit.cs` | 64 | — | 0 | 0 | 2 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/StyleRecalculationAudit/DocumentDefaultsAudit.cs` | 73 | — | 0 | 0 | 3 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/StyleRecalculationAudit/EditableMetricsAudit.cs` | 85 | — | 0 | 0 | 3 | 0 | 0 | 0 | 2 |
| `thirdparty/hcsr_newest/tools/StyleRecalculationAudit/FlexCrossSizeAudit.cs` | 32 | — | 0 | 0 | 1 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/StyleRecalculationAudit/GpuGeometryAudit.cs` | 158 | — | 0 | 0 | 9 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/StyleRecalculationAudit/HitProjectionAudit.cs` | 71 | — | 0 | 0 | 2 | 0 | 2 | 4 | 0 |
| `thirdparty/hcsr_newest/tools/StyleRecalculationAudit/LongTextAudit.cs` | 57 | — | 0 | 0 | 4 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/StyleRecalculationAudit/LongTextAudit.csproj` | 4 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/StyleRecalculationAudit/MigrationReviewAudit.cs` | 140 | — | 0 | 0 | 6 | 0 | 0 | 1 | 1 |
| `thirdparty/hcsr_newest/tools/StyleRecalculationAudit/MotionPathAudit.cs` | 101 | — | 0 | 0 | 6 | 3 | 1 | 4 | 2 |
| `thirdparty/hcsr_newest/tools/StyleRecalculationAudit/PaintAccuracyAudit.cs` | 87 | — | 0 | 0 | 3 | 2 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/StyleRecalculationAudit/PaintOrderAudit.cs` | 60 | — | 0 | 0 | 4 | 0 | 0 | 3 | 0 |
| `thirdparty/hcsr_newest/tools/StyleRecalculationAudit/PopupMutationAudit.cs` | 137 | — | 0 | 0 | 1 | 0 | 12 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/StyleRecalculationAudit/Program.cs` | 247 | — | 0 | 0 | 7 | 1 | 1 | 1 | 14 |
| `thirdparty/hcsr_newest/tools/StyleRecalculationAudit/PropertyNamesAudit.cs` | 85 | — | 0 | 0 | 2 | 0 | 0 | 0 | 1 |
| `thirdparty/hcsr_newest/tools/StyleRecalculationAudit/QuotesAudit.cs` | 43 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/StyleRecalculationAudit/README.md` | 93 | — | 0 | 1 | 0 | 2 | 2 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/StyleRecalculationAudit/RasterOwnerAudit.cs` | 117 | — | 0 | 0 | 4 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/StyleRecalculationAudit/SceneStorageReuseAudit.cs` | 104 | — | 0 | 0 | 6 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/StyleRecalculationAudit/ScrollbarAudit.cs` | 94 | — | 0 | 0 | 4 | 0 | 0 | 3 | 1 |
| `thirdparty/hcsr_newest/tools/StyleRecalculationAudit/SelectMetricsAudit.cs` | 55 | — | 0 | 0 | 2 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/StyleRecalculationAudit/ShadowPackingAudit.cs` | 61 | — | 0 | 0 | 3 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/StyleRecalculationAudit/ShadowPackingAudit.csproj` | 13 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/StyleRecalculationAudit/StorageAudit.cs` | 148 | — | 0 | 0 | 8 | 0 | 0 | 0 | 2 |
| `thirdparty/hcsr_newest/tools/StyleRecalculationAudit/StyleAllocationAudit.cs` | 150 | — | 0 | 0 | 4 | 0 | 0 | 2 | 1 |
| `thirdparty/hcsr_newest/tools/StyleRecalculationAudit/StyleRecalculationAudit.csproj` | 9 | XML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/StyleRecalculationAudit/SubmissionLifetimeAudit.cs` | 119 | — | 0 | 1 | 4 | 0 | 0 | 2 | 0 |
| `thirdparty/hcsr_newest/tools/StyleRecalculationAudit/SubmissionPlanAudit.cs` | 74 | — | 0 | 0 | 4 | 0 | 0 | 1 | 0 |
| `thirdparty/hcsr_newest/tools/StyleRecalculationAudit/SurfaceInstanceAudit.cs` | 105 | — | 0 | 0 | 6 | 0 | 1 | 6 | 0 |
| `thirdparty/hcsr_newest/tools/StyleRecalculationAudit/TypedValuesAudit.cs` | 194 | — | 0 | 0 | 4 | 0 | 0 | 1 | 3 |
| `thirdparty/hcsr_newest/tools/StyleRecalculationAudit/deepdesktop-rule-audit.gd` | 118 | — | 2 | 5 | 1 | 0 | 0 | 0 | 2 |
| `thirdparty/hcsr_newest/tools/analyze-mask-raster-basis.py` | 87 | AST | 0 | 0 | 1 | 0 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/animation-chromium-harness.html` | 71 | HTML | 0 | 3 | 0 | 0 | 0 | 2 | 2 |
| `thirdparty/hcsr_newest/tools/backdrop-surface-cases.json` | 82 | JSON | 0 | 0 | 0 | 0 | 0 | 5 | 0 |
| `thirdparty/hcsr_newest/tools/benchmark-deepdesktop-continuous-motion.gd` | 59 | — | 0 | 4 | 1 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/benchmark-deepdesktop-cursor.gd` | 70 | — | 1 | 4 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/benchmark-deepdesktop-dropdowns.gd` | 84 | — | 3 | 4 | 2 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/benchmark-deepdesktop-settled.gd` | 94 | — | 1 | 12 | 0 | 0 | 0 | 1 | 0 |
| `thirdparty/hcsr_newest/tools/benchmark-godot-backdrop.gd` | 55 | — | 0 | 2 | 0 | 0 | 0 | 1 | 0 |
| `thirdparty/hcsr_newest/tools/benchmark-gpu-scroll.gd` | 86 | — | 3 | 9 | 1 | 0 | 2 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/build-hcsr-bundle-android.ps1` | 81 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/build-hcsr-bundle-unix.sh` | 294 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/build-hcsr-bundle.ps1` | 123 | — | 0 | 0 | 0 | 1 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/build-hcsr-renderers.ps1` | 47 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/build-hcsr-scene.ps1` | 23 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/build-native-codecs.ps1` | 22 | — | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/capture-godot-paint-catalog.gd` | 107 | — | 2 | 7 | 1 | 0 | 0 | 0 | 1 |
| `thirdparty/hcsr_newest/tools/chromium-scene-reference.mjs` | 590 | — | 2 | 13 | 0 | 0 | 3 | 2 | 4 |
| `thirdparty/hcsr_newest/tools/generate-css-property-ids.py` | 31 | AST | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/generate-vertical-orientation.py` | 41 | AST | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/hcsr-atlas-sharing-experiment.py` | 110 | AST | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/hcsr-gc-configuration.py` | 49 | AST | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/hcsr-source-identity.py` | 27 | AST | 0 | 0 | 0 | 0 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/instrument-string-allocation-sites.py` | 109 | AST | 0 | 0 | 0 | 0 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/prepare-mask-density-references.py` | 40 | AST | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/run-example-baseline.py` | 131 | AST | 1 | 7 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/summarize-allocation-types.py` | 125 | AST | 0 | 1 | 0 | 0 | 4 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/summarize-buffer-allocations.py` | 140 | AST | 0 | 0 | 0 | 0 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/summarize-packet-profile.py` | 67 | AST | 0 | 0 | 0 | 0 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/summarize-property-id-benchmark.py` | 37 | AST | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/test-source-identity.py` | 28 | AST | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/test-summarize-buffer-allocations.py` | 58 | AST | 0 | 1 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/text-editing-chromium-harness.html` | 21 | HTML | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/validate-godot-paint-shaders.py` | 39 | AST | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/verify-backdrop-surfaces.gd` | 46 | — | 2 | 5 | 1 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/verify-godot-backdrop-order.gd` | 37 | — | 4 | 8 | 5 | 0 | 0 | 1 | 0 |
| `thirdparty/hcsr_newest/tools/verify-godot-backdrop-overlap.gd` | 34 | — | 4 | 7 | 5 | 0 | 0 | 3 | 0 |
| `thirdparty/hcsr_newest/tools/verify-godot-backdrop-placement.gd` | 86 | — | 2 | 10 | 4 | 0 | 0 | 5 | 0 |
| `thirdparty/hcsr_newest/tools/verify-godot-canvas-input.gd` | 93 | — | 2 | 5 | 1 | 0 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/verify-godot-clip-placement.gd` | 69 | — | 2 | 8 | 1 | 0 | 0 | 1 | 0 |
| `thirdparty/hcsr_newest/tools/verify-godot-compositing-opacity.gd` | 71 | — | 3 | 7 | 2 | 0 | 1 | 7 | 0 |
| `thirdparty/hcsr_newest/tools/verify-godot-control-part-surfaces.gd` | 67 | — | 2 | 11 | 3 | 0 | 0 | 2 | 0 |
| `thirdparty/hcsr_newest/tools/verify-godot-document-backdrop.gd` | 110 | — | 5 | 9 | 4 | 0 | 0 | 1 | 0 |
| `thirdparty/hcsr_newest/tools/verify-godot-font-style.gd` | 66 | — | 5 | 8 | 3 | 0 | 0 | 3 | 0 |
| `thirdparty/hcsr_newest/tools/verify-godot-gpu-compositing.gd` | 75 | — | 2 | 8 | 2 | 0 | 0 | 1 | 0 |
| `thirdparty/hcsr_newest/tools/verify-godot-gpu-hierarchy.gd` | 226 | — | 4 | 1 | 6 | 0 | 2 | 1 | 0 |
| `thirdparty/hcsr_newest/tools/verify-godot-gpu-visibility.gd` | 33 | — | 1 | 6 | 2 | 0 | 0 | 2 | 0 |
| `thirdparty/hcsr_newest/tools/verify-godot-inline-style-dependency.gd` | 69 | — | 3 | 7 | 2 | 0 | 1 | 1 | 0 |
| `thirdparty/hcsr_newest/tools/verify-godot-mask-edges.gd` | 74 | — | 2 | 3 | 1 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/verify-godot-native-control-surfaces.gd` | 60 | — | 2 | 9 | 3 | 0 | 0 | 2 | 0 |
| `thirdparty/hcsr_newest/tools/verify-godot-ordered-backdrop-render.gd` | 57 | — | 4 | 8 | 3 | 0 | 0 | 2 | 0 |
| `thirdparty/hcsr_newest/tools/verify-godot-popup-placement.gd` | 66 | — | 1 | 8 | 3 | 0 | 0 | 2 | 1 |
| `thirdparty/hcsr_newest/tools/verify-godot-raster-density.gd` | 89 | — | 6 | 11 | 1 | 0 | 0 | 1 | 0 |
| `thirdparty/hcsr_newest/tools/verify-godot-scroll-surfaces.gd` | 61 | — | 1 | 8 | 5 | 0 | 1 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/verify-godot-surface-minification.gd` | 49 | — | 1 | 3 | 1 | 0 | 0 | 0 | 0 |
| `thirdparty/hcsr_newest/tools/verify-godot-surface-tiles.gd` | 56 | — | 2 | 7 | 4 | 0 | 1 | 2 | 0 |
