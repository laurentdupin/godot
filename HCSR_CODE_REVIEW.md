# HCSR rendering and performance review

[Coverage and handoff](HCSR_REVIEW_PROGRESS.md) · [Finding index](#finding-index)

The review covers same-frame rendering, visual accuracy and performance. These are static review findings at Godot `605edc73599da4b38b08f1baa020bdfa84e04194` and HCSR `cb8b96f8b4c72fe166723214105b634e2cf18172`. Runtime impact and proposed fixes require testing. Source links open the local checkout.

The 577 IDs track reports. Some reports overlap. [HCSR-064](#hcsr-064) and [HCSR-095](#hcsr-095) cover the same image traversal. [Part 4](#part-4) adds evidence for [HCSR-031](#hcsr-031). Keep the original IDs when recording fixes.

The archive preserves the original assessments, examples, recommendations and test proposals. Earlier scope totals and proposed next steps are historical. The coverage ledger takes precedence.

## Recommended order

1. **Protect the first visible frame.** Trace one mutation through input, packet, render target and canvas. Exercise [early publication](#hcsr-030), [first backdrop](#hcsr-031), [secondary output failure](#hcsr-032), [resize](#hcsr-033) and [3D scheduling](#hcsr-545). Require coherent pixels and generation on the first eligible draw, including retries. Keep the synchronous path.
2. **Prevent persistent damage.** Start with [raw frame arithmetic](#hcsr-541), [font table validation](#hcsr-542), [atlas exhaustion](#hcsr-016), [geometry retries](#hcsr-017) and [variation identity](#hcsr-543). Inject one failure at a time and verify the last valid output survives.
3. **Compare pixels before optimizing.** Cover [odd image dimensions](#hcsr-003), [moving clips](#hcsr-019), [perspective](#hcsr-513) and [font order](#hcsr-547). Use fixed fonts and animation time, translucent backgrounds and more than one device scale.
4. **Measure costs separately.** Correct [monitor attribution](#hcsr-548) first. Then profile [quadratic compositing](#hcsr-020), [texture uploads](#hcsr-021), [font retention](#hcsr-549) and [Metal group churn](#hcsr-558). Compare cold and warm runs with identical inputs. Report tail frame times, uploaded bytes and peak live resources alongside the first-frame checks.

**Coverage limit** — The [ledger](HCSR_REVIEW_PROGRESS.md) separates full source reads from automated scans and targeted inspection. The latter cannot establish the absence of other defects. The report concerns the two revisions above. Recheck each item against current work before making changes.

| Part | Subject | New IDs |
|---:|---|---|
| [1](#part-1) | Raster resources and atlas management | 001–015 |
| [2](#part-2) | Scene rendering, compositing and backdrops | 016–029 |
| [3](#part-3) | Frame publication and multiple outputs | 030–043 |
| [4](#part-4) | HTMLView lifecycle, input and scheduling | 044–058 |
| [5](#part-5) | Invalidation, mutations and publication | 059–071 |
| [6](#part-6) | GPU hierarchy and transforms | 072–080 |
| [7](#part-7) | Paint packets and text emission | 081–094 |
| [8](#part-8) | Native exports and packet ownership | 095–105 |
| [9](#part-9) | Raster resources and box painting | 106–119 |
| [10](#part-10) | Gradients, masks, borders and decorations | 120–134 |
| [11](#part-11) | Text shaping and typography | 135–149 |
| [12](#part-12) | Flow, inline formatting and flex layout | 150–176 |
| [13](#part-13) | Grid, tables, columns, intrinsic sizing and replay | 177–214 |
| [14](#part-14) | Viewport, positioning, scrolling and input | 215–256 |
| [15](#part-15) | Motion, diagnostic geometry and document compilation | 257–300 |
| [16](#part-16) | Computed styles, selectors and CSS values | 301–345 |
| [17](#part-17) | CSS parsing, animation, images and text editing | 346–394 |
| [18](#part-18) | HTML, controls, scene state, transforms and counters | 395–443 |
| [19](#part-19) | Scene state, native submission, profiling and managed rendering | 444–477 |
| [20](#part-20) | Native presentation, Windows input, fonts and validation | 478–512 |
| [21](#part-21) | Native presenters, coverage and shared GPU shaders | 513–540 |
| [22](#part-22) | Godot surfaces, font lifetime, image codecs and Metal | 541–565 |
| [23](#part-23) | What the regression and performance tools can miss | 566–573 |
| [24](#part-24) | Scene ABI and shader generation | 574 |
| [25](#part-25) | Native rendering fixtures and coverage validation | 575–577 |

## Finding index

| ID | Original severity or priority | Finding |
|---|---|---|
| [HCSR-001](#hcsr-001) | High | Duplicate glyph upgrades can leak shared atlas allocations |
| [HCSR-002](#hcsr-002) | High | Image metadata survives indefinitely and can become stale |
| [HCSR-003](#hcsr-003) | High for rendering accuracy | Image reduction produces incorrect weighting for odd dimensions |
| [HCSR-004](#hcsr-004) | Medium-high | OpenGL can recreate the entire atlas when one page changes size |
| [HCSR-005](#hcsr-005) | Medium-high | Every dirty atlas rectangle can create a temporary GPU texture |
| [HCSR-006](#hcsr-006) | Medium-high | Excessive pixel conversions and intermediate allocations |
| [HCSR-007](#hcsr-007) | Medium | Resolving an image's dimensions requires decoding its pixels |
| [HCSR-008](#hcsr-008) | Medium | Fallback glyphs can bypass the quality threshold |
| [HCSR-009](#hcsr-009) | Medium | Glyph upgrade scheduling can starve older requests |
| [HCSR-010](#hcsr-010) | Medium | Resource retirement repeatedly scans complete collections |
| [HCSR-011](#hcsr-011) | Medium | Atlas allocation and deallocation can become expensive under fragmentation |
| [HCSR-012](#hcsr-012) | Medium | The image metadata mutex protects expensive work |
| [HCSR-013](#hcsr-013) | Low-medium | Repeated XML parsing for SVG filter detection |
| [HCSR-014](#hcsr-014) | Low-medium, diagnostics only | Atlas dumping can significantly distort benchmark results |
| [HCSR-015](#hcsr-015) | Low-medium for implementation, high importance for acceptance testing | Existing atlas tests can miss first-frame regressions |
| [HCSR-016](#hcsr-016) | High | An image can remain missing permanently after atlas exhaustion |
| [HCSR-017](#hcsr-017) | High | Failed geometry preparation can be accepted as valid on retry |
| [HCSR-018](#hcsr-018) | High | Fragmented CSS masks lose their fragment boundaries |
| [HCSR-019](#hcsr-019) | High | A moving ancestor clip can leave a stale backdrop mask |
| [HCSR-020](#hcsr-020) | High | The disjoint compositing optimization has quadratic complexity |
| [HCSR-021](#hcsr-021) | High | OpenGL performs excessive texture upload calls |
| [HCSR-022](#hcsr-022) | High for dynamic documents | GPU buffers grow by exactly the requested amount |
| [HCSR-023](#hcsr-023) | Medium to high | OpenGL allocates unused full-screen backdrop targets |
| [HCSR-024](#hcsr-024) | High for software rendering | CPU compositing processes the entire output for small effects |
| [HCSR-025](#hcsr-025) | Medium | CPU rendering can repeatedly materialize complete atlas pages |
| [HCSR-026](#hcsr-026) | Medium | OpenGL repeatedly looks up shader uniform locations |
| [HCSR-027](#hcsr-027) | Medium | Backdrop mask resources can survive after all effects disappear |
| [HCSR-028](#hcsr-028) | Medium | The backdrop cache test cannot establish whether a redraw occurred |
| [HCSR-029](#hcsr-029) | Medium | Backdrop fusion tests can succeed without checking visual equivalence |
| [HCSR-030](#hcsr-030) | High | A frame can be published before the main canvas is rendered |
| [HCSR-031](#hcsr-031) | High | Introducing the first backdrop effect can miss the current canvas preparation |
| [HCSR-032](#hcsr-032) | High | A failed secondary output can expose inconsistent generations and pixels |
| [HCSR-033](#hcsr-033) | High | Resizing can destroy the last valid texture before its replacement exists |
| [HCSR-034](#hcsr-034) | High for output APIs and testing | The GPU texture readback path discards mipmaps |
| [HCSR-035](#hcsr-035) | Medium | Frame metadata can retain an obsolete device scale |
| [HCSR-036](#hcsr-036) | High for CSS accuracy | HTML stylesheet discovery can activate commented-out or inappropriate stylesheets |
| [HCSR-037](#hcsr-037) | High | OpenGL can accumulate obsolete compositing pools during backdrop resizing |
| [HCSR-038](#hcsr-038) | High for secondary-output applications | A suspended main view can still force high-resolution rasterization |
| [HCSR-039](#hcsr-039) | Medium to high | Secondary output rendering holds the scene mutex for the whole drawing operation |
| [HCSR-040](#hcsr-040) | Medium for diagnostics, potentially high for applications using readback frequently | GPU texture readback allocates and copies an entire additional texture |
| [HCSR-041](#hcsr-041) | Medium | Deep hierarchy evaluation repeats ancestor calculations |
| [HCSR-042](#hcsr-042) | High for regression protection | The render recovery test can pass with stale geometry |
| [HCSR-043](#hcsr-043) | Medium to high | Multi-output synchronization tests can conceal temporary presentation failures |
| [HCSR-044](#hcsr-044) | High | Switching backends can discard accepted startup mutations |
| [HCSR-045](#hcsr-045) | High | Clearing a live document can leave its previous pixels visible |
| [HCSR-046](#hcsr-046) | High for idle applications | A missing or invalid document can keep the rendering scheduler awake indefinitely |
| [HCSR-047](#hcsr-047) | High | The first GPU presentation can retain the placeholder canvas command |
| [HCSR-048](#hcsr-048) | Medium to high | Secondary output coordinate conversion can disagree with the actual CSS viewport |
| [HCSR-049](#hcsr-049) | Medium | Changing viewport mode can invalidate existing output aspect ratios |
| [HCSR-050](#hcsr-050) | Medium to high for interactive forms | Public focus APIs are unimplemented in the current HCSR backend |
| [HCSR-051](#hcsr-051) | Medium to high | Pointer interaction can survive document replacement |
| [HCSR-052](#hcsr-052) | Medium | Reentrant hover callbacks can produce duplicate leave events or erase new interactions |
| [HCSR-053](#hcsr-053) | Medium to high for applications with many views | Every HTMLView constructs a backdrop shader and auxiliary Control |
| [HCSR-054](#hcsr-054) | Medium | A single presentation update can perform redundant backdrop and canvas refreshes |
| [HCSR-055](#hcsr-055) | Medium | Document and viewport updates repeatedly synchronize the entire backend state |
| [HCSR-056](#hcsr-056) | Medium to high for input-heavy applications | Mouse interaction performs avoidable hit testing, allocations and string formatting |
| [HCSR-057](#hcsr-057) | Medium | The active renderer reports scheduler counters that it never updates |
| [HCSR-058](#hcsr-058) | High for desktop applications | A late script mutation may fail to wake rendering during the current process frame |
| [HCSR-059](#hcsr-059) | High | Interactive CSS selectors can fail when multiple adjacent sibling combinators are involved |
| [HCSR-060](#hcsr-060) | High | Replacing a stylesheet can modify the wrong stylesheet |
| [HCSR-061](#hcsr-061) | High | Updating an initially empty stylesheet can terminate rendering |
| [HCSR-062](#hcsr-062) | Medium to high | Changing an option's displayed text can leave its submitted value stale |
| [HCSR-063](#hcsr-063) | Medium to high | The style invalidation cache can reuse an incorrect classification for `offset-path` |
| [HCSR-064](#hcsr-064) | Very high | Every nonempty DOM mutation batch triggers a document-wide image scan |
| [HCSR-065](#hcsr-065) | Very high | Every style-changing transaction performs a document-wide details-element scan |
| [HCSR-066](#hcsr-066) | Very high | Changing one CSS class takes a complete computed-style snapshot of the document |
| [HCSR-067](#hcsr-067) | High | Class and attribute invalidation repeatedly search the entire document for already-known nodes |
| [HCSR-068](#hcsr-068) | High | Interactive pseudo-element rules can scan the entire document twice per rule |
| [HCSR-069](#hcsr-069) | High | Unrelated mutations in one transaction can contaminate each other's invalidation domains |
| [HCSR-070](#hcsr-070) | Medium to high | Localized publication splices still traverse the complete drawing list |
| [HCSR-071](#hcsr-071) | Medium | Publication pages can retain oversized backing arrays and become fragmented after repeated edits |
| [HCSR-072](#hcsr-072) | High | Non-invertible transforms can apply placement twice |
| [HCSR-073](#hcsr-073) | Medium-high | The managed reference and GPU multiply transforms in different orders |
| [HCSR-074](#hcsr-074) | Medium | Raster density can underestimate the resolution needed by sheared elements |
| [HCSR-075](#hcsr-075) | Medium | Raster reuse tolerance can hide significant changes on one axis |
| [HCSR-076](#hcsr-076) | High | The hierarchy can be evaluated three times for one appearance update |
| [HCSR-077](#hcsr-077) | High | Appearance changes invalidate the entire native hierarchy |
| [HCSR-078](#hcsr-078) | High | Local appearance edits can have quadratic complexity |
| [HCSR-079](#hcsr-079) | Medium-high | State lookup falls back to scanning every binding |
| [HCSR-080](#hcsr-080) | Medium-high | Binding and clip recycling repeatedly search entire collections |
| [HCSR-081](#hcsr-081) | High | Reusing an appearance can silently remove background blending |
| [HCSR-082](#hcsr-082) | High | Empty clip paths can reveal the entire element |
| [HCSR-083](#hcsr-083) | High | Perspective clip paths do not use perspective projection |
| [HCSR-084](#hcsr-084) | High | Valid concave CSS polygons lose their clipping entirely |
| [HCSR-085](#hcsr-085) | Medium-high | Password placeholders are masked as passwords |
| [HCSR-086](#hcsr-086) | Medium-high | Editable text loses the actual raster font size |
| [HCSR-087](#hcsr-087) | Medium-high | Text selection and resize handles use diagnostic grayscale materials |
| [HCSR-088](#hcsr-088) | Medium-high | Blurred text shadows are discarded |
| [HCSR-089](#hcsr-089) | High for text-heavy interfaces | Text strokes multiply glyph submission by seventeen |
| [HCSR-090](#hcsr-090) | Medium | Aligned control labels calculate the wrong text width |
| [HCSR-091](#hcsr-091) | Medium | Incremental root scrollbar painting loses the HTML style source |
| [HCSR-092](#hcsr-092) | High | Moving appearance ranges after edits has quadratic complexity |
| [HCSR-093](#hcsr-093) | Medium-high | Surface-count changes perform another quadratic placement search |
| [HCSR-094](#hcsr-094) | Medium-high | Polygon winding and area calculations lose precision at large coordinates |
| [HCSR-095](#hcsr-095) | High | Every mutation batch triggers a complete image discovery traversal |
| [HCSR-096](#hcsr-096) | High | A small appearance change still reconstructs the complete native drawing buffers |
| [HCSR-097](#hcsr-097) | Medium-high | Unchanged raster resources are repeatedly pinned and unpinned |
| [HCSR-098](#hcsr-098) | Medium | The raster page image collector accidentally retains the previous page's working list |
| [HCSR-099](#hcsr-099) | Medium-high | Resource liveness is reconstructed in full for every new appearance publication |
| [HCSR-100](#hcsr-100) | High for ABI compatibility | Legacy input event arrays are read using the wrong stride |
| [HCSR-101](#hcsr-101) | Medium | A rejected input batch can leave earlier events queued |
| [HCSR-102](#hcsr-102) | Medium-high | Clipboard reads can consume mutation rejections before Godot receives them |
| [HCSR-103](#hcsr-103) | Medium | Queued form-state queries can resolve against obsolete DOM identities |
| [HCSR-104](#hcsr-104) | High for optimization decisions | The profiler can underreport layout time and misattribute it to styling |
| [HCSR-105](#hcsr-105) | Low-medium | UTF-8 sizing queries allocate and encode complete strings unnecessarily |
| [HCSR-106](#hcsr-106) | High | Attached backgrounds can reuse rasterized SVG pixels from the wrong resolution |
| [HCSR-107](#hcsr-107) | High | Rounded overflow clipping ignores perspective projection |
| [HCSR-108](#hcsr-108) | High | An attached background without an explicit image can throw during painting |
| [HCSR-109](#hcsr-109) | Medium-high | Null raster results can remain cached indefinitely |
| [HCSR-110](#hcsr-110) | Medium-high | Box shadows ignore output density and transform magnification |
| [HCSR-111](#hcsr-111) | Medium-high | Large shadows lose resolution before nine-slice compression is applied |
| [HCSR-112](#hcsr-112) | Medium | Background raster downscaling can alias fine image details |
| [HCSR-113](#hcsr-113) | High | The same bitmap can be decoded and retained multiple times at different requested sizes |
| [HCSR-114](#hcsr-114) | High | The active raster cache has no memory budget |
| [HCSR-115](#hcsr-115) | High | Large local backgrounds eagerly rasterize their complete scrollable area |
| [HCSR-116](#hcsr-116) | Medium-high | Intermediate source images are treated as permanently active box resources |
| [HCSR-117](#hcsr-117) | High | A localized repaint still scans all raster resources and box bindings |
| [HCSR-118](#hcsr-118) | Medium-high | Resource liveness rebuilds complete hash sets despite having cached page summaries |
| [HCSR-119](#hcsr-119) | High for large tiled appearances | Large tiled boxes rebuild their entire vector geometry for every tile |
| [HCSR-120](#hcsr-120) | High | Explicit radial gradient dimensions are accepted and ignored |
| [HCSR-121](#hcsr-121) | High | Unitless zero produces an inverted linear gradient |
| [HCSR-122](#hcsr-122) | High | Gradient positions and stops lose relative lengths and mathematical expressions |
| [HCSR-123](#hcsr-123) | High | Multiple gradient layers share a single background origin and clipping rectangle |
| [HCSR-124](#hcsr-124) | Medium-high | Independently evaluated gradient layers can use the first layer's axis positions |
| [HCSR-125](#hcsr-125) | Medium | Radial gradient position keywords can be assigned to the wrong axis |
| [HCSR-126](#hcsr-126) | Medium | Degenerate repeating gradients produce the last color instead of the average color |
| [HCSR-127](#hcsr-127) | High | Oversized inset clips can reveal a rectangle that should be empty |
| [HCSR-128](#hcsr-128) | High | Mask-border outsets bypass the intended raster size limit |
| [HCSR-129](#hcsr-129) | Medium-high | Filtered clip paths can allocate excessive stack space |
| [HCSR-130](#hcsr-130) | High | Border image widths can use unresolved CSS length magnitudes |
| [HCSR-131](#hcsr-131) | High | Border images allocate an entire element-sized bitmap even when its center is empty |
| [HCSR-132](#hcsr-132) | Medium-high | Text decoration propagation crosses boundaries where it should stop |
| [HCSR-133](#hcsr-133) | High for large text documents | Text decoration generation has multiple quadratic operations |
| [HCSR-134](#hcsr-134) | Medium | Text decorations ignore physical output density |
| [HCSR-135](#hcsr-135) | High | A single shaping failure disables rendering for an entire text node |
| [HCSR-136](#hcsr-136) | High | Incorrect bidirectional classification |
| [HCSR-137](#hcsr-137) | High | Line breaking can split grapheme clusters |
| [HCSR-138](#hcsr-138) | High | Non-breaking spaces become wrapping and trimming opportunities |
| [HCSR-139](#hcsr-139) | High | Letter spacing is applied per glyph |
| [HCSR-140](#hcsr-140) | High | Excessive negative letter spacing reverses its effect |
| [HCSR-141](#hcsr-141) | Medium | Intrinsic text width disagrees with wrapping rules |
| [HCSR-142](#hcsr-142) | Medium | Ellipsis can completely replace the first character |
| [HCSR-143](#hcsr-143) | Medium | Ellipsis placement leaves unnecessary gaps |
| [HCSR-144](#hcsr-144) | Medium | Password clicks can select the wrong character |
| [HCSR-145](#hcsr-145) | High | Quadratic native shaping result conversion |
| [HCSR-146](#hcsr-146) | High | Quadratic segment metrics calculation |
| [HCSR-147](#hcsr-147) | High | Overflow publication repeatedly scans all glyphs and lines |
| [HCSR-148](#hcsr-148) | Medium | Editable text hit testing generates unnecessary allocations |
| [HCSR-149](#hcsr-149) | Medium | Text shaping cache has a complete eviction cliff |
| [HCSR-150](#hcsr-150) | Critical | Zero-width float placement can exhaust the stack |
| [HCSR-151](#hcsr-151) | High | A full-width float can overlap text and subsequent floats |
| [HCSR-152](#hcsr-152) | High | Nested floats can multiply layout work exponentially |
| [HCSR-153](#hcsr-153) | High | Automatic scrollbars can miss overflow on the second axis |
| [HCSR-154](#hcsr-154) | High | Forced vertical scrolling receives no gutter when content fits |
| [HCSR-155](#hcsr-155) | High | Relative inline top and bottom percentages use width |
| [HCSR-156](#hcsr-156) | High | Subtree and positioned layouts disagree on query container axes |
| [HCSR-157](#hcsr-157) | High | Reversed flex direction changes which items share a row |
| [HCSR-158](#hcsr-158) | High | Indefinite column flex layout advances by unclamped sizes |
| [HCSR-159](#hcsr-159) | High | Percentage flex bases collapse in auto-height columns |
| [HCSR-160](#hcsr-160) | High | Cross-axis auto margins are lost in flex alignment |
| [HCSR-161](#hcsr-161) | Medium | Flex shrink weights include borders and padding |
| [HCSR-162](#hcsr-162) | Medium | Wrap-reverse leaves the cross-axis origin unchanged |
| [HCSR-163](#hcsr-163) | High | Balanced line trials accumulate ruby offsets |
| [HCSR-164](#hcsr-164) | High | Multiple ruby annotations share one horizontal origin |
| [HCSR-165](#hcsr-165) | High | Empty decorated inline boxes disappear |
| [HCSR-166](#hcsr-166) | Medium | Zero advance is treated as collapsible whitespace |
| [HCSR-167](#hcsr-167) | Medium | Fragment membership is quadratic and ambiguous |
| [HCSR-168](#hcsr-168) | Medium | Mixed inline and block runs overwrite previous line data |
| [HCSR-169](#hcsr-169) | Medium | RTL whitespace resolution repeatedly scans the same neighbors |
| [HCSR-170](#hcsr-170) | Medium | The direct text path skips visual ordering and disagrees on tabs |
| [HCSR-171](#hcsr-171) | Medium | Nested vertical alignment drops outer shifts |
| [HCSR-172](#hcsr-172) | Medium | Shape geometry silently discards authored parameters |
| [HCSR-173](#hcsr-173) | Medium | Collapsed child margins use the wrong percentage basis |
| [HCSR-174](#hcsr-174) | Medium | Localized layout repeatedly compares every boundary |
| [HCSR-175](#hcsr-175) | Medium | Scroller sorting walks entire subtrees just to determine order |
| [HCSR-176](#hcsr-176) | Medium | Nested inline ownership allocates increasingly long arrays |
| [HCSR-177](#hcsr-177) | Critical | Zero-height column children can throw during layout |
| [HCSR-178](#hcsr-178) | High | Nested tables contribute their rows to the outer table |
| [HCSR-179](#hcsr-179) | High | Table spans allocate cells outside the real row set |
| [HCSR-180](#hcsr-180) | High | Grid occupancy storage grows with area even for one item |
| [HCSR-181](#hcsr-181) | High | Nested grid sizing recursively repeats both width calculations |
| [HCSR-182](#hcsr-182) | High | Grid auto-placement ignores CSS order |
| [HCSR-183](#hcsr-183) | High | Sparse row placement backfills earlier holes |
| [HCSR-184](#hcsr-184) | High | Grid auto margins lose space to stretch |
| [HCSR-185](#hcsr-185) | High | Percentage grid gaps resolve against the wrong axis |
| [HCSR-186](#hcsr-186) | High | Vertical grids skip final baseline alignment |
| [HCSR-187](#hcsr-187) | High | Relative positioning contaminates grid baseline groups |
| [HCSR-188](#hcsr-188) | High | Grid measurement cache hits can read unrelated box geometry |
| [HCSR-189](#hcsr-189) | High | Explicitly constrained grid minima can grow from content |
| [HCSR-190](#hcsr-190) | Medium | Capped spanning tracks leave growth undistributed |
| [HCSR-191](#hcsr-191) | Medium | Grid coordinate lookup repeatedly sums prefixes |
| [HCSR-192](#hcsr-192) | Medium | Auto-fit and named track expansion perform quadratic searches |
| [HCSR-193](#hcsr-193) | Medium | Subgrid auto-fill consumes names reserved by a later repeat |
| [HCSR-194](#hcsr-194) | High | Table intrinsic sizing ignores outstanding row spans |
| [HCSR-195](#hcsr-195) | Medium | Table colspan sizing disagrees between passes |
| [HCSR-196](#hcsr-196) | Medium | Nested column hints are ignored during table sizing |
| [HCSR-197](#hcsr-197) | Medium | Table fitting can shrink tracks below explicit constraints |
| [HCSR-198](#hcsr-198) | Medium | An empty table can count its top caption twice |
| [HCSR-199](#hcsr-199) | Medium | Interior collapsed borders change outer table insets |
| [HCSR-200](#hcsr-200) | High | Overflow columns stop fragmenting later children |
| [HCSR-201](#hcsr-201) | High | Column traversal rejects breaks between text-free blocks |
| [HCSR-202](#hcsr-202) | Medium | Column balancing rebuilds invariant break data on every trial |
| [HCSR-203](#hcsr-203) | Medium | Column splitting and relocation scan all candidate lines and segments |
| [HCSR-204](#hcsr-204) | Medium | Restored column wrappers retain stale hit and clip bounds |
| [HCSR-205](#hcsr-205) | High | Preserved line breaks disappear from intrinsic text measurement |
| [HCSR-206](#hcsr-206) | Medium | Inline element boundaries introduce false minimum-width breaks |
| [HCSR-207](#hcsr-207) | Medium | Intrinsic sizing loses negative margins and post-ratio limits |
| [HCSR-208](#hcsr-208) | High | Nested scroll extents skip boxless wrappers and transformations |
| [HCSR-209](#hcsr-209) | Medium | Mixed-sign margin collapse loses the original extrema |
| [HCSR-210](#hcsr-210) | Medium | Bottom margin collapse incorrectly depends on the top edge |
| [HCSR-211](#hcsr-211) | Medium | Root overflow classification repeats ancestor walks |
| [HCSR-212](#hcsr-212) | Medium | Layout records diagnostic hash sets on every pass |
| [HCSR-213](#hcsr-213) | Medium | Length context construction repeatedly walks the tree |
| [HCSR-214](#hcsr-214) | Medium | Replay bookkeeping repeats recursive margin searches |
| [HCSR-215](#hcsr-215) | High | Painted inline links can have empty hit bounds |
| [HCSR-216](#hcsr-216) | High | Container styles can reflect the width before scrollbar reservation |
| [HCSR-217](#hcsr-217) | High | Visibility retries can invalidate settled overflow and anchoring |
| [HCSR-218](#hcsr-218) | High | Sticky positioning discards the 3D transform |
| [HCSR-219](#hcsr-219) | High | Sticky children can jump into view before reaching the threshold |
| [HCSR-220](#hcsr-220) | High | Positioning can undo the containing scroller’s offset |
| [HCSR-221](#hcsr-221) | High | One-axis insets are selected in world axes |
| [HCSR-222](#hcsr-222) | High | Sibling anchors can read provisional positions |
| [HCSR-223](#hcsr-223) | High | Wheel input can scroll a covered sibling |
| [HCSR-224](#hcsr-224) | High | One-shot listeners can recursively call themselves |
| [HCSR-225](#hcsr-225) | High | Mouse release outside a pressed control can still activate it |
| [HCSR-226](#hcsr-226) | High | Secondary buttons can edit range controls |
| [HCSR-227](#hcsr-227) | High | Zoomed relayout can discard a valid scroll offset |
| [HCSR-228](#hcsr-228) | Medium | Prior scrollbars can sustain unnecessary overflow |
| [HCSR-229](#hcsr-229) | Medium | Partial and full sticky updates use different zoom bases |
| [HCSR-230](#hcsr-230) | Medium | Scrollbar gutters count as usable space in several consumers |
| [HCSR-231](#hcsr-231) | Medium | Fixed overlays bypass anchor placement |
| [HCSR-232](#hcsr-232) | Medium | One global anchor entry loses eligible alternatives |
| [HCSR-233](#hcsr-233) | Medium | Anchor end edges subtract the opposite margins |
| [HCSR-234](#hcsr-234) | Medium | Anchor fallback arguments are discarded |
| [HCSR-235](#hcsr-235) | Medium | Snapping can reverse the remaining wheel delta |
| [HCSR-236](#hcsr-236) | Medium | Small wheel increments can never escape a mandatory snap point |
| [HCSR-237](#hcsr-237) | Medium | Overscroll containment cancels both axes |
| [HCSR-238](#hcsr-238) | Medium | Smooth reveal can overshoot nested targets |
| [HCSR-239](#hcsr-239) | Medium | Immediate reveal bypasses scroll notifications and snap resolution |
| [HCSR-240](#hcsr-240) | Medium | Nearest reveal overscrolls large targets |
| [HCSR-241](#hcsr-241) | Medium | Focused scroll containers are skipped by keyboard paging |
| [HCSR-242](#hcsr-242) | Medium | Keyboard and scrollbar movement can miss visibility refresh |
| [HCSR-243](#hcsr-243) | Medium | Hit testing ignores shaped clipping |
| [HCSR-244](#hcsr-244) | Medium | A visible descendant cannot override hidden ancestry for input |
| [HCSR-245](#hcsr-245) | Medium | Flex paint order ignores the order property |
| [HCSR-246](#hcsr-246) | Medium | Tab traversal includes hidden and negative-tabindex elements |
| [HCSR-247](#hcsr-247) | Medium | Scrollbar gestures can lose ownership and retain touch records |
| [HCSR-248](#hcsr-248) | Medium | Intrinsic memory marks unsampled dimensions as valid |
| [HCSR-249](#hcsr-249) | Medium | Singular scrollers retain stale snap points |
| [HCSR-250](#hcsr-250) | Performance | Viewport and anchoring paths repeat full transform propagation |
| [HCSR-251](#hcsr-251) | Performance | Smooth wheel fallback materializes the same tree twice |
| [HCSR-252](#hcsr-252) | Performance | Scroll animation ticks scan inactive objects |
| [HCSR-253](#hcsr-253) | Performance | Positioning partial updates still rebuild global dependencies |
| [HCSR-254](#hcsr-254) | Performance | Snap and anchor selection revisit nested subtrees |
| [HCSR-255](#hcsr-255) | Performance | Bounds helpers allocate arrays for four corners |
| [HCSR-256](#hcsr-256) | Performance | Pointer misses perform ancestry checks before geometry rejection |
| [HCSR-257](#hcsr-257) | Critical | Label activation can recurse until stack exhaustion |
| [HCSR-258](#hcsr-258) | High | Repeated property descriptors can abort compilation |
| [HCSR-259](#hcsr-259) | High | Large nth coefficients can throw or misclassify siblings |
| [HCSR-260](#hcsr-260) | High | Custom properties differing only in case collapse in the cascade |
| [HCSR-261](#hcsr-261) | High | Animated inheritance can erase unrelated descendant styles |
| [HCSR-262](#hcsr-262) | High | Paint-only recascade can clear scroll snap geometry |
| [HCSR-263](#hcsr-263) | High | Conditional registration bypasses the stylesheet parser |
| [HCSR-264](#hcsr-264) | High | Generated content is evaluated before variable substitution |
| [HCSR-265](#hcsr-265) | High | First-letter extraction can remove the wrong text |
| [HCSR-266](#hcsr-266) | High | Type changes leave live controls in their original mode |
| [HCSR-267](#hcsr-267) | High | Single and multiple selects initialize differently from incremental insertion |
| [HCSR-268](#hcsr-268) | High | Generated text can enter editable values and selection offsets |
| [HCSR-269](#hcsr-269) | High | Container thresholds use a fixed root font size |
| [HCSR-270](#hcsr-270) | High | Logical sizes override stronger physical declarations |
| [HCSR-271](#hcsr-271) | Medium | Identity individual transforms can lose stacking isolation |
| [HCSR-272](#hcsr-272) | Medium | Anchor fallback lists are recorded without a placement consumer |
| [HCSR-273](#hcsr-273) | Medium | Motion anchors ignore the configured reference box |
| [HCSR-274](#hcsr-274) | Medium | Root snap state is invisible to conditional styles |
| [HCSR-275](#hcsr-275) | Medium | A motion path can look like sticky displacement |
| [HCSR-276](#hcsr-276) | Medium | A style reset can invalidate the query it is applying |
| [HCSR-277](#hcsr-277) | Medium | Dynamic hyperlink behavior can disagree with link styling |
| [HCSR-278](#hcsr-278) | Medium | Option labels leak into submitted values |
| [HCSR-279](#hcsr-279) | Medium | Required checkbox validity depends on its submission value |
| [HCSR-280](#hcsr-280) | Medium | Fragment parsing rejects omitted end tags accepted on initial load |
| [HCSR-281](#hcsr-281) | Medium | Embedded style media conditions are lost on the legacy entry point |
| [HCSR-282](#hcsr-282) | Medium | Generated text can change whether an element matches empty |
| [HCSR-283](#hcsr-283) | Medium | Viewport dependency detection misses valid unit spellings |
| [HCSR-284](#hcsr-284) | Medium | Nested selector expansion can grow geometrically |
| [HCSR-285](#hcsr-285) | Medium | Geometry snapshots lose the location of point-sized boxes |
| [HCSR-286](#hcsr-286) | Performance | Sibling path construction is quadratic in geometry captures |
| [HCSR-287](#hcsr-287) | Performance | Bulk replacement repeatedly shifts the child list |
| [HCSR-288](#hcsr-288) | Performance | Select initialization repeatedly searches the selected list |
| [HCSR-289](#hcsr-289) | Performance | Form ownership walks ancestors of ordinary elements |
| [HCSR-290](#hcsr-290) | Performance | Initial layout state allocates dozens of components per text node |
| [HCSR-291](#hcsr-291) | Performance | Style metrics force an extra traversal even without detailed profiling |
| [HCSR-292](#hcsr-292) | Performance | Candidate gathering allocates and sorts before every cascade cache hit |
| [HCSR-293](#hcsr-293) | Performance | Animation resolution reparses property registrations per tick |
| [HCSR-294](#hcsr-294) | Performance | Resize scans and recompiles media conditions before checking reuse |
| [HCSR-295](#hcsr-295) | Performance | Container query checks test every rule against every element |
| [HCSR-296](#hcsr-296) | Performance | Structural restyles recreate unrelated generated objects |
| [HCSR-297](#hcsr-297) | Performance | Pseudo rule preparation repeats for each element and kind |
| [HCSR-298](#hcsr-298) | Performance | Structural selectors repeatedly rescan sibling prefixes |
| [HCSR-299](#hcsr-299) | Performance | Simple relational selectors traverse unrelated subtrees |
| [HCSR-300](#hcsr-300) | Performance | Motion path polylines allocate cubic sampling structures per line |
| [HCSR-301](#hcsr-301) | High | Standalone rotateZ is discarded |
| [HCSR-302](#hcsr-302) | High | Two-value overflow can disable both scrolling and clipping |
| [HCSR-303](#hcsr-303) | High | Inherited animation can remove a live scroller |
| [HCSR-304](#hcsr-304) | High | Variable substitution can publish invalid winning declarations |
| [HCSR-305](#hcsr-305) | High | Overlapping variable cycles can resolve through a fallback |
| [HCSR-306](#hcsr-306) | High | Registered custom properties bypass typed computation |
| [HCSR-307](#hcsr-307) | High | Registered defaults arrive too late for dependent variables |
| [HCSR-308](#hcsr-308) | High | Percentage line height is recomputed at each descendant |
| [HCSR-309](#hcsr-309) | High | Zero text sizes are clamped to visible metrics |
| [HCSR-310](#hcsr-310) | High | Physical border keywords are overwritten by generic lengths |
| [HCSR-311](#hcsr-311) | High | Selector list splitting breaks quoted commas and escapes |
| [HCSR-312](#hcsr-312) | High | Flex and gap shorthands bypass normal cascade order |
| [HCSR-313](#hcsr-313) | High | Logical inset precedence looks up nonexistent physical keys |
| [HCSR-314](#hcsr-314) | Medium | Element direction can disagree with its logical edges |
| [HCSR-315](#hcsr-315) | Medium | Both overflow axes are treated independently even when one must scroll |
| [HCSR-316](#hcsr-316) | Medium | Font-relative units can collapse to one pixel or zero spacing |
| [HCSR-317](#hcsr-317) | Medium | Logical viewport units are hardwired to physical axes |
| [HCSR-318](#hcsr-318) | Medium | Functional fit-content sizing is accepted then reduced to auto |
| [HCSR-319](#hcsr-319) | Medium | Relative font weight can move in the wrong direction |
| [HCSR-320](#hcsr-320) | Medium | Individual transforms silently drop depth and axis information |
| [HCSR-321](#hcsr-321) | Medium | Percentage scales do not reach transform matrices |
| [HCSR-322](#hcsr-322) | Medium | Center followed by a horizontal keyword misplaces transform origins |
| [HCSR-323](#hcsr-323) | Medium | Pure 3D transforms can fail to isolate stacking |
| [HCSR-324](#hcsr-324) | Medium | Valid and invalid transforms are combined piecemeal |
| [HCSR-325](#hcsr-325) | Medium | Grid area parsing accepts holes and invents cells |
| [HCSR-326](#hcsr-326) | Medium | Grid area shorthand requires an unnecessary slash |
| [HCSR-327](#hcsr-327) | Medium | Font shorthand leaves unrelated OpenType settings active |
| [HCSR-328](#hcsr-328) | Medium | Multiple anchor names collapse to an empty string |
| [HCSR-329](#hcsr-329) | Medium | Selector support queries can advertise discarded pseudo-elements |
| [HCSR-330](#hcsr-330) | Medium | Attribute matching loses HTML value case rules |
| [HCSR-331](#hcsr-331) | Medium | Nonbreaking spaces split class and attribute tokens |
| [HCSR-332](#hcsr-332) | Medium | Control selector state disagrees with editable and disabled markup |
| [HCSR-333](#hcsr-333) | Medium | Forced palettes can leave an authored currentColor background |
| [HCSR-334](#hcsr-334) | Medium | Background shorthand accepts conflicting layers |
| [HCSR-335](#hcsr-335) | Medium | Length parsing limits miss recursion outside primary expressions |
| [HCSR-336](#hcsr-336) | Medium | CSS lengths can retain nonfinite arithmetic results |
| [HCSR-337](#hcsr-337) | Performance | Computed style misses repeatedly walk to the root |
| [HCSR-338](#hcsr-338) | Performance | Incremental and generated roots lose shared computation scratch |
| [HCSR-339](#hcsr-339) | Performance | Registered properties force repeated custom map copying |
| [HCSR-340](#hcsr-340) | Performance | Deferred shorthands expand once per winning longhand |
| [HCSR-341](#hcsr-341) | Performance | Grid templates repeat parsing and rescan every cell per area |
| [HCSR-342](#hcsr-342) | Performance | Disabled fieldsets repeatedly traverse the first legend |
| [HCSR-343](#hcsr-343) | Performance | Rule validation repeatedly splits the same CSS sequence |
| [HCSR-344](#hcsr-344) | Performance | Transform preparation builds two operation lists for affine styles |
| [HCSR-345](#hcsr-345) | Performance | Custom property dependency traversal repeatedly searches the active chain |
| [HCSR-346](#hcsr-346) | High | Mid-field insertion can erase the untouched suffix |
| [HCSR-347](#hcsr-347) | High | Composition updates can overwrite text before the composition |
| [HCSR-348](#hcsr-348) | High | Managed clipboard shortcuts can copy the raw password |
| [HCSR-349](#hcsr-349) | High | Editing one styled span moves the whole editable value into the first span |
| [HCSR-350](#hcsr-350) | High | A finished transition can keep overriding a running animation |
| [HCSR-351](#hcsr-351) | High | A delayed zero-duration transition shows its destination immediately |
| [HCSR-352](#hcsr-352) | High | Zero-duration animations lose their fill styles |
| [HCSR-353](#hcsr-353) | High | Alternate scroll animations jump at internal iteration boundaries |
| [HCSR-354](#hcsr-354) | High | Unregistered custom properties tween as ordinary numbers or lengths |
| [HCSR-355](#hcsr-355) | High | Color mixing drops the channels when both alphas are missing |
| [HCSR-356](#hcsr-356) | High | Matrix transforms can collapse midway through a rotation |
| [HCSR-357](#hcsr-357) | High | A CSS comment can introduce a descendant combinator |
| [HCSR-358](#hcsr-358) | Medium | Inline parsing can lose the final declaration before an unfinished comment |
| [HCSR-359](#hcsr-359) | Medium | A stray closing delimiter can hide all subsequent CSS rules |
| [HCSR-360](#hcsr-360) | Medium | Invalid layer blocks can apply at their parent’s priority |
| [HCSR-361](#hcsr-361) | Medium | Quoted imports without a space bypass preparation |
| [HCSR-362](#hcsr-362) | Medium | Godot stylesheet rebasing normalizes query text as path segments |
| [HCSR-363](#hcsr-363) | Medium | Overflowing numeric literals enter the typed CSS tree |
| [HCSR-364](#hcsr-364) | Medium | Logical scroll-state directions are rejected before evaluation |
| [HCSR-365](#hcsr-365) | Medium | Boolean orientation container queries behave as landscape tests |
| [HCSR-366](#hcsr-366) | Medium | Contradictory range syntax is accepted in media and container conditions |
| [HCSR-367](#hcsr-367) | Medium | Media bounds at exact aspect ratios can miss |
| [HCSR-368](#hcsr-368) | Medium | Negative media length thresholds are discarded |
| [HCSR-369](#hcsr-369) | Medium | A single viewport segment can suppress the env fallback |
| [HCSR-370](#hcsr-370) | Medium | Piecewise linear timing functions run at constant speed |
| [HCSR-371](#hcsr-371) | Medium | Easing overshoot is clipped for transforms and lengths |
| [HCSR-372](#hcsr-372) | Medium | Default visibility transitions are suppressed |
| [HCSR-373](#hcsr-373) | Medium | Changing animation list order restarts unchanged effects |
| [HCSR-374](#hcsr-374) | Medium | Animation shorthand leaves previous timeline and range bindings active |
| [HCSR-375](#hcsr-375) | Medium | Keyframe parsing can replace a valid endpoint with an invalid one |
| [HCSR-376](#hcsr-376) | Medium | Transition matching misses shorthand longhands and can repeat a property |
| [HCSR-377](#hcsr-377) | Medium | Reversing a transition restarts its full duration |
| [HCSR-378](#hcsr-378) | Medium | Additive keyframes double count implicit base values |
| [HCSR-379](#hcsr-379) | Medium | Different length expression shapes force a discrete switch |
| [HCSR-380](#hcsr-380) | Medium | An image-set MIME spelling can discard a supported image |
| [HCSR-381](#hcsr-381) | Medium | Synthetic oblique angles collapse to a fixed slant or upright |
| [HCSR-382](#hcsr-382) | Medium | An edit can leave the caret inside a new grapheme |
| [HCSR-383](#hcsr-383) | Medium | Undo can modify a read-only editor |
| [HCSR-384](#hcsr-384) | Medium | Multiline Home and End jump to document boundaries |
| [HCSR-385](#hcsr-385) | Medium | Accessible labels use the wrong precedence and drop hidden reference text |
| [HCSR-386](#hcsr-386) | Medium | Combining marks split words during automatic hyphenation |
| [HCSR-387](#hcsr-387) | Performance | Animation advancement scans the scene and unrelated keyframes |
| [HCSR-388](#hcsr-388) | Performance | Named timeline lookup repeatedly scans expanded scopes |
| [HCSR-389](#hcsr-389) | Performance | Editable controls repeatedly rebuild the same Unicode map |
| [HCSR-390](#hcsr-390) | Performance | Editable text lookup repeatedly traverses the document |
| [HCSR-391](#hcsr-391) | Performance | Inherited semantic updates enumerate descendants repeatedly |
| [HCSR-392](#hcsr-392) | Performance | Shared shape images can rebuild identical alpha contours per float |
| [HCSR-393](#hcsr-393) | Performance | Nested imports have a depth cap but no aggregate expansion bound |
| [HCSR-394](#hcsr-394) | Performance | Comment-free stylesheets are copied during rule parsing |
| [HCSR-395](#hcsr-395) | High | A valid CSS clamp can throw during transform evaluation |
| [HCSR-396](#hcsr-396) | High | Disabled popup rows can pass input to controls behind them |
| [HCSR-397](#hcsr-397) | High | Direct popup painting gives no feedback for keyboard highlighting |
| [HCSR-398](#hcsr-398) | High | A short viewport leaves popup rows unreachable |
| [HCSR-399](#hcsr-399) | High | Adjacent wheel events can move the wrong scroller |
| [HCSR-400](#hcsr-400) | High | Queue overflow can discard releases or committed text |
| [HCSR-401](#hcsr-401) | High | Unquoted resource paths can prevent the entire document from compiling |
| [HCSR-402](#hcsr-402) | High | Textarea and title text can become real scene elements |
| [HCSR-403](#hcsr-403) | High | Valid attribute names can abort scene construction |
| [HCSR-404](#hcsr-404) | High | Container and font metric units silently become zero in transforms |
| [HCSR-405](#hcsr-405) | High | Cross-scene attachment can break the canonical object index |
| [HCSR-406](#hcsr-406) | Medium | Escape leaves a cancelled selection as the next keyboard starting point |
| [HCSR-407](#hcsr-407) | Medium | Removing the last option leaves stale popup geometry |
| [HCSR-408](#hcsr-408) | Medium | Popup hit rectangles include clipped option pixels |
| [HCSR-409](#hcsr-409) | Medium | Disabled option groups do not disable their rows |
| [HCSR-410](#hcsr-410) | Medium | Multiple-select reset and activation collapse all selections to one |
| [HCSR-411](#hcsr-411) | Medium | Validation can disagree with styling and block optional fields |
| [HCSR-412](#hcsr-412) | Medium | Unnamed radios share validity despite independent checkedness |
| [HCSR-413](#hcsr-413) | Medium | Labels can focus disabled controls |
| [HCSR-414](#hcsr-414) | Medium | A secondary summary can toggle its ancestor details |
| [HCSR-415](#hcsr-415) | Medium | Reset can leave the document selection out of sync |
| [HCSR-416](#hcsr-416) | Medium | Range resets can show a different value from the live control |
| [HCSR-417](#hcsr-417) | Medium | Vertical sliders still paint and respond horizontally |
| [HCSR-418](#hcsr-418) | Medium | Slider percentage heights resolve against width |
| [HCSR-419](#hcsr-419) | Medium | Image submit inputs bypass image loading and activation |
| [HCSR-420](#hcsr-420) | Medium | Enter can submit a form through the wrong default action |
| [HCSR-421](#hcsr-421) | Medium | A form intent can lose the activated submitter and selected values |
| [HCSR-422](#hcsr-422) | Medium | Leading line feeds alter preformatted text and textarea values |
| [HCSR-423](#hcsr-423) | Medium | Raw text terminates on an end-tag prefix |
| [HCSR-424](#hcsr-424) | Medium | HTML character reference decoding uses a smaller legacy vocabulary |
| [HCSR-425](#hcsr-425) | Medium | Omitted-tag repair can change unrelated balanced subtrees |
| [HCSR-426](#hcsr-426) | Medium | Subpixel perspective distances can produce excessive projection |
| [HCSR-427](#hcsr-427) | Medium | Tiny nonzero rotation axes are discarded |
| [HCSR-428](#hcsr-428) | Medium | Projected popup corners behind the viewer enter the screen bounds |
| [HCSR-429](#hcsr-429) | Medium | One valid filter function can erase an entire effect chain |
| [HCSR-430](#hcsr-430) | Medium | Column rules consume unresolved length magnitudes |
| [HCSR-431](#hcsr-431) | High | Dashed column rules can fail to advance at float precision |
| [HCSR-432](#hcsr-432) | Medium | Quoted list markers can be interpreted as counter style names |
| [HCSR-433](#hcsr-433) | Medium | Extending an algorithmic counter style can discard the custom style |
| [HCSR-434](#hcsr-434) | Performance | Every pointer hit checks the entire tree for open popups |
| [HCSR-435](#hcsr-435) | Performance | An open popup rebuilds every option list for small input changes |
| [HCSR-436](#hcsr-436) | Performance | Element ID references can turn semantic updates quadratic |
| [HCSR-437](#hcsr-437) | Performance | Required radio checks rescan the document per group member |
| [HCSR-438](#hcsr-438) | Performance | Text history is bounded by edit count alone |
| [HCSR-439](#hcsr-439) | Performance | Counter style extension chains can take cubic compilation work |
| [HCSR-440](#hcsr-440) | Performance | Mixed image and text counters repeatedly copy growing strings |
| [HCSR-441](#hcsr-441) | Performance | Built-in counter symbols are reconstructed per marker |
| [HCSR-442](#hcsr-442) | Performance | Fieldset legend clipping allocates for individual triangles and clip planes |
| [HCSR-443](#hcsr-443) | Performance | Deep tree construction repeatedly walks the ancestor chain |
| [HCSR-444](#hcsr-444) | High, conditional | Switching popups can leave the next appearance edit pointing past its range |
| [HCSR-445](#hcsr-445) | High | Queued radio reads can lose a surviving moved control |
| [HCSR-446](#hcsr-446) | High, managed viewer | Separate stylesheet directories can share the wrong font |
| [HCSR-447](#hcsr-447) | High, managed viewer | Failed atlas preparation can invalidate the last successful packet |
| [HCSR-448](#hcsr-448) | Medium | Queued form lookup can choose the wrong radio owner |
| [HCSR-449](#hcsr-449) | Medium | Vertical orientation can split an emoji from its variation selector |
| [HCSR-450](#hcsr-450) | Medium | Kana transforms silently leave text unchanged |
| [HCSR-451](#hcsr-451) | Medium | Capitalization restarts inside words at inline boundaries |
| [HCSR-452](#hcsr-452) | Medium | Native and managed language-sensitive casing can disagree |
| [HCSR-453](#hcsr-453) | Medium | Property normalization strips characters from decoded custom names |
| [HCSR-454](#hcsr-454) | Medium, managed viewer | Font fallback can split combining and emoji sequences |
| [HCSR-455](#hcsr-455) | Medium, managed viewer | Font family lists lose quoted commas and generic fallback mappings |
| [HCSR-456](#hcsr-456) | Medium, managed viewer | Vertical size adjustment can magnify a fallback glyph excessively |
| [HCSR-457](#hcsr-457) | Medium, managed viewer | Binary data URLs can be corrupted by text conversion |
| [HCSR-458](#hcsr-458) | Medium, managed viewer | Relative resource URLs can include the query in the filename |
| [HCSR-459](#hcsr-459) | Medium, managed viewer | Temporary image errors can outlive the failed request |
| [HCSR-460](#hcsr-460) | Medium, validation | CPU comparisons skip backdrop effects |
| [HCSR-461](#hcsr-461) | Medium, validation | Local GPU geometry can be mistaken for screen geometry |
| [HCSR-462](#hcsr-462) | Medium, validation | The CPU bitmap cache returns a disposable object it still owns |
| [HCSR-463](#hcsr-463) | Medium, validation | A failing group filter can leave a bitmap locked |
| [HCSR-464](#hcsr-464) | Performance | Intrinsic size inspection broadens future layout work |
| [HCSR-465](#hcsr-465) | Performance | Equivalent math expressions can defeat pooled box styles |
| [HCSR-466](#hcsr-466) | Performance | Each pending radio read reconstructs the group simulation |
| [HCSR-467](#hcsr-467) | Performance, managed viewer | Atlas upgrades can rasterize obsolete sizes and rebuild every draw |
| [HCSR-468](#hcsr-468) | Performance, managed viewer | Multiple image levels can decode the same source repeatedly in one frame |
| [HCSR-469](#hcsr-469) | Performance, managed viewer | Metadata discovery retains full rasters for unpainted images |
| [HCSR-470](#hcsr-470) | Performance, managed viewer | Unsupported characters repeat the entire fallback search |
| [HCSR-471](#hcsr-471) | Performance, managed viewer | Shaping repeats metric probes and allocates per span |
| [HCSR-472](#hcsr-472) | Performance, managed viewer | Animated font settings can retain variation instances until disposal |
| [HCSR-473](#hcsr-473) | Performance, validation | Small groups pay for viewport-sized filter passes |
| [HCSR-474](#hcsr-474) | Diagnostics | A packetless step can prematurely finish transition profiling |
| [HCSR-475](#hcsr-475) | Diagnostics | The census misses retained contiguous surface copies |
| [HCSR-476](#hcsr-476) | Diagnostics | Computed map totals omit separate animation state |
| [HCSR-477](#hcsr-477) | Diagnostics | Allocation sampling adds work even on excluded events |
| [HCSR-478](#hcsr-478) | High, native presenters | A nested shadow can overwrite a pending backdrop |
| [HCSR-479](#hcsr-479) | High, native presenters | Foreground filter lengths ignore the element transform |
| [HCSR-480](#hcsr-480) | High, managed viewer | Windows can paint before queued input and resize are applied |
| [HCSR-481](#hcsr-481) | High, managed viewer | Cut and paste can throw with no focused editor |
| [HCSR-482](#hcsr-482) | High, managed viewer | Clipboard and undo shortcuts can overtake earlier input |
| [HCSR-483](#hcsr-483) | High, managed viewer | Space is consumed without inserting text |
| [HCSR-484](#hcsr-484) | High, managed viewer | A rejected hierarchy can leave cached native data from a different packet |
| [HCSR-485](#hcsr-485) | Medium, managed viewer | A failed atlas switch can leave the wrong pixels marked resident |
| [HCSR-486](#hcsr-486) | Medium, conditional | Shared atlas dirty regions are consumed by the first presenter |
| [HCSR-487](#hcsr-487) | Medium, conditional | Native row reuse compares only the first mask plane |
| [HCSR-488](#hcsr-488) | Medium, managed viewer | Capture and focus loss can leave interaction state active |
| [HCSR-489](#hcsr-489) | Medium, managed viewer | Cursor selection uses the previous hover state |
| [HCSR-490](#hcsr-490) | Medium, managed viewer | Character input splits supplementary characters into separate edits |
| [HCSR-491](#hcsr-491) | Medium, managed viewer | Viewport presets size the whole client including menu and status bars |
| [HCSR-492](#hcsr-492) | Medium, managed viewer | Stylesheet discovery can apply inactive or commented styles |
| [HCSR-493](#hcsr-493) | Medium, managed viewer | Font discovery ignores CSS rule context and source fallback |
| [HCSR-494](#hcsr-494) | Medium, managed viewer | An empty font family can abort document loading |
| [HCSR-495](#hcsr-495) | Medium, managed viewer | Equal-style author faces cannot select by Unicode coverage |
| [HCSR-496](#hcsr-496) | Medium, managed viewer | Registry name heuristics can erase a real family name |
| [HCSR-497](#hcsr-497) | Medium, managed viewer | DirectWrite fallback scale is discarded |
| [HCSR-498](#hcsr-498) | Medium, managed viewer | Regional fallback can select simplified glyphs for traditional Chinese |
| [HCSR-499](#hcsr-499) | Performance, CPU viewer | CPU-only atlas use accumulates upload history |
| [HCSR-500](#hcsr-500) | Performance, native presenters | Small atlas growth can copy all resident pages into every frame slot |
| [HCSR-501](#hcsr-501) | Performance, native presenters | Pending atlas copies can repeat identical regions |
| [HCSR-502](#hcsr-502) | Performance, managed viewer | Sparse appearance updates still scan the entire draw table repeatedly |
| [HCSR-503](#hcsr-503) | Performance, native presenters | Compact surfaces still expand six corners for validation |
| [HCSR-504](#hcsr-504) | Performance, managed viewer | Static documents are continuously resubmitted |
| [HCSR-505](#hcsr-505) | Performance, managed viewer | Font lookup repeatedly probes the filesystem |
| [HCSR-506](#hcsr-506) | Performance, managed viewer | Font collections are read repeatedly before deduplication |
| [HCSR-507](#hcsr-507) | Diagnostics | The native marshalling benchmark measures a different placement path |
| [HCSR-508](#hcsr-508) | Diagnostics | Cursor percentiles combine input frames with nine quiet hover frames |
| [HCSR-509](#hcsr-509) | Diagnostics | The viewer frame display excludes most input and layout work |
| [HCSR-510](#hcsr-510) | Diagnostics | The compositing probe misses secondary mask images |
| [HCSR-511](#hcsr-511) | Validation | GPU text recovery checks draw counts without checking displayed pixels |
| [HCSR-512](#hcsr-512) | Validation | Scale tests can pass when raster demand remains too low |
| [HCSR-513](#hcsr-513) | High, shared GPU shaders | Perspective projection flattens texture interpolation |
| [HCSR-514](#hcsr-514) | High, shared GPU shaders | Geometry crossing the eye plane can flip into view |
| [HCSR-515](#hcsr-515) | High, native presenters | Failed recording can make an unsubmitted hierarchy look current |
| [HCSR-516](#hcsr-516) | High, D3D12 | Present failure bypasses the fence protecting submitted work |
| [HCSR-517](#hcsr-517) | High, Vulkan | Resuming an attachment can miss its previous color writes |
| [HCSR-518](#hcsr-518) | High, Vulkan | Presentation semaphore reuse follows the frame slot instead of the acquired image |
| [HCSR-519](#hcsr-519) | High, both swapchain paths | Concurrent resize can invalidate an acquired target before recording |
| [HCSR-520](#hcsr-520) | High, Vulkan | First use of an attached swapchain assumes every image was presented |
| [HCSR-521](#hcsr-521) | High, Vulkan | Swapchain recreation can retain pipelines for the old format |
| [HCSR-522](#hcsr-522) | High, Vulkan | Failed blend allocation can be reused as a valid target |
| [HCSR-523](#hcsr-523) | Medium, native presenters | Resize failure can leave presentation unusable |
| [HCSR-524](#hcsr-524) | Medium, Vulkan viewer | A normal out-of-date result can terminate painting |
| [HCSR-525](#hcsr-525) | Medium, shared shaders | Fractional shadow offsets and angled blur taps snap to whole pixels |
| [HCSR-526](#hcsr-526) | Medium, shared shaders | Clipping uses an absolute determinant threshold across scales |
| [HCSR-527](#hcsr-527) | Medium, Vulkan | Large atlases can exceed the storage buffer descriptor range |
| [HCSR-528](#hcsr-528) | Medium, native presenters | Coverage dispatch width can exceed device limits |
| [HCSR-529](#hcsr-529) | Medium, Vulkan engine adapter | Preserving the current frame can require undeclared transfer-source usage |
| [HCSR-530](#hcsr-530) | Medium, native presenters | Allocation exceptions can escape the renderer result API |
| [HCSR-531](#hcsr-531) | Performance, native presenters | Group memory follows peak depth across all frame slots |
| [HCSR-532](#hcsr-532) | Performance, Vulkan | GPU-only intermediate buffers use mapped host memory |
| [HCSR-533](#hcsr-533) | Performance, Vulkan | Unchanged frame slots rewrite scene descriptors |
| [HCSR-534](#hcsr-534) | Performance, native presenters | First use of group effects creates pipelines during recording |
| [HCSR-535](#hcsr-535) | Performance, shared shaders | Blur recalculates the entire Gaussian kernel for every pixel |
| [HCSR-536](#hcsr-536) | Performance, coverage | Appending derived regions repeatedly shifts the coverage order |
| [HCSR-537](#hcsr-537) | Performance, Godot | Every snapshot candidate repeats the same overlap proof |
| [HCSR-538](#hcsr-538) | Performance, Godot OpenGL | Every coverage level copies the whole group table |
| [HCSR-539](#hcsr-539) | Performance, shared shaders | Axis-aligned area sampling can fetch zero-weight neighbors |
| [HCSR-540](#hcsr-540) | Diagnostics, native presenters | Frame upload totals exclude atlas traffic |
| [HCSR-541](#hcsr-541) | High, CPU frame receiver | Frame byte counts overflow before allocation |
| [HCSR-542](#hcsr-542) | High, native font codec | Invalid table spans can reach decoration metrics |
| [HCSR-543](#hcsr-543) | High, font lifetime | Reopening the same font can lose a live variation |
| [HCSR-544](#hcsr-544) | High, font accuracy | Resetting the last axis can keep the old variation |
| [HCSR-545](#hcsr-545) | High, Godot 3D | A 3D surface has no driver for follow-up frames |
| [HCSR-546](#hcsr-546) | High, Godot validation | Ordinary text can suppress the whole document |
| [HCSR-547](#hcsr-547) | High, Godot text | Authored fonts jump ahead of earlier system families |
| [HCSR-548](#hcsr-548) | High, diagnostics | Input to visible stops at recording and sums unrelated views |
| [HCSR-549](#hcsr-549) | Medium-high, Godot text | Document reload retains old font configurations |
| [HCSR-550](#hcsr-550) | Medium-high, Godot text | Font resolution serializes file access and rebuilds long keys on hits |
| [HCSR-551](#hcsr-551) | Medium-high, font cost | New metric RIDs repeatedly process the entire font |
| [HCSR-552](#hcsr-552) | Medium, Godot text | A filename can decide whether a face is italic |
| [HCSR-553](#hcsr-553) | Medium, native text | Raster failures look like successful blank glyphs |
| [HCSR-554](#hcsr-554) | Medium, native text | Cold monochrome glyphs pay for color lookup every time |
| [HCSR-555](#hcsr-555) | Medium, native text | Shaping exceptions leak native resources |
| [HCSR-556](#hcsr-556) | Medium, SVG | Raster buckets miss both very small and very large assets |
| [HCSR-557](#hcsr-557) | Medium, SVG | Mask wrapper changes the source selector context |
| [HCSR-558](#hcsr-558) | Medium, Metal | Changing effect depth repeatedly reallocates full-view storage |
| [HCSR-559](#hcsr-559) | Medium, Metal | A clear still asks for the previous target contents |
| [HCSR-560](#hcsr-560) | Medium, Metal | Each presenter compiles the same shader library |
| [HCSR-561](#hcsr-561) | Medium, CPU | Raw frames copy and allocate even when already tightly packed |
| [HCSR-562](#hcsr-562) | Medium, Godot properties | A partial background alpha can be lost when properties are replayed |
| [HCSR-563](#hcsr-563) | Low, Godot properties | Metal is absent from two backend pickers |
| [HCSR-564](#hcsr-564) | Low, raw fallback | Placeholder color is stored but ignored |
| [HCSR-565](#hcsr-565) | Low, editor only | Nested-rule lookahead can miscolor CSS and repeatedly scan long lines |
| [HCSR-566](#hcsr-566) | High, regression coverage | A failed interaction capture can reuse an old trace |
| [HCSR-567](#hcsr-567) | Medium-high, regression coverage | Hidden elements and case-only text changes can escape enforcement |
| [HCSR-568](#hcsr-568) | Medium-high, regression coverage | Resize checks miss transient stale frames |
| [HCSR-569](#hcsr-569) | Medium-high, regression coverage | A frozen transformed blur can satisfy reuse checks |
| [HCSR-570](#hcsr-570) | Medium, regression coverage | The seam test passes a blank image |
| [HCSR-571](#hcsr-571) | Medium, benchmarks | The cursor summary accepts malformed click sequences |
| [HCSR-572](#hcsr-572) | Medium, benchmarks | An interrupted run can compare stale normalized screenshots |
| [HCSR-573](#hcsr-573) | Medium, diagnostics | Unavailable counters are shown as zero work |
| [HCSR-574](#hcsr-574) | Medium, shared GPU shaders | A shifted shadow cuts off at the viewport edge |
| [HCSR-575](#hcsr-575) | Medium, validation | The translated mask test also passes without translation |
| [HCSR-576](#hcsr-576) | Medium, validation | Unwritten coverage can look like a correct empty group |
| [HCSR-577](#hcsr-577) | Medium, validation | A vertical shadow displacement can be ignored without failing the fixture |

---

<a id="part-1"></a>

[Finding index](#finding-index) · [Coverage](HCSR_REVIEW_PROGRESS.md)

# HCSR exhaustive code review — Part 1
## Raster resources, image decoding integration, glyph caching and atlas management

**Verdict — The shared atlas architecture is good, but I found several correctness and resource-lifetime defects that I would fix before pursuing further performance optimizations.** The most concerning are a shared glyph allocation leak, stale image metadata, inaccurate image reduction and unnecessary GPU texture allocation.

I will conduct this review sequentially, as requested, including the underlying HCSR repository, its native dependencies and the Godot integration. I will keep a cumulative coverage record so that no files or lines are deliberately skipped.

I am reviewing the following fixed revisions so that changes made by Opus during the review do not invalidate the coverage accounting.

| Repository | Revision |
|---|---|
| Godot | `605edc73599da4b38b08f1baa020bdfa84e04194` |
| HCSR | `cb8b96f8b4c72fe166723214105b634e2cf18172` |

The previous review concerned an earlier revision. Opus has subsequently committed several corrections, including the SVG decoded-image cleanup, pointer cancellation and form-control changes.

This installment is a read-only source review. No files were modified, no builds were started, and no editor or application was launched.

---

# 1. Complete review inventory

I enumerated the tracked files in both repositories and counted their text lines, including comments and blank lines.

| Area | Text files | Lines |
|---|---:|---:|
| Godot HTML/CSS integration | 245 | 31,289 |
| HCSR scene, layout and painting | 165 | 43,646 |
| HCSR native scene interface | 12 | 3,106 |
| HCSR interactive renderer | 88 | 14,854 |
| HCSR managed rendering projects | 3 | 83 |
| Native renderer implementations | 63 | 15,181 |
| Native public interfaces | 30 | 7,330 |
| Native codecs | 6 | 2,510 |
| Native scene integration and tests | 7 | 2,134 |
| Native third-party dependencies | 617 | 259,069 |
| Examples and fixtures | 295 | 34,205 |
| Documentation | 188 | 49,955 |
| Tools | 115 | 10,651 |
| Remaining project and configuration files | 8 | 706 |
| **Total** | **1,842** | **474,719** |

There are also 27 binary files, which require separate consideration because they do not have reviewable source lines.

Of the total, **215,650 lines are outside the vendored third-party dependencies**.

I will distinguish production code, testing code, generated code, documentation and third-party implementation findings throughout the review.

---

# 2. Coverage of this installment

I read every line of the following files, including comments, error handling, diagnostic paths and test code.

| File | Lines | Coverage |
|---|---:|---|
| [hcsr_newest_raster_resources.h](modules/html_css/backend/hcsr_newest_raster_resources.h) | 1–163 | Complete |
| [hcsr_newest_raster_resources.cpp](modules/html_css/backend/hcsr_newest_raster_resources.cpp) | 1–575 | Complete |
| [hcsr_newest_atlas_pool.cpp](modules/html_css/backend/hcsr_newest_atlas_pool.cpp) | 1–195 | Complete |
| [hcsr_newest_atlas_debug.cpp](modules/html_css/backend/hcsr_newest_atlas_debug.cpp) | 1–199 | Complete |
| [RasterAtlas.cs](thirdparty/hcsr_newest/src/Renderer.Scene/RasterAtlas.cs) | 1–207 | Complete |
| [Exports.RasterAtlas.cs](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.RasterAtlas.cs) | 1–93 | Complete |
| [hcsr_atlas.h](thirdparty/hcsr_newest/native/include/hcsr_atlas.h) | 1–41 | Complete |
| [hcsr_atlas_asset_lifetime_smoke.gd](modules/html_css/tests/hcsr_atlas_asset_lifetime_smoke.gd) | 1–79 | Complete |
| [hcsr_newest_text_atlas_smoke.gd](modules/html_css/tests/hcsr_newest_text_atlas_smoke.gd) | 1–100 | Complete |
| [hcsr_newest_image_atlas_smoke.gd](modules/html_css/tests/hcsr_newest_image_atlas_smoke.gd) | 1–143 | Complete |
| **Total** | **1,795** | **10 files** |

I additionally inspected relevant portions of the scene renderer, backend, asset provider and codec implementation to verify how these files are used. Those files will receive their own complete reviews and are excluded from the completed count here.

---

# 3. Findings summary

I am assigning permanent identifiers to findings so that Opus can address them individually and future reviews can refer to them.

| ID | Severity | Finding | Classification |
|---|---|---|---|
| HCSR-001 | 🔴 High | Duplicate queued glyph upgrades can leak shared atlas allocations | Resource lifetime |
| HCSR-002 | 🔴 High | Image metadata survives indefinitely and can become stale | Rendering and memory |
| HCSR-003 | 🔴 High | Odd-sized image reductions produce inaccurate pixel weighting | Rendering accuracy |
| HCSR-004 | 🟠 Medium-high | OpenGL can recreate and repopulate the entire atlas during resizing | Performance |
| HCSR-005 | 🟠 Medium-high | Per-region temporary GPU textures during uploads | Performance |
| HCSR-006 | 🟠 Medium-high | Repeated pixel format conversions and allocations | Performance |
| HCSR-007 | 🟠 Medium | Large images are fully decoded to obtain metadata | Performance and memory |
| HCSR-008 | 🟠 Medium | Glyph fallback can bypass the intended quality threshold | Rendering accuracy |
| HCSR-009 | 🟠 Medium | Glyph upgrade scheduling can starve older requests | Rendering consistency |
| HCSR-010 | 🟠 Medium | Atlas cleanup repeatedly scans complete resource collections | Performance |
| HCSR-011 | 🟠 Medium | Atlas allocator can become fragmented and expensive | Performance |
| HCSR-012 | 🟠 Medium | Image metadata mutex includes expensive decoding and file operations | Frame latency |
| HCSR-013 | 🟡 Low-medium | SVG filter detection requires repeated XML parsing | Performance |
| HCSR-014 | 🟡 Low-medium | Diagnostic atlas dumping distorts performance measurements | Diagnostics |
| HCSR-015 | 🟡 Low-medium | Existing atlas tests permit several frames before checking results | Testing |

I distinguish verified implementation problems from possible runtime consequences below. I have not measured the performance impact of these findings.

---

# 4. Rendering and resource-lifetime defects

<a id="hcsr-001"></a>

## HCSR-001 — Duplicate glyph upgrades can leak shared atlas allocations

**Severity — High**

**Files**

- [hcsr_newest_raster_resources.cpp, lines 398–470](modules/html_css/backend/hcsr_newest_raster_resources.cpp#L398)
- [hcsr_newest_raster_resources.cpp, lines 501–507](modules/html_css/backend/hcsr_newest_raster_resources.cpp#L501)
- [hcsr_newest_atlas_pool.cpp, lines 75–82](modules/html_css/backend/hcsr_newest_atlas_pool.cpp#L75)

This is the most interesting defect I found in this installment.

### How the system works

When a glyph is requested at a new resolution, the renderer either:

- Uses an existing exact glyph.
- Uses an acceptable temporary glyph and queues the upgrade.
- Immediately rasterizes a new glyph.

This is ordinarily sensible.

However, a previously queued glyph can be rasterized immediately by a later request before the queue is processed.

The pending request remains in the queue.

### Concrete reproduction sequence

Consider the same font face and glyph rendered at four sizes, in this order.

```html
<span style="font-size:10px">A</span>
<span style="font-size:13px">A</span>
<span style="font-size:25px">A</span>
<span style="font-size:14px">A</span>
```

Assume a cold atlas and an output scale of 1.

I evaluated the actual level-selection and fallback conditions from `RasterAtlas.cs`.

| Requested size | Selected raster level | Result |
|---:|---:|---|
| 10 px | 12 | Rasterize level 12 |
| 13 px | 18 | Use level 12 temporarily and queue level 18 |
| 25 px | 41 | Rasterize level 41 |
| 14 px | 18 | Level 41 is unacceptable, rasterize level 18 immediately |

At the end of preparation, level 18 is resident and is still queued.

The queue cleanup retains the request because the level was requested during the frame.

```cpp
if (requested_glyphs.has(pending.key))
    pending_glyphs.write[kept++] = pending;
```

The next preparation processes it again.

```cpp
rasterize_glyph(pending.glyph, pending.level);
```

Inside `rasterize_glyph()`:

```cpp
if (acquire_shared_glyph(key, entry)) {
    glyph_entries.insert(key, entry);
    last_glyphs.insert(face_glyph, entry);
    return entry;
}
```

The shared glyph acquisition increments the reference count.

```cpp
++slot.references;
```

The per-view map already has that glyph key. Inserting the same key replaces its value without releasing the previous reference.

### Consequence

The reference count can evolve as follows.

```text
Immediate rasterization      references = 1
Queued acquisition           references = 2
View releases glyph          references = 1
```

The allocation remains alive with no corresponding view owner.

Repeated creation and removal of mixed-size text can gradually consume the shared atlas.

This is particularly important for long-lived desktop applications.

### Recommended correction

Prevent duplicate acquisition at the point where a pending request is processed.

Conceptually:

```cpp
if (glyph_entries.has(pending.key)) {
    continue;
}
```

Additionally, remove or invalidate a queued request whenever its exact glyph becomes resident through another path.

I would establish the invariant that each view holds exactly one lease for each resident glyph key.

### Required regression test

1. Start with an empty atlas.
2. Draw the four-size example.
3. Allow pending upgrades to finish.
4. Remove all text.
5. Verify the shared glyph count and allocation count return to their initial values.
6. Repeat with another HTMLView keeping the shared pool alive.

**Confidence — High. The request sequence was checked against the implemented selection calculations. The full renderer reproduction is still pending.**

---

<a id="hcsr-002"></a>

## HCSR-002 — Image metadata survives indefinitely and can become stale

**Severity — High**

**Files**

- [hcsr_newest_raster_resources.h, lines 96–101](modules/html_css/backend/hcsr_newest_raster_resources.h#L96)
- [hcsr_newest_raster_resources.cpp, lines 141–145](modules/html_css/backend/hcsr_newest_raster_resources.cpp#L141)
- [hcsr_newest_raster_resources.cpp, lines 228–243](modules/html_css/backend/hcsr_newest_raster_resources.cpp#L228)
- [hcsr_newest_raster_resources.cpp, lines 307–337](modules/html_css/backend/hcsr_newest_raster_resources.cpp#L307)

Opus corrected the previously identified issue where non-scaling SVGs retained unnecessary decoded pixels.

That correction is present and looks appropriate.

There remains a separate lifetime problem.

The class has two CPU-side image maps.

```cpp
HashMap<String, Ref<Image>> decoded_sources;
HashMap<String, SourceMetadata> source_metadata;
```

The decoded source map is now cleaned up.

The metadata map has no equivalent retirement mechanism in the reviewed implementation.

### Problem A — Memory growth through data URLs

The metadata key contains the complete image source.

For an embedded image:

```html
<img src="data:image/png;base64,...">
```

The entire Base64 representation becomes part of the key.

Consider an application displaying dynamically generated previews by repeatedly replacing an embedded image.

```gdscript
view.set_element_attribute(
    "preview",
    "src",
    generated_image_data_url
)
```

Even after the previous image disappears from the atlas, its metadata key can remain alive for the lifetime of the resource owner.

For 1,000 unique images containing 100 KiB of Base64 text each, the retained source text alone represents approximately 98 MiB before string storage representation, map overhead and other allocations.

Godot's internal character representation can make the actual storage considerably larger.

### Problem B — Failed resources can remain failed

A failed load stores empty metadata.

```cpp
source_metadata.insert(
    key,
    SourceMetadata{
        image.is_valid() ? image->get_size() : Size2i(),
        ...
    }
);
```

Subsequent size resolution returns the cached value immediately.

```cpp
if (const SourceMetadata *cached = source_metadata.getptr(key))
    return cached->size;
```

Consider:

```html
<img src="user://preview.png">
```

The image does not exist when the HTML is first prepared.

Later, the application creates it and reloads the document using the same path.

The previous empty metadata can prevent successful rediscovery within the same resource owner.

### Problem C — Replacing a file under the same name

The cache identity consists primarily of:

```text
HTML file + resource root + source
```

It does not include an explicit resource revision.

An image originally measuring 64 × 64 can be replaced by a 512 × 256 image at the same path.

The renderer can continue using its previous intrinsic dimensions or previous atlas pixels until a broader invalidation occurs.

### Recommended correction

Introduce a single authoritative image-resource lifetime policy.

It should cover:

- Intrinsic metadata.
- Decoded pixels.
- Atlas variants.
- Orientation.
- Non-scaling stroke information.
- Failed resolutions.

Use resource revisions for paths that may change. Embedded immutable data URLs can use a compact resource identity while their source remains owned by the document or resource registry.

Retire metadata when it is no longer live, or maintain a clearly bounded warm metadata cache.

### Required tests

- Replace a missing file with a valid image.
- Replace a file with another image of different dimensions.
- Reload the same HTML document with modified assets.
- Replace an embedded Base64 image thousands of times.
- Verify metadata memory after removing all images.

**Confidence — The unbounded metadata retention is verified. The exact stale-resource behavior depends on which higher-level recreation paths the application uses.**

---

<a id="hcsr-003"></a>

## HCSR-003 — Image reduction produces incorrect weighting for odd dimensions

**Severity — High for rendering accuracy**

**File**

[RasterAtlas.cs, lines 79–102](thirdparty/hcsr_newest/src/Renderer.Scene/RasterAtlas.cs#L79)

The renderer uses a premultiplied reduction filter before packing images into the atlas.

Using premultiplied values during filtering is a good choice. It prevents invisible RGB values in transparent pixels from contaminating the result.

The issue is how the contribution of source pixels is weighted.

```csharp
int left = x * width / w;
int right = (x + 1) * width / w;
```

This partitions the input image using integer boundaries.

### Example

Consider a 5 × 5 image whose first four columns are black and whose final column is white.

```text
⬛⬛⬛⬛⬜
⬛⬛⬛⬛⬜
⬛⬛⬛⬛⬜
⬛⬛⬛⬛⬜
⬛⬛⬛⬛⬜
```

Reducing from five columns to two creates these groups.

```text
[Black Black] [Black Black White]
```

The resulting values are approximately:

```text
0     85
```

Reducing those two pixels to a single pixel gives approximately:

```text
43
```

An area-weighted average of the original image gives:

```text
51
```

The intermediate pixels represent different amounts of source area, but the next reduction treats them as equal.

The same problem affects transparency.

A thin opaque edge can lose or gain coverage depending on its position within an odd-sized image.

### Additional numerical issue

The boundary expressions use 32-bit multiplication.

```csharp
x * width
```

Very wide, short images can overflow that multiplication despite satisfying the total pixel-count check. This deserves an explicit large-dimension test and a 64-bit intermediate calculation.

### Recommended correction

Use an area-weighted filter with fractional source boundaries, or another verified reduction method that preserves coverage across odd dimensions.

Maintain premultiplied alpha during the reduction and convert to straight alpha at the existing boundary.

### Regression tests

Include:

- 3 × 3.
- 5 × 5.
- 7 × 9.
- 17 × 31.
- 101 × 103.
- Highly asymmetric dimensions.

Test transparent borders, single-pixel vertical lines, checkerboards, gradients and colored transparent edges.

Compare the reduced output with a high-quality reference implementation.

**Confidence — The unequal weighting is mathematically verified. The visual magnitude in existing application assets is unmeasured.**

---

# 5. GPU performance problems

<a id="hcsr-004"></a>

## HCSR-004 — OpenGL can recreate the entire atlas when one page changes size

**Severity — Medium-high**

**File**

[hcsr_newest_atlas_pool.cpp, lines 152–181](modules/html_css/backend/hcsr_newest_atlas_pool.cpp#L152)

The OpenGL implementation uses a texture array.

All layers must have the same dimensions.

The current implementation calculates the maximum occupied extent across pages and immediately recreates the array whenever that extent or layer count changes.

```cpp
const bool resized =
    !pool->gl_texture ||
    layers != pool->gl_layers ||
    extent != pool->gl_extent;
```

A resize invokes:

```cpp
glTexImage3D(...);
```

The implementation subsequently clears every layer and uploads the complete occupied bounds of every page.

### Why this becomes expensive

Consider four atlas pages.

| State | Page extent | GPU storage |
|---|---:|---:|
| Ordinary interface | 1024² × 4 | 16 MiB |
| Large popup appears | 4096² × 4 | 256 MiB |
| Popup closes | 1024² × 4 | 16 MiB |

A single temporary image can force all four layers to grow.

When the temporary allocation disappears, they can immediately shrink again.

Repeated opening and closing of a large popup can therefore cause repeated GPU allocation and upload spikes.

The maximum eight-layer array at 4096 × 4096 represents 512 MiB of RGBA8 GPU storage.

### Recommended correction

I would implement asymmetric capacity management.

- Grow immediately when required.
- Delay shrinking until a smaller capacity has remained sufficient for a reasonable period.
- Shrink earlier under memory pressure.
- Where supported, copy existing GPU regions directly into replacement storage.

A delayed capacity reduction is compatible with same-frame latency. The visible content is still updated immediately.

I would also investigate grouping textures by physical extent so that a single large resource cannot expand every small page.

That would require measuring the additional binding complexity.

**Confidence — The recreation behavior is verified. Its cost requires profiling.**

---

<a id="hcsr-005"></a>

## HCSR-005 — Every dirty atlas rectangle can create a temporary GPU texture

**Severity — Medium-high**

**File**

[hcsr_newest_atlas_pool.cpp, lines 129–142](modules/html_css/backend/hcsr_newest_atlas_pool.cpp#L129)

The RenderingDevice path currently performs this sequence for each dirty rectangle.

```cpp
auto pixels = page_pixels(index, rect);

auto patch = device->texture_create(
    format,
    RD::TextureView(),
    data
);

device->texture_copy(...);

device->free_rid(patch);
```

The native atlas records a dirty rectangle for every packed allocation.

[RasterAtlas.cs, line 119](thirdparty/hcsr_newest/src/Renderer.Scene/RasterAtlas.cs#L119)

Consequently, a frame introducing 300 new glyphs can potentially produce hundreds of individual temporary texture creations and copy operations when uploading into an existing page.

The actual driver cost depends on RenderingDevice and its underlying backend, but the amount of host work is visible in the code.

### Current structure

```text
Dirty rectangle A → create texture → copy → release
Dirty rectangle B → create texture → copy → release
Dirty rectangle C → create texture → copy → release
Dirty rectangle D → create texture → copy → release
```

### Preferred structure

```text
Dirty rectangles
       │
       ▼
Combine suitable neighboring regions
       │
       ▼
Reusable upload storage
       │
       ▼
One or a few GPU upload commands
```

A cost model should decide when merging rectangles is beneficial.

For example, merging two adjacent 32 × 32 rectangles is usually inexpensive. Merging distant rectangles at opposite corners of a 4096 × 4096 page would be wasteful.

### Required measurements

- Temporary textures created per frame.
- Dirty rectangle count.
- Uploaded bytes.
- GPU copy command count.
- Time spent creating and retiring temporary resources.
- Median and worst-frame preparation time.

This is a strong candidate for improving cold text rendering and opening complex menus.

---

<a id="hcsr-006"></a>

## HCSR-006 — Excessive pixel conversions and intermediate allocations

**Severity — Medium-high**

**Files**

- [hcsr_newest_raster_resources.cpp, lines 102–135](modules/html_css/backend/hcsr_newest_raster_resources.cpp#L102)
- [hcsr_newest_raster_resources.cpp, lines 166–225](modules/html_css/backend/hcsr_newest_raster_resources.cpp#L166)
- [Exports.RasterAtlas.cs, lines 20–33](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.RasterAtlas.cs#L20)
- [hcsr_newest_atlas_pool.cpp, lines 131–139](modules/html_css/backend/hcsr_newest_atlas_pool.cpp#L131)

The current ordinary image path performs several incompatible pixel conversions.

```text
Native image decoder
        BGRA
          │
          ▼
Godot Image conversion
        RGBA
          │
          ▼
Managed atlas input conversion
        BGRA
          │
          ▼
Atlas region extraction
        BGRA
          │
          ▼
Godot RenderingDevice conversion
        RGBA
          │
          ▼
GPU texture
```

The first conversion occurs when native decoded pixels are copied into a Godot `Image`.

The second occurs in the managed atlas interface.

```csharp
var bgra = source.ToArray();
```

The third occurs during RenderingDevice upload.

```cpp
for (int i = 0; i < pixels.size(); i += 4)
    SWAP(rgba[i], rgba[i + 2]);
```

A CSS tile can similarly undergo a BGRA-to-RGBA conversion followed by an immediate conversion back to BGRA.

### Cost illustration

A 2048 × 2048 image contains 16 MiB of RGBA8 data.

Three complete read/write conversion passes represent approximately 96 MiB of memory traffic, excluding:

- Decoding.
- Allocating buffers.
- Atlas packing.
- Region extraction.
- GPU transfer.

### Recommended correction

Preserve the native straight-alpha BGRA representation wherever the consumer already accepts BGRA.

For the ordinary image-to-atlas path, allow the decoded buffer to be packed directly.

For Godot image-specific APIs, perform conversion only where required.

For GPU upload, investigate native BGRA texture support or equivalent shader swizzling, with validation on all supported graphics drivers.

The existing OpenGL implementation already uses texture channel swizzling.

The managed atlas should remain the authoritative owner of packed appearance pixels.

---

<a id="hcsr-007"></a>

## HCSR-007 — Resolving an image's dimensions requires decoding its pixels

**Severity — Medium**

**File**

[hcsr_newest_raster_resources.cpp, lines 228–243](modules/html_css/backend/hcsr_newest_raster_resources.cpp#L228)

The current implementation does:

```cpp
Ref<Image> image = load_image(document, source);
return image.is_valid() ? image->get_size() : Size2i();
```

This means that determining intrinsic dimensions can perform:

- Resource loading.
- Base64 decoding.
- XML parsing.
- Image decompression.
- Complete pixel allocation.
- Pixel format conversion.

The renderer may need only a width, height and orientation to perform layout.

The existing native image codec already contains a metadata inspection path for supported raster formats.

### Concrete scenario

An HTML interface contains 500 images in a scrollable library.

Only 20 images are visible.

The layout engine may need the intrinsic dimensions of all 500 images to calculate the correct scroll range.

Decoding their full pixels solely for that purpose can produce significant initial latency and peak memory consumption.

The newer cleanup code helps release unused decoded images, although the initial cost has already been paid.

### Recommended correction

Separate metadata discovery from raster decoding.

```text
Resource request
      │
      ▼
Read metadata
      │
      ├── Intrinsic dimensions
      ├── Orientation
      └── SVG rendering requirements
      │
      ▼
Layout
      │
      ▼
Decode pixels when appearance needs them
```

The visible image must still be decoded and rendered in the same frame in which it becomes required.

A synchronous metadata-first approach preserves that requirement.

---

# 6. Glyph rendering problems

<a id="hcsr-008"></a>

## HCSR-008 — Fallback glyphs can bypass the quality threshold

**Severity — Medium**

**File**

[hcsr_newest_raster_resources.cpp, lines 398–422](modules/html_css/backend/hcsr_newest_raster_resources.cpp#L398)

The managed implementation defines a usable fallback range.

```csharp
return rasterSize >= required * .8f
    && rasterSize <= required * 1.5f;
```

This prevents very low-resolution glyphs from being used at a dramatically larger size during normal upgrade scheduling.

However, when a requested glyph entry already exists with an invalid page, the code takes a different path.

```cpp
if (const Entry *fallback = last_glyphs.getptr(face_glyph)) {
    return *fallback;
}
```

This path does not call `hcsr_atlas_glyph_fallback_usable()`.

### Example

An application previously displayed a glyph at 12 pixels.

The user zooms the interface to a size requiring a 96-pixel raster.

The new allocation fails because the atlas is full.

A previous 12-pixel glyph can be used despite falling substantially below the normal quality threshold.

This is clearly preferable to disappearing text in some circumstances, but it creates an unreported quality degradation.

The same branch also handles other kinds of missing glyph entries, which makes the reason for degraded output unclear.

### Recommended correction

Differentiate between:

- Exact available glyph.
- Acceptable temporary glyph.
- Emergency degraded glyph.
- Missing glyph.
- Atlas allocation failure.

Track each category separately in diagnostics.

Under capacity pressure, I would prioritize reclaiming unnecessary allocations and resolving the correct glyph whenever possible.

I would avoid silently describing severely degraded output as a successfully prepared exact appearance.

---

<a id="hcsr-009"></a>

## HCSR-009 — Glyph upgrade scheduling can starve older requests

**Severity — Medium**

**File**

[hcsr_newest_raster_resources.cpp, lines 463–470](modules/html_css/backend/hcsr_newest_raster_resources.cpp#L463)

The renderer upgrades a maximum of 32 pending glyphs during one preparation.

```cpp
for (int i = 0; i < 32 && !pending_glyphs.is_empty(); i++) {
    PendingGlyph pending =
        pending_glyphs[pending_glyphs.size() - 1];

    pending_glyphs.resize(pending_glyphs.size() - 1);
    ...
}
```

This is a last-in-first-out queue.

### Consequence

If new requests appear faster than upgrades complete, older requests can remain pending indefinitely.

For example:

```text
Frame 1    Queue 100 glyphs
Frame 2    Upgrade newest 32, add 40
Frame 3    Upgrade newest 32, add 40
Frame 4    Upgrade newest 32, add 40
```

The original queued glyphs can remain unresolved.

Additionally, 32 glyphs is a count-based workload budget.

The cost of rasterizing 32 small Latin glyphs can be substantially different from rasterizing 32 large color emoji or complex CJK glyphs.

### Recommended correction

Use a fair scheduling mechanism.

Possible priorities include:

- Age.
- Visible demand.
- Difference between current and required resolution.
- Estimated pixel area.

Preserve immediate rendering for newly required glyphs that do not have an acceptable fallback.

There is an architectural decision here worth making explicit.

**The existing implementation guarantees immediate visibility under its fallback conditions, but exact glyph resolution can arrive several frames later.**

Your existing text atlas test explicitly expects pending upgrades after a resolution change.

[hcsr_newest_text_atlas_smoke.gd, lines 69–80](modules/html_css/tests/hcsr_newest_text_atlas_smoke.gd#L69)

If exact first-frame glyph accuracy is required for every output-size change, this policy deserves reconsideration.

---

# 7. Cache management and algorithmic performance

<a id="hcsr-010"></a>

## HCSR-010 — Resource retirement repeatedly scans complete collections

**Severity — Medium**

**Files**

- [hcsr_newest_raster_resources.cpp, lines 283–352](modules/html_css/backend/hcsr_newest_raster_resources.cpp#L283)
- [hcsr_newest_raster_resources.cpp, lines 480–514](modules/html_css/backend/hcsr_newest_raster_resources.cpp#L480)

The resource owner currently maintains multiple overlapping tracking structures.

```cpp
glyph_entries
entries
surface_entries

live_images
live_glyphs

requested_images
requested_glyphs
requested_glyph_identities
requested_surfaces

last_glyphs
glyph_levels
pending_glyphs
queued_glyphs
```

Each serves a purpose.

The performance concern is how often complete collections are scanned and reconstructed during preparation.

### Example

The end of the resolution epoch:

1. Scans every image entry.
2. Removes unused image variants.
3. Scans every glyph entry.
4. Removes unused glyph variants.
5. Clears the entire fallback glyph map.
6. Iterates all surviving glyphs to reconstruct that map.
7. Scans every glyph identity.
8. Compacts pending upgrades.
9. Scans every surface entry.
10. Clears all request sets.

When resources have been released, another cleanup pass can scan the collections for failed allocations.

This is in addition to the earlier asset-retention phase.

These paths execute during full preparation rather than necessarily on every unchanged frame. Nevertheless, they are relevant to the scaling problem identified in the previous review.

### Recommended architecture

Keep one authoritative resource record per identity and resolution variant.

Conceptually:

```cpp
struct ResourceResidency {
    ResourceKey identity;
    AtlasLease lease;

    uint64_t last_asset_epoch;
    uint64_t last_resolution_epoch;

    ResourceStatus status;
};
```

Separate asset liveness from resolution liveness, because they represent different concepts.

Avoid maintaining completely independent lookup structures where flags or epochs on the existing authoritative entry would provide the same information.

For fallback glyph selection, update the best available resident level incrementally when an entry is inserted or retired.

There is a particularly easy improvement in `retry_failed_allocations()`.

```cpp
if (failed_allocation_count == 0) {
    return;
}
```

The function currently scans multiple maps even when there are no failed allocations to retry, provided a caller invokes it after releasing an entry.

That is unnecessary work and should be straightforward to remove.

---

<a id="hcsr-011"></a>

## HCSR-011 — Atlas allocation and deallocation can become expensive under fragmentation

**Severity — Medium**

**File**

[RasterAtlas.cs, lines 124–206](thirdparty/hcsr_newest/src/Renderer.Scene/RasterAtlas.cs#L124)

The allocator maintains a list of free rectangles.

For every new allocation, it searches the complete list for a suitable location.

It subsequently:

- Finds overlapping free regions.
- Removes them.
- Splits them into new free regions.
- Performs containment checks against existing free regions.

The release path attempts to merge rectangles horizontally or vertically when their dimensions align exactly.

### Potential issues

The cost can become approximately quadratic in the number of free rectangles for certain operations.

Additionally, two or more neighboring free regions can jointly provide sufficient space while the current representation cannot easily produce the required combined rectangle.

That may produce capacity failures despite substantial unused area.

### Representative workload

A desktop interface repeatedly opens and closes:

- Context menus.
- Tooltips.
- SVG previews.
- Different-sized popups.
- Dynamic text.
- Thumbnail collections.

These cause a mixture of short-lived and long-lived atlas allocations.

### Recommended investigation

Expose the following metrics before replacing the allocator.

| Metric | Purpose |
|---|---|
| Free rectangle count | Fragmentation |
| Largest free rectangle | Maximum available contiguous area |
| Total live area | Actual utilization |
| Allocation search iterations | CPU cost |
| Rectangle splits per allocation | Allocator complexity |
| Failed allocations despite low occupancy | Fragmentation severity |
| Allocation and release time | Frame impact |

Potential improvements include size-indexed free region lookup and separate allocation policies within the existing shared atlas owner for predictable glyph-sized allocations and large image allocations.

I would keep stable live coordinates. Moving live atlas rectangles introduces significant invalidation complexity.

**Confidence — The algorithmic complexity is visible in the code. The amount of fragmentation in real applications needs measurement.**

---

<a id="hcsr-012"></a>

## HCSR-012 — The image metadata mutex protects expensive work

**Severity — Medium**

**File**

[hcsr_newest_raster_resources.cpp](modules/html_css/backend/hcsr_newest_raster_resources.cpp)

The mutex protecting image metadata also covers calls that can include:

- File access.
- Resource resolution.
- Base64 decoding.
- SVG parsing.
- SVG rasterization.
- PNG and JPEG decompression.
- Pixel conversion.
- Buffer allocation.

For example:

```cpp
MutexLock lock(image_mutex);

Ref<Image> image = load_image(...);
```

This can serialize operations that access unrelated image sources.

The header explains that metadata access can occur during layout while other resource operations run on the render thread.

That makes the lock scope relevant to frame-time consistency.

### Recommended correction

Measure lock waiting time first.

Where ownership permits, reduce the protected section to:

1. Look up an existing source entry.
2. Establish that a particular source is being resolved.
3. Release the bookkeeping lock.
4. Decode the source.
5. Publish the completed result under the lock.

It is important that competing requests do not cause duplicate work or publish results belonging to a replaced document.

I would implement this only after profiling demonstrates meaningful contention.

Moving the decode into an asynchronous frame queue would conflict with your latency requirements.

---

# 8. Additional performance and diagnostic findings

<a id="hcsr-013"></a>

## HCSR-013 — Repeated XML parsing for SVG filter detection

**Severity — Low-medium**

[Article in source, lines 39–46](modules/html_css/backend/hcsr_newest_raster_resources.cpp#L39)

Each SVG load runs an XML parser to determine whether the document contains a filter.

```cpp
if (svg_has_filters(bytes)) {
    ...
}
```

The selected SVG renderer subsequently parses the SVG for rendering.

For a non-scaling SVG that is rerasterized continuously at different sizes, the filter detection can also be repeated continuously.

The source metadata already contains:

```cpp
Size2i size;
int orientation;
bool non_scaling_stroke;
```

It should also remember stable decoder-selection information such as whether the source requires filter support.

That information must share the resource revision and lifetime described in HCSR-002.

---

<a id="hcsr-014"></a>

## HCSR-014 — Atlas dumping can significantly distort benchmark results

**Severity — Low-medium, diagnostics only**

[Debug atlas implementation](modules/html_css/backend/hcsr_newest_atlas_debug.cpp#L101)

The debug atlas implementation is disabled by default, which is good.

When enabled, it performs substantial work on the rendering path:

- Material traversal.
- Dictionary construction.
- Image extraction.
- Complete per-pixel conversion.
- Image duplication.
- Per-entry overlay drawing.
- Insertion sorting.
- PNG compression.
- JSON serialization.
- Multiple file writes.

The insertion sort is particularly unnecessary.

```cpp
for (int i = 1; i < tallest.size(); ++i) {
    ...
}
```

The implementation sorts all entries before retaining only the ten tallest ones.

A fixed-size top-ten selection would avoid most of that work.

### Recommendation

- Clearly identify when atlas dumping is active in benchmark output.
- Replace the complete insertion sort.
- Avoid performing two independent PNG encodings for revision and latest copies if identical encoded bytes can be reused.
- Ensure published benchmark measurements exclude diagnostic export costs.

I would leave the ordinary disabled path alone.

---

<a id="hcsr-015"></a>

## HCSR-015 — Existing atlas tests can miss first-frame regressions

**Severity — Low-medium for implementation, high importance for acceptance testing**

The three inspected atlas tests use settling periods.

| Test | Typical settling period |
|---|---:|
| Asset lifetime | 6 frames |
| Text atlas | 12 frames |
| Image atlas | 4 frames |

The text atlas test allows 24 frames for resolution upgrades.

These tests are useful for validating final output and resource lifetime.

However, they do not establish that the correct visual result was already available on the first frame after each mutation.

For example, the following sequence could pass:

```text
Frame 0    Set new image
Frame 1    Previous image still visible
Frame 2    New image appears
Frame 3    Correct
Frame 4    Test checks image
```

Given your explicit requirements, I would separate the tests into two categories.

### Immediate publication tests

Check the first drawn frame following:

- Image source replacement.
- Glyph changes.
- Atlas slot reuse.
- Popup creation.
- Popup destruction.
- Resource reclamation.
- Document replacement.
- Output resizing.

### Settled resource tests

Check after sufficient frames:

- Upgrade queue completion.
- Memory reclamation.
- GPU allocation stability.
- Repeated-image caching.
- No additional uploads during idle frames.

Both test categories should remain.

---

# 9. Additional risk requiring targeted investigation

There is another case I would investigate before classifying it as a confirmed defect.

## Atlas allocation failure during resolution replacement

[Resource resolution retirement](modules/html_css/backend/hcsr_newest_raster_resources.cpp#L480)

The current preparation sequence generally requests new resolution variants before retiring obsolete resolution variants.

Consider an atlas already close to its capacity.

```text
Existing allocation at previous resolution
                │
                ▼
Request replacement at higher resolution
                │
                ▼
Allocation fails because previous variant
still occupies the necessary space
                │
                ▼
End of preparation retires previous variant
                │
                ▼
Failed allocation removed from cache
```

The current preparation may already have constructed geometry with an unavailable resource.

The geometry reuse path can subsequently avoid full preparation when it believes the appearance remains unchanged.

[Scene renderer, lines 257–262](modules/html_css/backend/hcsr_newest_scene_renderer.cpp#L257)

I would verify that releasing the previous variant reliably forces a retry and that the replacement cannot remain missing until an unrelated visual mutation.

The existing capacity test removes other image sources, which exercises a different reclamation path.

This deserves a test that changes only the requested resolution while keeping all source identities unchanged.

**Status — Suspected rendering defect. Further tracing and runtime reproduction required.**

---

# 10. What I would keep

There are several good design decisions in the reviewed implementation.

## Shared atlas ownership

The pool is shared at the rendering-context level.

Multiple HTML views can reuse shared glyph allocations without duplicating complete atlas resources.

This is appropriate for DeepDesktop and applications using multiple HTML surfaces.

I would preserve the shared owner and correct the lease-accounting issue.

## Stable atlas coordinates

The allocator deliberately tries to keep surviving allocations at low coordinates when temporary large surfaces appear.

That allows GPU storage to shrink without moving unrelated live allocations.

This is a good property.

## Transparent glyph padding

The glyph implementation reserves transparent space around glyphs and adjusts the glyph destination.

That is important for filtering and preventing neighboring atlas entries from contaminating text sampling.

## Premultiplied reduction

The use of premultiplied color accumulation during image reduction is appropriate.

The odd-dimension weighting needs correction, while the alpha-handling principle should remain.

## Permanent empty sampling page

The permanent empty sampler allows solid-only scenes and missing resources to use the same drawing infrastructure.

This avoids unnecessary alternative rendering paths.

## Exact-only recent glyph cache

The small per-preparation glyph cache now remembers successful exact resolutions.

Temporary fallback results remain eligible for reconsideration.

That change from Opus addresses the previous cache correctness concern.

---

# 11. Recommended order of corrections

| Priority | Findings | Reason |
|---|---|---|
| **P0** | HCSR-001 | Shared allocation leak can progressively exhaust the atlas |
| **P0** | HCSR-002 | Stale resources and potentially unbounded retained memory |
| **P0** | HCSR-003 | Demonstrable image accuracy problem |
| **P1** | HCSR-004, HCSR-005 | GPU allocation and upload spikes |
| **P1** | HCSR-006, HCSR-007 | Avoidable decoding and memory traffic |
| **P1** | HCSR-008, HCSR-009 | Glyph quality consistency |
| **P1** | HCSR-015 | Protect the same-frame rendering guarantee |
| **P2** | HCSR-010, HCSR-011 | Improve scaling after profiling |
| **P2** | HCSR-012, HCSR-013 | Reduce unnecessary resource processing |
| **P3** | HCSR-014 | Improve diagnostic efficiency |

I would give Godot and HCSR a dedicated resource-lifetime and first-frame regression suite before changing the allocator or GPU upload architecture significantly.

---

# 12. Cumulative review progress

| Coverage | Completed | Total |
|---|---:|---:|
| Text files | 10 | 1,842 |
| Text lines | 1,795 | 474,719 |
| Non-vendored lines | 1,795 | 215,650 |
| Binary files | 0 | 27 |
| Findings recorded | 15 | — |
| Additional suspected defects | 1 | — |

**Overall line coverage — 0.38%.**

**Non-vendored line coverage — 0.83%.**

The percentages include documentation, fixtures and configuration files in the inventory.

This is the first installment of the exhaustive review. The previous higher-level reviews are excluded from these coverage figures because they did not inspect every line.

## Next installment

I will continue with the complete Godot scene renderer implementation, including:

- `hcsr_newest_scene_renderer.h`
- `hcsr_newest_scene_renderer.cpp`
- `hcsr_newest_scene_renderer_gl.cpp`
- `hcsr_newest_backdrop.h`
- `hcsr_newest_backdrop.cpp`
- Their relevant rendering contracts and regression tests.

The focus will be geometry reuse, stale render state, clipping, compositing, opacity, backdrop filters, transform-dependent raster resolution, GPU resource lifetime and unnecessary repeated preparation.

I will continue the finding identifiers from **HCSR-016** and retain the existing coverage ledger.

---

<a id="part-2"></a>

[Finding index](#finding-index) · [Coverage](HCSR_REVIEW_PROGRESS.md)

# HCSR review — Part 2

**Verdict — Keep the architecture. Fix the cache validity and rendering recovery paths before pursuing further performance improvements.**

The separation between geometry, placement, raster resources and compositing is fundamentally sensible. In particular, reusing geometry when only placement changes is exactly the kind of optimization HCSR needs to preserve same-frame rendering.

However, I found four important correctness problems in this installment, including one where the renderer discards information that the shader explicitly needs, and another where a failed rendering attempt can be treated as successfully prepared.

I also confirmed the atlas allocation retry problem suspected in Part 1.

## Review progress

| | This installment | Cumulative |
|---|---:|---:|
| Files reviewed completely | 17 | 27 |
| Lines reviewed | 4,410 | 6,205 |
| Total tracked text lines | | 474,719 |
| Completion | | 1.31% |
| Remaining lines | | 468,514 |

I am continuing against the same pinned revisions to avoid inconsistencies between installments.

- Godot — `605edc7359`
- HCSR — `cb8b96f8b4`

This remains a sequential, read-only review. I have not modified files, built anything, launched the editor or run benchmarks. The findings below are based on static inspection. Performance costs are identified from the algorithms and allocations, without claiming measured frame-time improvements.

---

# 1. Rendering correctness

<a id="hcsr-016"></a>

## HCSR-016 — An image can remain missing permanently after atlas exhaustion

**Severity — High | Confirmed control-flow defect**

This is the unresolved case from Part 1.

**Locations**

- [hcsr_newest_scene_renderer.cpp — 620–645](modules/html_css/backend/hcsr_newest_scene_renderer.cpp#L620)
- [hcsr_newest_scene_renderer.cpp — 756](modules/html_css/backend/hcsr_newest_scene_renderer.cpp#L756)
- [hcsr_newest_raster_resources.cpp — 480–513](modules/html_css/backend/hcsr_newest_raster_resources.cpp#L480)
- [hcsr_newest_atlas_pool.cpp — 69–73](modules/html_css/backend/hcsr_newest_atlas_pool.cpp#L69)
- [hcsr_scene_submission.h — 33–52](thirdparty/hcsr_newest/native/include/hcsr_scene_submission.h#L33)

### What happens

Consider a shared atlas that is completely occupied. Several views own most of its pages, and the remaining space contains a large image.

The output scale changes, requiring a smaller rasterization of that image.

1. The renderer requests the new image resolution.
2. The old resolution still occupies the atlas.
3. Allocation fails.
4. The geometry is generated without the texture.
5. The renderer finishes resolving resources.
6. The obsolete resolution is released, making enough space available.
7. The failed allocation bookkeeping is cleared.
8. The next frame qualifies for geometry reuse.

The renderer can consequently keep drawing the incomplete geometry even though the resources necessary to render correctly are now available.

The ordinary image submission path can turn the missing image into a solid grayscale rectangle.

### Why this is particularly problematic

A subsequent unrelated DOM change might make the image suddenly appear. That makes this defect look random to an application developer.

### Recommended correction

Use two distinct phases within the same frame.

- Collect the complete set of raster resolutions required by the current scene.
- Release obsolete resolutions before allocating replacements.

If allocation still fails, mark the prepared geometry as incomplete and preserve an explicit retry condition.

I would also allow an immediate retry following successful reclamation, without introducing a frame of latency.

---

<a id="hcsr-017"></a>

## HCSR-017 — Failed geometry preparation can be accepted as valid on retry

**Severity — High | Confirmed control-flow defect**

**Locations**

- [hcsr_newest_scene_renderer.cpp — 257–272](modules/html_css/backend/hcsr_newest_scene_renderer.cpp#L257)
- [hcsr_newest_scene_renderer.cpp — 329](modules/html_css/backend/hcsr_newest_scene_renderer.cpp#L329)
- [hcsr_newest_scene_renderer.cpp — 514](modules/html_css/backend/hcsr_newest_scene_renderer.cpp#L514)
- [hcsr_newest_scene_renderer.cpp — 606](modules/html_css/backend/hcsr_newest_scene_renderer.cpp#L606)
- [hcsr_newest_scene_renderer.cpp — 891–900](modules/html_css/backend/hcsr_newest_scene_renderer.cpp#L891)

This is the architectural issue that concerns me most in this installment.

The geometry reuse condition is effectively based on the following information.

```cpp
geometry_generation == packet.gpu.geometry_generation
prepared_scale == output_scale
!had_pending
next_backdrop_identities == backdrop_identities
```

Immediately after rejecting reuse, the renderer updates its generation and scale, then clears its existing geometry.

```cpp
geometry_generation = ...;
geometry_dirty = true;
prepared_scale = output_scale;
primitives.clear();
vertices.clear();
batches.clear();
```

Preparation still has multiple opportunities to fail after these assignments.

Consequently, a failed attempt can leave the renderer holding the correct cache identity and incomplete cache contents.

On the next attempt, the reuse path can return success and even clear `geometry_dirty`.

### Concrete example

A document contains 100 ordinary elements followed by a masked element.

The renderer successfully prepares the first 100 elements, then fails to allocate a resource for the mask.

The application retries with the same document. If the remaining reuse conditions match, preparation can be skipped.

Possible consequences include missing elements, stale GPU geometry or inconsistent batches.

There is also a related resource-lifetime problem because early returns can bypass the normal resolution request finalization.

### Recommended correction

Separate the identity of the requested geometry from the validity of the prepared geometry.

I would introduce explicit validity for at least these three stages.

| Stage | Becomes valid when |
|---|---|
| Prepared geometry | All batches and resource references are complete |
| Uploaded geometry | All necessary GPU transfers succeeded |
| Presented output | Rendering completed successfully |

Invalidate the relevant stage before modifying it. Commit its identity only after successful completion.

Use a scope guard for raster resolution request cleanup, including failures.

This can be implemented synchronously and does not require duplicating the entire scene every frame.

---

<a id="hcsr-018"></a>

## HCSR-018 — Fragmented CSS masks lose their fragment boundaries

**Severity — High | Confirmed data loss**

**Locations**

- [SceneMaskPaint.cs — 49](thirdparty/hcsr_newest/src/Renderer.Scene/SceneMaskPaint.cs#L49)
- [Exports.cs — 1444–1446](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.cs#L1444)
- [hcsr_scene.h — 490](thirdparty/hcsr_newest/native/include/hcsr_scene.h#L490)
- [hcsr_newest_scene_renderer.cpp — 551–555](modules/html_css/backend/hcsr_newest_scene_renderer.cpp#L551)
- [hcsr_paint_shader.inc — 158–177](thirdparty/hcsr_newest/native/include/hcsr_paint_shader.inc#L158)

This is a particularly clear defect because both ends of the implementation agree on what should happen.

The managed renderer produces fragment groups. The native export preserves them. The compositor validates them. The shader consumes them.

The Godot renderer discards them when packing the shader parameters.

```cpp
parameter(metadata.flags, metadata.composite, 0, 0);
```

Meanwhile, the shader explicitly reads the third value.

```cpp
int fragment_group = int(HCSR_EFFECT(record+9*stride).z);
```

It uses that value to distinguish separate fragments before combining their opacity.

Every fragment therefore arrives as group zero.

### Example

Consider a masked element fragmented across two columns, with two intersecting mask layers per fragment.

The intended calculation is conceptually:

```text
(A1 intersect A2) union (B1 intersect B2)
```

The implementation can instead evaluate:

```text
A1 intersect A2 intersect B1 intersect B2
```

If the fragments occupy different regions, the result can become completely transparent.

### Recommended correction

The immediate fix appears straightforward.

```cpp
parameter(
    metadata.flags,
    metadata.composite,
    metadata.fragment_group,
    0
);
```

The regression test should run through the Godot renderer on the CPU reference path, RenderingDevice and OpenGL.

There is already related test material in [GeneratedFragmentationCompletionTests.cs — 197–200](thirdparty/hcsr_newest/src/Renderer.Interactive/GeneratedFragmentationCompletionTests.cs#L197).

This finding is especially valuable because it demonstrates that validating the managed renderer alone cannot establish correctness of the final Godot output.

---

<a id="hcsr-019"></a>

## HCSR-019 — A moving ancestor clip can leave a stale backdrop mask

**Severity — High | Confirmed missing cache dependency**

**Locations**

- [hcsr_newest_backdrop.cpp — 56–76](modules/html_css/backend/hcsr_newest_backdrop.cpp#L56)
- [hcsr_scene_clip.inc — 9–17](thirdparty/hcsr_newest/native/include/hcsr_scene_clip.inc#L9)

The backdrop mask cache attempts to identify the minimum set of information affecting the mask.

It includes the following.

- The backdrop surface.
- Its resolved placement.
- Its clip records.
- The planes belonging to those clips.

However, a clip can reference an independently transformed state.

The shared clipping shader reads that state to determine the actual position of the clip. The backdrop signature does not include that state's resolved transformation.

### Example

```html
<div class="window">
    <div class="glass"></div>
</div>
```

```css
.window {
    overflow: hidden;
    transform: translateX(40px);
}

.glass {
    transform: translateX(-40px);
    backdrop-filter: blur(12px);
}
```

The parent moves right while the child compensates by moving left.

The glass stays in the same position on screen, but the parent's clipping region moves.

The following can all remain unchanged.

- The glass placement.
- The clip identifier.
- The clip definition.
- The mask raster identity.

The visible portion of the glass has nevertheless changed.

The external backdrop mask can be reused incorrectly.

### Recommended correction

When traversing the clip chain, include the resolved placement of every referenced clip state in the signature.

Deduplicate those states using the existing dependency collection approach.

This preserves the useful optimization of ignoring unrelated motion elsewhere in the document.

I would apply the same dependency rules to OpenGL, which currently uses a broader revision-based invalidation mechanism.

---

# 2. Performance and memory

<a id="hcsr-020"></a>

## HCSR-020 — The disjoint compositing optimization has quadratic complexity

**Priority — High | Verified algorithmic cost**

**Locations**

- [hcsr_compositing.h — 192–218](thirdparty/hcsr_newest/native/include/hcsr_compositing.h#L192)
- [hcsr_newest_scene_renderer.cpp — 1307–1315](modules/html_css/backend/hcsr_newest_scene_renderer.cpp#L1307)

The compositor tries to determine whether groups at the same depth overlap, allowing disjoint groups to be processed more efficiently.

The optimization itself is useful.

The problem is that every new group is compared against every previously encountered group at the same depth.

```cpp
for (const auto &other : coverage[current]) {
    if (/* overlapping */) {
        passes.clear();
        return false;
    }
}
```

The most expensive case is a document in which all the groups are disjoint, precisely the case where the optimization succeeds.

| Disjoint sibling groups | Rectangle comparisons |
|---:|---:|
| 100 | 4,950 |
| 500 | 124,750 |
| 1,000 | 499,500 |
| 5,000 | 12,497,500 |
| 10,000 | 49,995,000 |

With three outputs independently evaluating 5,000 groups, the count could reach approximately 37.5 million comparisons.

These are mathematical counts for eligible inputs, not measured timings.

### Recommended correction

Use a spatial grid or a sweep-line algorithm to detect intersection.

Cache the resulting schedule when the relevant placements, coverage and physical output dimensions remain unchanged.

Preserve the current conservative one-pixel expansion. Removing that expansion for speed could introduce errors around antialiased edges.

This optimization should require no change to rendering semantics.

---

<a id="hcsr-021"></a>

## HCSR-021 — OpenGL performs excessive texture upload calls

**Priority — High | Verified implementation cost**

**Location**

[hcsr_newest_scene_renderer_gl.cpp — 245–280](modules/html_css/backend/hcsr_newest_scene_renderer_gl.cpp#L245)

OpenGL represents several renderer data buffers using integer textures.

The upload helper splits every transfer into individual texture rows.

```cpp
while (count) {
    // Determine the remaining part of this row.
    glTexSubImage2D(..., n, 1, ...);
    ...
}
```

Even a completely contiguous texture transfer is submitted one row at a time.

Additionally, when geometry is dirty, the renderer transfers all four data collections.

- Geometry
- Primitives
- Clips
- Planes

The hierarchy update also performs a separate write for each changed node.

A large animation can consequently generate thousands of driver calls.

### Recommended correction

Implement a common transfer-range collector for RenderingDevice and OpenGL.

For OpenGL, a contiguous range normally requires at most three operations.

1. A partial first row.
2. A rectangular block containing all complete rows.
3. A partial final row.

Merge adjacent changed hierarchy nodes before submission.

The RenderingDevice implementation already contains useful ideas for managing changed data ranges. I would reuse those principles instead of maintaining two substantially different approaches to change detection.

This is one of the more promising harmonization opportunities I have encountered so far.

---

<a id="hcsr-022"></a>

## HCSR-022 — GPU buffers grow by exactly the requested amount

**Priority — High for dynamic documents | Verified allocation behavior**

**Locations**

- [hcsr_newest_scene_renderer.cpp — 832–849](modules/html_css/backend/hcsr_newest_scene_renderer.cpp#L832)
- [hcsr_newest_scene_renderer.cpp — 1049–1057](modules/html_css/backend/hcsr_newest_scene_renderer.cpp#L1049)

The allocation policy is currently:

```cpp
capacity = MAX(bytes, 65536u);
```

Once a buffer exceeds 64 KiB, every increase beyond the existing high-water mark can trigger a new allocation.

The cost extends beyond allocating memory. The function also invalidates several dependent resources.

- Hierarchy uniforms.
- Coverage uniforms.
- Atlas page uniforms.
- Compositing group bindings.
- Previously uploaded data.

### Example

An application appends a row to a continuously growing table every frame.

Once the geometry exceeds the initial capacity, each additional row can require buffer replacement and binding reconstruction.

This is particularly undesirable in an HTML renderer intended to handle dynamic application interfaces.

### Recommended correction

Use geometric capacity growth, for example:

```cpp
capacity = MAX(
    required_bytes,
    current_capacity + current_capacity / 2
);
```

Apply suitable alignment and maximum-size checks.

Consider invalidating only bindings that reference the replaced buffer.

I would also avoid immediate shrinking during normal rendering. Memory reclamation can be handled explicitly under pressure or after sustained inactivity.

---

<a id="hcsr-023"></a>

## HCSR-023 — OpenGL allocates unused full-screen backdrop targets

**Priority — Medium to high | Verified allocation behavior**

**Location**

[hcsr_newest_scene_renderer_gl.cpp — 421–438](modules/html_css/backend/hcsr_newest_scene_renderer_gl.cpp#L421)

The implementation finds the greatest backdrop destination index and allocates every intermediate target.

```cpp
underlays = MAX(
    underlays,
    int(b.backdrop_destination) + 1
);
```

It then ensures that every target in that range exists.

A document requiring only one underlay at a relatively deep nesting level can allocate several additional full-screen textures that are never used.

For an RGBA8 target, the raw texture storage is approximately:

| Resolution | One target | Seven unnecessary targets |
|---|---:|---:|
| 1920 × 1080 | 7.9 MiB | 55.4 MiB |
| 2560 × 1440 | 14.1 MiB | 98.4 MiB |
| 3840 × 2160 | 31.6 MiB | 221.5 MiB |

These figures exclude framebuffer overhead and other resources.

### Recommended correction

Collect the actual destination indices and allocate only those targets.

The RenderingDevice implementation already takes a more selective approach around [line 1266](modules/html_css/backend/hcsr_newest_scene_renderer.cpp#L1266).

The longer-term improvement would be a shared description of the temporary surfaces required by a compositing plan, consumed by both backends.

---

<a id="hcsr-024"></a>

## HCSR-024 — CPU compositing processes the entire output for small effects

**Priority — High for software rendering | Verified implementation cost**

**Location**

[hcsr_newest_scene_renderer.cpp — 1590–1625](modules/html_css/backend/hcsr_newest_scene_renderer.cpp#L1590)

The CPU implementation creates full-size intermediate images and traverses every output pixel for several group operations.

```cpp
for (int y = 0; y < int(size.y); ++y)
    for (int x = 0; x < int(size.x); ++x) {
        ...
    }
```

A 100 × 100 filtered icon inside a 4K document can therefore cause a traversal of 8,294,400 pixels for a single pass.

The visible icon occupies only 10,000 pixels before accounting for filter expansion.

There is also avoidable work inside the loop.

- Copying constant vertex parameters for each pixel.
- Recalculating output scaling information.
- Reading a source pixel whose value can subsequently be replaced by a filtered result.
- Looking up mask resources repeatedly.

### Recommended correction

Use the conservative compositing bounds already calculated by the renderer.

Account explicitly for blur radius, shadows, transforms and sampling margins. Then process only the necessary rectangle.

Move batch-invariant values outside the pixel loop and reuse scratch images.

I would preserve the existing implementation as a reference during development so that optimized output can be compared pixel by pixel.

---

<a id="hcsr-025"></a>

## HCSR-025 — CPU rendering can repeatedly materialize complete atlas pages

**Priority — Medium | Verified implementation cost**

**Location**

[hcsr_newest_scene_renderer.cpp — 1609–1614 and 1628 onward](modules/html_css/backend/hcsr_newest_scene_renderer.cpp#L1609)

The CPU reference path obtains atlas pixels, swaps color channels and constructs an `Image`.

At the maximum atlas size, a 4096 × 4096 RGBA8 page contains 64 MiB.

Even when the renderer needs a small region, a complete page can be materialized.

The local page cache avoids repeating this work for every primitive within the same draw. That is already useful. Its lifetime still allows repeated conversion across draws.

### Recommended correction

Investigate retaining a CPU-readable representation keyed by atlas page revision.

Alternatively, expose a direct CPU sampling interface supporting the native atlas channel order.

The second approach could eliminate both the additional full-page allocation and color-channel conversion.

Whether this deserves immediate attention depends on how frequently the CPU renderer is used outside correctness testing.

---

<a id="hcsr-026"></a>

## HCSR-026 — OpenGL repeatedly looks up shader uniform locations

**Priority — Medium | Verified implementation cost**

**Location**

[hcsr_newest_scene_renderer_gl.cpp — 641–660](modules/html_css/backend/hcsr_newest_scene_renderer_gl.cpp#L641)

The OpenGL drawing path performs uniform location lookups during batch submission.

Uniform locations remain stable for the lifetime of a successfully linked shader program.

Repeated lookup introduces unnecessary driver work, particularly for documents containing many small batches.

### Recommended correction

Resolve the locations once when linking the program and store them alongside its OpenGL handle.

Invalidate the location table whenever that program is replaced or relinked.

This is a straightforward optimization with very little architectural risk.

---

<a id="hcsr-027"></a>

## HCSR-027 — Backdrop mask resources can survive after all effects disappear

**Priority — Medium | Verified retention behavior**

**Locations**

- [hcsr_newest_backdrop.cpp — 10–27](modules/html_css/backend/hcsr_newest_backdrop.cpp#L10)
- [hcsr_newest_backdrop.cpp — 179–191](modules/html_css/backend/hcsr_newest_backdrop.cpp#L179)

When a document no longer contains backdrop effects, the public frame information is cleared, but the underlying mask texture can remain allocated.

This is potentially intentional resource reuse. I would not classify it as a memory leak.

However, an application that briefly opens an overlay containing a backdrop filter can continue holding a large texture long after that overlay disappears.

Multiple views amplify the cost.

### Recommended correction

Retain the texture during short-lived transitions, then allow reclamation after a configurable period of inactivity or under memory pressure.

Distinguish between active resources and cached resources in renderer diagnostics so that memory usage can be understood accurately.

---

# 3. Test coverage problems

<a id="hcsr-028"></a>

## HCSR-028 — The backdrop cache test cannot establish whether a redraw occurred

**Priority — Medium | Confirmed test limitation**

**Location**

[hcsr_newest_backdrop_mask_smoke.gd — 45](modules/html_css/tests/hcsr_newest_backdrop_mask_smoke.gd#L45)

The test uses texture identity as evidence of cache reuse.

A texture can be redrawn in place without changing its identity.

The renderer could consequently redraw the mask every frame and still satisfy that assertion.

### Recommended correction

Expose a diagnostic counter for actual mask renders.

Test the following independently.

| Operation | Expected mask redraw |
|---|---|
| Unchanged document | No |
| Unrelated sibling moves | No |
| Backdrop element moves | Yes |
| Ancestor clipping region moves | Yes |
| Mask raster changes | Yes |
| Output dimensions change | Yes |

For changed cases, verify the expected pixels in the same frame.

This would also protect against HCSR-019.

---

<a id="hcsr-029"></a>

## HCSR-029 — Backdrop fusion tests can succeed without checking visual equivalence

**Priority — Medium | Confirmed test limitation**

**Location**

[hcsr_newest_backdrop_fusion_smoke.gd — 41–63](modules/html_css/tests/hcsr_newest_backdrop_fusion_smoke.gd#L41)

Pixel comparison depends on an externally supplied `HCSR_FUSION_REFERENCE`.

Without that reference, the test can establish that the optimization was activated while missing an incorrect visual result.

It also waits several frames, allowing transient rendering failures to disappear before verification.

### Recommended correction

Provide two explicit modes.

- **Correctness mode** renders the same scene with fusion enabled and disabled, then compares the results.
- **Performance mode** verifies the intended reduction in passes, copies and temporary resources.

For correctness, compare both the first affected frame and the settled result.

Given HCSR's same-frame requirement, eventual visual correctness is insufficient.

---

# 4. Architectural observations

After these first two installments, I see three recurring opportunities for harmonization.

## A. Give every reusable resource an explicit validity contract

Currently, several different concepts are represented through combinations of generations, dirty flags, resource existence and pending counts.

The first two installments have already uncovered cases where these concepts diverge.

I would progressively standardize cache entries around the following information.

| Property | Meaning |
|---|---|
| Identity | Which input produced this resource? |
| Dependencies | Which additional changes invalidate it? |
| Validity | Did its creation complete successfully? |
| Residency | Is the underlying resource still available? |
| Revision | Which version is available to consumers? |
| Retry state | Is an unsuccessful request still outstanding? |

The implementations can remain specialized. A glyph atlas, a GPU geometry buffer and a backdrop mask have substantially different storage requirements.

Their validity and failure semantics should be consistent.

## B. Share the rendering decisions between GPU backends

There is already a useful common foundation in `hcsr_compositing.h`, `hcsr_scene_submission.h` and the shared shader implementation.

I would extend that foundation to cover more of the decisions currently made individually by the backends.

| Responsibility | Recommended ownership |
|---|---|
| Geometry preparation | Shared |
| Resource dependency collection | Shared |
| Dirty-range calculation | Shared |
| Compositing schedule | Shared |
| Temporary target requirements | Shared |
| GPU resource creation | Backend-specific |
| GPU transfer commands | Backend-specific |
| Graphics API state management | Backend-specific |

This should reduce both optimization discrepancies and rendering differences between OpenGL and RenderingDevice.

## C. Keep synchronous preparation, with explicit completion boundaries

I would preserve your current same-frame architecture.

The pipeline could have clearer completion boundaries without becoming asynchronous.

```text
Current document
       │
       ▼
Resolve placement and geometry
       │
       ▼
Collect required resources
       │
       ▼
Reclaim obsolete resources
       │
       ▼
Resolve missing resources
       │
       ▼
Finalize valid geometry
       │
       ▼
Upload changed ranges
       │
       ▼
Render and publish
```

Every stage can execute during the current frame.

A failed stage must prevent downstream stages from treating incomplete work as valid.

That principle would address several of the most serious findings so far.

---

# 5. What I would leave alone

There are several good design decisions in these files that I would preserve.

- **Geometry and placement separation.** This is essential for inexpensive scrolling, transforms and animation.
- **Shared paint shader implementation.** Having common rendering logic across CPU and GPU paths is valuable for maintaining accuracy.
- **Conservative compositing bounds.** The extra pixel around group coverage has a legitimate correctness purpose.
- **Selective backdrop dependencies.** The approach is sound once independently transformed clip states are accounted for.
- **RenderingDevice partial uploads.** The existing approach provides a useful basis for improving OpenGL.
- **The dedicated same-frame appearance test.** [hcsr_same_frame_appearance_smoke.gd](modules/html_css/tests/hcsr_same_frame_appearance_smoke.gd) tests an important property that should become standard across the other rendering tests.

I would avoid a general renderer rewrite based on the evidence available so far.

---

# 6. Recommended priority

| Order | Finding | Expected benefit | Implementation risk |
|---:|---|---|---|
| 1 | HCSR-018 — Fragment mask metadata | Correct rendering | Low |
| 2 | HCSR-017 — Failed preparation validity | Rendering reliability | Medium |
| 3 | HCSR-016 — Atlas allocation retry | Rendering reliability | Medium |
| 4 | HCSR-019 — Clip dependency tracking | Correct backdrop masks | Low–medium |
| 5 | HCSR-028/029 — Regression tests | Prevent future regressions | Low |
| 6 | HCSR-022 — GPU capacity growth | Dynamic document performance | Low |
| 7 | HCSR-026 — Uniform locations | OpenGL performance | Low |
| 8 | HCSR-021 — Upload coalescing | OpenGL performance | Medium |
| 9 | HCSR-023 — Sparse underlays | GPU memory usage | Low–medium |
| 10 | HCSR-020 — Spatial overlap detection | Large document performance | Medium |
| 11 | HCSR-024/025 — CPU rendering | Software rendering performance | Medium |
| 12 | HCSR-027 — Inactive mask reclamation | Memory usage | Low |

The performance priorities remain provisional until measured.

---

# 7. Exact coverage ledger

Every line of the following files has been inspected. Files consulted only to trace individual producers or consumers are excluded from the completed count.

### Godot backend

Directory — [modules/html_css/backend](modules/html_css/backend)

| File | Lines reviewed |
|---|---:|
| `hcsr_newest_scene_renderer.h` | 1–166 |
| `hcsr_newest_scene_renderer.cpp` | 1–1,781 |
| `hcsr_newest_scene_renderer_gl.cpp` | 1–761 |
| `hcsr_newest_backdrop.h` | 1–30 |
| `hcsr_newest_backdrop.cpp` | 1–284 |
| **Subtotal** | **3,022** |

### Native HCSR contracts and shaders

Directory — [thirdparty/hcsr_newest/native](thirdparty/hcsr_newest/native)

| File | Lines reviewed |
|---|---:|
| `include/hcsr_backdrop_submission.h` | 1–68 |
| `include/hcsr_scene_submission.h` | 1–87 |
| `include/hcsr_compositing.h` | 1–360 |
| `include/hcsr_gpu_packet.h` | 1–121 |
| `include/hcsr_scene_clip.inc` | 1–30 |
| `include/hcsr_paint_shader.inc` | 1–260 |
| `renderers/common/shaders/godot.vert` | 1–92 |
| `renderers/common/shaders/opengl.vert` | 1–69 |
| **Subtotal** | **1,087** |

### Godot regression tests

Directory — [modules/html_css/tests](modules/html_css/tests)

| File | Lines reviewed |
|---|---:|
| `hcsr_same_frame_appearance_smoke.gd` | 1–53 |
| `hcsr_newest_backdrop_mask_smoke.gd` | 1–66 |
| `hcsr_newest_backdrop_fusion_smoke.gd` | 1–72 |
| `hcsr_gpu_group_coverage_smoke.gd` | 1–110 |
| **Subtotal** | **301** |

**Part 2 complete — 14 additional findings, HCSR-016 through HCSR-029.**

The next installment will cover the Godot backend's frame activation and output lifecycle, the native hierarchy and submission contracts, and their associated tests. I will specifically investigate whether multiple outputs can publish inconsistent generations when one render fails, how the renderer recovers from GPU allocation failures, and whether any path can introduce a frame of latency.

The full review remains in progress. No files have been changed.

---

<a id="part-3"></a>

[Finding index](#finding-index) · [Coverage](HCSR_REVIEW_PROGRESS.md)

# HCSR review — Part 3

**Verdict — Keep the synchronous frame architecture, but strengthen the boundary between preparing a frame and publishing it.**

This installment uncovered several problems directly related to your same-frame requirement. The most concerning one is that HCSR can report a frame as successfully recorded before the main HTML canvas has actually been rendered.

I also found an OpenGL resource retention problem that can progressively consume GPU memory during resizing, a discrepancy between mipmapped texture generation and readback, and multiple weaknesses in the recovery tests.

The native hierarchy implementation is generally well designed. I would preserve most of it.

## Review progress

| | This installment | Cumulative |
|---|---:|---:|
| Files reviewed completely | 18 | 45 |
| Lines reviewed | 3,479 | 9,684 |
| Total tracked text lines | | 474,719 |
| Completion | | 2.04% |
| Remaining lines | | 465,035 |
| Findings | 14 | 43 |

The pinned revisions remain unchanged.

- Godot — `605edc7359`
- HCSR — `cb8b96f8b4`

Everything below is based on read-only static inspection. I have distinguished confirmed implementation defects from cases requiring runtime reproduction.

---

# 1. Same-frame rendering and correctness

<a id="hcsr-030"></a>

## HCSR-030 — A frame can be published before the main canvas is rendered

**Severity — High | Confirmed ordering problem**

**Locations**

- [html_surface_hcsr_newest_backend.cpp — 457](modules/html_css/backend/html_surface_hcsr_newest_backend.cpp#L457)
- [html_surface_hcsr_newest_backend.cpp — 487–492](modules/html_css/backend/html_surface_hcsr_newest_backend.cpp#L487)
- [html_surface_hcsr_newest_backend.cpp — 540–555](modules/html_css/backend/html_surface_hcsr_newest_backend.cpp#L540)
- [html_surface_hcsr_newest_backend.cpp — 386–404](modules/html_css/backend/html_surface_hcsr_newest_backend.cpp#L386)

Ordinary HTML rendering and HTML rendering with ordered backdrop effects follow different paths.

When a backdrop needs the current Godot canvas pixels, the main HTML draw is deferred until the canvas preparation callback.

That is a reasonable architectural decision. The renderer needs access to pixels that do not yet exist during the initial preparation.

The problem is how completion is reported.

The initial render function can perform only the following operations for the main presentation.

```cpp
ensure_gpu_target(...)
state->scene_renderer.prepare_gpu_resources(device)
```

It then continues to publish the frame.

```cpp
state->presentation_changed = true;
state->metadata.generation = rendered_generation;
state->recorded_count++;
state->active_generation = rendered_generation;
```

The actual draw happens later in `_prepare_canvas_on_render_thread()`.

### Current sequence

```text
Prepare HTML scene
        │
        ▼
Prepare GPU resources
        │
        ▼
Render secondary outputs
        │
        ▼
Publish generation and report success
        │
        ▼
Godot reaches the HTML canvas
        │
        ▼
Actually render the main HTML texture
```

If the final operation fails, the generation has already advanced.

Furthermore, that final failure is treated as terminal, whereas several earlier GPU recording failures are recoverable.

### Why this matters

A consumer querying the generation, frame metadata or latency diagnostics can receive information describing a frame whose main pixels have yet to be produced.

This also makes it harder to establish whether the same-frame guarantee is actually being respected.

### Recommended correction

Distinguish these states explicitly.

| State | Meaning |
|---|---|
| Prepared | The scene packet is ready |
| Resources ready | GPU inputs and targets are available |
| Recorded | The necessary draw commands have been recorded |
| Published | The presentation can be consumed |

For ordered backdrop rendering, finalize the main presentation when its canvas preparation succeeds.

Keep everything inside the current Godot frame. No additional frame queue is necessary.

---

<a id="hcsr-031"></a>

## HCSR-031 — Introducing the first backdrop effect can miss the current canvas preparation

**Severity — High | Strongly supported, runtime reproduction needed**

**Locations**

- [html_view.cpp — 431–448](modules/html_css/html_view.cpp#L431)
- [html_view.cpp — 593–607](modules/html_css/html_view.cpp#L593)
- [html_surface_hcsr_newest_backend.cpp — 537](modules/html_css/backend/html_surface_hcsr_newest_backend.cpp#L537)
- [html_surface_hcsr_newest_backend.cpp — 958–963](modules/html_css/backend/html_surface_hcsr_newest_backend.cpp#L958)
- [html_render_surface.cpp — 765–785](modules/html_css/html_render_surface.cpp#L765)

This is the finding I would investigate first with a running renderer.

The canvas preparation callback is attached during `NOTIFICATION_DRAW`.

```cpp
canvas_item_set_render_target_preparation(
    get_canvas_item(),
    surface->get_canvas_render_target_preparation()
);
```

However, the backend only supplies that callback when `canvas_required` is already true.

```cpp
if (state->canvas_enabled && state->canvas_required)
    return state->canvas_preparation;
```

The decision that the new frame needs canvas preparation is made in the later rendering preparation path.

### Example

A menu initially has no backdrop filter.

```css
.menu {
    background: rgba(20, 20, 20, 0.8);
}
```

The user opens a dialog.

```css
.menu.open {
    backdrop-filter: blur(18px);
}
```

The following sequence is possible.

1. Godot records the HTMLView's canvas commands.
2. The previous frame did not require a backdrop callback.
3. No callback is attached.
4. HCSR prepares the new document state.
5. HCSR discovers the backdrop and defers the main draw to the callback.
6. The current canvas item has no callback.
7. A subsequent redraw attaches it.

The result could be a one-frame delay or an initially stale backdrop.

I have verified the dependency ordering in the code. I have not reproduced the exact presentation sequence across Godot's different rendering-thread configurations.

### Recommended correction

Attach the persistent canvas preparation adapter whenever ordered backdrop rendering is enabled on a GPU backend.

The callback already contains a cheap early exit.

```cpp
if (!state->canvas_required)
    return;
```

That allows the render thread to decide whether work is needed using the current packet.

It removes the dependency on a previous frame's `canvas_required` value.

This is a particularly attractive solution because it is small and preserves the existing synchronous architecture.

---

<a id="hcsr-032"></a>

## HCSR-032 — A failed secondary output can expose inconsistent generations and pixels

**Severity — High | Confirmed failure-path inconsistency**

**Locations**

- [html_surface_hcsr_newest_backend.cpp — 492–501](modules/html_css/backend/html_surface_hcsr_newest_backend.cpp#L492)
- [html_surface_hcsr_newest_backend.cpp — 540–566](modules/html_css/backend/html_surface_hcsr_newest_backend.cpp#L540)
- [html_surface_hcsr_newest_backend.cpp — 1650–1653](modules/html_css/backend/html_surface_hcsr_newest_backend.cpp#L1650)

This confirms the concern identified at the end of Part 2.

The secondary outputs are drawn sequentially.

```cpp
if (rendered)
    rendered = draw_output(output, ...);

if (rendered)
    output->active_generation = rendered_generation;
```

Each output commits its generation immediately.

The main generation is committed later, provided all the necessary operations succeeded.

### Example

Suppose a view has a primary presentation and three secondary outputs.

All are displaying generation 42.

Generation 43 produces the following outcome.

| Presentation | Draw result | Reported generation | Possible texture contents |
|---|---|---:|---|
| Main | Success | 42 | 43 |
| Output A | Success | 43 | 43 |
| Output B | Failure | 42 | 42 or incomplete |
| Output C | Skipped | 42 | 42 |

The main texture may already have been overwritten, despite its generation remaining unchanged.

### An important distinction

The documentation currently permits outputs to briefly expose different completed generations.

[HTMLViewOutput.xml — 18–20](modules/html_css/doc_classes/HTMLViewOutput.xml#L18)

However, the existing multi-output tests explicitly check for synchronized generations.

More importantly, even if independent completion is permitted, a presentation should accurately describe its own texture contents.

### Recommended correction

First, validate all output sizes, allocations and required resources before drawing.

Then collect successful presentation results and commit their metadata together under the existing mutex.

For failures that can occur after drawing has begun, either preserve the previous target until successful completion or explicitly track which presentations have actually changed.

I would avoid adding permanent double buffering to every output without first measuring the memory cost.

---

<a id="hcsr-033"></a>

## HCSR-033 — Resizing can destroy the last valid texture before its replacement exists

**Severity — High | Confirmed resource-lifetime problem**

**Location**

[html_surface_hcsr_newest_backend.cpp — 317–352](modules/html_css/backend/html_surface_hcsr_newest_backend.cpp#L317)

When a RenderingDevice texture changes dimensions, the current implementation releases the existing target before allocating its replacement.

```cpp
release_gpu_target(p_state, p_server, p_device);
```

It subsequently attempts to create a new texture.

```cpp
p_state->rd_texture = p_device->texture_create(...);

if (!p_state->rd_texture.is_valid())
    return false;
```

The OpenGL branch follows a similar pattern.

This contradicts the recovery assumption expressed later in the backend.

> GPU allocation/recording failures do not invalidate the scene or the last published texture.

A failed resize can invalidate that texture.

### Example

An application is displaying a valid 1920 × 1080 HTML surface.

The user moves the window to a high-DPI monitor, requesting a larger render target.

If GPU allocation fails under memory pressure, the existing presentation has already been released.

The subsequent retry may restore rendering, but the previous valid frame cannot reliably be preserved in the meantime.

### Recommended correction

Use replacement-based allocation.

1. Allocate a temporary target of the requested size.
2. Create and validate its canvas texture.
3. Prepare the required output resources.
4. Publish the replacement through the existing stable proxy.
5. Release the previous target.

This temporarily increases memory usage during resizing, so an explicit low-memory fallback may still be useful.

The normal path should keep the last valid presentation alive until replacement succeeds.

---

<a id="hcsr-034"></a>

## HCSR-034 — The GPU texture readback path discards mipmaps

**Severity — High for output APIs and testing | Confirmed implementation discrepancy**

**Locations**

- [html_surface_hcsr_newest_backend.cpp — 476–484](modules/html_css/backend/html_surface_hcsr_newest_backend.cpp#L476)
- [html_texture.cpp — 166–184](modules/html_css/html_texture.cpp#L166)
- [rendering_server.h — 118](servers/rendering/rendering_server.h#L118)

The RenderingDevice backend creates a mipmapped output and generates its mip chain.

That part is intentional.

However, `HTMLTexture2D::get_image()` creates an intermediate readback texture using:

```cpp
texture_drawable_create(
    size.x,
    size.y,
    TEXTURE_DRAWABLE_FORMAT_RGBA8_SRGB,
    Color(0, 0, 0, 0),
    false
);
```

The final argument disables mipmaps.

It then copies only level zero.

```cpp
texture_drawable_copy_level_zero(
    external_texture_rid,
    readback_texture
);
```

The returned image consequently cannot expose the original GPU mip chain through this path.

### Why this matters

Existing tests explicitly expect the returned image to contain mipmaps.

- [hcsr_multi_output_smoke.gd — 227–235](modules/html_css/tests/hcsr_multi_output_smoke.gd#L227)
- [hcsr_runtime_v9_multi_output_atomic_probe.gd — 35–36](modules/html_css/tests/hcsr_runtime_v9_multi_output_atomic_probe.gd#L35)

The actual material may still sample valid GPU mipmaps. The defect is in the image readback contract and the ability to verify those mipmaps.

### Recommended correction

Preserve mip information in `HTMLTexture2D` and provide an appropriate readback path for mipmapped external textures.

For correctness testing, read the actual generated mip levels. Regenerating them on the CPU would hide errors in the GPU implementation.

I would also check whether the existing mipmap regression tests are still included in the regularly executed test suite.

---

<a id="hcsr-035"></a>

## HCSR-035 — Frame metadata can retain an obsolete device scale

**Severity — Medium | Confirmed metadata defect**

**Locations**

- [html_surface_hcsr_newest_backend.cpp — 755–757](modules/html_css/backend/html_surface_hcsr_newest_backend.cpp#L755)
- [html_surface_hcsr_newest_backend.cpp — 785–798](modules/html_css/backend/html_surface_hcsr_newest_backend.cpp#L785)
- [html_surface_hcsr_newest_backend.cpp — 543–550](modules/html_css/backend/html_surface_hcsr_newest_backend.cpp#L543)

During scene creation, the renderer sets:

```cpp
state->metadata.device_scale_factor = state->device_scale;
```

Changing the viewport configuration subsequently updates the current device scale and requests another frame.

On successful presentation, the renderer updates logical and physical dimensions, but it does not refresh the published device scale.

### Example

A document starts at a device scale of 1.0.

The application switches to a device scale of 2.0 without replacing the document.

The rendered dimensions can be correct while the associated frame metadata still reports 1.0.

I have not established that a current consumer uses this stale value to position pixels incorrectly. The inconsistency itself is present.

### Recommended correction

Include the device scale in `PreparedFrame` and publish it alongside the logical and physical dimensions.

Avoid modifying active frame metadata during scene construction before successful rendering.

All published metadata should describe the same completed frame.

---

<a id="hcsr-036"></a>

## HCSR-036 — HTML stylesheet discovery can activate commented-out or inappropriate stylesheets

**Severity — High for CSS accuracy | Confirmed parsing limitation**

**Location**

[html_surface_hcsr_newest_backend.cpp — 162–207](modules/html_css/backend/html_surface_hcsr_newest_backend.cpp#L162)

Stylesheet discovery uses a regular expression over the raw HTML.

```cpp
(?is)<style\b[^>]*>(.*?)</style\s*>|<link\b([^>]*)>
```

This does not maintain HTML parsing context.

### Example 1 — Commented styles

```html
<!--
<style>
    body {
        background: red;
    }
</style>
-->
```

The expression can still discover the style block and submit its contents as a stylesheet.

### Example 2 — Print-only styles

```html
<style media="print">
    .toolbar {
        display: none;
    }
</style>
```

The extraction forwards the CSS contents without preserving the `media` attribute.

### Example 3 — Disabled linked stylesheet

```html
<link rel="stylesheet"
      disabled
      href="alternate.css">
```

The discovery code checks `rel` and `href`, but does not check `disabled`.

### Example 4 — A link inside an HTML comment

```html
<!-- <link rel="stylesheet" href="removed.css"> -->
```

The backend may attempt to load a file that should have no effect on the document.

If the file is absent, that can even interfere with scene creation.

### Recommended correction

Use the HTML parser's authoritative representation of stylesheet elements and links.

The Godot integration should provide resource loading and resolution services. The renderer's HTML processing should determine which stylesheets participate in the cascade.

This is another area where harmonization would improve both correctness and maintainability.

I will revisit this when reviewing the managed HTML parser and stylesheet compiler, particularly to establish whether style elements are processed more than once.

---

# 2. Performance and resource management

<a id="hcsr-037"></a>

## HCSR-037 — OpenGL can accumulate obsolete compositing pools during backdrop resizing

**Priority — High | Confirmed missing cleanup path**

**Locations**

- [html_surface_hcsr_newest_backend.cpp — 470–472](modules/html_css/backend/html_surface_hcsr_newest_backend.cpp#L470)
- [html_surface_hcsr_newest_backend.cpp — 489–491](modules/html_css/backend/html_surface_hcsr_newest_backend.cpp#L489)
- [hcsr_newest_scene_renderer_gl.cpp — 362–386](modules/html_css/backend/hcsr_newest_scene_renderer_gl.cpp#L362)
- [hcsr_newest_scene_renderer_gl.cpp — 736–753](modules/html_css/backend/hcsr_newest_scene_renderer_gl.cpp#L736)

The ordinary OpenGL drawing path handles a target resize by calling:

```cpp
state->scene_renderer.release_gl_output(
    output->canvas_texture
);
```

The ordered backdrop path bypasses that code and directly calls `ensure_gpu_target()`.

That function can replace the canvas texture without releasing its associated OpenGL compositing pool.

The OpenGL renderer indexes its pools by output RID.

When the new RID arrives, it creates another pool.

Unlike the RenderingDevice implementation, the OpenGL pool lookup does not appear to remove entries whose previous output has ceased to exist.

### Consequence

Continuously resizing a window containing an active backdrop effect can accumulate obsolete intermediate textures until renderer teardown.

For a hypothetical workload retaining one RGBA8 intermediate per obsolete target:

| Retained targets | Approximate size at 1080p |
|---:|---:|
| 10 | 79 MiB |
| 25 | 198 MiB |
| 50 | 396 MiB |
| 100 | 791 MiB |

Actual allocations depend on the document, target sizes and compositing passes. These are illustrative memory calculations.

### Recommended correction

Move output-pool retirement into the common target replacement operation.

There should be one authoritative operation responsible for replacing a presentation target and releasing every dependent resource.

This would also prevent future drawing paths from accidentally bypassing cleanup.

**This is the most concerning memory issue in this installment.**

---

<a id="hcsr-038"></a>

## HCSR-038 — A suspended main view can still force high-resolution rasterization

**Priority — High for secondary-output applications | Confirmed unnecessary demand**

**Locations**

- [html_surface_hcsr_newest_backend.cpp — 449–453](modules/html_css/backend/html_surface_hcsr_newest_backend.cpp#L449)
- [html_surface_hcsr_newest_backend.cpp — 912–920](modules/html_css/backend/html_surface_hcsr_newest_backend.cpp#L912)

The renderer determines raster density from the largest presentation demand.

This is a sensible way to share raster resources between multiple outputs.

However, the main view's physical dimensions are always included, even when its presentation is suspended.

### Example

A hidden HTMLView has the following configuration.

| Property | Value |
|---|---:|
| Logical size | 1920 × 1080 |
| Main physical size | 3840 × 2160 |
| Main presentation | Suspended |
| Only visible secondary output | 960 × 540 |

The current raster demand begins at 2.0.

The active output requires a scale of only 0.5.

That represents a fourfold difference in linear resolution and potentially a sixteenfold difference in raster pixel count for adaptable resources.

The issue affects both the scene-step demand calculation and native resource preparation.

### Recommended correction

Collect demand exclusively from active presentation targets.

```text
Active main presentation, if any
            +
Non-closing secondary outputs
            │
            ▼
Maximum required raster density
```

Calculate this once and reuse the result throughout the frame.

When the main presentation becomes visible again, resolve its additional demand synchronously during that frame.

This is particularly relevant to applications using HTMLView as an offscreen texture provider for 3D surfaces.

---

<a id="hcsr-039"></a>

## HCSR-039 — Secondary output rendering holds the scene mutex for the whole drawing operation

**Priority — Medium to high | Confirmed contention opportunity**

**Location**

[html_surface_hcsr_newest_backend.cpp — 493–501](modules/html_css/backend/html_surface_hcsr_newest_backend.cpp#L493)

The main draw occurs outside the state mutex.

The secondary outputs are rendered while holding it.

```cpp
MutexLock lock(state->mutex);

for (...) {
    ...
    rendered = draw_output(...);
}
```

Depending on the backend, this section can include:

- CPU image allocation.
- Software rasterization.
- GPU resource creation.
- Compositing.
- Mipmap generation.
- Texture proxy updates.

Meanwhile, numerous other operations require the same mutex, including input, mutations, frame status queries and output management.

### Example

A single HTMLView provides six independent textures.

A slow secondary output can block unrelated access to the document state for the duration of all subsequent output rendering.

The actual impact depends on the rendering-thread configuration and application workload.

### Recommended correction

Capture the active output list and its required configuration under the mutex.

Retain the output objects safely for the recording operation.

Release the mutex while drawing, then reacquire it to publish results and retire closed outputs.

This preserves the synchronous frame boundary and avoids requiring a separate asynchronous renderer.

The existing render-thread retirement policy is a good starting point.

---

<a id="hcsr-040"></a>

## HCSR-040 — GPU texture readback allocates and copies an entire additional texture

**Priority — Medium for diagnostics, potentially high for applications using readback frequently**

**Location**

[html_texture.cpp — 166–181](modules/html_css/html_texture.cpp#L166)

Every RenderingDevice-backed `get_image()` call performs several operations.

1. Creates a new drawable texture.
2. Copies the external texture into it.
3. Reads the texture back to CPU memory.
4. Frees the temporary texture.

At 4K, a single additional RGBA8 texture represents approximately 31.6 MiB of raw GPU storage.

Repeated readback can introduce substantial allocation churn and GPU synchronization.

This does not affect normal rendering when applications never request images.

### Recommended correction

First determine whether a direct readback of the appropriate underlying texture view can preserve the required color representation.

If an intermediate remains necessary, reuse a compatible staging resource.

I would keep readback explicitly opt-in. Avoid maintaining a continuously updated CPU mirror simply to make occasional diagnostics cheaper.

This change should be coordinated with HCSR-034 so the mipmap readback behavior remains correct.

---

<a id="hcsr-041"></a>

## HCSR-041 — Deep hierarchy evaluation repeats ancestor calculations

**Priority — Medium | Verified algorithmic cost, workload-dependent impact**

**Locations**

- [hcsr_scene_hierarchy.inc — 5–33](thirdparty/hcsr_newest/native/include/hcsr_scene_hierarchy.inc#L5)
- [hcsr_scene_hierarchy.h — 89–125](thirdparty/hcsr_newest/native/include/hcsr_scene_hierarchy.h#L89)

Each output placement independently walks its ancestor chain to resolve the final transformation.

When inherited opacity is present, another traversal can be necessary.

For shallow documents this is a reasonable GPU strategy. It avoids synchronization between parent and child writes, including the danger of applying an ancestor's transform twice.

The potential problem is highly nested documents with many descendants sharing the same ancestry.

| Output placements | Average ancestor depth | Approximate ancestor visits |
|---:|---:|---:|
| 10,000 | 5 | 50,000 |
| 10,000 | 20 | 200,000 |
| 10,000 | 100 | 1,000,000 |
| 10,000 | 500 | 5,000,000 |

The CPU reference calls can repeat comparable work.

### Recommended correction

I would measure this before changing the implementation.

Collect the following counters.

- Maximum hierarchy depth.
- Average depth of output placements.
- Total ancestor traversals.
- Number of changed local nodes.
- Number of affected descendants.
- Time spent in the hierarchy compute pass.

If deep structures prove expensive, investigate resolving common ancestor segments or selectively evaluating affected subtrees.

I would retain the current independent evaluation for typical shallow documents. A more complicated algorithm may introduce dispatch and synchronization costs that outweigh the savings.

Any alternative must also preserve transform multiplication order and opacity accuracy.

---

# 3. Regression test quality

<a id="hcsr-042"></a>

## HCSR-042 — The render recovery test can pass with stale geometry

**Severity — High for regression protection | Confirmed test defect**

**Location**

[hcsr_render_recovery_smoke.gd — 14–39](modules/html_css/tests/hcsr_render_recovery_smoke.gd#L14)

The test creates a red rectangle.

```css
#box {
    width: 80px;
    height: 60px;
    background: red;
}
```

It then changes its width.

```gdscript
view.set_element_attribute("box", "style", "width:90px")
```

After waiting for recovery, it checks:

```gdscript
if image.get_pixel(20, 20).r < 0.9:
```

The pixel at `(20, 20)` is red both before and after the change.

| Pixel | Initial geometry | Updated geometry |
|---|---|---|
| `(20, 20)` | Red | Red |
| `(75, 20)` | Red | Red |
| `(85, 20)` | Transparent | Red |
| `(95, 20)` | Transparent | Transparent |

The existing check verifies that some old scene content survived. It cannot establish that the updated geometry was successfully rendered.

This is especially relevant to HCSR-017 from Part 2.

### Recommended correction

Verify all three regions.

```gdscript
var image := output.texture.get_image()

assert(image.get_pixel(20, 20).r > 0.9)
assert(image.get_pixel(85, 20).r > 0.9)
assert(image.get_pixel(95, 20).a < 0.1)
```

Also compare the recovered image against a fresh rendering of the final document.

The existing fault injection mechanism is useful. It should be extended to cover failures after partial geometry preparation, after the first output has drawn, during resize and during ordered canvas preparation.

---

<a id="hcsr-043"></a>

## HCSR-043 — Multi-output synchronization tests can conceal temporary presentation failures

**Priority — Medium to high | Confirmed test limitation**

**Locations**

- [hcsr_runtime_v9_multi_output_atomic_probe.gd — 46–59](modules/html_css/tests/hcsr_runtime_v9_multi_output_atomic_probe.gd#L46)
- [hcsr_runtime_v9_multi_output_resize_probe.gd — 36–42](modules/html_css/tests/hcsr_runtime_v9_multi_output_resize_probe.gd#L36)
- [hcsr_retained_transition_multi_output_smoke.gd — 66–70](modules/html_css/tests/hcsr_retained_transition_multi_output_smoke.gd#L66)

Several tests repeatedly wait for the outputs to become consistent.

For example, the atomic probe permits up to 600 process frames for a matching generation.

The retained transition test skips frames where secondary and primary generations differ.

```gdscript
if generation <= baseline_generation or secondary.generation != generation:
    continue
```

These tests are useful for verifying eventual recovery and final output.

They cannot establish same-frame synchronization throughout the transition.

There is already a stronger implementation in [hcsr_multi_output_smoke.gd — 164–177](modules/html_css/tests/hcsr_multi_output_smoke.gd#L164), which explicitly fails when mixed generations are observed.

### Recommended correction

Create separate tests for three different guarantees.

| Guarantee | Required observation |
|---|---|
| Same-frame appearance | Check the first `frame_post_draw` after the mutation |
| Synchronized presentation | Check every affected host frame for mixed generations and pixels |
| Failure recovery | Permit retries while verifying that previous valid pixels remain coherent |

Tests should distinguish an expected recovery delay caused by an injected failure from ordinary rendering latency.

---

# 4. Native hierarchy and submission contract assessment

I reviewed all of the following together.

- [hcsr_scene_hierarchy.h](thirdparty/hcsr_newest/native/include/hcsr_scene_hierarchy.h)
- [hcsr_scene_hierarchy.inc](thirdparty/hcsr_newest/native/include/hcsr_scene_hierarchy.inc)
- [hcsr_scene_opacity.h](thirdparty/hcsr_newest/native/include/hcsr_scene_opacity.h)
- [hcsr_submission_contract.h](thirdparty/hcsr_newest/native/include/hcsr_submission_contract.h)

There are several things here that I consider particularly good.

### Hierarchy patch validation

The implementation validates patches before applying them.

It checks:

- Node indices.
- Ascending patch order.
- Stable topology.
- Finite transform values.
- Valid opacity encoding.

This prevents partially applying a malformed patch sequence.

The full-revision fallback when the expected base revision is unavailable is also appropriate.

### Independent opacity inheritance

Separating inherited CSS opacity from the transform hierarchy is a useful design decision.

The implementation does not assume that every visual dependency follows the same ancestry relationship.

The CPU reference and shared GPU implementation also use compatible opacity representations.

### Per-slot changed-node accumulation

The implementation in [hcsr_scene_hierarchy.h — 139–175](thirdparty/hcsr_newest/native/include/hcsr_scene_hierarchy.h#L139) is particularly interesting.

```cpp
struct hierarchy_slot {
    std::vector<uint32_t> changed;
    std::vector<uint8_t> pending;
    uint64_t revision;
    bool full_update;
};
```

It accumulates changes separately for each GPU resource slot, coalesces adjacent uploads and clears pending changes only on commit.

**This is one of the best existing examples of the cache behavior I would like to see reused elsewhere in HCSR.**

It has several desirable properties.

- A consumer can temporarily lag without requiring a complete update.
- Repeated changes to the same entry are deduplicated.
- Missing revision history can be recovered through a full update.
- Failed uploads can preserve pending work.
- Successful completion is explicit.

I would investigate extracting its general dirty-range and commit behavior for other resource types.

### Submission contract failure

The submission contract aborts the process when exceptions are unavailable and an internal precondition fails.

That is severe, but the file explicitly defines these as internal preconditions following validation.

I have not established a valid document that reaches such a failure. I am therefore leaving this as a future call-site review item, without classifying it as a rendering defect.

---

# 5. Architectural recommendation after three installments

A pattern is becoming clear across the renderer.

The individual systems already contain many of the mechanisms needed to make the architecture reliable. They apply those mechanisms inconsistently.

| System | Existing strength | Identified weakness |
|---|---|---|
| Raster atlas | Resource identities and reclamation | Failed requests can become invisible |
| Geometry cache | Placement-independent reuse | Incomplete preparation can appear valid |
| Backdrop cache | Selective dependency tracking | Missing clip transformation dependency |
| Hierarchy slots | Explicit pending changes and commit | Repeated ancestor traversal |
| Presentation outputs | Shared logical document | Publication can precede completion |
| GPU target management | Stable public texture proxy | Replacement can discard the last valid target |
| OpenGL pools | Reusable intermediates | Cleanup depends on the calling path |

## The harmonization I would pursue

I would organize the common behavior around three small reusable mechanisms.

### 1. Revision and validity tracking

```text
Requested revision
        │
        ▼
Prepare resource
        │
        ├── Failure → Preserve retry requirement
        │
        ▼
Commit completed revision
```

Geometry, raster resources, backdrop masks and presentations all need this behavior.

### 2. Shared dirty-range tracking

Use the existing hierarchy slot implementation as a starting point for:

- Geometry uploads.
- Primitive uploads.
- Clip definitions.
- Hierarchy nodes.
- Other suitable GPU data tables.

Keep actual uploads backend-specific.

### 3. Centralized presentation target ownership

A target should own or explicitly reference all the resources associated with its lifetime.

```text
Presentation target
├── Public texture proxy
├── Render texture
├── Canvas texture
├── Optional mipmapped texture
├── Compositing intermediates
├── Backdrop intermediates
└── Published frame metadata
```

Resizing, suspending and destroying a presentation would go through the same resource retirement mechanism.

The existing architecture is close enough to this that I would favor incremental changes.

---

# 6. Recommended priority

| Order | Finding | Benefit | Implementation risk |
|---:|---|---|---|
| 1 | HCSR-031 — First backdrop activation | Same-frame correctness | Low–medium |
| 2 | HCSR-030 — Premature frame publication | Presentation correctness | Medium |
| 3 | HCSR-037 — OpenGL resize retention | GPU memory stability | Low–medium |
| 4 | HCSR-042 — Recovery test | Regression protection | Low |
| 5 | HCSR-033 — Target replacement | Failure resilience | Medium |
| 6 | HCSR-032 — Multi-output publication | Presentation consistency | Medium |
| 7 | HCSR-036 — Stylesheet discovery | CSS accuracy | Medium |
| 8 | HCSR-034 — Mipmap readback | API correctness | Medium |
| 9 | HCSR-038 — Suspended raster demand | Memory and rendering performance | Low–medium |
| 10 | HCSR-043 — Synchronization tests | Regression protection | Low |
| 11 | HCSR-035 — Device scale metadata | Metadata consistency | Low |
| 12 | HCSR-039 — Mutex scope | Reduced contention | Medium |
| 13 | HCSR-040 — Readback allocation | Diagnostic performance | Low–medium |
| 14 | HCSR-041 — Hierarchy evaluation | Deep document performance | Higher |

The same-frame findings deserve priority over performance improvements.

---

# 7. Exact coverage ledger

All lines of the following files have been inspected. Additional files consulted to verify callers have not been included in this count.

### Godot backend and presentation

Directory — [modules/html_css](modules/html_css)

| File | Lines reviewed |
|---|---:|
| `backend/html_surface_hcsr_newest_backend.h` | 1–113 |
| `backend/html_surface_hcsr_newest_backend.cpp` | 1–1,726 |
| `html_texture.h` | 1–72 |
| `html_texture.cpp` | 1–243 |
| `html_view_output.h` | 1–40 |
| `html_view_output.cpp` | 1–107 |
| `doc_classes/HTMLViewOutput.xml` | 1–56 |
| **Subtotal** | **2,357** |

### Native HCSR hierarchy and submission contracts

Directory — [thirdparty/hcsr_newest/native/include](thirdparty/hcsr_newest/native/include)

| File | Lines reviewed |
|---|---:|
| `hcsr_scene_hierarchy.h` | 1–178 |
| `hcsr_scene_hierarchy.inc` | 1–34 |
| `hcsr_scene_opacity.h` | 1–19 |
| `hcsr_submission_contract.h` | 1–21 |
| **Subtotal** | **252** |

### Regression tests

Directory — [modules/html_css/tests](modules/html_css/tests)

| File | Lines reviewed |
|---|---:|
| `hcsr_render_recovery_smoke.gd` | 1–40 |
| `hcsr_runtime_v9_multi_output_atomic_probe.gd` | 1–63 |
| `hcsr_runtime_v9_multi_output_resize_probe.gd` | 1–46 |
| `hcsr_newest_secondary_output_smoke.gd` | 1–88 |
| `hcsr_hidden_output_low_processor_smoke.gd` | 1–125 |
| `hcsr_multi_output_smoke.gd` | 1–387 |
| `hcsr_retained_transition_multi_output_smoke.gd` | 1–121 |
| **Subtotal** | **870** |

**Part 3 complete — 14 additional findings, HCSR-030 through HCSR-043.**

The next installment will cover `html_render_surface`, `html_view`, their frame scheduling, input routing, canvas integration and associated tests. This should allow me to establish the remaining details behind HCSR-031 and investigate whether ordinary HTML mutations, initial presentation, visibility changes or input events can experience similar same-frame problems.

The full review remains in progress. No files have been modified.

---

<a id="part-4"></a>

[Finding index](#finding-index) · [Coverage](HCSR_REVIEW_PROGRESS.md)

# HCSR review — Part 4

**Verdict — The current frame scheduling architecture is worth preserving, but the Godot integration contains several lifecycle problems that can undermine its same-frame guarantee.**

I have now reviewed the complete `HTMLView` and `HTMLRenderSurface` implementations, including their input handling, backend selection, presentation callbacks, viewport management and associated tests.

The most important discovery is that there are two separate decisions governing presentation. Godot decides what canvas commands to execute, and HCSR subsequently decides what the current document requires. Some operations assume those decisions have already been synchronized.

I also found a path that can discard accepted startup mutations, a problem with clearing live documents, and unnecessary work performed by every HTMLView, including views that never use backdrop filters.

## Review progress

Vendored libraries remain excluded.

| Metric | Part 4 | Cumulative |
|---|---:|---:|
| Files reviewed completely | 16 | 61 |
| Lines reviewed | 4,797 | 14,481 |
| First-party review scope | | 215,650 |
| **Completion** | | **6.72%** |
| Remaining lines | | 201,169 |
| New findings | 15 | 58 |

The pinned revisions remain Godot `605edc7359` and HCSR `cb8b96f8b4`.

I have continued the read-only review without launching the editor, building, executing tests or modifying files.

---

# 1. Follow-up from Part 3

<a id="hcsr-031-update"></a>

## HCSR-031 — First backdrop activation can miss the current frame

**Severity — High | Ordering now confirmed**

I investigated the complete Godot execution sequence behind this finding.

**Locations**

- [main.cpp — 5138–5170](main/main.cpp#L5138)
- [canvas_item.cpp — 144–181](scene/main/canvas_item.cpp#L144)
- [canvas_item.cpp — 541–552](scene/main/canvas_item.cpp#L541)
- [rendering_server_default.cpp — 445–455](servers/rendering/rendering_server_default.cpp#L445)
- [html_view.cpp — 593–607](modules/html_css/html_view.cpp#L593)
- [html_surface_hcsr_newest_backend.cpp — 958–963](modules/html_css/backend/html_surface_hcsr_newest_backend.cpp#L958)

The relevant sequence is:

```text
Godot script processing
        │
        ▼
Deferred message queue flush
        │
        ▼
CanvasItem::_redraw_callback()
        │
        ▼
HTMLView::NOTIFICATION_DRAW
        │
        ├── Select canvas preparation callback
        └── Record texture drawing command
        │
        ▼
RenderingServer::draw()
        │
        ▼
frame_pre_draw
        │
        ▼
HCSR prepares current document
        │
        └── Discovers whether backdrop input is required
        │
        ▼
Godot executes canvas commands
```

The callback selection happens using the previous value of `canvas_required`.

When HCSR subsequently discovers that the current frame requires a backdrop, calling `queue_redraw()` schedules a deferred update. Godot has already passed the normal message queue flush for that draw.

### Existing test coverage misses this case

[The first-frame smoke test — 137–155](modules/html_css/tests/hcsr_first_frame_smoke.gd#L137) enables the backdrop and waits eight frames before moving it.

That verifies the movement of an established backdrop.

It does not verify the first activation.

### Recommendation

Install the persistent preparation adapter whenever ordered backdrop submission is enabled.

Allow its existing render-thread guard to determine whether the current frame actually needs work.

I now consider the scheduling inconsistency established. The exact visual symptom still requires runtime reproduction.

---

# 2. Rendering and lifecycle defects

<a id="hcsr-044"></a>

## HCSR-044 — Switching backends can discard accepted startup mutations

**Severity — High | Confirmed control-flow defect**

**Locations**

- [html_view.cpp — 656–665](modules/html_css/html_view.cpp#L656)
- [html_render_surface.cpp — 254–271](modules/html_css/html_render_surface.cpp#L254)
- [html_surface_hcsr_newest_factory.cpp — 77–87](modules/html_css/backend/html_surface_hcsr_newest_factory.cpp#L77)
- [html_surface_hcsr_newest_backend.cpp — 1314–1349](modules/html_css/backend/html_surface_hcsr_newest_backend.cpp#L1314)

When a GPU HTMLView does not yet have valid viewport dimensions, the view can temporarily select the CPU backend.

Startup mutations are stored inside that backend.

When the view enters the tree with a valid size, Godot can replace the temporary CPU backend with a GPU backend.

The old backend is deleted.

Its pending mutations are deleted with it.

### Example

```gdscript
var view := HTMLView.new()

view.backend_preference = HTMLView.BACKEND_GPU_AUTO
view.size = Vector2(400, 200)
view.html = "<div id='title'>Loading</div>"

var result := view.set_element_text("title", "Ready")
assert(result == OK)

add_child(view)
```

On a configuration where entry into the tree selects a different backend, the final document can display `Loading` despite the mutation having returned `OK`.

The replacement backend receives the original document resource and presentation configuration. The pending mutation journal is not transferred.

### Why the existing tests miss it

The startup mutation test adds the view to the tree before applying the mutations.

[hcsr_newest_startup_mutations_smoke.gd — 17–25](modules/html_css/tests/hcsr_newest_startup_mutations_smoke.gd#L17)

By that point, backend selection has already occurred.

### Recommended correction

Move ownership of accepted startup mutations above the replaceable renderer backend.

`HTMLRenderSurface` is the natural owner.

Alternatively, defer creation of the temporary rendering backend while still accepting and validating document mutations through a backend-independent service.

The first rendered frame must include all accepted startup changes.

---

<a id="hcsr-045"></a>

## HCSR-045 — Clearing a live document can leave its previous pixels visible

**Severity — High | Confirmed missing invalidation path**

**Locations**

- [html_render_surface.cpp — 158–171](modules/html_css/html_render_surface.cpp#L158)
- [html_render_surface.cpp — 765–766](modules/html_css/html_render_surface.cpp#L765)
- [html_surface_hcsr_newest_backend.cpp — 800–808](modules/html_css/backend/html_surface_hcsr_newest_backend.cpp#L800)
- [html_surface_hcsr_newest_backend.cpp — 1106–1128](modules/html_css/backend/html_surface_hcsr_newest_backend.cpp#L1106)

Consider this ordinary operation.

```gdscript
view.document = null
```

The backend updates its document reference, clears pending mutations and marks the document dirty.

However, host-frame preparation immediately returns when the document is null.

```cpp
if (backend == nullptr ||
    document.is_null() ||
    !document->is_source_valid())
    return;
```

The placeholder path only updates the texture when:

```cpp
state->active_generation == 0
```

A previously rendered document has a nonzero generation.

There is consequently no normal path here that replaces its existing visible texture.

The old native scene also remains allocated until another rebuild or teardown.

### Consequences

- A removed document can remain visible.
- Previous backdrop information can survive.
- Secondary textures can continue exposing old content.
- Hit testing can still consult the old native scene.
- The previous document can retain renderer resources.

### Recommended correction

Introduce an explicit empty-document transition.

It should:

1. Cancel existing interactions.
2. Invalidate the current scene and document-dependent resources.
3. Clear or replace active presentation textures.
4. Clear published frame and backdrop metadata.
5. Produce a defined empty presentation for existing secondary outputs.

Keep temporary source-loading failures separate from deliberate document removal. An editor temporarily referencing a missing file may reasonably retain the previous picture.

---

<a id="hcsr-046"></a>

## HCSR-046 — A missing or invalid document can keep the rendering scheduler awake indefinitely

**Severity — High for idle applications | Confirmed scheduling defect**

**Locations**

- [html_render_surface.cpp — 765–766](modules/html_css/html_render_surface.cpp#L765)
- [html_view.cpp — 437–448](modules/html_css/html_view.cpp#L437)
- [html_view.cpp — 609–622](modules/html_css/html_view.cpp#L609)
- [html_surface_hcsr_newest_backend.cpp — 761–771](modules/html_css/backend/html_surface_hcsr_newest_backend.cpp#L761)

This is related to HCSR-045 but has an independent performance consequence.

Document and viewport changes set `needs_another_frame`.

The surface's preparation function returns before servicing that request when the document is missing or invalid.

The HTMLView subsequently evaluates:

```cpp
frame_render_pending =
    surface->has_pending_frame_request() ||
    surface->has_pending_output();
```

It then keeps internal processing enabled.

Internal processing requests another redraw.

### Feedback loop

```text
Document unavailable
        │
        ▼
Pending frame remains set
        │
        ▼
Internal processing requests redraw
        │
        ▼
Frame preparation exits early
        │
        └────────── Repeat
```

For an empty HTMLView, a cleared document, or a temporarily invalid resource, this can defeat low-processor-usage mode.

This is especially relevant to desktop applications and the Godot editor, where static interfaces should consume very little processing time.

### Recommended correction

Distinguish between pending executable work and waiting for an external document change.

An unavailable document should consume its current scheduling request and remain dormant until a relevant change occurs.

Add an idle test covering an empty view, a cleared live document and an invalid document source.

---

<a id="hcsr-047"></a>

## HCSR-047 — The first GPU presentation can retain the placeholder canvas command

**Severity — High | Strongly supported, runtime verification needed**

**Locations**

- [html_view.cpp — 598–606](modules/html_css/html_view.cpp#L598)
- [html_texture.cpp — 201–209](modules/html_css/html_texture.cpp#L201)
- [html_texture.cpp — 108–118](modules/html_css/html_texture.cpp#L108)
- [image_texture.cpp — 148–152](scene/resources/image_texture.cpp#L148)

HCSR has a stable texture proxy. That is a good mechanism for enabling a canvas command to continue working when the underlying render target changes.

However, the proxy is not used consistently.

When `HTMLTexture2D` contains an external GPU texture, `draw_rect()` submits the stable proxy RID.

When it contains the initial CPU or placeholder image, it delegates to:

```cpp
texture->draw_rect(...)
```

`ImageTexture::draw_rect()` submits its own internal texture RID.

### Potential sequence

1. The HTMLView initially contains a placeholder image.
2. Godot records a canvas command referencing that image's RID.
3. HCSR prepares its first GPU frame.
4. The stable proxy is redirected to the new GPU texture.
5. The old placeholder image is released.
6. The current canvas command still references the placeholder's RID.

This shares the timing problem identified in HCSR-031.

The raw HTML texture may already be correct while the composed Godot viewport displays an earlier or empty result.

### Recommended correction

Use the stable proxy RID for all three drawing methods, regardless of whether the current storage is CPU-backed or GPU-backed.

- `draw()`
- `draw_rect()`
- `draw_rect_region()`

Then verify both the raw texture and the composed viewport on the very first frame after adding an HTMLView.

---

<a id="hcsr-048"></a>

## HCSR-048 — Secondary output coordinate conversion can disagree with the actual CSS viewport

**Severity — Medium to high | Confirmed mathematical discrepancy**

**Locations**

- [html_view.cpp — 956–995](modules/html_css/html_view.cpp#L956)
- [html_view.cpp — 1086–1091](modules/html_css/html_view.cpp#L1086)
- [html_view_output.cpp — 59–75](modules/html_css/html_view_output.cpp#L59)

`VIEWPORT_SIZE_PHYSICAL_SIZE` intentionally ignores the configured `logical_size`.

It derives CSS layout dimensions from the hosting viewport.

Secondary output coordinate conversion, however, uses:

```cpp
owner->get_logical_size()
```

That returns the configured property.

### Example

```gdscript
view.logical_size = Vector2i(320, 180)
view.viewport_size_mode = HTMLView.VIEWPORT_SIZE_PHYSICAL_SIZE
```

Assume a 1920 × 1080 host window and a 960 × 540 secondary output.

The output center is `(480, 270)`.

| Calculation | Result |
|---|---|
| Actual CSS viewport center | `(960, 540)` |
| Current `output_to_logical()` result | `(160, 90)` |

An application using this method to route a 3D raycast into the HTML document can target a completely different element.

### Recommended correction

Expose a single authoritative effective logical viewport size.

Use it consistently for:

- CSS layout.
- Main presentation coordinate conversion.
- Secondary presentation coordinate conversion.
- Output aspect-ratio validation.
- Hit testing.
- Element rectangle conversion.

Keep the configured property available independently for Inspector serialization.

---

<a id="hcsr-049"></a>

## HCSR-049 — Changing viewport mode can invalidate existing output aspect ratios

**Severity — Medium | Confirmed missing validation**

**Locations**

- [html_view.cpp — 997–1011](modules/html_css/html_view.cpp#L997)
- [html_view.cpp — 1769–1777](modules/html_css/html_view.cpp#L1769)
- [html_view.cpp — 756–761](modules/html_css/html_view.cpp#L756)

The implementation carefully prevents changing `logical_size` to a different aspect ratio while secondary outputs exist.

It does not apply the same validation when the effective logical size changes through a viewport mode switch or a physical viewport resize.

### Example

An application creates a 16:9 interface and a 16:9 secondary output.

```gdscript
view.logical_size = Vector2i(1280, 720)
var output := view.create_output(Vector2i(640, 360))
```

It then switches to physical-size mode inside a square viewport.

The output remains 640 × 360, while the actual layout can become square.

The existing aspect-ratio guarantee has been bypassed.

### Recommended correction

Centralize effective viewport validation.

For existing outputs, define an explicit policy for a physical viewport whose aspect ratio changes. Possible approaches include preserving the original logical layout or using a defined content rectangle and corresponding input mapping.

Silently stretching the document is undesirable.

---

<a id="hcsr-050"></a>

## HCSR-050 — Public focus APIs are unimplemented in the current HCSR backend

**Severity — Medium to high for interactive forms | Confirmed**

**Locations**

- [html_view.cpp — 1980–1994](modules/html_css/html_view.cpp#L1980)
- [html_render_surface.cpp — 642–650](modules/html_css/html_render_surface.cpp#L642)
- [html_surface_backend.h — 162–163](modules/html_css/backend/html_surface_backend.h#L162)
- [html_surface_hcsr_newest_backend.h](modules/html_css/backend/html_surface_hcsr_newest_backend.h)
- [HTMLView.xml — 319–330](modules/html_css/doc_classes/HTMLView.xml#L319)

Godot publicly exposes:

```gdscript
view.focus_element("search")
view.blur_focused_element()
```

Both methods are documented.

Both are forwarded through `HTMLRenderSurface`.

The current HCSR backend has no overrides for these methods.

The inherited implementations return `ERR_UNAVAILABLE`.

### Visible consequences

Applications cannot reliably request:

- Initial input focus.
- Programmatic focus movement.
- Removal of focus styling.
- Activation of the expected text caret through these methods.
- Focus restoration after opening a dialog.

### Recommended correction

Connect these methods to the native focus system, including the appropriate focus state changes, CSS invalidation and caret updates within the current frame.

The native ABI already contains a focus-related input kind. Its exact suitability for targeted element focus should be established when reviewing the native input implementation.

---

<a id="hcsr-051"></a>

## HCSR-051 — Pointer interaction can survive document replacement

**Severity — Medium to high | Confirmed missing interaction reset, resulting activation requires reproduction**

**Locations**

- [html_view.cpp — 1290–1310](modules/html_css/html_view.cpp#L1290)
- [html_view.cpp — 1624–1627](modules/html_css/html_view.cpp#L1624)
- [html_view.cpp — 2164–2184](modules/html_css/html_view.cpp#L2164)
- [html_view.cpp — 2213–2245](modules/html_css/html_view.cpp#L2213)

The host remembers the pressed element and compares it against the release target.

When both targets have a stable native identifier, matching is based exclusively on that identifier.

```cpp
return p_pressed.stable_target_id ==
       p_released.stable_target_id;
```

Replacing the document does not explicitly reset the host's stored pointer interaction.

### Example

1. The user presses a button on page A.
2. An application replaces the document while the mouse is held.
3. Page B creates a button at the same position.
4. The user releases the mouse.

If the native object identifiers are reused across scene creation, the old press can be matched against the new document.

Even when identifiers differ, hover state can refer to an element belonging to the previous document.

### Recommended correction

Associate interaction targets with a document instance identifier.

Cancel active pointer and scrollbar interactions when replacing the document or backend.

The comparison should require both the same document instance and the same stable target.

I would avoid binding this to every visual generation, because normal animations and style changes should not cancel an otherwise valid press.

---

<a id="hcsr-052"></a>

## HCSR-052 — Reentrant hover callbacks can produce duplicate leave events or erase new interactions

**Severity — Medium | Confirmed unsafe event ordering**

**Location**

[html_view.cpp — 1348–1369](modules/html_css/html_view.cpp#L1348)

When the pointer leaves an element, the current host hover implementation emits the signal before clearing the previous state.

```cpp
_emit_pointer_phase(
    SNAME("leave"),
    pointer_hover_hit,
    ...
);

pointer_hover_active = false;
pointer_hover_hit = HTMLElementHit();
```

Godot signal handlers are allowed to execute application code immediately.

### Example

```gdscript
func _on_element_pointer_event(
        phase, id, action, button, payload):
    if phase == &"leave":
        view.cancel_pointer_interaction()
```

The cancellation handler can still observe the previous hover as active.

It can emit additional events for an interaction that was already ending.

A handler that starts another interaction can also have its state overwritten when control returns to `_update_host_pointer_hover()`.

Interestingly, `_end_host_pointer_interaction()` already handles this problem correctly by copying and clearing state before delivering callbacks.

[html_view.cpp — 1371–1394](modules/html_css/html_view.cpp#L1371)

### Recommended correction

Apply that same ordering consistently to hover transitions and mouse release operations.

This is a good opportunity to harmonize interaction state management without altering public event semantics.

---

# 3. Performance and unnecessary work

<a id="hcsr-053"></a>

## HCSR-053 — Every HTMLView constructs a backdrop shader and auxiliary Control

**Priority — Medium to high for applications with many views | Confirmed unnecessary allocation**

**Locations**

- [html_view.cpp — 771–799](modules/html_css/html_view.cpp#L771)
- [html_view.cpp — 2309–2320](modules/html_css/html_view.cpp#L2309)

Every `HTMLView` calls:

```cpp
_ensure_backdrop_filter_canvas();
```

That creates:

- A `Shader`.
- A `ShaderMaterial`.
- An internal `ColorRect`.
- Associated rendering resources.

The backdrop property defaults to false.

Additionally, GPU backends using ordered backdrop submission explicitly bypass this auxiliary rendering mechanism.

The implementation therefore creates these objects even when they will never be used.

### Example

For 100 HTMLViews that do not use the fallback backdrop canvas, the implementation creates 100 shader resources, 100 material resources and 100 additional Controls.

Godot or its graphics backend may internally share compiled shader code. The per-view objects and their initialization still exist.

### Recommended correction

Create the auxiliary canvas only after establishing that it is required.

```cpp
if (surface->uses_ordered_backdrop_submission() ||
        !backdrop_filter_enabled) {
    disable_existing_backdrop_if_needed();
    return;
}

_ensure_backdrop_filter_canvas();
```

Share the shader resource across views where applicable.

The existing shared premultiplied-alpha material demonstrates the appropriate lifetime management pattern.

---

<a id="hcsr-054"></a>

## HCSR-054 — A single presentation update can perform redundant backdrop and canvas refreshes

**Priority — Medium | Confirmed redundant invocation paths**

**Locations**

- [html_view.cpp — 437–441](modules/html_css/html_view.cpp#L437)
- [html_view.cpp — 667–671](modules/html_css/html_view.cpp#L667)
- [html_render_surface.cpp — 347–356](modules/html_css/html_render_surface.cpp#L347)
- [html_view.cpp — 593–600](modules/html_css/html_view.cpp#L593)

When presentation changes, `HTMLRenderSurface::consume_pending_output_state()` calls `_notify_changed()`.

That invokes `HTMLView::_surface_changed()`.

The callback performs:

```cpp
update_minimum_size();
_update_backdrop_filter_canvas();
queue_redraw();
```

Control then returns to `_frame_pre_draw()`, which again performs:

```cpp
_update_backdrop_filter_canvas();
queue_redraw();
```

The following drawing notification updates the backdrop canvas again.

Godot can coalesce repeated `queue_redraw()` requests. The preceding function calls and renderer state updates still occur.

### Additional overhead

The minimum size is derived from the document's default size when enabled. Ordinary hover animations and changes to HTML pixels generally do not change that property.

### Recommended correction

Separate notifications for:

- Document size changes.
- Presentation pixel changes.
- Backdrop configuration changes.
- Target replacement.

Only update minimum-size information when its inputs change.

Use one authoritative presentation notification for each completed frame.

---

<a id="hcsr-055"></a>

## HCSR-055 — Document and viewport updates repeatedly synchronize the entire backend state

**Priority — Medium | Confirmed redundant work**

**Locations**

- [html_render_surface.cpp — 51–74](modules/html_css/html_render_surface.cpp#L51)
- [html_render_surface.cpp — 100–106](modules/html_css/html_render_surface.cpp#L100)
- [html_render_surface.cpp — 158–171](modules/html_css/html_render_surface.cpp#L158)
- [html_render_surface.cpp — 319–333](modules/html_css/html_render_surface.cpp#L319)

Several setters call `_sync_backend_state()` and then immediately call `render_now()`.

`render_now()` calls `_sync_backend_state()` again.

Each synchronization updates or checks:

- Viewport dimensions.
- Device scale.
- Document reference.
- Background transparency.
- Background color.
- Placeholder background.
- Backdrop enablement.
- Main presentation suspension.
- Every presentation output binding.

Most of those operations individually acquire the backend mutex.

The intermediate setters often have equality checks, which is good. The method calls, locks and output traversal still happen.

### Recommended correction

Use a small configuration structure for values that belong together.

Apply the configuration once per actual change, with the backend comparing old and new values under one lock.

Retain full synchronization when creating or replacing a backend.

This is a low-risk harmonization opportunity.

---

<a id="hcsr-056"></a>

## HCSR-056 — Mouse interaction performs avoidable hit testing, allocations and string formatting

**Priority — Medium to high for input-heavy applications | Verified implementation cost**

**Locations**

- [html_view.cpp — 1348–1369](modules/html_css/html_view.cpp#L1348)
- [html_view.cpp — 2051–2075](modules/html_css/html_view.cpp#L2051)
- [html_view.cpp — 2162–2198](modules/html_css/html_view.cpp#L2162)
- [html_activation_engine.cpp — 33–64](modules/html_css/bridge/html_activation_engine.cpp#L33)
- [html_surface_hcsr_newest_backend.cpp — 1509–1551](modules/html_css/backend/html_surface_hcsr_newest_backend.cpp#L1509)

I found three related costs.

### A. Duplicate hit testing on initial press

The press path obtains a hit.

```cpp
const bool has_press_hit =
    _hit_test(html_position, pointer_press_hit);
```

If the pointer has not entered that target, it calls `_update_host_pointer_hover()`.

That function performs another hit test at the same position.

Each backend hit test can involve native calls, UTF-8 conversion, temporary vectors and attribute queries.

The already obtained hit could be passed to the hover handler.

### B. Building event payloads for every move

The host constructs a dictionary containing element metadata and a second attributes dictionary when delivering pointer phases.

This occurs even when application code has no listener interested in those events.

Applications using high-frequency mouse input can incur significant object and dictionary churn.

### C. Formatting disabled debug messages

Several input paths use:

```cpp
html_view_input_trace(vformat(...));
```

The `vformat()` expression executes before the trace function checks whether tracing is enabled.

Wheel, pan and mouse-button input can consequently perform diagnostic formatting even when tracing is disabled.

### Recommended correction

- Reuse the initial hit-test result.
- Separate lightweight internal hover state from public signal payload construction.
- Construct detailed payloads only when required.
- Guard string formatting at the call site.

I would preserve the ordering of actual input events. Coalescing input indiscriminately could break pointer phases, drag interactions and callbacks.

---

<a id="hcsr-057"></a>

## HCSR-057 — The active renderer reports scheduler counters that it never updates

**Priority — Medium | Confirmed diagnostic defect**

**Locations**

- [html_view.cpp — 431–549](modules/html_css/html_view.cpp#L431)
- [html_view.cpp — 1072–1083](modules/html_css/html_view.cpp#L1072)

The publicly exposed diagnostics include:

```text
submitted
no_visual_output
superseded_by_newer_revision
physical_pool_blocked
preparation_failed
submission_failed
```

Several corresponding counters are updated exclusively inside the alternative compilation branch:

```cpp
#ifdef HTML_CSS_USE_HCSR_NEWEST
    // Current scheduler
#else
    // Other scheduler
#endif
```

For the current renderer, the counters for preparation failures and submission failures are never incremented in that alternative scheduler code.

The newer backend does expose separate recovery and synchronization information, but a consumer inspecting the top-level counters may incorrectly conclude that no failures occurred.

There is a related issue with the `render_error` signal. The reviewed HTMLView implementation emits it for failed action callbacks, while several actual rendering failures are reported through engine error logging and backend diagnostics.

### Recommended correction

Define diagnostics according to events the active renderer actually observes.

| Counter | Recommended meaning |
|---|---|
| `preparations` | Scene preparation attempts |
| `recordings` | Completed command recording |
| `presentations` | Successfully published outputs |
| `preparation_failures` | Failed resource or scene preparation |
| `recording_failures` | Failed GPU or CPU rendering |
| `retries` | Recovery attempts |
| `same_frame_misses` | Requested presentation missing the expected host frame |

Remove obsolete counters or explicitly classify them as unavailable for the selected backend.

Accurate instrumentation is important before using existing measurements to justify architectural work.

---

# 4. Same-frame scheduling under low-processor mode

<a id="hcsr-058"></a>

## HCSR-058 — A late script mutation may fail to wake rendering during the current process frame

**Severity — High for desktop applications | Strongly supported, runtime reproduction needed**

**Locations**

- [html_view.cpp — 1615–1622](modules/html_css/html_view.cpp#L1615)
- [html_view.cpp — 609–622](modules/html_css/html_view.cpp#L609)
- [scene_tree.cpp — 1316–1323](scene/main/scene_tree.cpp#L1316)
- [main.cpp — 5164–5170](main/main.cpp#L5164)

This is particularly relevant to applications such as DeepDesktopGodot and ExtractAndTranslate.

The current `_queue_frame_render()` function performs:

```cpp
_note_frame_budget_request();
frame_render_request_generation++;
frame_render_pending = true;

if (is_inside_tree()) {
    set_process_internal(true);
}
```

The actual redraw request occurs in the internal processing notification.

In low-processor-usage mode, Godot can skip rendering entirely when `RenderingServer::has_changed()` is false.

### Potential sequence

```text
Frame N
  HTMLView currently idle
  HTMLView internal processing has already passed
  Later application script changes HTML
  HCSR marks a frame as pending
  No RenderingServer redraw has been requested yet
  Godot skips drawing

Frame N+1
  HTMLView internal processing wakes
  Redraw is requested
  HCSR finally prepares and presents the mutation
```

Whether another unrelated Godot change happens to wake rendering determines whether this symptom becomes visible.

### Recommended correction

On transition from idle to pending, immediately request the necessary redraw.

For example, conceptually:

```cpp
void HTMLView::_queue_frame_render() {
    _note_frame_budget_request();
    frame_render_request_generation++;

    const bool was_pending = frame_render_pending;
    frame_render_pending = true;

    if (is_inside_tree()) {
        set_process_internal(true);

        if (!was_pending) {
            RenderingServer::get_singleton()->request_redraw();
        }
    }
}
```

The precise implementation should account for visible canvas changes and secondary-output-only rendering.

Scene preparation would still occur at `frame_pre_draw`, after all scripts have finished.

### Existing test limitation

The hidden-output low-processor smoke test allows up to four process loops for several changes.

[hcsr_hidden_output_low_processor_smoke.gd — 31–40](modules/html_css/tests/hcsr_hidden_output_low_processor_smoke.gd#L31)

That is useful for detecting stalls. It permits the one-frame delay being investigated here.

---

# 5. Assessment of existing tests

I want to highlight several tests that are genuinely useful.

## First-frame rendering test

[hcsr_first_frame_smoke.gd](modules/html_css/tests/hcsr_first_frame_smoke.gd)

This is the strongest rendering correctness test I have reviewed so far.

It checks:

- The exact host frame.
- The first composed image after mutation.
- Specific expected pixels.
- Whether that image differs from the previous presentation.
- Whether that image remains identical after settling.

The combination is excellent.

I would expand this existing test with the following cases.

| Additional case | Finding covered |
|---|---|
| First-ever visible HTMLView frame | HCSR-047 |
| Enable a previously absent backdrop | HCSR-031 |
| Remove the final backdrop | HCSR-030 |
| Mutate before entering the scene tree | HCSR-044 |
| Clear a live document | HCSR-045 |
| Resize while changing backdrop configuration | HCSR-031, HCSR-037 |
| Change device scale during animation | HCSR-035 |
| Mutate an idle view in low-processor mode | HCSR-058 |

## Startup mutations

[hcsr_newest_startup_mutations_smoke.gd](modules/html_css/tests/hcsr_newest_startup_mutations_smoke.gd)

The implementation checks several important cases, including dependent mutations, renamed elements, replacement documents and ordered form writes.

The explicit A → B → A form-state test is particularly valuable. I had considered whether the form setter equality optimization could lose the final write, but the existing test and backend's pending-state handling provide sufficient evidence to leave that concern unreported for now.

## Pointer cancellation

[hcsr_pointer_cancel_target_smoke.gd](modules/html_css/tests/hcsr_pointer_cancel_target_smoke.gd)

This test correctly distinguishes the pressed element from the currently hovered element.

I would preserve those semantics while addressing reentrant callbacks and document replacement.

---

# 6. Other observations requiring later investigation

These are not included in the 15 new findings.

### CPU fallback backdrop accuracy

The auxiliary Godot backdrop shader approximates blur through mip-level selection, takes the maximum blur radius and applies other color operations afterward.

It also applies rounded geometry to mask coverage.

This potentially creates accuracy differences for:

- Multiple blur operations.
- Ordered filter chains.
- Overlapping backdrop regions.
- Masks already containing rounded coverage.
- Nonuniform scaling.

However, the current GPU renderer bypasses this shader, and I want to establish exactly which supported configurations still execute it before counting these as active rendering defects.

### Keyboard behavior

The Godot-to-HCSR key mapping is narrow.

I will compare it with the managed input ABI before classifying missing navigation, text editing and key-repeat behavior.

### Backend replacement and external texture references

The surface recreates secondary outputs during backend replacement. A material that retained a previous backend's texture may continue holding the orphaned proxy.

The expected stability contract across explicit backend changes needs further examination.

---

# 7. Architectural recommendation after Part 4

There is now enough evidence to identify a specific improvement to the same-frame architecture.

## Keep the existing frame boundary

Preparing the document after script execution through `frame_pre_draw` is a good design.

I would keep it.

## Make persistent canvas commands independent of changing renderer state

The current architecture sometimes requires rebuilding Godot canvas commands after HCSR has already decided what the current presentation requires.

That dependency should be eliminated wherever possible.

```text
Persistent Godot canvas configuration
├── Stable texture proxy
├── Persistent preparation adapter
└── Shared default material
            │
            ▼
Current-frame HCSR preparation
├── Resolve document changes
├── Resolve raster demand
├── Prepare geometry and resources
└── Determine backdrop requirements
            │
            ▼
Current-frame canvas execution
├── Execute preparation when required
├── Render current presentation
└── Publish completed metadata
```

The static canvas configuration would remain valid through ordinary HTML changes, target replacement, backdrop activation and resource transitions.

This approach could improve both latency reliability and CPU overhead.

## Move document-dependent state above renderer replacement

The current backend owns more than rendering resources.

It also owns pending document mutations, input state and scene lifetime.

I would establish clearer ownership boundaries.

| State | Recommended owner |
|---|---|
| HTML document resource | Render surface |
| Accepted startup mutations | Render surface |
| Effective viewport configuration | Render surface |
| Document instance identity | Render surface |
| Public presentation identity | Render surface |
| Native scene execution | HCSR runtime |
| Raster resources | Renderer and shared atlas |
| GPU targets | Renderer |
| API-specific submission | Renderer backend |

This does not require introducing asynchronous scene processing or an extra frame of presentation latency.

---

# 8. Priority for future fixes

| Priority | Finding | Expected benefit |
|---:|---|---|
| 1 | HCSR-031 — First backdrop activation | Same-frame correctness |
| 2 | HCSR-047 — Placeholder canvas RID | First-frame correctness |
| 3 | HCSR-044 — Lost startup mutations | Application reliability |
| 4 | HCSR-045 — Clearing live documents | Rendering correctness |
| 5 | HCSR-046 — Pending invalid documents | Idle CPU/GPU usage |
| 6 | HCSR-058 — Late mutation wakeup | Desktop interaction latency |
| 7 | HCSR-048 — Output coordinates | 3D and secondary output accuracy |
| 8 | HCSR-051 — Interaction after replacement | Input correctness |
| 9 | HCSR-052 — Reentrant hover callbacks | Interaction reliability |
| 10 | HCSR-050 — Missing focus implementation | Form functionality |
| 11 | HCSR-053 — Unused backdrop resources | Initialization and memory |
| 12 | HCSR-054 — Duplicate refreshes | CPU overhead |
| 13 | HCSR-055 — Repeated synchronization | Locking and CPU overhead |
| 14 | HCSR-056 — Input allocations | Interaction performance |
| 15 | HCSR-049 — Output aspect validation | Output consistency |
| 16 | HCSR-057 — Diagnostic counters | Measurement reliability |

HCSR-031 remains an existing finding from Part 3 and is not counted twice.

---

# 9. Exact coverage ledger

### Godot presentation and scheduling

Directory — [modules/html_css](modules/html_css)

| File | Lines reviewed |
|---|---:|
| `html_render_surface.cpp` | 1–806 |
| `html_render_surface.h` | 1–176 |
| `html_view.cpp` | 1–2,336 |
| `html_view.h` | 1–292 |
| **Subtotal** | **3,610** |

### Backend contracts and activation

| File | Lines reviewed |
|---|---:|
| `backend/html_surface_backend.h` | 1–175 |
| `backend/html_surface_backend_factory.h` | 1–27 |
| `backend/html_surface_hcsr_newest_factory.cpp` | 1–87 |
| `bridge/html_activation_engine.cpp` | 1–64 |
| `bridge/html_activation_engine.h` | 1–49 |
| **Subtotal** | **402** |

### Regression tests

Directory — [modules/html_css/tests](modules/html_css/tests)

| File | Lines reviewed |
|---|---:|
| `hcsr_first_frame_smoke.gd` | 1–171 |
| `hcsr_newest_startup_mutations_smoke.gd` | 1–147 |
| `hcsr_pointer_phase_smoke.gd` | 1–104 |
| `hcsr_newest_pointer_leave_smoke.gd` | 1–58 |
| `hcsr_pointer_cancel_target_smoke.gd` | 1–87 |
| `hcsr_viewport_size_modes_smoke.gd` | 1–106 |
| `hcsr_frame_budget_smoke.gd` | 1–112 |
| **Subtotal** | **785** |

**Part 4 complete — 15 new findings, HCSR-044 through HCSR-058.**

The next installment will concentrate on the document resource, asset provider, stylesheet resolution, text shaping, font management and their associated cache invalidation paths. I want to determine how much unnecessary work occurs before HCSR reaches the raster atlas, and whether font fallback, resource replacement or scaling can produce incorrect text geometry.

**Overall progress is 6.72%, with 201,169 first-party lines remaining.** No files have been changed.

---

<a id="part-5"></a>

[Finding index](#finding-index) · [Coverage](HCSR_REVIEW_PROGRESS.md)

# HCSR review — Part 5 — Invalidation, mutations and publication

**Verdict — The architecture already has a good foundation for incremental rendering. The largest optimization opportunity identified so far is eliminating unnecessary document-wide work that occurs before the renderer reaches its incremental publication system.**

This installment was particularly interesting. Several operations that appear to be localized optimizations still perform work proportional to the entire document.

I also found a concrete CSS selector invalidation defect, an inconsistency in stylesheet replacement, and situations where unrelated changes in the same mutation batch can cause unnecessary invalidation.

The encouraging part is that these can largely be addressed while preserving your synchronous architecture and the existing rendering model.

## Review progress

| Metric | Part 5 | Cumulative |
|---|---:|---:|
| Files reviewed completely | 9 | 70 |
| Lines reviewed | 2,744 | 17,225 |
| First-party review scope | | 215,650 |
| **Completion** | | **7.99%** |
| Remaining lines | | 198,425 |
| New findings | 13 | 71 |

Vendored libraries remain excluded. I also inspected relevant portions of the native exports, document compiler, paint packet builder, transform system and input system to verify the findings. Those additional files have not been counted as completed.

No files have been modified or built.

---

# 1. How the managed rendering pipeline actually works

One correction to my earlier assessment is that `SceneRuntime.cs` is primarily a registry of scene instances and document sources.

The main production frame execution path used by Godot is implemented in [Exports.cs — 706–846](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.cs#L706).

The following is the current execution sequence.

```text
Godot frame_pre_draw
        │
        ▼
Native SceneStep
        │
        ├── Update animation time
        ├── Apply environment changes
        ├── Flush pending DOM mutations
        │       ├── Resolve form ownership
        │       ├── Resolve CSS dependencies
        │       ├── Compare computed styles
        │       ├── Update layout if required
        │       ├── Update transforms if required
        │       └── Update semantics
        │
        ├── Resolve image metadata
        ├── Process queued input
        ├── Resize viewport if required
        ├── Process pending scroll requests
        ├── Advance scrolling
        ├── Advance animations
        │
        ▼
ScenePaintPacketBuilder
        │
        ├── Unchanged
        ├── Placement
        ├── Appearance
        └── Rebuild
        │
        ▼
Native packet construction or reuse
        │
        ▼
Godot rendering backend
```

The publication system has four distinct routes.

| Route | Purpose | Relative expected cost |
|---|---|---|
| `Unchanged` | Reuse the existing packet | Very low |
| `Placement` | Refresh placement while retaining drawing definitions | Low |
| `Appearance` | Replace affected drawing records | Moderate |
| `Rebuild` | Reconstruct the drawing schedule | Highest |

The route selection is implemented in [ScenePublicationWork.cs — 30–52](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePublicationWork.cs#L30).

**The important discovery is that HCSR can spend considerable CPU time before it even reaches the `Unchanged` decision.**

That distinction matters when interpreting cache hit rates and rendering benchmarks.

---

# 2. Rendering correctness defects

<a id="hcsr-059"></a>

## HCSR-059 — Interactive CSS selectors can fail when multiple adjacent sibling combinators are involved

**Severity — High | Confirmed algorithmic defect**

**Locations**

- [SceneIncrementalStyles.cs — 356–406](thirdparty/hcsr_newest/src/Renderer.Scene/SceneIncrementalStyles.cs#L356)
- [SceneStructuralStyles.cs — 186–203](thirdparty/hcsr_newest/src/Renderer.Scene/SceneStructuralStyles.cs#L186)
- [SceneDocumentCompiler.cs — 2908–2939](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L2908)

This is the clearest rendering defect in this installment.

Consider the following HTML.

```html
<div class="trigger">Hover me</div>
<div class="separator"></div>
<div class="panel">Panel</div>
```

```css
.panel {
    background: red;
}

.trigger:hover + .separator + .panel {
    background: green;
}
```

The full selector matcher understands the complete selector.

However, when hover changes, the incremental style system determines which elements might need to be reconsidered.

For the `+` combinator, it only visits the immediately following sibling and that sibling's descendants.

```csharp
if (next == "+")
{
    var sibling = NextElementSibling(
        siblings, ref siblingIndex);

    if (sibling is not null)
        foreach (var candidate in sibling.TraverseDepthFirst())
            yield return candidate;
}
```

In this example, it visits `.separator`.

It does not reach `.panel`.

The actual target of the CSS rule can therefore remain red even though the selector now matches.

### Why this is particularly interesting

The structural style system already contains a solution to essentially the same problem.

Its implementation explicitly recognizes that subsequent combinators can reach additional siblings.

```csharp
// Later combinators may reach further siblings
// (.a + .b + .c).
```

Consequently, a class-based version of the same interaction can behave differently from a hover-based version.

```css
.trigger.active + .separator + .panel {
    background: green;
}
```

### Recommended correction

Unify the candidate traversal logic used by structural and interactive style invalidation.

As an immediate correctness fix, conservatively visit subsequent siblings when the selector contains further combinators.

The longer-term implementation should follow the actual remaining selector chain, allowing it to stop as soon as the possible subject set is exhausted.

Add tests for:

```css
.a:hover + .b + .c
.a:focus + .b ~ .c
.a:checked + .b + .c
.a:hover + .b + .c .child
```

Test both entering and leaving the matching state.

This is an excellent example of why harmonizing equivalent subsystems is valuable.

---

<a id="hcsr-060"></a>

## HCSR-060 — Replacing a stylesheet can modify the wrong stylesheet

**Severity — High | Confirmed identity defect**

**Location**

[SceneMutationSystem.cs — 633–663](thirdparty/hcsr_newest/src/Renderer.Scene/SceneMutationSystem.cs#L633)

The stylesheet replacement API targets a `<style>` element by its identifier.

However, after locating that element, the implementation searches the stylesheet collection using the previous CSS contents.

```csharp
var sheetIndex = Array.FindIndex(
    sheets,
    sheet => (sheet.AuthoredCss ?? sheet.Css) == previousCss
);
```

This assumes that stylesheet contents uniquely identify their owner.

They do not.

### Example

```html
<style id="first">
.box { background: red; }
</style>

<style id="second">
.box { background: red; }
</style>

<div class="box"></div>
```

The application calls:

```gdscript
view.replace_stylesheet_text(
    "second",
    ".box { background: blue; }"
)
```

The intended stylesheet is the second one.

The implementation can replace the first matching stylesheet instead.

The unchanged second stylesheet then overrides the replacement because it occurs later in cascade order.

| Sheet | Intended result | Possible current result |
|---|---|---|
| First | Red | Blue |
| Second | Blue | Red |
| Final rendered color | **Blue** | **Red** |

The text stored in the DOM can also disagree with the actual stylesheet collection.

### Recommended correction

Associate each stylesheet with a stable source identity.

For embedded stylesheets, preserve the owning scene object identifier or another stable stylesheet identifier during compilation.

Use content equality for sharing immutable parsed data. Use ownership identity for mutation.

That distinction would allow identical stylesheets to share compiled data safely while preserving their independent cascade positions.

---

<a id="hcsr-061"></a>

## HCSR-061 — Updating an initially empty stylesheet can terminate rendering

**Severity — High | Confirmed exception path, parser representation requires verification**

**Locations**

- [SceneMutationSystem.cs — 640–645](thirdparty/hcsr_newest/src/Renderer.Scene/SceneMutationSystem.cs#L640)
- [Exports.cs — 1075–1077](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.cs#L1075)
- [Exports.cs — 1091–1139](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.cs#L1091)

Consider a document with a reserved dynamic stylesheet.

```html
<style id="theme"></style>
```

This is a natural pattern for an application intending to inject its theme later.

```gdscript
view.replace_stylesheet_text(
    "theme",
    "body { background: #222; }"
)
```

The implementation contains:

```csharp
if (textNodes.Length == 0)
    throw new InvalidOperationException(
        "The style element has no text node."
    );
```

The native mutation validation only checks whether the target is a style element.

If the HTML parser represents an empty style element without a text child, the mutation passes target validation and subsequently throws during application.

The native scene step converts that exception into a scene failure. The Godot backend can then treat it as terminal.

### Recommended correction

Allow an empty stylesheet to acquire its first text node.

Register the replacement at the original stylesheet's cascade position.

If a particular stylesheet cannot be changed, reject that individual operation with a recoverable diagnostic.

An ordinary dynamic theme update should never freeze the entire document.

---

<a id="hcsr-062"></a>

## HCSR-062 — Changing an option's displayed text can leave its submitted value stale

**Severity — Medium to high | Confirmed inconsistent state update**

**Locations**

- [SceneDocumentCompiler.cs — 410–456](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L410)
- [SceneMutationSystem.cs — 337–368](thirdparty/hcsr_newest/src/Renderer.Scene/SceneMutationSystem.cs#L337)
- [SceneMutationSystem.cs — 159–199](thirdparty/hcsr_newest/src/Renderer.Scene/SceneMutationSystem.cs#L159)

During initial compilation, an option without an explicit value derives its value from its label.

```csharp
values[index] =
    element.Attributes.TryGetValue("value", out var value)
        ? value ?? string.Empty
        : labels[index];
```

When the option's text changes later, `RefreshOptionLabel()` updates its displayed label and the select's list of option labels.

It does not update the corresponding implicit option value.

### Example

```html
<select id="language">
    <option id="en">English</option>
    <option id="fr">French</option>
</select>
```

```gdscript
view.set_element_text("en", "English (US)")
```

The displayed text can become `English (US)` while the internal value remains `English`.

A later selection request using the visible text can fail to find the option.

The selected control's reported value may also remain stale.

### Recommended correction

Create a single option-state refresh operation that updates:

- Display label.
- Explicit or implicit value.
- Selected control value.
- Relevant form selector state.
- Accessibility state.
- Intrinsic layout demand.

Preserve explicitly authored values.

A mutated document and a newly compiled equivalent document should produce the same result.

---

<a id="hcsr-063"></a>

## HCSR-063 — The style invalidation cache can reuse an incorrect classification for `offset-path`

**Severity — Medium to high | Confirmed incomplete cache dependency, visual impact needs reproduction**

**Locations**

- [SceneInvalidation.cs — 360–375](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInvalidation.cs#L360)
- [SceneInvalidation.cs — 406–421](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInvalidation.cs#L406)
- [ScenePositioningSystem.cs — 19–30](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePositioningSystem.cs#L19)

The style classifier caches decisions using:

```csharp
ClassificationKey(
    string Property,
    CssValue? Before,
    CssValue? After,
    bool DefinitePositioned
)
```

Several properties bypass this cache because their invalidation requirements depend on the element's descendants.

The excluded properties include:

```csharp
"transform"
"translate"
"rotate"
"scale"
"perspective"
"filter"
"backdrop-filter"
"will-change"
```

However, `offset-path` is missing.

Further down, the classifier explicitly recognizes that changing `offset-path` can establish a containing block.

It can then call:

```csharp
HasOutOfFlowDescendant(node)
```

That result depends on the individual node and cannot be determined from the current cache key.

### Example

Two elements receive the same motion-path declaration in one mutation.

```html
<div class="card"></div>

<div class="card">
    <div style="position:absolute;width:50%"></div>
</div>
```

The first has no absolutely positioned descendants.

The second does.

If the first classification is reused for the second, the necessary subtree layout invalidation can be omitted from that decision.

Subsequent transform processing may compensate for some positioning changes, but a containing-block size change can require actual layout.

### Recommended correction

Include `offset-path` in the hierarchy-dependent classification path.

More generally, define the dependency characteristics next to the classification rule itself so adding a new property does not require updating an independent exclusion list elsewhere.

---

# 3. Major optimization findings

<a id="hcsr-064"></a>

## HCSR-064 — Every nonempty DOM mutation batch triggers a document-wide image scan

**Priority — Very high | Confirmed unnecessary traversal**

**Locations**

- [Exports.cs — 1135–1139](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.cs#L1135)
- [Exports.cs — 746–749](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.cs#L746)
- [HostImageResolver.cs — 81–114](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/HostImageResolver.cs#L81)

This is one of the most promising optimizations identified across all five installments.

At the end of the pending mutation flush, the native implementation unconditionally performs:

```csharp
state.NeedsImageMetadataRefresh = true;
```

The next step consequently calls the host image resolver.

The resolver performs:

```csharp
foreach (var node in scene.TraverseDepthFirst())
{
    if (!node.TryGet<ReplacedContentComponent>(out var replaced)
        || ...)
        continue;

    ...
}
```

It walks the whole document.

Already resolved images are correctly skipped, so this does not mean every image is decoded again. The entire tree traversal and component checking still take place.

### Operations that can trigger the scan

```gdscript
view.set_element_text("clock", "15:32:41")
```

```gdscript
view.set_element_style("button", "background: blue")
```

```gdscript
view.set_form_control_value("search", "hello")
```

Even a batch containing only unchanged or rejected mutations can reach the metadata refresh assignment.

### Theoretical cost

Assume a document with 20,000 scene objects.

| Mutation batches per second | Scene-object visits per second |
|---:|---:|
| 1 | 20,000 |
| 10 | 200,000 |
| 60 | 1,200,000 |
| 144 | 2,880,000 |

These visits occur solely for image discovery, potentially in a document without any images.

### Recommended correction

Maintain a scene-owned collection of image nodes requiring metadata resolution.

Populate it when:

- An image is created.
- An image source changes.
- A relevant resource base changes.
- An image's metadata is explicitly invalidated.
- A newly generated content object requires image metadata.

The existing `RefreshImageSource()` method already provides a natural place to register changed sources.

Keep a full discovery pass during initial document creation and as a conservative recovery path.

This preserves same-frame metadata resolution and can reduce unchanged image discovery work from **O(total document objects)** to **O(changed images)**.

---

<a id="hcsr-065"></a>

## HCSR-065 — Every style-changing transaction performs a document-wide details-element scan

**Priority — Very high | Confirmed unnecessary traversal**

**Locations**

- [SceneMutationSystem.cs — 832](thirdparty/hcsr_newest/src/Renderer.Scene/SceneMutationSystem.cs#L832)
- [SceneHtmlElementBehaviorSystem.cs — 9–22](thirdparty/hcsr_newest/src/Renderer.Scene/SceneHtmlElementBehaviorSystem.cs#L9)

After resolving styles, the mutation system always calls:

```csharp
SceneHtmlElementBehaviorSystem.ApplyRenderingState(scene);
```

That function iterates over every object in the scene.

```csharp
foreach (var details in scene.ObjectsInTreeOrder)
{
    if (!details.TryGet<DetailsStateComponent>(out var state)
        || state.Open)
        continue;

    ...
}
```

Its purpose is to hide the appropriate content of closed `<details>` elements.

That behavior is important. The traversal is unnecessarily broad.

### Example

A large application contains 15,000 scene objects and no `<details>` elements.

A button changes its hover state.

Even if the incremental style classifier determines that there are no relevant hover rules, the style transaction can still execute this scan.

### Recommended correction

Maintain a collection of live `<details>` elements, or preferably closed details elements affected by the current style operation.

A particularly cheap initial improvement would be:

```csharp
if (scene.ClosedDetailsCount == 0)
    return;
```

Then progressively narrow updates to details owners whose rendered child state may have changed.

This optimization has a very favorable potential benefit-to-risk ratio.

---

<a id="hcsr-066"></a>

## HCSR-066 — Changing one CSS class takes a complete computed-style snapshot of the document

**Priority — Very high | Confirmed document-wide work**

**Locations**

- [SceneStructuralStyles.cs — 20–22](thirdparty/hcsr_newest/src/Renderer.Scene/SceneStructuralStyles.cs#L20)
- [SceneInvalidation.cs — 219–238](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInvalidation.cs#L219)
- [SceneStructuralStyles.cs — 143–151](thirdparty/hcsr_newest/src/Renderer.Scene/SceneStructuralStyles.cs#L143)
- [SceneInvalidation.cs — 288–340](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInvalidation.cs#L288)

Consider the following simple application.

```css
.button {
    background: gray;
}

.button.active {
    background: green;
}
```

```gdscript
view.set_element_attribute(
    "button",
    "class",
    "button active"
)
```

The structural style resolution path begins with:

```csharp
var before = SceneComputedStyleSnapshot.Capture(scene);
```

That captures the entire scene.

The snapshot constructs a dictionary of computed styles and a set of object identifiers.

After resolving the selected style subjects, the implementation compares against the entire scene again.

There is already an optimization for property maps sharing underlying values, which is good. It avoids deeply comparing every property of every unchanged node.

However, it does not eliminate:

- Full scene traversal.
- Object identifier collection.
- Creation of snapshot entries.
- Construction of property-map wrappers.
- Full scene comparison.
- Temporary dictionaries and hash sets.

### The surprising consequence

An inline style change and an equivalent class change can have substantially different CPU costs.

```gdscript
view.set_element_style(
    "button",
    "background:green"
)
```

versus:

```gdscript
view.set_element_attribute(
    "button",
    "class",
    "button active"
)
```

The inline style path already has a more localized snapshot mechanism.

### Recommended correction

Determine the potentially affected subjects before capturing the snapshot.

Capture previous values for that dependency set only.

Keep conservative full-scene handling for selectors and generated content whose effects cannot yet be bounded safely.

In particular, preserve correctness for:

- `:has()`.
- Sibling combinators.
- Counters.
- Generated content.
- Inheritance.
- Container queries.
- Structural selectors.

This is potentially a major improvement for application interfaces that rely heavily on toggling CSS classes.

---

<a id="hcsr-067"></a>

## HCSR-067 — Class and attribute invalidation repeatedly search the entire document for already-known nodes

**Priority — High | Confirmed algorithmic inefficiency**

**Location**

[SceneStructuralStyles.cs — 91–128](thirdparty/hcsr_newest/src/Renderer.Scene/SceneStructuralStyles.cs#L91)

The implementation already knows which object identifiers changed.

```csharp
changedClasses
changedAttributes
```

It also has access to a scene-wide object lookup table.

Nevertheless, for each relevant selector compound, it performs:

```csharp
foreach (var changed in objects.Where(
    node => changedClasses.ContainsKey(node.Id)))
```

The equivalent operation occurs for attribute changes.

This scans the object array once for every relevant compound.

### Example

A document contains:

- 10,000 objects.
- 100 CSS selector compounds depending on `.active`.
- One button whose class changed.

The implementation can perform approximately one million object identifier membership checks just to rediscover the same changed button.

The actual selector matching and style computation costs are additional.

### Recommended correction

Resolve the changed object identifiers once.

Conceptually:

```csharp
var changedNodes = changedClasses.Keys
    .Where(scene.ObjectsById.ContainsKey)
    .Select(id => scene.ObjectsById[id])
    .ToArray();
```

Then process the changed nodes directly.

A subsequent improvement would index selector dependencies by class and attribute name so unrelated rules need not be searched either.

The first improvement is particularly attractive because it can preserve the existing candidate-selection algorithm.

---

<a id="hcsr-068"></a>

## HCSR-068 — Interactive pseudo-element rules can scan the entire document twice per rule

**Priority — High | Confirmed algorithmic cost**

**Location**

[SceneIncrementalStyles.cs — 272–307](thirdparty/hcsr_newest/src/Renderer.Scene/SceneIncrementalStyles.cs#L272)

The interactive pseudo-element path temporarily restores previous interaction states and evaluates matching rules against every scene object.

It then restores the new interaction states and performs the complete evaluation again.

```csharp
foreach (var rule in rules)
    foreach (var node in objects)
        if (Matches(node, rule))
            ...
```

This happens twice.

### Example

```css
.button:hover::before {
    background: red;
}

.card:hover::after {
    opacity: 1;
}
```

Suppose a document has 20,000 objects and 20 relevant pseudo-element rules.

The candidate evaluation can reach approximately 800,000 object-rule checks per interaction transaction.

That is before accounting for the internal cost of selector matching.

### Recommended correction

Use the same candidate-subject discovery system as ordinary interactive selectors.

Pseudo-elements still require special handling when generated content appears or disappears, but the operation that identifies potential owners can be shared.

I would also distinguish between:

- Existing pseudo-elements changing appearance.
- Pseudo-elements changing layout.
- Pseudo-elements being created or removed.

A color change on an existing `::before` element should ideally avoid a complete generated-content reconstruction.

---

<a id="hcsr-069"></a>

## HCSR-069 — Unrelated mutations in one transaction can contaminate each other's invalidation domains

**Priority — High | Confirmed over-invalidation**

**Location**

[SceneMutationSystem.cs — 784–859](thirdparty/hcsr_newest/src/Renderer.Scene/SceneMutationSystem.cs#L784)

The mutation system collects two broad pieces of information.

- The set of affected objects.
- The combined set of dirty domains.

It subsequently applies the common domains to the affected objects.

```csharp
foreach (var objectId in affectedObjects)
    invalidation.Mark(objectId, commonDirectDomains);
```

The style-derived path follows a similar pattern.

### Example

An application batches three changes.

| Object | Actual change | Necessary work |
|---|---|---|
| A | Background color | Paint |
| B | Transform | Placement |
| C | Pointer events | Hit testing |

The combined style invalidation contains paint, transformation and hit-testing work.

That combination can be assigned to all three objects.

| Object | Paint | Transform | Hit test |
|---|---:|---:|---:|
| A | Required | Unnecessary | Unnecessary |
| B | Unnecessary | Required | Required |
| C | Unnecessary | Unnecessary | Required |

The implementation does track more precise sets for certain layout changes, which limits some of the impact.

However, drawing revision tracking and transform-source selection can still receive overly broad object sets.

### Recommended correction

Preserve the association between affected objects and their independently classified products.

For example:

```csharp
struct ObjectInvalidation
{
    public SceneObjectId Object;
    public SceneDirtyDomain Domains;
}
```

Retain a combined domain mask for quickly determining which processing stages must run.

Use the per-object masks when determining which elements those stages should process.

This is particularly valuable because mutation batching should improve performance. Currently, combining unrelated operations can partially undermine that benefit.

---

<a id="hcsr-070"></a>

## HCSR-070 — Localized publication splices still traverse the complete drawing list

**Priority — Medium to high | Confirmed algorithmic cost**

**Locations**

- [ScenePublicationPages.cs — 20–31](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePublicationPages.cs#L20)
- [ScenePublicationPages.cs — 116–150](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePublicationPages.cs#L116)
- [ScenePaintPacket.cs — 448–458](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L448)

The renderer uses immutable publication pages containing up to 64 records.

This is a good architecture for sharing unchanged data.

However, after a localized insertion or removal, the implementation iterates over every resulting page.

For each drawing page, it calls:

```csharp
var summary = page.SurfaceSummary();
```

`SurfaceSummary()` loops over every draw in that page to determine the number of surfaces and the first vertex.

As a result, a small splice can still visit every drawing record in the document.

### Example

A document contains 100,000 drawing records.

Opening a small dropdown adds 20 records.

The immutable records can remain shared, but recalculating page summaries can still examine approximately 100,000 existing records.

### Recommended correction

Store the following information in each immutable page.

```csharp
int SurfaceCount;
int FirstSurfaceVertex;
```

Compute it when constructing or finalizing that page.

Reuse the summary for unchanged pages and recalculate it when a page is copied, modified or sliced.

For 100,000 records and a page capacity of 64, that could reduce this particular operation from roughly 100,000 record examinations to about 1,563 page-summary reads.

That is a theoretical reduction in work for the summary calculation, not a predicted 64× renderer improvement.

The design already caches resource identities at page level. Surface summaries fit naturally into the same ownership model.

---

<a id="hcsr-071"></a>

## HCSR-071 — Publication pages can retain oversized backing arrays and become fragmented after repeated edits

**Priority — Medium | Confirmed storage behavior, practical impact requires measurement**

**Location**

[ScenePublicationPages.cs — 39–50, 58–76 and 116–162](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePublicationPages.cs#L39)

Surface-instance storage initially uses one contiguous array.

```csharp
FullStorage = source.ToArray();
```

Each surface page references the relevant part of that array.

When a surface page is sliced, the new page continues referencing the original array.

```csharp
return new(
    Values,
    Offset + offset,
    length,
    VertexOffset
);
```

The implementation deliberately copies material records during slicing to avoid retaining removed raster assets. That is a good decision.

However, surface-coordinate records can keep a much larger original array alive through a small surviving slice.

Additionally, repeated insertions and removals can produce numerous partially filled pages, because the splice implementation does not merge neighboring small pages.

### Example

A document starts with a large number of surface instances.

A succession of localized edits removes most of those instances while preserving a small number of original records.

The surviving records can keep the original backing array alive until a full reconstruction occurs.

Repeated fragmentation also changes indexed access from direct division to binary searching the page offsets.

### Recommended correction

Monitor:

- Live record count.
- Referenced backing storage.
- Page occupancy.
- Number of publication pages.
- Number of fragmented pages.

Compact when the difference becomes significant.

Use conservative thresholds, such as a substantial retained-to-live storage ratio, and ensure compaction preserves immutable records still used by older packet handles.

I would avoid compacting every frame.

---

# 4. What the eight representative scenarios currently reveal

This is the first useful assessment of the complete mutation path. Several downstream stages still require review before the full cost can be established.

| Scenario | Current verified behavior | Assessment |
|---|---|---|
| Static document | Godot can skip scene stepping when no work is pending | Good |
| Mouse movement without visual change | Input processing occurs, and interaction transitions can cause broader style-related scans | Needs optimization |
| Background color change | Localized appearance publication is possible, but a DOM mutation can still trigger image and details scans | **High priority** |
| Transform change | Placement-only GPU publication is supported when topology remains compatible | Good foundation |
| Opacity change | Compositing can reuse drawing definitions, with additional paint-order work when crossing full opacity | Good foundation |
| Scrolling | Placement and scroll systems are separated from drawing definitions | Further review needed |
| Text replacement | Can request bounded subtree layout, but image metadata discovery still traverses the scene | **High priority** |
| Structural DOM mutation | Specialized subtree paths exist, alongside full style snapshots and broad dependency collection | **High priority** |

## A particularly revealing example

Consider a 20,000-object document containing one button whose class changes from inactive to active.

The reviewed code exposes the following potential work.

| Operation | Approximate scale |
|---|---:|
| Capture previous computed styles | 20,000 objects |
| Collect structural style objects | 20,000 objects |
| Find affected owners | 20,000 objects |
| Find changed nodes for 10 relevant selector compounds | 200,000 membership checks |
| Compare computed styles | 20,000 objects |
| Apply details rendering state | 20,000 objects |
| Refresh image metadata | 20,000 objects |

Several hundred thousand object visits or lookups can occur before counting actual selector matching, style computation, drawing reconstruction and GPU submission.

This is an illustrative workload based on the verified loops. It is not a measured benchmark.

**The application may ultimately change the appearance of only one button.**

---

# 5. Architectural improvements I would prioritize

Based on these findings, I would introduce four improvements.

## A. A single authoritative per-object change set

HCSR already maintains several overlapping collections.

- `affectedObjects`
- `subtreeLayoutObjects`
- `localizedStyleObjects`
- `structuralStyleOwners`
- `changedClasses`
- `changedAttributes`
- `DrawingObjects`
- `LocalPlacementObjects`
- Per-domain affected object sets

Some describe different kinds of information and should remain distinct. However, the object identity and resulting rendering work could be coordinated more consistently.

A conceptual design would be:

```text
Scene change set
│
├── Global dirty domains
│
├── Object A
│   ├── Changed selector inputs
│   ├── Changed properties
│   └── Required rendering products
│
├── Object B
│   └── Required rendering products
│
└── Object C
    └── Required rendering products
```

The style, layout, paint, image and publication consumers could derive the relevant work from that common information.

This would reduce repeated object discovery and prevent unrelated invalidations from becoming mixed.

## B. A shared selector dependency engine

There are currently separate approaches for:

- Inline style changes.
- Class changes.
- Attribute changes.
- Structural changes.
- Interaction changes.
- Pseudo-element changes.

The sibling selector defect demonstrates the danger of maintaining separate traversal algorithms.

I would retain specialized entry points while sharing the dependency traversal and candidate collection implementation.

```text
Changed input
     │
     ▼
Find dependent selectors
     │
     ▼
Calculate possible subjects
     │
     ▼
Compare previous and current matches
     │
     ▼
Classify changed computed properties
```

Conservative full-scene fallback should remain available wherever dependency correctness cannot be established.

## C. Incremental registries for specialized scene objects

Certain operations repeatedly traverse the entire document to find objects belonging to a particular category.

Image discovery and details elements are the most obvious examples so far.

I would investigate scene-owned registries for:

- Unresolved images.
- Closed details elements.
- Active animations.
- Active scroll containers.
- Elements requiring conditional query evaluation.
- Other specialized rendering dependencies discovered during later installments.

These registries should be maintained by the existing scene mutation and compilation paths.

I would avoid adding a registry for every component type. Each one needs a demonstrated traversal cost and a reliable update mechanism.

## D. Better publication page metadata

The current immutable page architecture is worth retaining.

I would extend it with cached summaries and bounded fragmentation management.

```text
Publication page
├── Immutable records
├── Surface count
├── First surface address
├── Resource identities
├── Storage occupancy
└── Relocation information
```

This would allow localized edits to remain localized further into native publication.

---

# 6. What is already well designed

There are several decisions here that I would explicitly protect during future optimization work.

### Independent drawing and placement revisions

[SceneInvalidation.cs — 70–110](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInvalidation.cs#L70)

The implementation distinguishes scheduling work from actual drawing-product changes.

A transform change does not automatically invalidate local drawing definitions.

This is essential for efficient animation.

### Conservative layout fallback

[SceneMutationSystem.cs — 875–918](thirdparty/hcsr_newest/src/Renderer.Scene/SceneMutationSystem.cs#L875)

The renderer attempts local box updates and bounded subtree layout, then promotes to more comprehensive layout when necessary.

This is the correct general approach for protecting rendering accuracy.

Optimization work should improve the conditions under which localized layout is provably safe.

### Publication acceptance

[ScenePublicationState.cs — 23–31](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePublicationState.cs#L23)

The managed publication state accepts the completed packet and acknowledges drawing changes together.

This is stronger than some of the native geometry preparation behavior identified in Part 2.

I would consider adopting this explicit acceptance pattern throughout the renderer.

### Scratch storage lifetime

[ScenePublicationState.cs — 34–81](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePublicationState.cs#L34)

The workspace reuses temporary storage and clears managed references when the lease ends.

It also contains a policy for releasing exceptionally large buffers after the scene has become smaller.

That is sensible memory management.

### Immutable native packet references

[Exports.cs — 811–831](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.cs#L811)

When the managed packet and associated inputs remain unchanged, the native representation can be reused.

Old public packet handles maintain their own references.

This preserves the useful separation between scene mutation and the lifetime of already-issued rendering data.

---

# 7. Recommended implementation priority

If we were beginning an optimization pass today, my recommendation would be:

| Order | Finding | Potential benefit | Risk |
|---:|---|---|---|
| 1 | HCSR-059 — Selector traversal | Correct rendering | Low |
| 2 | HCSR-064 — Image metadata scans | Very high | Low–medium |
| 3 | HCSR-065 — Details scans | High | Low |
| 4 | HCSR-067 — Changed-node lookup | High | Low |
| 5 | HCSR-060 — Stylesheet identity | Correct rendering | Medium |
| 6 | HCSR-061 — Empty stylesheets | Reliability | Low–medium |
| 7 | HCSR-062 — Option state | Form accuracy | Low |
| 8 | HCSR-063 — Classification cache | Layout accuracy | Low |
| 9 | HCSR-070 — Page summaries | High for large scenes | Low–medium |
| 10 | HCSR-066 — Full style snapshots | Very high | Medium–high |
| 11 | HCSR-068 — Pseudo-element matching | High | Medium |
| 12 | HCSR-069 — Per-object invalidation | Very high | Medium–high |
| 13 | HCSR-071 — Page fragmentation | Memory stability | Medium |

The first group offers several improvements that could be implemented without fundamentally redesigning the renderer.

The more invasive invalidation changes should come after establishing accurate performance counters and differential rendering tests.

---

# 8. Exact coverage ledger

### Managed scene implementation

Directory — [thirdparty/hcsr_newest/src/Renderer.Scene](thirdparty/hcsr_newest/src/Renderer.Scene)

| File | Lines reviewed |
|---|---:|
| `SceneRuntime.cs` | 1–87 |
| `SceneInvalidation.cs` | 1–529 |
| `SceneMutationSystem.cs` | 1–942 |
| `ScenePublicationState.cs` | 1–83 |
| `ScenePublicationWork.cs` | 1–53 |
| `ScenePublicationPages.cs` | 1–168 |
| `SceneStructuralStyles.cs` | 1–214 |
| `SceneIncrementalStyles.cs` | 1–460 |
| **Subtotal** | **2,536** |

### Native resource integration

Directory — [thirdparty/hcsr_newest/src/Hcsr.Scene.Native](thirdparty/hcsr_newest/src/Hcsr.Scene.Native)

| File | Lines reviewed |
|---|---:|
| `HostImageResolver.cs` | 1–208 |
| **Subtotal** | **208** |

---

**Part 5 complete — 13 new findings, HCSR-059 through HCSR-071.**

My strongest conclusion so far is that HCSR's incremental rendering architecture is more advanced than its incremental work scheduling. The publication system can reuse considerable amounts of data, while earlier processing stages still repeatedly visit the entire document.

That makes the next installment particularly important. Part 6 will examine `SceneGpuPacket.cs`, `SceneGpuHierarchy.cs`, `ScenePaintPacket.cs`, `HierarchyStorage.cs` and the managed-to-native transfer path, following the priority order we established.

**Overall progress is 7.99%, with 198,425 first-party lines remaining.** No files have been changed.

---

<a id="part-6"></a>

[Finding index](#finding-index) · [Coverage](HCSR_REVIEW_PROGRESS.md)

## HCSR review — Part 6

**Verdict — Keep the GPU hierarchy architecture, but tighten its correctness guarantees and invalidation boundaries.**

The separation between appearance and placement is a good architectural decision. Immutable hierarchy pages, partial updates and lazy CPU resolution are all worth preserving. The main problem is that several paths defeat the optimization by reconstructing information that is already available.

I also found two concrete mathematical inconsistencies affecting transform resolution and two raster-resolution risks.

This installment is a read-only source review. I have excluded vendored libraries and have not started Godot, built anything or modified files.

## 1. Rendering correctness

<a id="hcsr-072"></a>

### HCSR-072 — Non-invertible transforms can apply placement twice

**Severity — High | Verified implementation defect**

[SceneGpuPacket.cs, lines 291–301](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGpuPacket.cs#L291)<br>
[SceneGpuHierarchy.cs, lines 74–82](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGpuHierarchy.cs#L74)

The GPU packet builder calculates a relative transform by removing the owner's world transform.

```csharp
if (!Matrix4x4.Invert(baseWorld, out var inv))
{
    inv = Matrix4x4.Identity;
    CanRefresh = false;
}
```

The resulting binding still contains `transform * inv`, and the hierarchy subsequently applies the owner's placement.

When inversion fails, this can effectively produce:

```text
Expected    transform
Actual      transform × baseWorld
```

Consider an element with:

```css
transform-origin: 0 0;
transform: translateX(100px) scale3d(1, 1, 0);
```

The matrix is singular, but its XY projection can still describe a visible rectangle. Applying the translation twice would move that rectangle by an additional 100 pixels.

Setting `CanRefresh = false` prevents future placement reuse. It does not repair the packet currently being constructed.

There is a related fallback in the clip-coordinate calculation at [lines 251–255](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGpuPacket.cs#L251).

**Recommendation**

Introduce an explicit representation for absolute placement when decomposition fails, or reject the affected drawing according to the renderer's intended CSS behavior. Never silently substitute an identity inverse while retaining the same transform parent.

This requires a rendering regression test to establish which singular CSS cases reach the problematic path.

---

<a id="hcsr-073"></a>

### HCSR-073 — The managed reference and GPU multiply transforms in different orders

**Severity — Medium-high | Verified**

[SceneGpuPacket.cs, lines 79–112](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGpuPacket.cs#L79)<br>
[hcsr_scene_hierarchy.inc, lines 9–22](thirdparty/hcsr_newest/native/include/hcsr_scene_hierarchy.inc#L9)

The managed implementation explicitly claims that its parent-first multiplication matches the GPU.

The GPU actually starts with the leaf and walks upwards.

| Implementation | Evaluation order |
|---|---|
| Managed reference | `local × (parent × root)` |
| GPU shader | `(local × parent) × root` |
| Native reference | `(local × parent) × root` |

These expressions are mathematically equivalent in exact arithmetic. Floating-point arithmetic makes the distinction important.

For example, consider three horizontal translations.

| Transform | Translation |
|---|---:|
| Local | 0.01 px |
| Parent | 1,000,000 px |
| Root | −1,000,000 px |

With single-precision arithmetic, the managed grouping can preserve the 0.01 px displacement while the GPU grouping loses it.

Large scrolling documents, zoomed interfaces and nested fractional transforms make this relevant to clipping, glyph placement and antialiasing comparisons.

**Recommendation**

Use the same leaf-to-root traversal in all three implementations.

This would also eliminate the managed reference's temporary stack buffer and its `ArrayPool` fallback for deep hierarchies.

It is a relatively straightforward improvement to both accuracy verification and performance.

---

<a id="hcsr-074"></a>

### HCSR-074 — Raster density can underestimate the resolution needed by sheared elements

**Severity — Medium | Verified calculation, visual impact unmeasured**

[SceneGpuPacket.cs, line 43](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGpuPacket.cs#L43)<br>
[SceneRasterDensity.cs, lines 12–16](thirdparty/hcsr_newest/src/Renderer.Scene/SceneRasterDensity.cs#L12)<br>
[SceneGpuPacket.cs, lines 421–434](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGpuPacket.cs#L421)

The code correctly recognizes that comparing individual axis lengths is insufficient when determining whether a previous rasterization can be reused.

However, the initial raster density calculation still uses the maximum length of those two axes.

Consider this transform:

```css
transform: skewX(45deg);
```

Its linear matrix has these properties.

| Measurement | Value |
|---|---:|
| First axis length | 1.000 |
| Second axis length | 1.414 |
| Current raster demand | 1.414 |
| Maximum directional stretch | 1.618 |
| Underestimation | 12.6% |

I traced the GPU raster demand into the Godot renderer, where it participates in image and glyph resource resolution.

The discrepancy can produce insufficient source resolution for transformed content. The actual visual impact depends on texture sampling, density buckets and existing oversampling margins.

**Recommendation**

Consolidate the transform-density mathematics into `SceneRasterDensity`. Use the largest singular value of the 2D linear transform when a conservative scalar density is required.

Preserve the current inexpensive calculation for ordinary uncorrelated axes and uniform rotations.

---

<a id="hcsr-075"></a>

### HCSR-075 — Raster reuse tolerance can hide significant changes on one axis

**Severity — Medium | Verified mathematical weakness, rendering impact unconfirmed**

[SceneRasterDensity.cs, lines 24–39](thirdparty/hcsr_newest/src/Renderer.Scene/SceneRasterDensity.cs#L24)

The metric comparison is a good approach. Its tolerance deserves reconsideration.

```csharp
var tolerance = 1e-5 * Math.Max(
    1,
    Math.Max(
        Square(source.M11, source.M12),
        Square(source.M21, source.M22)));
```

The largest axis controls the tolerance applied to both axes.

For example:

```css
/* Original placement */
transform: scale(2000, 1);

/* New placement */
transform: scale(2000, 6);
```

The tolerance becomes 40. The difference in the squared vertical scale is 35.

Consequently, the comparison can accept a sixfold increase in vertical demand.

The existing maximum-axis raster density may already cover this particular example, so I would not classify it as a demonstrated pixel defect. It does establish that the comparison does not always enforce its stated directional guarantee.

**Recommendation**

Use a scale-aware tolerance for each axis and an appropriate relative tolerance for the cross term. Add tests involving highly anisotropic transforms.

## 2. Performance and unnecessary work

<a id="hcsr-076"></a>

### HCSR-076 — The hierarchy can be evaluated three times for one appearance update

**Severity — High | Verified**

[SceneGpuPacket.cs, lines 379–386](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGpuPacket.cs#L379)<br>
[SceneGpuHierarchy.cs, lines 147–191](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGpuHierarchy.cs#L147)<br>
[Exports.cs, lines 804–814](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.cs#L804)

This is one of the more worthwhile optimizations in this installment.

An appearance publication performs the following sequence.

```text
PublishAppearance
    ├── CaptureHierarchyInputs()
    ├── Reidentify()
    └── CaptureHierarchyInputs()

Native export
    └── BuildHierarchyInputs()
            └── CaptureHierarchyInputs()
```

Each capture can perform work including:

- Clearing and populating candidate collections.
- Iterating dynamic bindings.
- Sorting candidates.
- Calculating opacity.
- Looking up scrollbar geometry.
- Evaluating transforms.
- Comparing the results with existing pages.

The implementation does avoid allocating replacement pages when nothing changed. That is good. It still performs the preceding work.

The unchanged publication path also calls the native hierarchy builder before checking whether the previous native packet can be retained.

**Recommendation**

Make the immutable hierarchy inputs already stored by `SceneGpuPacket` the authoritative publication for that packet.

```text
Evaluate placement once
        ↓
Publish immutable hierarchy inputs
        ↓
Managed packet ─── Native packet ─── GPU
```

Reidentification should reuse those inputs directly.

This preserves same-frame updates and removes opportunities for two consumers to observe different evaluations of the same publication.

---

<a id="hcsr-077"></a>

### HCSR-077 — Appearance changes invalidate the entire native hierarchy

**Severity — High | Verified**

[SceneGpuPacket.cs, lines 379–386](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGpuPacket.cs#L379)<br>
[SceneGpuHierarchy.cs, lines 85–88](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGpuHierarchy.cs#L85)<br>
[hcsr_scene_hierarchy.h, lines 55–71](thirdparty/hcsr_newest/native/include/hcsr_scene_hierarchy.h#L55)

Local appearance publication always allocates a new geometry ID.

```csharp
geometryId = (ulong)Interlocked.Increment(ref nextGeometry);
```

The hierarchy is then assigned the new identity, its base revision becomes zero and its patches are discarded.

The native consumer interprets the geometry change as a hierarchy replacement.

That causes it to:

1. Allocate a replacement node vector.
2. Copy every hierarchy page.
3. Validate the entire hierarchy.
4. Reconstruct the output-node index.
5. Mark the hierarchy for a full update.

Consider a dashboard containing 10,000 elements where a single button changes its background color on hover.

Even if every transform and hierarchy link remains identical, the appearance publication can trigger all of this work.

There is an important backend distinction.

| Backend | Consequence |
|---|---|
| Native CPU | Full hierarchy reconstruction |
| Godot RenderingDevice | Can compare previous blocks and avoid unchanged uploads, but still performs the comparison and hierarchy evaluation |
| OpenGL | Geometry replacement selects the full hierarchy update path |

See [RenderingDevice upload handling](modules/html_css/backend/hcsr_newest_scene_renderer.cpp#L922) and [OpenGL hierarchy handling](modules/html_css/backend/hcsr_newest_scene_renderer_gl.cpp#L271).

**Recommendation**

Separate the identities of the following resources.

| Identity | Changes when |
|---|---|
| Surface geometry | Surface definitions or their ordering change |
| Hierarchy topology | Parent relationships or binding slots change |
| Placement revision | Transform or opacity values change |
| Appearance revision | Painted content changes |

A color-only change should leave hierarchy topology and placement untouched.

This is the most significant architectural recommendation from this installment.

---

<a id="hcsr-078"></a>

### HCSR-078 — Local appearance edits can have quadratic complexity

**Severity — High | Verified**

[SceneGpuAppearanceBindings.cs, lines 58–78](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGpuAppearanceBindings.cs#L58)

When an appearance edit requires additional binding management, the renderer constructs a list of affected ranges.

It then examines every existing surface against every affected range.

```csharp
for (int i = 0; i < surfaces.Count; i++)
{
    bool affected = false;

    foreach (var range in ranges)
        if (i >= range.First && i < range.First + range.Count)
        {
            affected = true;
            break;
        }

    if (!affected)
        ReserveState(surfaces[i].State);
}
```

The worst-case complexity is `O(surface count × affected range count)`.

| Surfaces | Dirty ranges | Maximum range checks |
|---:|---:|---:|
| 10,000 | 10 | 100,000 |
| 10,000 | 500 | 5,000,000 |
| 50,000 | 1,000 | 50,000,000 |
| 100,000 | 2,000 | 200,000,000 |

These are calculated bounds, not measured timings.

This path is entered when appearance binding editing is required. Ordinary appearance updates that successfully reuse all bindings avoid it.

**Recommendation**

Sort and merge affected ranges, then traverse surfaces and ranges together.

This reduces the operation to `O(R log R + S)` while maintaining the current reservation rules for scrollbars, group masks, backdrop effects and clip states.

---

<a id="hcsr-079"></a>

### HCSR-079 — State lookup falls back to scanning every binding

**Severity — Medium-high | Verified**

[SceneGpuPacket.cs, lines 220–234](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGpuPacket.cs#L220)

The state cache first performs a dictionary lookup containing the clip collection.

When a painter returns a new collection containing equivalent clip data, the lookup can miss. The appearance-edit path then searches the entire state dictionary.

```csharp
foreach (var pair in stateIds)
    if (/* matching owner, transform, tags and clips */)
        return UseAppearanceState(pair.Value);
```

This can become expensive for repeatedly repainted elements with rounded clipping and nested overflow containers.

A cache intended to provide constant-time access develops linear lookup behavior precisely when repainting generates fresh geometry.

**Recommendation**

Maintain a secondary index using the stable portions of the key.

- Owner
- Transform
- Attachment
- Popup owner
- Opacity mode
- Overflow or scrollbar identity

Perform structural contour comparison only among matching candidates.

A stable contour identity would improve this further, provided structural equality remains verified when necessary.

---

<a id="hcsr-080"></a>

### HCSR-080 — Binding and clip recycling repeatedly search entire collections

**Severity — Medium-high | Verified**

[SceneGpuAppearanceBindings.cs, lines 129–175](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGpuAppearanceBindings.cs#L129)

When allocating a binding during an appearance edit, the implementation starts at slot zero and searches for an available entry.

When it finds one, it searches the dictionary again to remove keys referring to that slot.

Clip allocation performs similar work, including structural comparisons against existing clip definitions.

The resulting pattern is:

```text
Allocate binding
    → Scan binding slots
    → Scan dictionary for obsolete keys

Allocate clip
    → Scan clips for matching contour
    → Scan available slots
    → Scan dictionary for obsolete keys
```

This can become quadratic during large appearance updates.

**Recommendation**

During the reservation pass, construct:

- An ordered collection of reusable binding slots.
- A reverse mapping from slot to cache key.
- Reusable clip slots indexed by capacity.
- A structural contour index incorporating coordinate state and parent.

The existing parent-first constraint for native clip records must remain intact. That constraint is correctly recognized by the current implementation.

## 3. Things that are already well designed

Several parts of these files are good enough that I would actively discourage replacing them.

| Mechanism | Assessment |
|---|---|
| Immutable hierarchy pages | Good foundation for incremental publication |
| Copy-on-write page replacement | Appropriate for sparse placement updates |
| Separate opacity ancestry | Correctly accommodates fixed and sticky positioning |
| Ordered hierarchy patches | Simplifies native validation and contiguous uploads |
| Native page pin sharing | Avoids copying all managed hierarchy data unnecessarily |
| Lazy CPU reference resolution | Appropriate for a GPU-oriented renderer |
| Separate raster demand metadata | Good separation of resolution selection from placement |
| Structural fallback on incompatible appearance edits | Important correctness protection |

In particular, I would preserve the synchronous publication model. None of the improvements identified here requires an additional frame of latency or asynchronous scene preparation.

## 4. Recommended implementation order

If this were my codebase, I would address these findings in the following order.

| Priority | Finding | Expected benefit | Regression risk |
|---:|---|---|---|
| 1 | HCSR-073 | More reliable reference comparisons | Low |
| 2 | HCSR-072 | Correct singular transform handling | Medium |
| 3 | HCSR-076 | Removes repeated hierarchy evaluation | Low–medium |
| 4 | HCSR-078 | Eliminates quadratic range processing | Low |
| 5 | HCSR-079 | Faster appearance state reuse | Low–medium |
| 6 | HCSR-080 | Faster binding allocation and recycling | Medium |
| 7 | HCSR-077 | Avoids unnecessary hierarchy reconstruction | Medium–high |
| 8 | HCSR-074–075 | Better transformed raster accuracy | Medium |

HCSR-077 has considerable performance potential. I would implement it after the simpler changes because it alters the revision contract across managed code, native storage and two GPU backends.

## 5. Review progress

The following files were reviewed in full during this installment.

| File | Lines |
|---|---:|
| [SceneGpuHierarchy.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGpuHierarchy.cs) | 228 |
| [SceneGpuPacket.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGpuPacket.cs) | 469 |
| [SceneGpuAppearanceBindings.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGpuAppearanceBindings.cs) | 200 |
| [SceneSurfaceBindingRebase.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneSurfaceBindingRebase.cs) | 144 |
| [HierarchyStorage.cs](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/HierarchyStorage.cs) | 67 |
| **Newly counted lines** | **1,108** |

I also inspected related call sites in the paint packet builder, native exports, raster density calculations and Godot backends. I have conservatively excluded those cross-checks from the new coverage count.

| Metric | Progress |
|---|---:|
| First-party lines in scope | 215,650 |
| Lines reviewed through Part 5 | 17,225 |
| Newly reviewed lines | 1,108 |
| **Total reviewed** | **18,333** |
| Remaining | 197,317 |
| Fully reviewed files | 75 |
| **Coverage** | **8.50%** |
| New findings | 9 |
| **Cumulative findings** | **80** |

```text
████░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░  8.50%
```

### Next installment

The next priority is [ScenePaintPacket.cs](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs), approximately 1,995 lines.

This is particularly important because it connects painting, localized appearance updates, clipping, opacity groups, backdrop effects, popup handling and GPU state creation. It is also where several of the optimizations reviewed so far depend on assumptions about what can safely be reused.

I will review it sequentially, including the less frequently executed fallback paths, before moving further into rasterization.

---

<a id="part-7"></a>

[Finding index](#finding-index) · [Coverage](HCSR_REVIEW_PROGRESS.md)

# HCSR review — Part 7

**Verdict — The paint packet builder needs a clearer separation between appearance generation and compositing commands.** Its incremental update architecture is promising, but some reuse paths assume that an appearance consists exclusively of surfaces. That assumption is already violated by features such as background blending.

I reviewed all **1,995 lines** of `ScenePaintPacket.cs`, including the CPU fallback, clipping helpers, text rendering, form controls, GPU publication and incremental updates.

This installment uncovered **14 additional findings**, bringing the cumulative total to **94**.

The review remains read-only. I did not build, launch or modify anything.

## 1. Most serious rendering defects

<a id="hcsr-081"></a>

### HCSR-081 — Reusing an appearance can silently remove background blending

**Severity — High | Verified implementation defect**

[ScenePaintPacket.cs, lines 659–688](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L659)<br>
[ScenePaintPacket.cs, lines 1516–1535](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L1516)<br>
[SceneAttachedBackground.cs, lines 23–68](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAttachedBackground.cs#L23)

This is the most concerning defect in this file.

An attached background with blending can produce a sequence containing both surfaces and compositing commands.

```text
Begin isolated group
    Background color
    Begin multiply group
        Background image
    End multiply group
End isolated group
```

The `TryReuseAppearance()` function reconstructs the appearance by iterating the old surfaces.

```csharp
for (int i = 0; i < range.Count; i++)
{
    var surface = oldSurfaces[range.First + i];
    var draw = reusablePacket.Draws[
        reusablePlan.DrawForSurface[range.First + i]];

    surfaces.Add(surface with { State = states[i] });
    draws.Add(draw with { FirstVertex = first });
}
```

The compositing commands have no vertices, so they have no entry in `DrawForSurface`.

The reconstructed sequence can therefore become:

```text
Background color
Background image
```

The blending information has disappeared.

#### Example

```css
.panel {
    background-color: #4285f4;
    background-image: url(texture.png);
    background-attachment: fixed;
    background-blend-mode: multiply;
}
```

An unrelated structural change that allows this panel's existing appearance to be reused can change its pixels despite the panel itself remaining unchanged.

**Recommendation**

An appearance range should retain both its surface range and its complete draw-command range.

```text
AppearanceRange
    FirstSurface
    SurfaceCount
    FirstDraw
    DrawCount
```

Rebind surface states while preserving every compositing command in its original order.

As an immediate conservative fix, reject appearance reuse for ranges containing internal compositing commands.

---

<a id="hcsr-082"></a>

### HCSR-082 — Empty clip paths can reveal the entire element

**Severity — High | Verified**

[ScenePaintPacket.cs, lines 727–753](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L727)<br>
[SceneClipPathPaint.cs, lines 22–39](thirdparty/hcsr_newest/src/Renderer.Scene/SceneClipPathPaint.cs#L22)

The clip-path builder returns `null` when the calculated circle or ellipse radius is zero.

```csharp
if (!float.IsFinite(rx + ry) || rx <= 0 || ry <= 0)
    return null;
```

The paint packet builder interprets `null` as the absence of clipping.

This produces the opposite of the intended result for a valid zero-radius clip.

```css
.notification {
    clip-path: circle(0% at 50% 50%);
}
```

| Expected | Current code path |
|---|---|
| Entire element hidden | Element rendered without this clip |

This is particularly dangerous for reveal animations.

```css
@keyframes reveal {
    from { clip-path: circle(0%); }
    to   { clip-path: circle(100%); }
}
```

The first frame can show the complete element, followed by a nearly invisible element on the second frame.

**Recommendation**

Represent clipping outcomes explicitly.

```csharp
enum ClipResultKind
{
    None,
    Empty,
    ConvexPolygon,
    Mask,
    Unsupported
}
```

An empty clip must suppress the applicable content, including descendants. The same distinction should be respected by painting and hit testing.

---

<a id="hcsr-083"></a>

### HCSR-083 — Perspective clip paths do not use perspective projection

**Severity — High | Verified**

[ScenePaintPacket.cs, lines 744–753](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L744)<br>
[SceneClipPathPaint.cs, line 50](thirdparty/hcsr_newest/src/Renderer.Scene/SceneClipPathPaint.cs#L50)<br>
[ExtendedLayoutComponents.cs, lines 450–453](thirdparty/hcsr_newest/src/Renderer.Scene/ExtendedLayoutComponents.cs#L450)

Most rectangle projection in the packet builder uses `SceneProjection.Project`, which performs the homogeneous division by W.

The clip-path builder instead does this:

```csharp
var v = Vector3.Transform(new(p, 0), transform);
return new Vector2(v.X, v.Y);
```

That drops the perspective division.

Consider:

```css
.card {
    transform: perspective(400px) rotateY(55deg);
    clip-path: circle(45%);
}
```

The element's surface and its clipping contour can be transformed into different screen coordinate systems.

Potential symptoms include:

- Clipping displaced from the element.
- Content leaking outside the intended contour.
- Incorrect backdrop-filter coverage.
- Visible movement between content and clipping during rotation.

**Recommendation**

Use `SceneProjection.Project` consistently for all projected contour points. For geometry crossing the perspective plane, additionally handle homogeneous clipping before projection.

This is a good candidate for harmonization because HCSR already has a shared projection implementation.

---

<a id="hcsr-084"></a>

### HCSR-084 — Valid concave CSS polygons lose their clipping entirely

**Severity — High | Verified unsupported rendering case**

[SceneClipPathPaint.cs, lines 43–50](thirdparty/hcsr_newest/src/Renderer.Scene/SceneClipPathPaint.cs#L43)<br>
[ScenePaintPacket.cs, lines 745–749](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L745)

The implementation detects concavity and returns `null`.

The decision to avoid passing a concave polygon through a convex clipper is correct. The fallback removes the clip altogether.

For example, this ordinary arrow shape contains concave corners:

```css
.arrow {
    clip-path: polygon(
        0 25%,
        60% 25%,
        60% 0,
        100% 50%,
        60% 100%,
        60% 75%,
        0 75%
    );
}
```

It can be rendered as an unclipped rectangle.

**Recommendation**

Route concave shapes through the existing mask infrastructure. Preserve the fast convex-plane implementation for convex polygons.

This would also provide a reasonable implementation path for:

- Rounded `inset()` shapes.
- More complex polygon fill rules.
- CSS paths.
- Future arbitrary clipping geometry.

There is no need to make the ordinary convex path more expensive.

---

<a id="hcsr-085"></a>

### HCSR-085 — Password placeholders are masked as passwords

**Severity — Medium-high | Verified**

[ScenePaintPacket.cs, lines 1409–1424](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L1409)<br>
[ScenePaintPacket.cs, lines 1680–1682](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L1680)

The editable control renderer first selects the value or placeholder.

```csharp
var visibleText = control.Value.Length > 0
    ? control.Value
    : placeholder;
```

It subsequently applies password masking to the selected text unconditionally.

```csharp
var visual = new SceneEditableVisualLine(
    node, Mask(control.Kind, line.Text));
```

For this HTML:

```html
<input type="password" placeholder="Enter your password">
```

The empty input can display bullets instead of the placeholder.

| State | Expected | Current code path |
|---|---|---|
| Empty | Enter your password | ••••••••••••••••••• |
| Value entered | •••••••• | •••••••• |

**Recommendation**

Apply password masking only to the actual entered value. Keep placeholder rendering and placeholder caret positioning separate from the password's grapheme mapping.

---

<a id="hcsr-086"></a>

### HCSR-086 — Editable text loses the actual raster font size

**Severity — Medium-high | Verified data loss**

[SceneEditableVisualLine.cs, lines 9–48](thirdparty/hcsr_newest/src/Renderer.Scene/SceneEditableVisualLine.cs#L9)<br>
[ScenePaintPacket.cs, lines 1434–1441](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L1434)

Ordinary text rendering accounts for the raster font size supplied by the shaping engine.

```csharp
run.RasterFontSize > 0
    ? run.RasterFontSize
    : style.FontSize
```

Editable text receives that same information from the shaper, but discards it while constructing the editable glyph records.

The packet builder then always uses:

```csharp
new SceneGlyphPaint(
    glyph.Font,
    glyph.Placement.GlyphId,
    textLayout.FontSize,
    baseline,
    color)
```

This can disagree with the metrics and glyph bounds used during shaping.

Situations worth testing include:

- Font fallback.
- Emoji and CJK fallback fonts.
- Font-size adjustment.
- Mixed-font text inside an input.
- Glyphs whose raster size differs from the requested CSS size.

**Recommendation**

Carry `RasterFontSize` through `SceneEditableVisualLine.Glyph` and use the same fallback rule as ordinary text and labels.

The glyph material construction should ideally be shared by all three paths.

---

<a id="hcsr-087"></a>

### HCSR-087 — Text selection and resize handles use diagnostic grayscale materials

**Severity — Medium-high | Verified material path**

[ScenePaintPacket.cs, lines 1428–1432](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L1428)<br>
[ScenePaintPacket.cs, lines 1458–1465](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L1458)<br>
[Exports.cs, lines 1489–1493](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.cs#L1489)<br>
[hcsr_scene_submission.h, lines 33–42](thirdparty/hcsr_newest/native/include/hcsr_scene_submission.h#L33)

Both text selection and resize handles are emitted as plain, untextured rectangles.

The packet builder calculates an area-dependent luminance for these rectangles.

```csharp
MathF.Log10(
    Math.Clamp(area / viewportArea, MinimumCoverage, 1f))
```

I followed this through native export and surface preparation. An untextured area material receives that luminance as grayscale RGB.

This means the appearance of a selection highlight can depend on:

- The width of the selected text.
- The height of the line.
- The size of the viewport.
- The number of selected characters.

For example, selecting five characters and selecting fifty characters can produce different highlight shades despite identical styling.

The caret renderer already takes a better approach by calling `EmitControl()` with an explicit caret color.

**Recommendation**

Use explicit selection colors, selected text colors and resize-handle appearance.

Longer term, I would introduce a lightweight solid-color GPU surface material. Simple solid rectangles should not need a raster image or diagnostic luminance.

---

## 2. Text rendering accuracy and performance

<a id="hcsr-088"></a>

### HCSR-088 — Blurred text shadows are discarded

**Severity — Medium-high | Verified**

[ScenePaintPacket.cs, lines 1161–1172](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L1161)<br>
[SceneTextPaintEffects.cs, lines 10–30](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextPaintEffects.cs#L10)

The helper explicitly rejects any shadow with a nonzero blur radius.

```csharp
if (lengths.Count is < 2 or > 3
    || lengths.Count == 3 && lengths[2] != 0)
    continue;
```

Consequently:

```css
.title {
    text-shadow: 0 2px 6px rgba(0, 0, 0, .5);
}
```

does not produce the requested shadow through this rendering path.

Multiple shadows are also partially lost when only some have blur.

**Recommendation**

Reuse the existing filter and raster infrastructure to generate a blurred glyph coverage mask, then apply the shadow color and offset.

Cache coverage independently from the shadow color where possible. That would permit inexpensive color animation without recalculating the blur.

---

<a id="hcsr-089"></a>

### HCSR-089 — Text strokes multiply glyph submission by seventeen

**Severity — High for text-heavy interfaces | Verified**

[ScenePaintPacket.cs, lines 1173–1191](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L1173)<br>
[ScenePaintPacket.cs, lines 1257–1265](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L1257)

Text strokes are simulated by drawing the same glyph sixteen times around a circle, followed by the original glyph.

```csharp
for (int sample = 0; sample < 16; sample++)
{
    // Offset glyph and submit it again.
}
```

The resulting submission count scales rapidly.

| Visible glyphs | Ordinary text | With stroke | With stroke and two shadows |
|---:|---:|---:|---:|
| 100 | 100 | 1,700 | 1,900 |
| 1,000 | 1,000 | 17,000 | 19,000 |
| 5,000 | 5,000 | 85,000 | 95,000 |
| 20,000 | 20,000 | 340,000 | 380,000 |

These are emitted glyph records before any downstream batching.

There is a correctness problem as well. Drawing overlapping translucent glyphs repeatedly accumulates opacity. A semitransparent stroke can become substantially more opaque than its specified color.

Widely separated samples also produce uneven outlines at larger stroke widths.

**Recommendation**

I would prioritize a cached stroked glyph coverage representation.

A possible cache key could include:

```text
Font face
Glyph ID
Raster size
Stroke width
Rasterization parameters
```

The overlap should be resolved in coverage space before applying stroke color and opacity.

This has the potential to reduce seventeen submitted glyphs to two while improving accuracy. The actual performance improvement would need measurement.

---

<a id="hcsr-090"></a>

### HCSR-090 — Aligned control labels calculate the wrong text width

**Severity — Medium | Verified**

[ScenePaintPacket.cs, lines 981–999](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L981)

The label renderer calculates alignment using only glyph advances.

```csharp
float advance = shaped.Runs
    .SelectMany(r => r.Glyphs)
    .Sum(g => Math.Abs(g.Advance.X));
```

When it actually positions the glyphs, it adds letter spacing and word spacing.

```csharp
cursor.X += MathF.Abs(glyph.Advance.X)
    + style.LetterSpacing
    + wordSpacing;
```

The measured width and painted width disagree.

```css
button {
    width: 300px;
    text-align: center;
    letter-spacing: 5px;
}
```

For a ten-character label, the accumulated spacing can move the visual center by more than twenty pixels.

The implementation also treats `text-align: end` as right alignment regardless of writing direction.

**Recommendation**

Use one shared advance calculation for measuring and placing control text. Resolve logical alignment against the text direction.

This would also reduce differences between ordinary text, editable controls and button labels.

---

## 3. Incremental rendering and performance

<a id="hcsr-091"></a>

### HCSR-091 — Incremental root scrollbar painting loses the HTML style source

**Severity — Medium | Verified inconsistency, trigger needs testing**

[ScenePaintPacket.cs, line 272](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L272)<br>
[ScenePaintPacket.cs, lines 1302–1308](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L1302)

During localized painting, the flattened scene is deliberately empty.

```csharp
var flattened = localized
    ? Array.Empty<SceneObject>()
    : ScenePaintOrder.Flatten(scene.Root);
```

The root scrollbar painter subsequently searches that collection for the HTML element.

```csharp
var styleNode = bar.IsRoot
    ? flattened.FirstOrDefault(/* html */)
    : node;
```

On a localized update, the root scrollbar has no style source.

It therefore falls back to default colors.

```css
html {
    scrollbar-color: #ff6600 #202020;
}
```

A full publication and a localized root scrollbar repaint can produce different colors.

The missing style source is certain from the code. I have not established which ordinary DOM or styling mutations reliably select this specific localized repaint route.

**Recommendation**

Use the existing `AppearancePublicationPlan.CanvasStyleOwner`, or retain the document element explicitly in the publication plan.

This avoids flattening and searching the document again.

---

<a id="hcsr-092"></a>

### HCSR-092 — Moving appearance ranges after edits has quadratic complexity

**Severity — High | Verified**

[ScenePaintPacket.cs, lines 450–478](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L450)<br>
[ScenePaintPacket.cs, lines 549–571](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L549)

When a localized edit changes the number of surfaces, the renderer relocates every subsequent appearance range.

```csharp
foreach (var range in plan.Ranges.Values)
    Relocate(range);
```

Each relocation calls `ShiftSurface()` and `ShiftDraw()`.

Both functions restart their traversal of the splice list at zero.

```csharp
for (int i = 0;
     i < surfaceSplices.Count && spliceOrdinals[i] < ordinal;
     i++)
{
    result += surfaceSplices[i].Values.Count
        - surfaceSplices[i].Count;
}
```

The splice ordinals are already sorted, which makes the repeated traversal unnecessary.

| Appearance ranges | Splices | Approximate upper bound for both scans |
|---:|---:|---:|
| 1,000 | 100 | 200,000 |
| 10,000 | 500 | 10 million |
| 50,000 | 1,000 | 100 million |
| 100,000 | 2,000 | 400 million |

These are algorithmic bounds, not benchmark results.

**Recommendation**

Build prefix sums for the sorted splice differences.

```text
Ordinal       10     25     40     60
Change        +2     -1     +5     -3
Cumulative    +2     +1     +6     +3
```

A binary search then finds the displacement for any range.

Alternatively, process the ranges once in submission order alongside the ordered edits.

The latter can achieve `O(ranges + edits)`.

This is separate from HCSR-078, which concerned binding reservation. Both costs can occur during the same appearance update.

---

<a id="hcsr-093"></a>

### HCSR-093 — Surface-count changes perform another quadratic placement search

**Severity — Medium-high | Verified**

[ScenePaintPacket.cs, lines 517–527](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L517)

For every newly generated surface, the patcher searches the previous surfaces for an equivalent placement.

```csharp
for (int i = 0; i < surfaces.Count; i++)
{
    for (int j = 0; j < count; j++)
    {
        if (gpu.EquivalentPlacement(
            surfaces[i].State,
            oldSurfaces[first + j].State))
        {
            // Reuse the old placement.
            break;
        }
    }
}
```

Large runs of ordinary glyphs often share the first matching state, so the common case can be cheap.

The pathological case becomes expensive when surfaces have different clip chains or placements.

Examples include:

- Large tiled backgrounds.
- Fragmented appearances.
- Text with many independently clipped lines.
- Complex control appearances.
- Repainting an element whose surface structure changes significantly.

A transition from 5,000 old surfaces to 5,100 new surfaces permits roughly 25.5 million comparisons.

**Recommendation**

Index the distinct previous placement states once per affected range.

Preserve the exact `EquivalentPlacement()` checks when resolving candidates. A dictionary or hash must not become the sole proof of equivalence.

---

<a id="hcsr-094"></a>

### HCSR-094 — Polygon winding and area calculations lose precision at large coordinates

**Severity — Medium-high | Verified numerical defect**

[ScenePaintPacket.cs, lines 1748–1752](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L1748)<br>
[ScenePaintPacket.cs, lines 1838–1846](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L1838)<br>
[ScenePaintPacket.cs, lines 1940–1950](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L1940)

Both area calculations use single-precision products of absolute coordinates.

```csharp
twiceArea += polygon[index].X * polygon[next].Y
    - polygon[next].X * polygon[index].Y;
```

This produces cancellation when the polygon is small relative to its position.

I reproduced the calculation independently using single-precision arithmetic for a 1 × 1 rectangle.

| Rectangle origin | Correct area | Calculated area |
|---|---:|---:|
| (0, 0) | 1 | 1 |
| (8,192, 8,192) | 1 | 0 |
| (10,000, 10,000) | 1 | 0 |
| (16,384, 16,384) | 1 | 0 |

This matters for large documents, zoomed interfaces, transformed geometry and clip contours retained outside the viewport.

A lost winding sign can orient clip planes incorrectly. A lost visible area can cause the CPU path to reject a valid polygon.

**Recommendation**

Translate the polygon to a nearby origin before calculating its area, and use double-precision intermediates.

```csharp
var origin = polygon[0];
double twiceArea = 0;

for (int i = 1; i + 1 < polygon.Count; i++)
{
    var a = polygon[i] - origin;
    var b = polygon[i + 1] - origin;

    twiceArea += (double)a.X * b.Y
               - (double)a.Y * b.X;
}

return (float)(twiceArea * 0.5);
```

Share the implementation between winding detection and visible-area calculation.

This is an inexpensive accuracy improvement.

---

## 4. Architectural observations

### The paint packet builder has accumulated too many responsibilities

`ScenePaintPacket.cs` currently handles all of the following inside one main construction process.

| Responsibility | Approximate location |
|---|---|
| Publication routing | 187–219 |
| Scene traversal and scheduling | 224–333 |
| Canvas appearance | 358–381 |
| Incremental appearance replacement | 383–572 |
| Popup rendering | 598–710 |
| Group and clipping planning | 712–783 |
| Submission and compositing | 785–971 |
| Text rendering | 973–1275 |
| Scrollbars | 1277–1323 |
| Form controls | 1325–1465 |
| Backdrop rendering | 1467–1507 |
| Box and raster emission | 1509–1571 |
| Geometry emission | 1573–1634 |
| Clipping mathematics | 1710–1951 |
| Glyph cluster indexing | 1954–1995 |

I would progressively separate these responsibilities while retaining one synchronous execution chain.

```text
Scene invalidation
        │
        ▼
Publication planner
        │
        ├── Unchanged
        ├── Placement update
        ├── Appearance update
        └── Structural rebuild
                │
                ▼
      Ordered paint schedule
                │
        ┌───────┼────────┐
        ▼       ▼        ▼
      Boxes    Text    Controls
        └───────┼────────┘
                ▼
       Compositing commands
                │
                ▼
      Immutable paint packet
                │
                ▼
        Native submission
```

The important invariant is that full construction and incremental construction produce equivalent command streams for the same final scene.

HCSR-081 demonstrates why enforcing that invariant is necessary.

### Harmonize text appearance generation

The file currently contains multiple implementations of essentially the same glyph emission operation.

| Feature | Ordinary text | Overflow markers | Labels | Editable text |
|---|---|---|---|---|
| Actual raster font size | Yes | Yes | Yes | No |
| Synthetic slant | Yes | Yes | Yes | Yes |
| Unblurred shadows | Yes | Yes | No | No |
| Text stroke | Yes | Yes | No | No |
| Blurred shadows | No | No | No | No |
| Shared glyph placement cache | Yes | No equivalent here | No equivalent here | No equivalent here |

I would introduce a shared glyph appearance emitter accepting:

- Glyph ID and font face.
- Actual raster size.
- Local baseline.
- Glyph orientation.
- Synthetic skew.
- Color and text effects.
- Clip binding.
- Opacity.

Each text subsystem could retain its specialized layout rules. The final appearance generation would be consistent.

This is directly aligned with your preference for harmonizing systems that perform similar work independently.

## 5. What I would keep

Several implementation details in this file are sound.

### Early publication routing

The unchanged and placement-only paths avoid entering the large closure-heavy `BuildDefinitions()` function.

That is a worthwhile optimization. I would preserve it.

### Immutable page replacement

The localized appearance update constructs replacement pages while leaving the previous packet available to consumers.

This is a good fit for same-frame rendering and safe resource lifetime management.

### Omitted opacity-group checks

The code explicitly guards against growing an appearance that previously had a collapsed opacity group.

That is precisely the kind of correctness safeguard incremental rendering needs.

### Scrollbar movement separation

The canonical scrollbar thumb starts at its original track position, with the hierarchy responsible for applying the current movement.

The code correctly avoids applying the scroll offset twice during repainting.

### Glyph cluster indexing

The final `GlyphClusterIndex` implementation handles ascending and descending glyph clusters and falls back to scanning when the input is nonmonotonic.

I did not find a correctness defect in its binary search or repeated-cluster handling.

## 6. Recommended priority

| Priority | Finding | Benefit | Implementation risk |
|---:|---|---|---|
| 1 | HCSR-081 | Prevents compositing corruption during reuse | Medium |
| 2 | HCSR-082 | Prevents completely incorrect clip visibility | Low–medium |
| 3 | HCSR-083 | Correct perspective clipping | Low |
| 4 | HCSR-094 | More reliable geometric calculations | Low |
| 5 | HCSR-085 | Correct password placeholders | Very low |
| 6 | HCSR-086 | Correct editable font rasterization | Low |
| 7 | HCSR-087 | Correct control appearance | Low–medium |
| 8 | HCSR-092 | Removes quadratic incremental work | Low–medium |
| 9 | HCSR-093 | Accelerates complex appearance replacement | Medium |
| 10 | HCSR-089 | Major reduction in stroked text submissions | Medium–high |
| 11 | HCSR-090 | Correct control label alignment | Low |
| 12 | HCSR-091 | Consistent scrollbar styling | Low |
| 13 | HCSR-084 | Complex CSS clipping support | Medium |
| 14 | HCSR-088 | Blurred text shadow support | Medium–high |

## 7. Review progress

The following file has now been reviewed in its entirety.

| File | Lines | Coverage |
|---|---:|---:|
| [ScenePaintPacket.cs](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs) | 1,995 | 100% |

Additional files were inspected to verify dependencies and downstream behavior. I have conservatively excluded those cross-checks from the cumulative line count.

| Metric | Progress |
|---|---:|
| First-party lines in scope | 215,650 |
| Reviewed through Part 6 | 18,333 |
| Newly reviewed lines | 1,995 |
| **Total reviewed** | **20,328** |
| Remaining | 195,322 |
| Fully reviewed files | 76 |
| **Coverage** | **9.43%** |
| New findings | 14 |
| **Cumulative findings** | **94** |

```text
█████░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░  9.43%
```

These are source-review findings. Except for the independently reproduced floating-point calculation, I have not executed runtime reproductions or performance benchmarks.

## 8. Next priority

I recommend continuing with native packet publication and resource management, followed by the rasterization pipeline.

| Order | Area | Reason |
|---:|---|---|
| 1 | `Hcsr.Scene.Native/Exports.cs` | Native packet lifetime, allocation, copying and cache coherency |
| 2 | `SceneRasterResources.cs` | Resource reuse, invalidation and memory retention |
| 3 | `SceneBoxAppearance.cs` | Background, border and shadow composition |
| 4 | `SceneBoxSurfacePaint.cs` | Raster density and surface generation |
| 5 | `SceneRasterTilePaint.cs` | Tile seams, sampling and excessive rasterization |
| 6 | `SceneGradientPaint.cs` | Gradient accuracy and repeated generation |
| 7 | `SceneMaskPaint.cs` | Mask compositing, clipping and coverage |
| 8 | Text shaping and placement | Glyph accuracy and repeated layout work |

**My main conclusion after these seven installments is that HCSR's incremental architecture is worth retaining.** The most promising performance improvements are increasingly concentrated in repeated processing of unchanged information, excessive appearance expansion and overly broad invalidation. All three can be addressed while preserving your same-frame latency requirement.

---

<a id="part-8"></a>

[Finding index](#finding-index) · [Coverage](HCSR_REVIEW_PROGRESS.md)

# HCSR review — Part 8

**Verdict — Keep the native packet ownership architecture, but reduce unnecessary work at the managed/native boundary.**

The reference-counted submission storage is one of the better-designed parts of HCSR. However, the native export layer still performs considerable work that undermines the incremental rendering optimizations implemented elsewhere.

The most important discovery is that **even a simple text mutation can cause a complete scene traversal looking for images**.

I reviewed all 1,821 lines of `Exports.cs` and cross-checked the related submission storage, appearance records, image resolver, native ABI and Godot integration.

This installment adds **11 findings**, bringing the cumulative total to **105**.

## 1. Most important performance problems

<a id="hcsr-095"></a>

### HCSR-095 — Every mutation batch triggers a complete image discovery traversal

**Severity — High | Verified**

[Exports.cs, lines 1091–1140](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.cs#L1091)<br>
[Exports.cs, lines 746–749](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.cs#L746)<br>
[HostImageResolver.cs, lines 81–107](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/HostImageResolver.cs#L81)

This is the first issue I would address in this installment.

After committing any pending mutation batch, HCSR executes:

```csharp
transaction.Commit();
state.NeedsImageMetadataRefresh = true;
```

The next scene step executes:

```csharp
var imageMetadataChanged =
    state.NeedsImageMetadataRefresh
    && (Runtimes[state.Runtime].ImageResolver
        ?.Apply(mutable) ?? false);
```

The image resolver then traverses the entire document.

```csharp
lock (this)
foreach (var node in scene.TraverseDepthFirst())
{
    // Check whether this node needs image metadata.
}
```

The resolver correctly skips images whose metadata is already available. It still visits every node to make that decision.

Godot registers this resolver in [html_surface_hcsr_newest_backend.cpp, line 658](modules/html_css/backend/html_surface_hcsr_newest_backend.cpp#L658).

#### Practical example

Imagine a dashboard containing 20,000 scene objects and a clock updated every frame.

```html
<span id="clock">12:34:56</span>
```

The application updates only the clock's text.

| Scene size | Node visits per update | Node visits at 60 updates/sec |
|---:|---:|---:|
| 1,000 | 1,000 | 60,000 |
| 10,000 | 10,000 | 600,000 |
| 20,000 | 20,000 | 1,200,000 |
| 100,000 | 100,000 | 6,000,000 |

These are traversal counts, excluding the cost of component lookups and other processing.

It happens even when the document contains no images.

**Recommendation**

Make the existing mutation and resource invalidation system responsible for identifying image metadata candidates.

```text
Mutation
    │
    ├── Text changed              → No image discovery
    ├── Checked state changed     → No image discovery
    ├── Selection changed         → No image discovery
    ├── Image source changed      → Resolve affected image
    ├── Subtree inserted          → Inspect inserted subtree
    └── Global resource change    → Full discovery if necessary
```

An unresolved-image queue maintained by the resource system would provide a clean solution. It should include generated images and style-dependent image selection.

The queue can be consumed synchronously before layout in the same frame.

---

<a id="hcsr-096"></a>

### HCSR-096 — A small appearance change still reconstructs the complete native drawing buffers

**Severity — High | Verified**

[Exports.cs, lines 1342–1356](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.cs#L1342)<br>
[Exports.cs, lines 1376–1390](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.cs#L1376)<br>
[AppearanceRecord.cs](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/AppearanceRecord.cs)

The managed renderer has a sophisticated immutable page system.

For an appearance change, it can replace only the affected pages.

However, native publication allocates complete replacement buffers.

```csharp
draws = Allocate<DrawItem>(packet.Draws.Count);
materials = Allocate<Material>(packet.Draws.Count);
payload = Allocate<byte>(payloadSize);
```

Unchanged pages are copied from the preceding publication.

```csharp
record.CopyFrom(source, from, draws, materials, payload);
```

This avoids recalculating individual material descriptions, which is valuable. It still copies all of their bytes.

#### Estimated native buffer traffic

Assuming ordinary raster draws on a 64-bit build:

| Structure | Approximate size |
|---|---:|
| DrawItem | 40 bytes |
| Material | 16 bytes |
| RasterMaterial | 56 bytes |
| **Total per draw** | **112 bytes** |

| Draw records | Native data reconstructed | At 60 appearance updates/sec |
|---:|---:|---:|
| 1,000 | 112 KB | 6.72 MB/s |
| 10,000 | 1.12 MB | 67.2 MB/s |
| 50,000 | 5.60 MB | 336 MB/s |
| 100,000 | 11.20 MB | 672 MB/s |

These estimates exclude surfaces, hierarchy data, resource liveness, allocation overhead and the eventual GPU transfer.

Placement-only updates already avoid much of this work.

**Recommendation**

Extend the existing exclusive ownership optimization used for surface buffers to the draw, material and payload buffers.

The implementation already detects when no external packet references remain.

```text
Previous packet exclusively owned?
    │
    ├── Yes
    │    Reuse compatible native buffers
    │    Patch changed appearance pages
    │
    └── No
         Allocate independent buffers
         Preserve the previous publication
```

For variable-length material payloads, use page-local storage or track relocated ranges carefully.

This must retain the current guarantee that outstanding packet handles remain immutable.

---

<a id="hcsr-097"></a>

### HCSR-097 — Unchanged raster resources are repeatedly pinned and unpinned

**Severity — Medium-high | Verified**

[Exports.cs, lines 1365–1375](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.cs#L1365)<br>
[Exports.cs, lines 1381–1388](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.cs#L1381)<br>
[SubmissionInputs.cs, lines 10–35](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/SubmissionInputs.cs#L10)

When rebuilding native appearance storage, the renderer creates a new dictionary of raster pins.

```csharp
pins = new Dictionary<ulong, MemoryHandle>();
```

Even when an appearance page is reused unchanged, every image belonging to that page goes through `Pin()` again.

```csharp
foreach (var image in record.Images)
    Pin(image);
```

The previous packet's pins remain alive while this occurs.

The current implementation is correct regarding pointer lifetime under ordinary publication. It performs avoidable pinning and disposal operations.

Interestingly, HCSR already solved a closely related problem for:

- Clip records.
- Clip planes.
- Raster demand scales.
- Hierarchy pages.

Those resources use reference-counted pinned inputs.

**Recommendation**

Harmonize raster pin management with `PinnedInput<T>`.

```text
Immutable raster image
        │
        ▼
Shared pixel pin
        ├── Publication A
        ├── Publication B
        └── Publication C
```

Release the pin when its final publication reference disappears.

I would keep ownership bounded to live publications. A permanent pin cache could introduce undesirable managed heap fragmentation and resource retention.

This is another strong candidate for the cache harmonization you previously requested.

---

<a id="hcsr-098"></a>

### HCSR-098 — The raster page image collector accidentally retains the previous page's working list

**Severity — Medium | Verified**

[Exports.cs, lines 1365–1392](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.cs#L1365)<br>
[Exports.cs, line 1496](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.cs#L1496)

This is a subtle performance defect.

`Pin()` has an additional responsibility beyond pinning the image.

```csharp
if (pageImages is not null && !pageImages.Contains(image))
    pageImages.Add(image);
```

When a changed page begins, `pageImages` becomes a new list.

When the page finishes, its contents are copied into an array.

```csharp
record.Images = pageImages!.ToArray();
```

The working list remains assigned.

If the subsequent pages are reused, their pinning operations continue appending images to the preceding page's working list.

```text
Changed page A
    Build image collection
    Save array

Unchanged page B
    Append images to A's obsolete working list

Unchanged page C
    Append images to A's obsolete working list

Unchanged page D
    Append images to A's obsolete working list
```

For a localized change near the beginning of a large document, this can create an increasingly expensive linear `Contains()` search across many unrelated pages.

With 5,000 distinct subsequent images, the redundant list comparisons can approach 12.5 million.

The saved page array remains correct because it was already copied.

**Recommendation**

Separate these operations.

```csharp
PinImage(image);
CollectPageImage(image);
```

Only collect page membership while encoding a newly calculated page.

An immediate fix would be clearing the `pageImages` reference before processing reused pages.

This is a particularly attractive optimization because it has little architectural risk.

---

<a id="hcsr-099"></a>

### HCSR-099 — Resource liveness is reconstructed in full for every new appearance publication

**Severity — Medium-high | Verified**

[Exports.cs, lines 1507–1511](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.cs#L1507)<br>
[Exports.cs, lines 1637–1668](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.cs#L1637)

Every newly constructed submission rebuilds native arrays containing:

- Live raster identities.
- Live glyph identities.
- Live image source strings.

The image sources receive particularly expensive treatment.

```csharp
var bytes = Encoding.UTF8.GetBytes(image);
var data = PacketState.Allocate<byte>(bytes.Length);
bytes.CopyTo(new Span<byte>(data, bytes.Length));
```

Each image source requires a managed byte array, unmanaged allocation and copy. Its unmanaged storage is individually freed when the submission retires.

Consider a document containing 2,000 distinct image URLs where one button changes color.

The native liveness publication can repeat thousands of allocations despite unchanged image membership.

**Recommendation**

Treat immutable resource membership as a separately shareable publication.

```text
Drawing publication
    ├── Appearance definitions
    ├── Placement hierarchy
    ├── Surface inputs
    └── Resource membership
            ├── Raster IDs
            ├── Glyph IDs
            └── Image identifiers
```

Only replace membership storage when the actual resource set changes.

For image identifiers, a single contiguous UTF-8 allocation with offset records would also reduce allocator traffic.

This is an opportunity to extend the existing reference-counted ownership model.

---

## 2. Correctness and reliability

<a id="hcsr-100"></a>

### HCSR-100 — Legacy input event arrays are read using the wrong stride

**Severity — High for ABI compatibility | Verified**

[Exports.cs, lines 368–377](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.cs#L368)<br>
[Exports.cs, lines 1738–1746](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.cs#L1738)<br>
[hcsr_scene.h, lines 663–682](thirdparty/hcsr_newest/native/include/hcsr_scene.h#L663)

The ABI explicitly supports legacy input structures.

```csharp
public const uint LegacySize = 52;
```

However, the implementation reads the event before checking the size.

```csharp
var input = events[index];

if (input.StructSize < InputEvent.LegacySize)
    return Fail(...);
```

`events[index]` uses the full current structure size and stride.

On a conventional 64-bit build, the previous structure can occupy 56 bytes after alignment, while the extended structure occupies 72 bytes.

| Event | Legacy array offset | Current indexing offset |
|---|---:|---:|
| 0 | 0 | 0 |
| 1 | 56 | 72 |
| 2 | 112 | 144 |
| 3 | 168 | 216 |

The second legacy event is therefore read from the wrong location.

Even one legacy event can cause a read beyond the caller's declared structure.

I checked Godot's current caller at [html_surface_hcsr_newest_backend.cpp, line 1150](modules/html_css/backend/html_surface_hcsr_newest_backend.cpp#L1150). It submits current-size events individually, so this is not an immediate defect in the current Godot input path.

**Recommendation**

Either formally remove unsupported legacy input array compatibility through an ABI revision, or read the declared legacy layout using an explicitly defined stride and copy only fields present in that layout.

The step descriptor already handles its legacy extension more carefully.

---

<a id="hcsr-101"></a>

### HCSR-101 — A rejected input batch can leave earlier events queued

**Severity — Medium | Verified**

[Exports.cs, lines 366–383](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.cs#L366)

Input validation and queue insertion happen in the same loop.

```csharp
for (...)
{
    // Validate event.

    SceneInputQueueSystem.Enqueue(...);
}
```

Consider a batch containing:

1. Pointer pressed.
2. Pointer moved.
3. Invalid event.
4. Pointer released.

The function returns an error at event three, while the first two events remain queued.

The next frame can receive a press without its corresponding release.

If an application corrects and resubmits the entire batch, the earlier events can also be duplicated.

This is inconsistent with the more careful mutation acceptance path, which validates into temporary storage before adding commands to the live queue.

**Recommendation**

Validate and map all events first, then append them together.

Preserve a zero-allocation fast path for Godot's normal single-event call.

---

<a id="hcsr-102"></a>

### HCSR-102 — Clipboard reads can consume mutation rejections before Godot receives them

**Severity — Medium-high | Verified control flow**

[Exports.cs, lines 678–702](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.cs#L678)<br>
[Exports.cs, lines 1091–1140](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.cs#L1091)<br>
[html_surface_hcsr_newest_backend.cpp, lines 1290–1299](modules/html_css/backend/html_surface_hcsr_newest_backend.cpp#L1290)

The clipboard API flushes pending mutations to support operations such as selecting text and copying immediately before the next rendered frame.

That is a reasonable same-frame behavior.

The problem occurs when one of the pending mutations is rejected.

```csharp
var rejection = FlushPendingMutations(state, mutable);

if (rejection is not null)
    return Fail(...);
```

`FlushPendingMutations()` commits valid mutations and clears the pending mutation list before returning the rejection.

Godot's clipboard caller converts this failure to `ERR_UNAVAILABLE`.

When the next scene step runs, the rejected mutation has already disappeared. The normal `HCSR_STEP_RESULT_MUTATION_REJECTED` reporting path no longer sees it.

#### Example

```text
Queue replacement of a panel
Queue modification of a child removed by that replacement
Request clipboard contents
Advance scene
```

The replacement is committed. The invalid child modification is consumed. The application can receive a clipboard failure without its usual mutation rejection notification.

**Recommendation**

Retain unreported mutation rejections in `SceneState` until the next successful scene step reports them.

Keep the synchronous clipboard behavior and ensure rejected commands are never replayed.

---

<a id="hcsr-103"></a>

### HCSR-103 — Queued form-state queries can resolve against obsolete DOM identities

**Severity — Medium | Verified inconsistency**

[Exports.cs, lines 475–495](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.cs#L475)<br>
[Exports.cs, lines 1201–1239](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.cs#L1201)<br>
[hcsr_scene.h, lines 819–827](thirdparty/hcsr_newest/native/include/hcsr_scene.h#L819)

Mutation application correctly recognizes that earlier commands can change the identity of subsequent targets.

For example, after an inner-HTML replacement, target resolution is deferred until execution.

The pending form-state queries instead use:

```csharp
mutation.Node ?? MutationTarget(state.Document.Scene, mutation)
```

That resolves the target against the currently committed DOM.

Consider this sequence:

```html
<input id="name" value="Alice">
```

```text
1. Queue replacement of the containing panel.
2. The replacement contains a new input with id="name".
3. Queue setting "name" to "Bob".
4. Query form state before the next step.
```

The query can attribute the pending value to the old input object, including its obsolete object ID, selection, disabled state and other metadata.

The eventual mutation applies to the newly created input.

This is particularly relevant because the native API explicitly promises read-your-writes behavior for queued form values and checked states.

**Recommendation**

Define a consistent rule for form queries across pending structural mutations.

For ordinary value and checkbox updates, retain the inexpensive pending-value overlay.

When object identity is ambiguous, either resolve through a transaction-aware identity mapping or explicitly report that the target cannot yet be identified.

Avoid silently combining the old object's properties with the new object's pending value.

---

## 3. Profiling problems

<a id="hcsr-104"></a>

### HCSR-104 — The profiler can underreport layout time and misattribute it to styling

**Severity — High for optimization decisions | Verified**

[Exports.cs, lines 738–769](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.cs#L738)<br>
[Exports.cs, lines 1143–1174](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.cs#L1143)<br>
[SceneLayoutSystem.cs, lines 122–125](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L122)

This is important because inaccurate profiling can lead to optimizing the wrong subsystem.

The layout profiler stores the last completed layout and increments a counter.

```csharp
profileComponent.Last = profile;
profileComponent.LayoutCount++;
```

The native wrapper obtains the layout work since a previous counter using:

```csharp
component.LayoutCount > priorCount
    ? component.Last
    : default;
```

If multiple layouts occurred during the measured interval, only the last one's duration and node counts are returned.

#### Example

Suppose input processing triggers three layout passes.

| Layout pass | Actual duration |
|---|---:|
| Mutation-related layout | 3.0 ms |
| Interaction-related layout | 2.0 ms |
| Final layout | 0.5 ms |
| **Total** | **5.5 ms** |

The native `LayoutSince()` function reports 0.5 ms for that interval.

The missing five milliseconds can subsequently be attributed to styling because the implementation calculates:

```csharp
styleSeconds = Math.Max(
    0,
    output->InputSeconds
        - inputLayout.TotalMilliseconds / 1000d);
```

Input processing, resource discovery, mutation application and unrelated work are also included in this derived style measurement.

The profiler already has proper accumulated counters for individual style stages, making this inconsistency particularly unfortunate.

**Recommendation**

Use accumulated layout totals, following the existing style profiling model.

```text
Before step       Snapshot cumulative counters
After step        Snapshot cumulative counters
Reported work     Difference between snapshots
```

Track at least:

- Layout duration.
- Layout passes.
- Node calls.
- Intrinsic measurements.
- Text shaping.
- Positioning.
- Finalization.
- Resource discovery.
- Mutation application.

I would correct this before relying on fine-grained benchmark comparisons.

Previously collected whole-frame measurements can remain useful. The reported breakdown may be misleading.

---

## 4. Additional avoidable allocation

<a id="hcsr-105"></a>

### HCSR-105 — UTF-8 sizing queries allocate and encode complete strings unnecessarily

**Severity — Low-medium | Verified**

[Exports.cs, lines 1029–1037](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.cs#L1029)

The shared copy helper always allocates a complete UTF-8 byte array.

```csharp
var bytes = Encoding.UTF8.GetBytes(value);
*outputRequired = (nuint)bytes.Length + 1;

if (utf8 is null || capacity < *outputRequired)
    return Result.BufferTooSmall;
```

The standard usage pattern calls this function twice.

```text
First call
    Allocate UTF-8 byte array
    Encode string
    Return required size
    Discard array

Second call
    Allocate UTF-8 byte array
    Encode string
    Copy into caller buffer
    Discard array
```

This affects element attributes, form values, clipboard selection and other native string queries.

Large editable documents or frequent interactions can generate significant transient allocations.

**Recommendation**

Calculate the required size without allocating an array, then encode directly into the caller's provided span.

```csharp
int count = Encoding.UTF8.GetByteCount(value);
*outputRequired = checked((nuint)count + 1);

if (utf8 is null || capacity < *outputRequired)
    return Result.BufferTooSmall;

Encoding.UTF8.GetBytes(
    value.AsSpan(),
    new Span<byte>(utf8, count));

utf8[count] = 0;
return Result.Ok;
```

This preserves the ABI and eliminates the intermediate byte arrays.

The same technique could be applied to image material encoding.

---

## 5. What is already well designed

I found several parts of this implementation that I would explicitly preserve.

### Reference-counted native packet ownership

[Exports.cs, lines 823–831](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.cs#L823)

The scene cache and public packet handles own separate references.

That allows the scene to advance while a previous packet remains available to a consumer.

This is an important property for the Godot integration.

### Separation of immutable drawing storage and frame placement

[Exports.cs, lines 1299–1340](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.cs#L1299)

The implementation correctly shares immutable drawing streams across placement updates.

```text
Drawing storage
    ├── Surfaces
    ├── Draw items
    ├── Materials
    ├── Clip definitions
    └── Raster resources

Frame publication
    ├── Reference to drawing storage
    ├── Current hierarchy
    └── Optional resolved reference states
```

This is the right general architecture for scroll and transform animations.

### Exclusive surface-buffer transfer

[Exports.cs, lines 1314–1322](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.cs#L1314)<br>
[SubmissionInputs.cs, lines 68–79](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/SubmissionInputs.cs#L68)

The code checks that the preceding publication and its shared storage are exclusively owned before transferring their surface allocation.

The transfer also occurs at the end of preparation, reducing the possibility of invalidating the preceding publication during construction.

I would extend this approach to compatible appearance buffers.

### Mutation transaction ordering

The mutation system deliberately defers target resolution after structural mutations and ID changes.

That correctly supports operations such as:

```text
Insert new HTML
Modify one of the newly inserted elements
Change its attributes
Scroll it into view
Render the result in the current frame
```

This is exactly the behavior that should survive future optimizations.

### Raster pointer lifetime

I specifically checked the reused-page path because copying material bytes containing native pixel pointers can be dangerous.

The existing code retains the preceding owner while acquiring the new pins. Under its ordinary ownership model, the copied pointers remain valid during this transition.

I did not find evidence of an ordinary placement-update use-after-free in this path.

---

## 6. Architectural recommendation — Harmonize native resource ownership

After reviewing the GPU packet, paint packet and native export layers, a common pattern is becoming clear.

HCSR already has several mechanisms solving variations of the same ownership problem.

| Resource | Current strategy |
|---|---|
| Surface definitions | Native buffer with exclusive transfer |
| Clip records | Reference-counted pinned input |
| Clip planes | Reference-counted pinned input |
| Raster scales | Reference-counted pinned input |
| Hierarchy pages | Shared pinned immutable pages |
| Raster pixels | Per-submission pin dictionary |
| Appearance draw items | Full replacement and copying |
| Material descriptions | Full replacement and copying |
| Resource liveness | Full replacement and copying |
| Image identifiers | Individual unmanaged allocations |

I would harmonize these around three established ownership strategies.

| Strategy | Applicable resources |
|---|---|
| Shared immutable inputs | Clip tables, raster pixels, hierarchy pages, raster demand |
| Exclusive writable buffers | Surfaces, draw items, compatible material payloads |
| Shared immutable resource sets | Liveness tables, image identifiers, glyph membership |

The resulting architecture would look like this:

```text
                  Scene publication
                          │
          ┌───────────────┼────────────────┐
          ▼               ▼                ▼
   Drawing storage   Placement inputs   Resource sets
          │               │                │
    ┌─────┴─────┐    Shared hierarchy   Shared pins
    ▼           ▼         pages          and IDs
 Surfaces    Materials
    │           │
    └─────┬─────┘
          ▼
  Native packet view
          │
          ▼
    Godot renderer
```

Each resource should have an independent lifetime and revision appropriate to what actually changed.

This can remain entirely synchronous. All required resources would be available before returning the current scene step.

## 7. Recommended implementation order

| Priority | Finding | Expected benefit | Risk |
|---:|---|---|---|
| 1 | HCSR-098 | Eliminates accidental quadratic image searches | Very low |
| 2 | HCSR-104 | Trustworthy performance measurements | Low |
| 3 | HCSR-095 | Avoids full-document scans after ordinary mutations | Medium |
| 4 | HCSR-105 | Eliminates unnecessary UTF-8 allocations | Very low |
| 5 | HCSR-100 | Correct legacy ABI handling | Low |
| 6 | HCSR-101 | Consistent input batch acceptance | Low |
| 7 | HCSR-102 | Reliable mutation rejection reporting | Low |
| 8 | HCSR-103 | Consistent pending form-state queries | Medium |
| 9 | HCSR-097 | Reduces raster pinning overhead | Medium |
| 10 | HCSR-099 | Avoids repeated resource membership reconstruction | Medium |
| 11 | HCSR-096 | Reduces native publication memory bandwidth | Medium-high |

HCSR-096 potentially offers the largest improvement on very large documents with localized appearance updates. Its ownership implications justify tackling it after the simpler changes.

## 8. Review progress

The following file has been reviewed in its entirety.

| File | Lines | Coverage |
|---|---:|---:|
| [Exports.cs](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.cs) | 1,821 | 100% |

I also examined the related native storage implementations and engine call sites. I have conservatively excluded those cross-checks from the cumulative coverage count to avoid double-counting.

| Metric | Progress |
|---|---:|
| First-party lines in scope | 215,650 |
| Reviewed through Part 7 | 20,328 |
| Newly reviewed lines | 1,821 |
| **Total reviewed** | **22,149** |
| Remaining | 193,501 |
| Fully reviewed files | 77 |
| **Coverage** | **10.27%** |
| New findings | 11 |
| **Cumulative findings** | **105** |

```text
█████░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░  10.27%
```

All findings in this installment are based on static source inspection. The operation counts and memory traffic estimates are calculated examples, without measured runtime timings.

**No files changed. No builds performed. No editor interaction.**

## 9. Next installment

The next priority is the raster resource system.

1. `SceneRasterResources.cs`
2. `SceneRasterImage.cs`
3. `SceneResourceLiveness.cs`
4. `SceneBoxAppearance.cs`
5. `SceneBoxSurfacePaint.cs`

I want to establish exactly how HCSR decides that previously rasterized pixels remain valid, how much memory it retains, whether equivalent resources are unnecessarily duplicated and whether the current invalidation rules can produce stale appearances.

That is the next major area where I expect to find opportunities to improve both rendering accuracy and performance while preserving same-frame latency.

---

<a id="part-9"></a>

[Finding index](#finding-index) · [Coverage](HCSR_REVIEW_PROGRESS.md)

# HCSR review — Part 9

**Verdict — The raster resource architecture is fundamentally sound, but its cache keys, resource accounting and raster resolution policies need harmonization.**

This installment uncovered several important problems affecting both rendering quality and memory consumption. In particular, HCSR can retain multiple identical decoded copies of the same bitmap, reuse a background raster generated at a different SVG resolution, and allocate hundreds of megabytes for a sufficiently large tiled background.

The nine-slice optimization for ordinary boxes is particularly good. I would preserve and extend it.

I reviewed **15 complete files containing 1,783 lines** and cross-checked their consumers in the native adapter and Godot renderer.

This installment adds **14 findings**, bringing the cumulative total to **119**.

## 1. Most serious rendering defects

<a id="hcsr-106"></a>

### HCSR-106 — Attached backgrounds can reuse rasterized SVG pixels from the wrong resolution

**Severity — High | Verified cache-key inconsistency**

[SceneBackgroundImagePaint.cs, lines 177–206](thirdparty/hcsr_newest/src/Renderer.Scene/SceneBackgroundImagePaint.cs#L177)<br>
[SceneRasterResources.cs, lines 17–27](thirdparty/hcsr_newest/src/Renderer.Scene/SceneRasterResources.cs#L17)

The attached-background renderer resolves its source image using the original requested density.

```csharp
image = resources.ResolveAsset(
    service, url.Url, placement.Size, density);
```

It then rounds the density to a whole-number tier.

```csharp
density = SceneRasterDensity.ForSurface(density);
```

The resulting background tile cache key contains the rounded density and the source URL. It does not contain the identity of the resolved source raster.

Consider a 100 × 100 CSS pixel SVG background.

```css
.panel {
    background-image: url(icon.svg);
    background-attachment: fixed;
    background-size: 100px 100px;
}
```

| Parameter | First publication | Second publication |
|---|---:|---:|
| Requested density | 1.1 | 1.9 |
| SVG source raster | 110 × 110 | 190 × 190 |
| Background density tier | 2 | 2 |
| Background tile cache key | A | A |

The second publication can resolve the higher-quality source image and subsequently reuse the background tile painted from the lower-quality image.

The stale reuse follows directly from the cache-key construction when the remaining placement inputs are unchanged. Its visual severity depends on the SVG and scaling.

**Recommendation**

Include the actual resolved source raster identity and optional spacing-tile identity in the final background appearance key.

Alternatively, establish the final density tier before requesting source rasterization so the source and destination policies agree.

I prefer including explicit source identities because it also handles future resource replacement and reloads.

---

<a id="hcsr-107"></a>

### HCSR-107 — Rounded overflow clipping ignores perspective projection

**Severity — High | Verified**

[SceneBoxPaintGeometry.cs, lines 134–155](thirdparty/hcsr_newest/src/Renderer.Scene/SceneBoxPaintGeometry.cs#L134)<br>
[ScenePaintPacket.cs, lines 1519–1533](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L1519)

In Part 7, HCSR-083 identified a perspective projection problem in CSS `clip-path`.

I have now confirmed that the ordinary rounded box contour implementation has the same mathematical defect.

```csharp
var v = Vector3.Transform(
    new Vector3(p, 0), transform);

return new Vector2(v.X, v.Y);
```

This omits the homogeneous division by W.

Unlike the previous finding, this affects ordinary box clipping without requiring explicit `clip-path`.

```css
.card {
    width: 400px;
    height: 250px;
    overflow: hidden;
    border-radius: 30px;
    transform: perspective(500px) rotateY(45deg);
}
```

Potential consequences include:

- Child elements escaping rounded corners.
- Background images clipped at incorrect positions.
- Misaligned curved borders and content.
- Incorrect clipping during 3D animations.
- Disagreement between backdrop coverage and foreground appearance.

**Recommendation**

Replace the contour-specific projection with the shared `SceneProjection.Project()` implementation.

HCSR-083 and HCSR-107 should be addressed together. The renderer should have one authoritative implementation of point projection and projected contour handling.

---

<a id="hcsr-108"></a>

### HCSR-108 — An attached background without an explicit image can throw during painting

**Severity — High | Verified unsafe lookup, runtime trigger requires confirmation**

[SceneAttachedBackground.cs, lines 11–20](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAttachedBackground.cs#L11)<br>
[SceneAttachedBackground.cs, lines 39–59](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAttachedBackground.cs#L39)<br>
[SceneBackgroundImagePaint.cs, lines 177–183](thirdparty/hcsr_newest/src/Renderer.Scene/SceneBackgroundImagePaint.cs#L177)

The attached-background system explicitly handles the absence of a background image.

```csharp
var images = values.GetValueOrDefault(
    CssPropertyId.BackgroundImage)
    ?? K(CssKeyword.None);
```

It then iterates the resulting layers and calls `DescribeLayer()`.

That function performs a direct dictionary lookup.

```csharp
var sources = values["background-image"]
    .Split(CssValueSeparator.Comma);
```

The property map throws `KeyNotFoundException` when a property is missing.

A candidate reproduction is:

```css
.panel {
    background-color: red;
    background-attachment: fixed;
}
```

Whether this reaches the exception depends on whether the applicable style compilation path materializes the initial `background-image` property.

The inconsistent handling itself is verified.

This deserves attention because Godot treats a failed native scene step as a terminal rendering error in [html_surface_hcsr_newest_backend.cpp, line 923](modules/html_css/backend/html_surface_hcsr_newest_backend.cpp#L923).

**Recommendation**

Skip `none` image layers before invoking the image painter and use a consistent default-value accessor throughout background evaluation.

A missing image should never prevent an otherwise valid background color from rendering.

---

<a id="hcsr-109"></a>

### HCSR-109 — Null raster results can remain cached indefinitely

**Severity — Medium-high | Verified cache behavior**

[SceneRasterResources.cs, lines 124–145](thirdparty/hcsr_newest/src/Renderer.Scene/SceneRasterResources.cs#L124)<br>
[SceneRasterResources.cs, lines 197–216](thirdparty/hcsr_newest/src/Renderer.Scene/SceneRasterResources.cs#L197)

The raster cache stores unsuccessful painting results.

```csharp
image = request.Paint(scratch.Workspace);

entry = new Entry(request.Inputs, image);
images.Add(request.Inputs, entry);
```

Subsequent requests immediately return the stored result.

```csharp
if (images.TryGetValue(request.Inputs, out var entry))
{
    Touch(entry);
    return entry.Image;
}
```

`entry.Image` may be null.

There is an additional problem in resource retention. `KeepPublished()` only rejects a binding when a **non-null** image is missing from the published resource set.

A failed image request can therefore remain associated with an active box indefinitely.

#### Example

1. An SVG background is requested.
2. The host cannot supply its pixels at that moment.
3. The cache stores a null result.
4. The asset becomes available later.
5. The same background is repainted using identical input values.
6. The cached null result is returned again.

Changing an asset at the same URL or recovering from a transient resource failure is particularly relevant here.

I have verified the permanent negative-cache behavior while the entry remains active. I have not established how frequently Godot's current synchronous asset loader produces recoverable failures.

**Recommendation**

Distinguish between three outcomes.

| Outcome | Cache behavior |
|---|---|
| Successfully rendered pixels | Cache normally |
| Intentionally empty appearance | Cache as a valid empty result |
| Failed or unavailable resource | Associate with resource revision or explicit retry eligibility |

A failed resource should become eligible for resolution when its source revision changes.

This does not require asynchronous loading or continuous polling.

---

<a id="hcsr-110"></a>

### HCSR-110 — Box shadows ignore output density and transform magnification

**Severity — Medium-high | Verified**

[SceneBoxAppearance.cs, lines 93–95](thirdparty/hcsr_newest/src/Renderer.Scene/SceneBoxAppearance.cs#L93)<br>
[SceneBoxAppearance.cs, lines 123–125](thirdparty/hcsr_newest/src/Renderer.Scene/SceneBoxAppearance.cs#L123)<br>
[SceneShadowPaint.cs, lines 22–57](thirdparty/hcsr_newest/src/Renderer.Scene/SceneShadowPaint.cs#L22)

Ordinary box surfaces calculate raster resolution using both the scene transform and output density.

Shadows do not receive either parameter.

```csharp
var shadow = SceneShadowPaint.Describe(
    node, box, false);
```

Inside the shadow painter:

```csharp
float scale = Math.Min(
    1,
    1024 / Math.Max(bounds.Width, bounds.Height));
```

The shadow raster never exceeds one source pixel per CSS pixel.

Consider a 200 × 100 button with a small sharp shadow.

```css
button {
    border-radius: 8px;
    box-shadow: 0 1px 2px #0008;
}
```

| Output scale | Shadow source density | Approximate magnification |
|---:|---:|---:|
| 1× | 1× | 1× |
| 2× | 1× | 2× |
| 3× | 1× | 3× |
| 4× | 1× | 4× |

This particularly affects:

- Small blur radii.
- Sharp spread shadows.
- Inset shadows.
- High-DPI interfaces.
- Transformed controls.

The sharpness mismatch is predictable from the resolution policy, although I have not measured its pixel difference.

**Recommendation**

Introduce a shadow-specific density policy in `SceneRasterDensity`.

Allow a lower density for heavily blurred shadows when mathematically justified, while retaining higher resolution for hard edges and narrow blur radii.

Avoid applying the maximum box density blindly to all shadows because that could substantially increase rasterization cost.

---

<a id="hcsr-111"></a>

### HCSR-111 — Large shadows lose resolution before nine-slice compression is applied

**Severity — Medium-high | Verified**

[SceneShadowPaint.cs, lines 43–82](thirdparty/hcsr_newest/src/Renderer.Scene/SceneShadowPaint.cs#L43)

The shadow implementation contains a useful nine-slice optimization.

It detects straight, invariant portions of the shadow and compresses them into a narrow stretchable region.

However, resolution is reduced based on the original full box size **before** calculating the compressed representation.

```csharp
float scale = Math.Min(
    1,
    1024 / Math.Max(bounds.Width, bounds.Height));
```

Only afterwards does it determine the compact raster dimensions.

Consider a panel that is 4,096 pixels wide and has a six-pixel blur radius.

The scale becomes slightly less than 0.25, so the blur radius is represented by approximately 1.5 raster pixels.

The compact nine-slice shadow might fit comfortably into a small texture at full resolution.

The quality loss is therefore avoidable for many large rectangular elements.

**Recommendation**

Calculate the required invariant edge and corner support in logical coordinates first.

Then choose the raster scale using the compact dimensions and the actual physical output demand.

```text
Current
    Full box dimensions
        ↓
    Reduce resolution
        ↓
    Compress straight portions

Recommended
    Determine required edge support
        ↓
    Calculate compact dimensions
        ↓
    Select appropriate resolution
```

This could improve shadow quality without proportionately increasing memory usage.

---

<a id="hcsr-112"></a>

### HCSR-112 — Background raster downscaling can alias fine image details

**Severity — Medium | Verified sampling limitation**

[SceneRasterImage.cs, lines 15–50](thirdparty/hcsr_newest/src/Renderer.Scene/SceneRasterImage.cs#L15)<br>
[SceneImageSampling.cs, lines 18–35](thirdparty/hcsr_newest/src/Renderer.Scene/SceneImageSampling.cs#L18)<br>
[SceneBackgroundImagePaint.cs, lines 132–155](thirdparty/hcsr_newest/src/Renderer.Scene/SceneBackgroundImagePaint.cs#L132)

HCSR already implements an exact box-coverage sampler.

```csharp
internal Vector4 SampleArea(Vector2 low, Vector2 high)
```

However, I found no callers of this function in `Renderer.Scene`.

The ordinary automatic image sampling path uses four-texel bilinear interpolation.

Imagine a 2,048 × 2,048 bitmap displayed as a 64 × 64 CSS background.

Each output pixel represents approximately 32 × 32 source pixels.

| Sampling technique | Source texels contributing to one output pixel |
|---|---:|
| Current bilinear sampling | 4 |
| Full area coverage | Up to 1,024 |

For detailed patterns, the current result can suffer from:

- Moiré patterns.
- Missing thin lines.
- Incorrect average colors.
- Flickering details as image dimensions change.

**Recommendation**

Introduce footprint-aware minification for automatic image rendering.

The existing `SampleArea()` implementation is a useful correctness reference. For repeated sampling, use prefiltered mip levels or another efficient area-filtering technique.

Preserve the intended behavior of `pixelated` and `crisp-edges`.

---

## 2. Memory and cache efficiency

<a id="hcsr-113"></a>

### HCSR-113 — The same bitmap can be decoded and retained multiple times at different requested sizes

**Severity — High | Verified across HCSR and Godot**

[SceneRasterResources.cs, lines 8–27](thirdparty/hcsr_newest/src/Renderer.Scene/SceneRasterResources.cs#L8)<br>
[SceneImageSourceMetadata.cs, lines 23–28](thirdparty/hcsr_newest/src/Renderer.Scene/SceneImageSourceMetadata.cs#L23)<br>
[hcsr_newest_raster_resources.cpp, lines 82–142](modules/html_css/backend/hcsr_newest_raster_resources.cpp#L82)<br>
[HostImageResolver.cs, lines 159–174](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/HostImageResolver.cs#L159)

This is probably the most important memory optimization in this installment.

The managed asset cache key includes the requested raster dimensions.

```csharp
private sealed record AssetInput(
    string Source,
    int Width,
    int Height,
    int Orientation,
    float StrokeScale);
```

This is appropriate for SVGs, whose pixels depend on the requested dimensions.

The Godot bitmap decoder, however, decodes PNG, JPEG and BMP images at their original dimensions through the relevant code path.

HCSR subsequently copies those original pixels into a new managed raster image.

#### Example

```css
.small  { background-size: 32px 32px; }
.medium { background-size: 64px 64px; }
.large  { background-size: 128px 128px; }
```

All three elements use the same 2,048 × 2,048 PNG.

The cache can contain:

```text
AssetInput(icon.png, 32, 32)    → 2048 × 2048 pixels
AssetInput(icon.png, 64, 64)    → 2048 × 2048 pixels
AssetInput(icon.png, 128, 128)  → 2048 × 2048 pixels
```

Each decoded copy occupies 16 MiB.

| Distinct requested sizes | Potential decoded pixel storage |
|---:|---:|
| 1 | 16 MiB |
| 3 | 48 MiB |
| 10 | 160 MiB |
| 30 | 480 MiB |

These figures assume simultaneous retained requests and exclude generated background surfaces and GPU storage.

**Recommendation**

Separate decoded bitmap identity from resolution-dependent vector rasterization.

```text
Source asset
    │
    ├── Bitmap
    │     One decoded image per source revision
    │
    └── Vector image
          Resolution-dependent raster variants
```

Account for orientation and any host-specific decoding behavior.

This would reduce decoding, pixel copying, managed memory, pinning and garbage collection pressure.

---

<a id="hcsr-114"></a>

### HCSR-114 — The active raster cache has no memory budget

**Severity — High | Verified design limitation**

[SceneRasterResources.cs, lines 29–30](thirdparty/hcsr_newest/src/Renderer.Scene/SceneRasterResources.cs#L29)<br>
[SceneRasterResources.cs, lines 170–196](thirdparty/hcsr_newest/src/Renderer.Scene/SceneRasterResources.cs#L170)

The cache establishes two limits.

```csharp
internal const long MaxInactiveBytes = 8 * 1024 * 1024;
internal const int MaxInactiveEntries = 128;
```

Both limits apply exclusively to inactive resources.

```csharp
while (InactiveBytes > MaxInactiveBytes
    || InactiveEntries > MaxInactiveEntries)
```

Resources belonging to the current publication are protected against eviction.

That protection is necessary for correctness. The problem is that active publication membership does not establish a practical memory ceiling.

For example, 300 independent 512 × 512 raster images consume approximately 300 MiB of managed pixel storage alone.

The situation becomes more significant when the renderer also retains intermediate source assets, native pinning, decoded host images and GPU atlas allocations.

**Recommendation**

Keep the existing inactive-resource history limits.

Add separate accounting for:

- Active published images.
- Intermediate decoded assets.
- Reconstructible appearance inputs.
- Resources retained by outstanding native packets.
- GPU atlas allocations.
- Temporary rasterization buffers.

For active resources under pressure, first eliminate duplicate and reconstructible intermediates. Avoid evicting pixels required by a current publication.

---

<a id="hcsr-115"></a>

### HCSR-115 — Large local backgrounds eagerly rasterize their complete scrollable area

**Severity — High | Verified**

[SceneAttachedBackground.cs, lines 45–65](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAttachedBackground.cs#L45)<br>
[SceneBackgroundImagePaint.cs, lines 193–207](thirdparty/hcsr_newest/src/Renderer.Scene/SceneBackgroundImagePaint.cs#L193)

For `background-attachment: local`, the renderer expands the background domain based on the scrollable content extent.

```csharp
domain = domain with {
    Width = ...,
    Height = domain.Height
        - reserved.Y
        + Math.Max(0,
            scroll.ContentExtent.Y
            - scroll.ViewportExtent.Y)
};
```

The painter then creates tiles covering the entire resulting domain.

```csharp
for (int y = 0; y < height; y += TileSize)
for (int x = 0; x < width; x += TileSize)
{
    // Describe tile.
}
```

The caller resolves those tiles immediately.

Consider:

```css
.document {
    width: 1280px;
    height: 720px;
    overflow: auto;
    background-attachment: local;
    background-image: linear-gradient(#222, #444);
}
```

Suppose that document contains 10,000 CSS pixels of vertical content.

| Output density | Approximate raw background storage |
|---:|---:|
| 1× | 48.8 MiB |
| 2× | 195.3 MiB |
| 3× | 439.5 MiB |
| 4× | 781.3 MiB |

These are theoretical BGRA storage requirements before tile support margins and other overhead.

The visible viewport covers only a fraction of that background.

**Recommendation**

Introduce visible-region tile selection with a small surrounding margin.

For your same-frame requirement, this must be integrated into synchronous placement evaluation.

```text
Scroll position changes
        ↓
Determine visible tile coordinates
        ↓
Reuse existing visible tiles
        ↓
Synchronously generate missing tiles
        ↓
Publish complete current frame
```

No visible tile should be deferred to the following frame.

I would also investigate whether common linear gradients can be represented analytically or by compact one-dimensional rasters, avoiding full-area rasterization entirely when their semantics permit it.

---

<a id="hcsr-116"></a>

### HCSR-116 — Intermediate source images are treated as permanently active box resources

**Severity — Medium-high | Verified**

[SceneRasterResources.cs, lines 73–85](thirdparty/hcsr_newest/src/Renderer.Scene/SceneRasterResources.cs#L73)<br>
[SceneRasterResources.cs, lines 128–143](thirdparty/hcsr_newest/src/Renderer.Scene/SceneRasterResources.cs#L128)<br>
[SceneBackgroundImagePaint.cs, lines 100–111](thirdparty/hcsr_newest/src/Renderer.Scene/SceneBackgroundImagePaint.cs#L100)

During box evaluation, `capturedEntries` collects every raster resource resolved while generating that appearance.

This includes both final appearance pixels and intermediate image assets.

```text
Decoded source image
        ↓
Background composition
        ↓
Final appearance raster
        ↓
Published surface
```

A cached `BoxBinding` retains those entries and touches all of them when reused.

The final surface may be the only image that appears in the draw packet.

The source image may only be required if the appearance needs to be regenerated.

This also creates a second inconsistency. `KeepPublished()` checks every captured image against the final published surface identities. Intermediate images generally do not appear in that set, which can cause otherwise reusable box bindings to be pruned on localized updates.

Consequently, the ownership model can simultaneously:

- Retain unnecessary intermediate pixels during some evaluations.
- Discard valid box descriptions during other evaluations.

**Recommendation**

Separate the dependencies used to **produce** an appearance from the resources required to **display** it.

| Dependency | Required residency |
|---|---|
| Final raster image | While published or externally retained |
| Decoded source asset | While needed for painting or justified by cache policy |
| Painter inputs | While needed for regeneration or validity checks |
| Geometry placement | While its publication is active |

An appearance can remain valid after its intermediate source pixels are evicted, provided the source revision remains unchanged.

---

## 3. Incremental rendering performance

<a id="hcsr-117"></a>

### HCSR-117 — A localized repaint still scans all raster resources and box bindings

**Severity — High | Verified**

[SceneRasterResources.cs, lines 170–177](thirdparty/hcsr_newest/src/Renderer.Scene/SceneRasterResources.cs#L170)<br>
[SceneRasterResources.cs, lines 197–216](thirdparty/hcsr_newest/src/Renderer.Scene/SceneRasterResources.cs#L197)

The localized appearance update currently calls:

```csharp
rasterResources.KeepPublished(scene, next);
rasterResources.EndEvaluation();
```

`KeepPublished()` traverses every retained raster entry.

```csharp
foreach (var entry in images.Values)
```

Then it traverses every box binding.

```csharp
foreach (var pair in boxes)
```

`EndEvaluation()` subsequently traverses the box dictionary again.

```csharp
foreach (var pair in boxes)
    if (pair.Value.Evaluation != evaluation)
        unusedBoxes.Add(pair.Key);
```

Suppose a scene retains 20,000 box descriptions and 5,000 raster entries.

Changing a single button's background color can require at least:

| Operation | Entries inspected |
|---|---:|
| Raster membership scan | 5,000 |
| Box publication scan | 20,000 |
| Box removal scan | 20,000 |
| **Total** | **45,000** |

This excludes per-binding image membership checks and dictionary operations.

**Recommendation**

Maintain resource membership incrementally using the publication pages that were actually replaced.

```text
Changed appearance pages
    ├── Remove old resource references
    ├── Add new resource references
    └── Update affected box ownership
```

Retain full reconciliation for complete rebuilds and as an optional diagnostic validation path.

This would allow localized appearance updates to scale much more closely with the amount of changed content.

---

<a id="hcsr-118"></a>

### HCSR-118 — Resource liveness rebuilds complete hash sets despite having cached page summaries

**Severity — Medium-high | Verified**

[SceneResourceLiveness.cs, lines 31–56](thirdparty/hcsr_newest/src/Renderer.Scene/SceneResourceLiveness.cs#L31)

The current implementation caches resource identities for each immutable appearance page.

That is good.

```csharp
var named = page.Resources ??= Collect(page);
```

However, every new liveness publication still combines every page's identities into three newly allocated hash sets.

```csharp
foreach (var id in named.Surfaces)
    surfaces.Add(id);

foreach (var glyph in named.Glyphs)
    glyphs.Add(glyph);

foreach (var image in named.Images)
    images.Add(image);
```

A localized edit to one page still processes the identities of every other page.

This is the managed equivalent of the native publication overhead identified in HCSR-099.

Together, the current sequence can look like this:

```text
Change one appearance page
        ↓
Reassemble all managed resource identities
        ↓
Scan all raster entries
        ↓
Scan all box bindings
        ↓
Reconstruct all native liveness arrays
        ↓
Re-encode image strings
```

**Recommendation**

Use resource reference counts derived from immutable page membership.

The new publication should reuse the previous membership snapshot when no identity changes occur.

When a page changes, apply only the difference between its previous and current resource sets.

The managed and native liveness systems should share the same membership revision.

This is an especially good harmonization opportunity across HCSR-099, HCSR-116, HCSR-117 and HCSR-118.

---

<a id="hcsr-119"></a>

### HCSR-119 — Large tiled boxes rebuild their entire vector geometry for every tile

**Severity — High for large tiled appearances | Verified**

[SceneBoxSurfacePaint.cs, lines 24–40](thirdparty/hcsr_newest/src/Renderer.Scene/SceneBoxSurfacePaint.cs#L24)<br>
[SceneRasterTilePaint.cs, lines 13–34](thirdparty/hcsr_newest/src/Renderer.Scene/SceneRasterTilePaint.cs#L13)<br>
[SceneLocalRasterizer.cs, lines 8–32](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLocalRasterizer.cs#L8)

The tiled rasterization function receives a painter callback.

```csharp
scratch => Build(inputs, scratch)
```

Each missing tile executes:

```csharp
SceneLocalRasterizer.Paint(
    paint(scratch),
    w + 2 * Support,
    h + 2 * Support,
    scale,
    Support,
    origin)
```

The `paint(scratch)` call reconstructs the complete box mesh.

That includes:

- Border sides.
- Rounded corner contours.
- Antialiasing contours.
- Corner join calculations.
- Triangle generation.
- Legend cutouts where applicable.

The rasterizer then iterates the resulting triangles for the individual tile.

For an appearance requiring 100 uncached tiles, the same source geometry can be generated 100 times.

This is particularly inefficient for complex rounded boxes and fieldsets.

**Recommendation**

Build the transient source geometry once per painting operation, then rasterize all missing tiles from that geometry.

```text
Describe appearance
        ↓
Identify missing raster tiles
        ↓
Build transient geometry once
        ↓
Rasterize missing tiles
        ↓
Release transient geometry
```

For very large meshes, triangle bounds could additionally be used to partition the work by tile.

I would preserve the existing policy of avoiding retained vector meshes. The geometry only needs to survive the current synchronous painting operation.

---

## 4. Additional architectural observations

### The raster cache already has a good foundation

[SceneRasterResources.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneRasterResources.cs)

The following decisions are worth keeping.

| Mechanism | Assessment |
|---|---|
| Detached appearance inputs | Allows different elements to share identical painted pixels |
| Immutable raster images | Simplifies native ownership and lifetime guarantees |
| Per-scene resource owner | Avoids uncontrolled global cache dependencies |
| Bounded inactive history | Useful for hover and reversible state transitions |
| Explicit raster identities | Appropriate for atlas and publication tracking |
| Caller-owned paint workspace | Avoids many transient geometry allocations |
| Separate box descriptions and pixel storage | Good architectural separation |

I would improve the existing resource owner incrementally.

### The nine-slice optimization for ordinary boxes is particularly effective

[SceneBoxSurfacePaint.cs, lines 99–131](thirdparty/hcsr_newest/src/Renderer.Scene/SceneBoxSurfacePaint.cs#L99)

The implementation calculates the minimum source dimensions needed to represent corners, borders and a stretchable interior.

For example, consider a 1,000 × 500 CSS pixel rectangle with:

- Eight-pixel corner radii.
- Two-pixel solid borders.
- Two raster pixels per CSS pixel.

A full rasterization would require approximately:

```text
2000 × 1000 × 4 bytes = 7.63 MiB
```

Using the nine-slice calculation in the source, the compact raster can be approximately:

```text
43 × 43 × 4 bytes = 7.22 KiB
```

That represents a potential source pixel storage reduction of more than **1,000 times** for this example.

There is a trade-off in surface count and sampling, but the memory reduction is excellent.

HCSR should extend compatible forms of this technique to more appearance families.

### Premultiplied sampling is handled correctly

[SceneRasterImage.cs, lines 15–58](thirdparty/hcsr_newest/src/Renderer.Scene/SceneRasterImage.cs#L15)

The implementation stores straight-alpha BGRA pixels and converts to premultiplied values before filtering.

That is important for preventing color fringes around transparent image edges.

I would preserve this behavior when adding improved minification and mipmap generation.

### The local rasterizer has sensible coverage rules

[SceneLocalRasterizer.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLocalRasterizer.cs)

The rasterizer uses:

- Shared subpixel snapping.
- Double-precision edge equations.
- Consistent top-left triangle coverage.
- Scanline intersection before visiting pixels.
- Premultiplied alpha compositing.

These are sensible choices.

I did not find a sufficiently supported coverage defect in the rasterizer itself during this pass.

Its larger optimization opportunity is reducing the amount of geometry and temporary storage supplied to it.

---

## 5. Recommended cache architecture

The previous installments identified several layers independently managing resource validity, membership and lifetime.

I would eventually consolidate them into the following structure.

```text
                    Scene resource owner
                             │
          ┌──────────────────┼──────────────────┐
          ▼                  ▼                  ▼
    Source assets      Raster appearances    Box descriptions
          │                  │                  │
     Source revision    Painting inputs      Layout inputs
     Orientation        Raster policy        Style revision
     Decode policy      Source identities    Surface instances
          │                  │                  │
          └──────────────────┴──────────────────┘
                             │
                   Resource membership
                             │
                ┌────────────┴────────────┐
                ▼                         ▼
        Native pixel storage         GPU atlas storage
```

The distinction between the following questions is essential.

| Question | Responsible subsystem |
|---|---|
| Have the original asset pixels changed? | Source asset owner |
| Would repainting produce different pixels? | Raster appearance owner |
| Has the placement of these pixels changed? | Scene hierarchy |
| Which resources must remain available? | Publication membership |
| Which resources are already uploaded? | GPU resource owner |

This would eliminate several redundant scans and prevent cache invalidation from unnecessarily propagating across unrelated layers.

## 6. Recommended implementation order

| Priority | Finding | Expected benefit | Regression risk |
|---:|---|---|---|
| 1 | HCSR-108 | Prevents possible painting exceptions | Very low |
| 2 | HCSR-107 | Correct perspective clipping | Low |
| 3 | HCSR-106 | Correct background raster reuse | Low |
| 4 | HCSR-113 | Potentially substantial decoded image memory savings | Medium |
| 5 | HCSR-109 | Reliable failed-resource recovery | Medium |
| 6 | HCSR-119 | Avoids repeated geometry generation | Low–medium |
| 7 | HCSR-111 | Improved shadow detail at similar memory cost | Medium |
| 8 | HCSR-110 | Improved high-DPI shadow quality | Medium |
| 9 | HCSR-116 | Reduces unnecessary resource retention | Medium |
| 10 | HCSR-117 | Faster localized appearance changes | Medium |
| 11 | HCSR-118 | Incremental resource membership | Medium |
| 12 | HCSR-112 | Better image minification | Medium |
| 13 | HCSR-114 | Predictable memory pressure handling | Medium-high |
| 14 | HCSR-115 | Large scrollable document memory reduction | High |

HCSR-115 deserves careful implementation because visible tile selection changes the amount of work required during scrolling. A naive implementation could introduce precisely the latency problem you want to avoid.

## 7. Review progress

The following files have been reviewed in their entirety during this installment.

| File | Lines |
|---|---:|
| [SceneRasterResources.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneRasterResources.cs) | 218 |
| [SceneRasterImage.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneRasterImage.cs) | 77 |
| [SceneResourceLiveness.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneResourceLiveness.cs) | 70 |
| [SceneBoxAppearance.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneBoxAppearance.cs) | 150 |
| [SceneBoxSurfacePaint.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneBoxSurfacePaint.cs) | 154 |
| [SceneBoxPaintGeometry.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneBoxPaintGeometry.cs) | 278 |
| [SceneLocalRasterizer.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLocalRasterizer.cs) | 69 |
| [SceneRasterTilePaint.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneRasterTilePaint.cs) | 36 |
| [SceneShadowPaint.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneShadowPaint.cs) | 155 |
| [SceneAttachedBackground.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAttachedBackground.cs) | 92 |
| [SceneImageSourceMetadata.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneImageSourceMetadata.cs) | 38 |
| [SceneBackgroundImagePaint.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneBackgroundImagePaint.cs) | 285 |
| [SceneImageTileSampler.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneImageTileSampler.cs) | 67 |
| [ScenePaintWorkspace.cs](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintWorkspace.cs) | 29 |
| [SceneImageSampling.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneImageSampling.cs) | 65 |
| **Total** | **1,783** |

### Cumulative coverage

| Metric | Progress |
|---|---:|
| First-party lines in scope | 215,650 |
| Reviewed through Part 8 | 22,149 |
| Newly reviewed lines | 1,783 |
| **Total reviewed** | **23,932** |
| Remaining | 191,718 |
| Fully reviewed files | 92 |
| **Coverage** | **11.10%** |
| New findings | 14 |
| **Cumulative findings** | **119** |

```text
██████░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░  11.10%
```

The reviewed snapshot remains unchanged.

- Godot — `605edc7359`
- HCSR — `cb8b96f8`

All performance and memory figures in this installment are calculated estimates. I have not executed runtime benchmarks or pixel comparisons.

**No files modified, no builds performed, no editor interaction, and no vendored library code included.**

## 8. Next installment

I recommend continuing with the remaining appearance-generation systems in this order.

1. `SceneGradientPaint.cs` — Gradient interpolation, color spaces, sampling and caching.
2. `SceneMaskPaint.cs` — Mask layers, compositing operators and clipping.
3. `SceneNineSlicePaint.cs` — Border images and source-region calculations.
4. `SceneBorderImagePaint.cs` — Dashed, dotted and complex borders.
5. `SceneClipPathPaint.cs` — Complete clipping semantics and unsupported shapes.
6. `SceneColorBlend.cs` — Alpha compositing and blend accuracy.
7. Native control and text decoration painting.

**The strongest optimization opportunity emerging across the last three installments is making localized appearance updates genuinely localized.** Several individually reasonable cache implementations currently combine into repeated whole-document work. Addressing that should be a major priority before considering more disruptive changes to the renderer's execution model.

---

<a id="part-10"></a>

[Finding index](#finding-index) · [Coverage](HCSR_REVIEW_PROGRESS.md)

# HCSR review — Part 10

**Verdict — Gradient rendering and masking need the most attention in this group.** The renderer accepts several CSS declarations that its painting implementation cannot faithfully reproduce. I also found important performance problems in text decoration generation and large mask rasterization.

The color blending implementation is comparatively solid. I would preserve most of it.

I reviewed **nine complete files containing 1,410 lines**, including the gradient grammar, and checked relevant behavior against the W3C specifications.

This installment adds **15 findings**, bringing the cumulative total to **134**.

## 1. Gradient rendering defects

<a id="hcsr-120"></a>

### HCSR-120 — Explicit radial gradient dimensions are accepted and ignored

**Severity — High | Verified**

[SceneGradientGrammar.cs, lines 54–64](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGradientGrammar.cs#L54)<br>
[SceneGradientPaint.cs, lines 228–243](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGradientPaint.cs#L228)

The gradient validator explicitly accepts radial gradients with authored dimensions.

```css
background: radial-gradient(
    circle 20px at center,
    red,
    transparent
);
```

The painter subsequently calculates the radii using only keywords such as `closest-side`, `farthest-side` and `closest-corner`.

```csharp
if (Has(CssKeyword.Circle))
    layer.Radii = new(
        side
            ? (closest ? Math.Min(x,y) : Math.Max(x,y))
            : MathF.Sqrt(x*x+y*y));
```

There is no calculation using the explicit `20px` radius.

Consider a 400 × 300 element.

| Declaration | Expected radius | Calculated radius |
|---|---:|---:|
| `circle 20px` | 20 px | 250 px |
| `circle 50px` | 50 px | 250 px |
| `circle 100px` | 100 px | 250 px |
| `circle farthest-corner` | 250 px | 250 px |

The same issue affects explicitly sized ellipses.

```css
background: radial-gradient(
    ellipse 80px 30px,
    white,
    transparent
);
```

The CSS specification permits explicit dimensions alongside keyword-based sizing. [CSS Images Level 3 — Radial gradients](https://www.w3.org/TR/css-images-3/#radial-gradients)

**Recommendation**

Introduce a shared gradient geometry representation containing:

- Shape.
- Explicit horizontal and vertical radii.
- Size keyword.
- Center position.
- Repetition.
- Interpolation method.

The verifier and painter should consume the same parsed representation.

This would prevent valid syntax from silently losing information between validation and painting.

---

<a id="hcsr-121"></a>

### HCSR-121 — Unitless zero produces an inverted linear gradient

**Severity — High | Verified**

[SceneGradientGrammar.cs, lines 41–46 and 65–67](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGradientGrammar.cs#L41)<br>
[SceneGradientPaint.cs, lines 246–257](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGradientPaint.cs#L246)

The grammar permits unitless zero as an angle.

The painter only recognizes a `CssDimensionValue`. Other numeric types fall back to 180 degrees.

```csharp
float degrees = hint is CssDimensionValue dimension
    ? dimension.Unit switch { /* ... */ }
    : 180;
```

These declarations can consequently produce opposite results.

```css
background: linear-gradient(0, red, blue);
```

```css
background: linear-gradient(0deg, red, blue);
```

| Input | Parsed painting angle |
|---|---:|
| `0` | 180° |
| `0deg` | 0° |
| `0turn` | 0° |
| `180deg` | 180° |

The first two should be equivalent.

The painter also lacks evaluation of several mathematical angle expressions accepted by the grammar.

**Recommendation**

Use one angle resolver for linear gradients, conic gradients, CSS transforms and other angular properties.

Unitless zero is a particularly inexpensive regression test and fix.

---

<a id="hcsr-122"></a>

### HCSR-122 — Gradient positions and stops lose relative lengths and mathematical expressions

**Severity — High | Verified**

[SceneGradientPaint.cs, lines 214–242](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGradientPaint.cs#L214)<br>
[SceneGradientPaint.cs, lines 260–286](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGradientPaint.cs#L260)<br>
[SceneGradientPaint.cs, lines 318–324](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGradientPaint.cs#L318)

The gradient painter has its own abbreviated length evaluator.

```csharp
private static float Position(CssValue value, float basis)
    => value switch
{
    CssPercentageValue p => ...,
    CssDimensionValue { Unit: CssUnit.Px } p => ...,
    _ => value.Keyword() switch
    {
        // ...
        _ => value.Number(float.NaN)
    }
};
```

This does not resolve several ordinary CSS length expressions.

```css
background: linear-gradient(
    to right,
    red 2em,
    blue 8em
);
```

```css
background: linear-gradient(
    to bottom,
    black calc(100% - 20px),
    transparent
);
```

```css
background: radial-gradient(
    circle at 2rem 30%,
    white,
    transparent
);
```

For unsupported stop lengths, the resulting `NaN` is subsequently treated as an unspecified color-stop position.

A deliberately positioned stop can therefore be redistributed automatically.

The renderer already has `SceneLengthResolver`, and the gradient input record already carries a length context.

**Recommendation**

Remove this independent interpretation of CSS lengths and use the shared length resolver.

Resolve percentages against the appropriate gradient-line length or positioning dimension. Preserve mathematical expressions until their correct basis is available.

---

<a id="hcsr-123"></a>

### HCSR-123 — Multiple gradient layers share a single background origin and clipping rectangle

**Severity — High | Verified**

[SceneGradientPaint.cs, lines 90–106](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGradientPaint.cs#L90)<br>
[SceneGradientPaint.cs, lines 157–198](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGradientPaint.cs#L157)

The gradient painter supports multiple layers and resolves individual sizes, repetitions, positions and blend modes.

However, its `Inputs` record contains only one origin and one clip rectangle.

```csharp
SceneRect Origin,
SceneRect Clip
```

Every gradient layer is then initialized with those same rectangles.

Consider a common CSS gradient-border technique.

```css
.card {
    border: 5px solid transparent;
    border-radius: 12px;

    background-image:
        linear-gradient(white, white),
        linear-gradient(90deg, red, blue);

    background-origin:
        padding-box,
        border-box;

    background-clip:
        padding-box,
        border-box;
}
```

The intended result is a white interior surrounded by a gradient border.

HCSR's gradient-only painting path cannot represent the two independent clipping rectangles.

The CSS background model assigns corresponding property values to each image layer. [CSS Backgrounds Level 3 — Layering multiple background images](https://www.w3.org/TR/css-backgrounds-3/#layering)

**Recommendation**

Unify the geometry description used by gradient layers and image layers.

`SceneBackgroundImagePaint.Placement` already contains most of the required information.

Each layer should have its own:

- Origin.
- Clip.
- Size.
- Position.
- Repeat mode.
- Blend mode.

The background color must retain the clipping behavior of the bottommost background layer.

---

<a id="hcsr-124"></a>

### HCSR-124 — Independently evaluated gradient layers can use the first layer's axis positions

**Severity — Medium-high | Verified**

[SceneGradientPaint.cs, lines 79–106](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGradientPaint.cs#L79)<br>
[SceneGradientPaint.cs, lines 186–190](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGradientPaint.cs#L186)

The `Value()` helper correctly selects a particular CSS layer when `layerIndex` is supplied.

```csharp
return list[layerIndex.Value % list.Count];
```

The explicit X and Y positioning properties bypass that helper.

```csharp
values.GetValueOrDefault(propertyPrefix + "-position-x")
```

Later, the gradient sampler selects an axis value using its local loop index.

For an independently evaluated gradient, that index starts at zero.

```css
background-image:
    url(texture.png),
    linear-gradient(red, blue);

background-size: 20px 20px, 40px 40px;
background-repeat: no-repeat;
background-position-x: 0%, 100%;
```

The second gradient can use the first layer's horizontal position.

This affects the mixed image/gradient path, independently attached layers and potentially layered masks.

**Recommendation**

Resolve axis-specific positions using the same layer selection helper as the combined position property.

This is another example where separate implementations of nearly identical CSS resolution rules have diverged.

---

<a id="hcsr-125"></a>

### HCSR-125 — Radial gradient position keywords can be assigned to the wrong axis

**Severity — Medium | Verified**

[SceneGradientPaint.cs, lines 228–236](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGradientPaint.cs#L228)

The radial gradient position parser assumes the first token is horizontal whenever two tokens are present.

```csharp
layer.Center.X = Position(pos[0], layer.Size.X);

if (pos.Length > 1)
    layer.Center.Y = Position(pos[1], layer.Size.Y);
```

The following declarations therefore produce different results.

```css
radial-gradient(circle at right top, red, blue)
```

```css
radial-gradient(circle at top right, red, blue)
```

For a 400 × 300 gradient:

| Position | Expected center | Calculated center |
|---|---|---|
| `right top` | (400, 0) | (400, 0) |
| `top right` | (400, 0) | (0, 300) |

The opposite corner is selected.

The conic-gradient parser contains additional logic for this case. The radial-gradient parser does not.

**Recommendation**

Use the existing `SceneImagePosition` implementation for gradient centers wherever compatible.

Maintaining separate position parsers for radial gradients, conic gradients, CSS images and clip paths is unnecessarily risky.

---

<a id="hcsr-126"></a>

### HCSR-126 — Degenerate repeating gradients produce the last color instead of the average color

**Severity — Medium | Verified**

[SceneGradientPaint.cs, lines 54–59](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGradientPaint.cs#L54)

The repeating gradient implementation contains:

```csharp
float period = Stops[^1].Offset - Stops[0].Offset;

if (period <= 0)
    return Stops[^1].Color;
```

Consider:

```css
background: repeating-linear-gradient(
    red 0px,
    blue 0px
);
```

HCSR returns solid blue.

CSS requires a degenerate repeating gradient to use its average color. Very small repeating periods that cannot be represented adequately at the output resolution also require special treatment. [CSS Images Level 3 — Repeating gradients](https://www.w3.org/TR/css-images-3/#repeating-gradients)

Currently, a very narrow nonzero period is still sampled individually at each raster point. That creates an additional aliasing risk.

**Recommendation**

Calculate an average color for degenerate and insufficiently resolved repetition periods.

Account for the interpolation space, transparency and relative stop lengths.

---

## 2. Mask and clipping defects

<a id="hcsr-127"></a>

### HCSR-127 — Oversized inset clips can reveal a rectangle that should be empty

**Severity — High | Verified**

[SceneClipPathPaint.cs, lines 35–40](thirdparty/hcsr_newest/src/Renderer.Scene/SceneClipPathPaint.cs#L35)

The inset implementation calculates its four corners directly.

```csharp
new(box.X + left, box.Y + top)
new(box.Right - right, box.Y + top)
```

It does not normalize opposing inset distances when they exceed the available size.

Consider:

```css
.element {
    width: 200px;
    height: 100px;
    clip-path: inset(0 75%);
}
```

The horizontal calculation becomes:

```text
Left edge  = 150 px
Right edge = 50 px
```

The resulting polygon is a valid reversed rectangle covering the region between 50 and 150 pixels.

The expected clipping area has zero width because opposing insets exceeding the available width must be proportionally reduced. [CSS Shapes Level 1 — Inset rectangles](https://www.w3.org/TR/css-shapes-1/#funcdef-basic-shape-inset)

This can produce especially confusing reveal and hide animations.

| Horizontal inset | Expected visible width | Generated geometric width |
|---:|---:|---:|
| 0% | 200 px | 200 px |
| 25% | 100 px | 100 px |
| 50% | 0 px | 0 px |
| 75% | 0 px | 100 px |
| 100% | 0 px | 200 px |

The content can reappear as the element is supposed to disappear.

**Recommendation**

Normalize opposing inset distances before polygon generation and explicitly represent empty coverage.

This should be addressed alongside HCSR-082 from Part 7.

---

<a id="hcsr-128"></a>

### HCSR-128 — Mask-border outsets bypass the intended raster size limit

**Severity — High | Verified**

[SceneMaskPaint.cs, lines 222–264](thirdparty/hcsr_newest/src/Renderer.Scene/SceneMaskPaint.cs#L222)<br>
[SceneMaskPaint.cs, lines 267–272](thirdparty/hcsr_newest/src/Renderer.Scene/SceneMaskPaint.cs#L267)

The mask painter calculates its density limit using the original element dimensions.

```csharp
float density = Math.Min(
    SceneRasterDensity.ForSurface(outputDensity),
    2048 / Math.Max(box.Width, box.Height));
```

It subsequently expands the painted bounds to include the mask border.

```csharp
bounds = new(
    left,
    top,
    Math.Max(box.Right, outer.Right) - left,
    Math.Max(box.Bottom, outer.Bottom) - top);
```

The original density is retained.

The final allocation uses the expanded dimensions.

#### Example

An element is 1,000 × 1,000 CSS pixels with an applicable mask border and a 1,000-pixel outset on all sides at 2× output density.

| Parameter | Value |
|---|---:|
| Original box | 1,000 × 1,000 |
| Expanded box | 3,000 × 3,000 |
| Selected density | 2× |
| Final raster | 6,000 × 6,000 |
| Final BGRA allocation | 137.3 MiB |

A 2,048 × 2,048 raster would occupy 16 MiB.

The mask-border image itself may additionally allocate a separate large buffer.

**Recommendation**

Determine the final coverage bounds before choosing the density and allocation strategy.

Large masks should use bounded tiles with correct support around their interiors. Preserve the requested resolution wherever possible through tiling.

---

<a id="hcsr-129"></a>

### HCSR-129 — Filtered clip paths can allocate excessive stack space

**Severity — Medium-high | Verified implementation risk**

[SceneMaskPaint.cs, lines 337–358](thirdparty/hcsr_newest/src/Renderer.Scene/SceneMaskPaint.cs#L337)

The exact coverage calculation dynamically allocates two arrays on the stack.

```csharp
Span<Vector2> source =
    stackalloc Vector2[planes.Length + 4];

Span<Vector2> target =
    stackalloc Vector2[planes.Length + 4];
```

The number of planes depends on the authored polygon.

| Polygon vertices | Approximate stack storage per call |
|---:|---:|
| 96 | 1.56 KiB |
| 1,000 | 15.7 KiB |
| 10,000 | 156.3 KiB |
| 50,000 | 781.3 KiB |

Ordinary rounded shapes are unlikely to cause problems.

Large generated convex polygons are a different matter. There is no local upper bound before `stackalloc`.

The coverage routine is also called for individual partially covered pixels, multiplying the cost of obtaining and initializing the temporary storage.

**Recommendation**

Use a bounded stack fast path and reusable scratch storage for larger contours.

Prefer allocating the two coverage buffers once per mask rasterization and passing their spans into the per-pixel routine.

The exact area clipping calculation itself is worth retaining.

---

## 3. Border image defects and memory consumption

<a id="hcsr-130"></a>

### HCSR-130 — Border image widths can use unresolved CSS length magnitudes

**Severity — High | Verified data-path inconsistency**

[SceneNineSlicePaint.cs, lines 34–54](thirdparty/hcsr_newest/src/Renderer.Scene/SceneNineSlicePaint.cs#L34)<br>
[SceneDocumentCompiler.cs, lines 3765–3772](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L3765)<br>
[SceneBoxPaintGeometry.cs, lines 71–74](thirdparty/hcsr_newest/src/Renderer.Scene/SceneBoxPaintGeometry.cs#L71)

The ordinary solid border renderer deliberately uses resolved layout widths.

The nine-slice border-image renderer instead obtains widths from `BorderPaintComponent`.

```csharp
var ordinary = new[]
{
    border.Top.Width,
    border.Right.Width,
    border.Bottom.Width,
    border.Left.Width
};
```

Those widths originate from:

```csharp
new BorderSidePaint(
    Math.Max(0, (float)width.Value),
    style,
    color);
```

This preserves a numeric value without resolving every CSS unit into its final layout length.

Consider:

```css
.panel {
    font-size: 20px;
    border: 1em solid transparent;

    border-image-source: url(frame.png);
    border-image-slice: 10;
    border-image-width: 1;
    border-image-outset: 1;
}
```

Both numeric border-image width and outset multipliers should use the computed border widths. [CSS Backgrounds Level 3 — Border image width](https://www.w3.org/TR/css-backgrounds-3/#border-image-width)

HCSR can instead use an unresolved magnitude or expression placeholder, depending on how the original length was represented.

**Recommendation**

Resolve the four border widths through the same layout-derived geometry used by ordinary border painting.

The numeric multipliers should then operate on those resolved widths.

---

<a id="hcsr-131"></a>

### HCSR-131 — Border images allocate an entire element-sized bitmap even when its center is empty

**Severity — High | Verified**

[SceneNineSlicePaint.cs, lines 106–124](thirdparty/hcsr_newest/src/Renderer.Scene/SceneNineSlicePaint.cs#L106)

The border-image painter calculates its final dimensions and allocates the complete raster.

```csharp
int width = ...;
int height = ...;

var pixels = new byte[checked(width * height * 4)];
```

The algorithm later skips painting the middle region when `fill` is absent.

```csharp
if (row == 1 && column == 1
    && !input.Fill && !input.Mask)
    continue;
```

The transparent center still occupies memory.

Consider a 3,840 × 2,160 panel with a ten-pixel decorative border.

| Representation | Approximate BGRA storage |
|---|---:|
| Full element-sized raster | 31.64 MiB |
| Four ten-pixel border strips | 0.46 MiB |
| Potential storage reduction | 98.6% |

At 2× density, the full raster grows to approximately 126.6 MiB.

Unlike several other appearance generators, this implementation does not have a practical raster dimension or area limit before allocation.

**Recommendation**

Extend the existing compact surface architecture to border images.

```text
Border image
    ├── Four corner regions
    ├── Four edge regions
    └── Optional center region
```

Preserve repetition and spacing semantics through individually described source regions.

Large repeated edges may need tiles, but there is no need to allocate a transparent center for a border-only appearance.

This could be one of the largest memory savings in decorative interfaces.

---

## 4. Text decoration rendering and performance

<a id="hcsr-132"></a>

### HCSR-132 — Text decoration propagation crosses boundaries where it should stop

**Severity — Medium-high | Verified**

[SceneTextDecorationPaint.cs, lines 35–40](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextDecorationPaint.cs#L35)

The decoration renderer walks all ancestors.

```csharp
for (var owner = decorationOwner;
     owner is not null;
     owner = owner.Parent)
```

It collects every applicable decoration without checking whether an intervening element prevents propagation.

Consider:

```html
<div style="text-decoration: underline">
    Normal text
    <span style="display: inline-block">
        Independent content
    </span>
</div>
```

The inline-block's contents can incorrectly inherit the ancestor's underline.

The same applies to independently positioned descendants.

CSS text decoration propagation excludes out-of-flow descendants and the contents of atomic inline-level descendants. [CSS Text Decoration Level 3 — Line decorations](https://www.w3.org/TR/css-text-decor-3/#line-decoration)

**Recommendation**

Resolve decoration propagation during construction of the inline formatting context, or stop the ancestor walk at the appropriate formatting boundaries.

Keep explicit decorations belonging to the independent child itself.

---

<a id="hcsr-133"></a>

### HCSR-133 — Text decoration generation has multiple quadratic operations

**Severity — High for large text documents | Verified**

[SceneTextDecorationPaint.cs, lines 64–89](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextDecorationPaint.cs#L64)

This is the most significant CPU optimization opportunity in the text decoration code.

For each text placement, HCSR traverses every glyph in every run.

```csharp
var glyphs = runs
    .SelectMany(r => r.Glyphs)
    .Where(g => g.Cluster >= placement.Start
        && g.Cluster < placement.Start + placement.Length)
    .ToArray();
```

For a long paragraph broken across many lines, the work becomes proportional to:

```text
Number of lines × total glyph count
```

| Glyphs | Placements | Glyph inspections |
|---:|---:|---:|
| 5,000 | 100 | 500,000 |
| 20,000 | 400 | 8 million |
| 100,000 | 2,000 | 200 million |

The ordinary glyph painter already has `GlyphClusterIndex`, which supports ordered range retrieval.

The decoration painter does not use it.

There is another expensive operation for underline ink skipping.

```csharp
spans = spans
    .SelectMany(/* split existing spans */)
    .ToList();
```

Every intersecting glyph can recreate the complete collection of underline spans.

A long underlined line containing many descending letters can therefore generate quadratic splitting work and numerous temporary arrays.

**Recommendation**

Share the glyph range indexing used by ordinary text rendering.

Then collect ink exclusion intervals, sort and merge them once, and generate the remaining underline spans in a forward traversal.

```text
Current
    For every glyph
        Split all existing underline spans

Recommended
    Collect exclusion intervals
    Merge overlapping intervals
    Emit remaining visible spans
```

This preserves the existing skip-ink geometry while significantly improving algorithmic complexity.

---

<a id="hcsr-134"></a>

### HCSR-134 — Text decorations ignore physical output density

**Severity — Medium | Verified**

[SceneTextDecorationPaint.cs, lines 92–99](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextDecorationPaint.cs#L92)<br>
[ScenePaintPacket.cs, lines 1194–1208](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L1194)

The decoration painter independently implements a raster scale calculation.

```csharp
float required = Math.Max(
    new Vector2(transform.M11, transform.M12).Length(),
    new Vector2(transform.M21, transform.M22).Length());

float scale = MathF.Pow(
    2,
    MathF.Ceiling(
        MathF.Log(Math.Max(2, required * 1.15f), 2)));
```

This resembles the existing box rasterization policy, but it does not receive physical output density.

For an identity transform:

| Output density | Decoration raster tier | Existing box raster tier |
|---:|---:|---:|
| 1× | 2× | 2× |
| 2× | 2× | 4× |
| 3× | 2× | 4× |
| 4× | 2× | 8× |

The difference is especially relevant to small wavy underlines, dotted decorations and fractional thicknesses.

**Recommendation**

Pass the current raster density through `Describe()` and `DescribeAnnotation()`.

Use the shared `SceneRasterDensity` policy, with any decoration-specific limit explicitly documented.

This also ensures that future corrections to shear and transformed sampling, discussed in HCSR-074, apply consistently.

---

## 5. Additional performance observations

### Gradient preparation is repeated for each raster tile

[SceneGradientPaint.cs, lines 111–154](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGradientPaint.cs#L111)

There is another instance of the repeated preparation problem previously identified in HCSR-119.

Each uncached gradient tile invokes `Paint()`, which calls `CreateSampler()`.

That reconstructs:

- Gradient layers.
- Stop positions.
- Color interpolation configuration.
- Placement.
- Repeat periods.
- Color conversion ramps.

For gradients using modern color spaces, each segment may generate 257 interpolated colors.

A ten-stop gradient spanning 100 uncached tiles could therefore perform approximately 231,300 ramp sample calculations.

Preparing the sampler once would require 2,313 samples.

I consider this an extension of HCSR-119 and have not assigned it another finding number.

The shared sampler should be temporary and lazily initialized on the first uncached tile.

### Mask clipping performs substantial per-pixel work

[SceneMaskPaint.cs, lines 317–329](thirdparty/hcsr_newest/src/Renderer.Scene/SceneMaskPaint.cs#L317)

Every mask pixel potentially evaluates every clipping plane.

For a 2,048 × 2,048 mask with a 96-segment circular contour, the theoretical maximum is approximately 403 million plane evaluations.

Early termination reduces the actual number.

A useful optimization would classify rectangular blocks as:

- Completely outside.
- Completely inside.
- Intersecting the contour.

Only intersecting blocks would need detailed edge evaluation.

This could preserve the existing exact coverage calculation while avoiding substantial interior work.

I have kept this as an optimization candidate pending profiling.

---

## 6. What is already well implemented

### Color blending

[SceneColorBlend.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneColorBlend.cs)

This implementation is good.

The common blend modes operate directly on premultiplied color vectors, avoiding unnecessary divisions and repeated scalar dispatch.

The nonseparable modes use luminosity and saturation transformations.

I did not find a concrete mathematical defect in the reviewed implementation that warrants a separate finding.

I would keep its existing structure and eventually verify CPU/GPU agreement with randomized color and alpha combinations.

### Mask composition ordering

[SceneMaskPaint.cs, lines 286–310](thirdparty/hcsr_newest/src/Renderer.Scene/SceneMaskPaint.cs#L286)

The mask compositing order and alpha calculations for add, subtract, intersect and exclude are internally consistent with the managed mask-plane sampling implementation.

The separate plane representation for unclipped masks is also a sensible architectural choice.

### Native control raster caching

[SceneNativeControlPaint.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneNativeControlPaint.cs)

The native control painter reuses the compact box representation for ordinary fields and buttons.

Checkboxes and radios retain distinct appearance inputs because their marks depend on the complete control dimensions.

That is a reasonable division of responsibilities.

There are some potential limitations for unusually small controls, but I have not established enough evidence to classify those as additional defects.

### Border slice sampling

[SceneNineSlicePaint.cs, lines 135–157](thirdparty/hcsr_newest/src/Renderer.Scene/SceneNineSlicePaint.cs#L135)

The painter explicitly attempts to avoid interpolation bleeding across adjacent source slices.

That is worth preserving if border image rendering moves to compact surface instances.

---

## 7. Architectural recommendation — Unify CSS geometry resolution

The recurring issue in this installment is duplicated interpretation of CSS geometry.

| Operation | Existing implementations |
|---|---|
| Image positioning | `SceneImagePosition` |
| Gradient positioning | Independent gradient logic |
| Radial center positioning | Independent radial logic |
| Conic center positioning | Independent conic logic |
| Clip-path positioning | Independent clip-path logic |
| Length evaluation | `SceneLengthResolver` and painter-specific alternatives |
| Raster density selection | Shared policy and painter-specific alternatives |
| Border width resolution | Layout geometry and unresolved paint magnitudes |

The existing architecture allows the declaration validator to support more values than the painter understands.

I would introduce a shared resolution layer between computed CSS values and the appearance generators.

```text
             Computed CSS values
                     │
                     ▼
        Shared geometry resolution
        ┌────────────────────────┐
        │ Length expressions     │
        │ Angles                 │
        │ Logical positions      │
        │ Layer selection        │
        │ Box reference geometry │
        │ Raster density         │
        └────────────────────────┘
                     │
         ┌───────────┼───────────┐
         ▼           ▼           ▼
     Gradients     Images       Masks
         │           │           │
         └───────────┼───────────┘
                     ▼
           Detached paint inputs
                     │
                     ▼
             Raster resources
```

This fits the existing synchronous architecture.

The resolved values should remain detached from mutable scene objects so equivalent appearances can continue sharing cached pixels.

It would address a significant portion of the correctness problems identified in Parts 7, 9 and 10.

## 8. Recommended implementation order

| Priority | Finding | Benefit | Regression risk |
|---:|---|---|---|
| 1 | HCSR-121 | Correct inverted gradients | Very low |
| 2 | HCSR-127 | Prevents incorrect clip reappearance | Low |
| 3 | HCSR-125 | Correct radial positioning | Low |
| 4 | HCSR-120 | Correct radial dimensions | Low–medium |
| 5 | HCSR-122 | Relative lengths and CSS mathematics | Medium |
| 6 | HCSR-124 | Correct layer positioning | Low |
| 7 | HCSR-130 | Consistent border image dimensions | Low–medium |
| 8 | HCSR-129 | Bounded coverage scratch storage | Low |
| 9 | HCSR-133 | Significant text decoration CPU savings | Medium |
| 10 | HCSR-134 | Consistent high-DPI decoration quality | Low |
| 11 | HCSR-132 | Correct decoration propagation | Medium |
| 12 | HCSR-126 | Correct degenerate repeating gradients | Medium |
| 13 | HCSR-123 | Accurate multilayer gradients | Medium |
| 14 | HCSR-128 | Bounded mask memory consumption | Medium |
| 15 | HCSR-131 | Substantial border image memory savings | Medium–high |

## 9. Review progress

The following files have been reviewed in their entirety.

| File | Lines |
|---|---:|
| [SceneGradientPaint.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGradientPaint.cs) | 325 |
| [SceneGradientGrammar.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGradientGrammar.cs) | 71 |
| [SceneMaskPaint.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneMaskPaint.cs) | 360 |
| [SceneNineSlicePaint.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneNineSlicePaint.cs) | 162 |
| [SceneBorderImagePaint.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneBorderImagePaint.cs) | 91 |
| [SceneClipPathPaint.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneClipPathPaint.cs) | 52 |
| [SceneColorBlend.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneColorBlend.cs) | 93 |
| [SceneNativeControlPaint.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneNativeControlPaint.cs) | 112 |
| [SceneTextDecorationPaint.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextDecorationPaint.cs) | 144 |
| **Total** | **1,410** |

### Cumulative coverage

| Metric | Progress |
|---|---:|
| First-party lines in scope | 215,650 |
| Reviewed through Part 9 | 23,932 |
| Newly reviewed lines | 1,410 |
| **Total reviewed** | **25,342** |
| Remaining | 190,308 |
| Fully reviewed files | 101 |
| **Coverage** | **11.75%** |
| New findings | 15 |
| **Cumulative findings** | **134** |

```text
██████░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░  11.75%
```

The repository snapshot remains unchanged.

- Godot — `605edc7359`
- HCSR — `cb8b96f8`

The findings are based on source inspection and CSS specification comparisons. The memory and operation estimates are calculated examples. Runtime pixel comparisons and benchmarks remain unperformed.

**No files modified, no builds performed, no editor interaction, and no vendored libraries included.**

## 10. Next installment

I recommend moving into the text shaping and typography pipeline next.

| Priority | Area | Main concerns |
|---:|---|---|
| 1 | `SceneTextShapingSystem.cs` | Shaping reuse, invalidation and repeated work |
| 2 | `HostTextShaper.cs` | Native boundary costs and font metrics |
| 3 | `SceneEditableVisualLine.cs` | Selection, cursor positioning and RTL |
| 4 | `SceneGraphemeCarets.cs` | Ligatures and grapheme boundaries |
| 5 | `SceneTextOverflow.cs` | Ellipsis placement and scrolling |
| 6 | `SceneTextControlGeometry.cs` | Form-control text consistency |
| 7 | `SceneTextAnnotation.cs` | Ruby, emphasis and annotation placement |

Text rendering is especially important for HCSR's desktop application use cases. Small discrepancies in shaping, line breaking or font metrics can propagate into incorrect element dimensions, additional layout passes, unnecessary rasterization and visible movement across frames.

---

<a id="part-11"></a>

[Finding index](#finding-index) · [Coverage](HCSR_REVIEW_PROGRESS.md)

## HCSR review — Part 11 — Text shaping and typography

**Verdict:** The text pipeline has a good foundation, but there are significant correctness issues with multilingual text, wrapping, ellipses and editable controls. I also found three independent quadratic algorithms that could cause substantial frame-time spikes.

I would prioritize fixing these before introducing further text caching.

### Progress

| | Completed |
|---|---:|
| First-party lines reviewed | 26,817 / 215,650 |
| Coverage | **12.44%** |
| Files completely reviewed | 108 |
| New findings | 15 |
| Total findings | 149 |
| Remaining lines | 188,833 |

Vendored libraries remain excluded.

---

## Rendering defects

<a id="hcsr-135"></a>

### HCSR-135 — High — A single shaping failure disables rendering for an entire text node

[SceneTextShapingSystem.cs:247–255](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextShapingSystem.cs#L247) · [ScenePaintPacket.cs:849–861](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L849)

```csharp
usesFontEngine &= shapedByEngine;
```

The renderer independently shapes directional spans but stores their collective success in one boolean.

Consider a paragraph containing English, Arabic and Japanese. If the Arabic shaping request fails, the successfully shaped English and Japanese glyphs remain in memory, but the normal glyph emission path is disabled for the entire node.

**Recommendation:** Track fallback status per run. Preserve successful glyphs and substitute missing glyphs only within failed spans. Ensure resource changes can invalidate failed results.

**Verified in code.** The frequency of native shaping failures remains unknown.

<a id="hcsr-136"></a>

### HCSR-136 — High — Incorrect bidirectional classification

[SceneTextShapingSystem.cs:619–647](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextShapingSystem.cs#L619)

The direction resolver classifies entire Unicode ranges as RTL.

```csharp
if (codepoint is >= 0x0590 and <= 0x08FF ...)
    return TextDirection.RightToLeft;
```

This includes Arabic-Indic digits such as `١٢٣`. It also assigns neutral characters the previous direction without examining the surrounding context.

Examples requiring more sophisticated resolution include:

- Arabic prices containing numbers and currency symbols.
- Hebrew text containing parentheses and English identifiers.
- Mixed-language filenames and URLs.

The native Godot bridge receives the resulting direction in [hcsr_newest_text.cpp:342](modules/html_css/backend/hcsr_newest_text.cpp#L342).

Unicode requires numeric sequences to resolve to even embedding levels under ordinary circumstances. [Unicode Bidirectional Algorithm](https://www.unicode.org/reports/tr9/)

**Recommendation:** Resolve bidirectional levels at paragraph scope using a standards-compliant implementation, then reuse the results for shaping, line ordering, selection and hit testing.

The classification defect is verified. Godot's internal shaping may compensate for some visible cases.

<a id="hcsr-137"></a>

### HCSR-137 — High — Line breaking can split grapheme clusters

[SceneTextShapingSystem.cs:338–378](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextShapingSystem.cs#L338)

```csharp
breakAnywhere && !char.IsHighSurrogate(text[index])
```

This protects UTF-16 surrogate pairs but permits breaks inside larger character sequences.

Examples include:

- `é` represented by a base character and combining accent.
- Family emoji joined with zero-width joiners.
- Emoji with skin-tone modifiers.
- Indic character combinations.

The renderer can generate segments that divide a single displayed character. CSS explicitly requires grapheme clusters to remain together under `overflow-wrap: anywhere`. [CSS Text Level 3](https://www.w3.org/TR/css-text-3/#overflow-wrap-property)

**Recommendation:** Compute valid character boundaries once during shaping and share them with wrapping, intrinsic measurement, caret movement and selection.

<a id="hcsr-138"></a>

### HCSR-138 — High — Non-breaking spaces become wrapping and trimming opportunities

[SceneTextShapingSystem.cs:357–364](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextShapingSystem.cs#L357)

`char.IsWhiteSpace()` includes non-breaking spaces.

```html
<span>1&nbsp;000&nbsp;€</span>
```

The renderer can consider these spaces valid breaking opportunities and include them in trailing whitespace removal.

This is particularly relevant to French typography, prices, measurements and formatted numbers.

**Recommendation:** Separate CSS collapsible whitespace, breakable whitespace, non-breaking characters and mandatory breaks. Reuse that classification throughout layout.

<a id="hcsr-139"></a>

### HCSR-139 — High — Letter spacing is applied per glyph

[SceneTextShapingSystem.cs:259–280](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextShapingSystem.cs#L259) · [SceneEditableVisualLine.cs:45–49](thirdparty/hcsr_newest/src/Renderer.Scene/SceneEditableVisualLine.cs#L45)

A character represented by a base glyph and a separate combining mark receives spacing twice.

For example, with `letter-spacing: 3px`, a two-glyph character can acquire 6 pixels of additional advance. Even a zero-advance mark receives spacing.

This can produce inconsistent widths depending on the selected fallback font and whether the font provides composed glyphs.

**Recommendation:** Apply spacing at eligible typographic character boundaries, with script-specific handling where required. Keep glyph offsets inside each character intact.

<a id="hcsr-140"></a>

### HCSR-140 — High — Excessive negative letter spacing reverses its effect

[SceneTextShapingSystem.cs:265–300](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextShapingSystem.cs#L265) · [ScenePaintPacket.cs:1071](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L1071)

The renderer adds signed spacing before taking the absolute advance.

| Glyph advance | Letter spacing | Resulting measured advance |
|---:|---:|---:|
| 8 px | 0 px | 8 px |
| 8 px | −6 px | 2 px |
| 8 px | −8 px | 0 px |
| 8 px | −10 px | 2 px |
| 8 px | −14 px | 6 px |

Increasing negative spacing eventually makes the text wider again.

Editable text uses a different calculation, creating additional inconsistencies between ordinary text and inputs.

**Recommendation:** Normalize writing direction before applying spacing and preserve signed positioning consistently throughout layout and paint.

<a id="hcsr-141"></a>

### HCSR-141 — Medium — Intrinsic text width disagrees with wrapping rules

[SceneTextShapingSystem.cs:388–425](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextShapingSystem.cs#L388)

The segment builder respects `word-break: keep-all`, but minimum-width calculation independently splits ideographs and hyphenated words.

```css
.label {
    word-break: keep-all;
    width: min-content;
}
```

The intrinsic sizing algorithm can therefore advertise a width at which the actual text cannot wrap according to its policy.

For `breakAnywhere`, the minimum width also uses the widest individual glyph instead of the widest indivisible character.

**Recommendation:** Derive intrinsic widths from the same legal break opportunities used by line layout, accounting for the specific intrinsic-sizing semantics of each wrapping policy.

<a id="hcsr-142"></a>

### HCSR-142 — Medium — Ellipsis can completely replace the first character

[SceneTextOverflow.cs:39–55](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextOverflow.cs#L39)

When no complete character fits alongside the ellipsis, the crop calculation can reduce the visible text region to zero while retaining the ellipsis.

```css
.label {
    width: 7px;
    font-size: 16px;
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
}
```

CSS requires the first character or atomic inline element to be clipped when necessary. [CSS Overflow Level 3](https://www.w3.org/TR/css-overflow-3/#text-overflow)

**Recommendation:** Preserve the first visual character or atomic inline and clip the marker appropriately when insufficient space remains.

<a id="hcsr-143"></a>

### HCSR-143 — Medium — Ellipsis placement leaves unnecessary gaps

[SceneTextOverflow.cs:45–64](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextOverflow.cs#L45)

The crop calculation finds the last fitting character boundary, but the marker is positioned against the container edge independently.

For a 100 px container with a 10 px ellipsis and a final fitting character ending at 78 px, the marker starts at 90 px, leaving a 12 px gap.

CSS specifies placement adjacent to the retained inline content. [CSS Overflow Level 3](https://www.w3.org/TR/css-overflow-3/#text-overflow)

**Recommendation:** Position the ellipsis using the resolved crop boundary, including the corresponding RTL and vertical transformations.

<a id="hcsr-144"></a>

### HCSR-144 — Medium — Password clicks can select the wrong character

[SceneTextControlGeometry.cs:112–121](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextControlGeometry.cs#L112) · [ScenePaintPacket.cs:1420–1424](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L1420)

Painting converts the password's selection offset into a visible bullet index. Hit testing passes the original UTF-16 offset into `Origin()`.

For a password containing emoji or combining characters, these offsets diverge.

In a narrow, horizontally scrolled password field, the hit tester can calculate a different text origin from the one used for painting.

**Recommendation:** Centralize the conversion between source offsets and masked visual offsets. Both painting and hit testing must consume the same mapping.

---

## Performance and optimization

<a id="hcsr-145"></a>

### HCSR-145 — High — Quadratic native shaping result conversion

[HostTextShaper.cs:154–181](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/HostTextShaper.cs#L154)

Every time a font run is flushed, the implementation scans the complete native glyph array to determine the next cluster boundary.

```csharp
for (nuint next = 0; next < glyphCount; next++)
    if (glyphData[next].Cluster > last)
        end = Math.Min(end, (int)glyphData[next].Cluster);
```

| Glyphs | Font runs | Cluster comparisons |
|---:|---:|---:|
| 1,000 | 10 | 10,000 |
| 10,000 | 100 | 1 million |
| 10,000 | 10,000 | 100 million |

These are calculated operation counts for the specified inputs, not benchmark results.

Alternating fallback fonts are particularly unfavorable.

**Recommendation:** Construct a cluster successor lookup once per shaping result. Preserve logical cluster ordering independently of glyph presentation order so RTL text remains correct.

<a id="hcsr-146"></a>

### HCSR-146 — High — Quadratic segment metrics calculation

[SceneTextShapingSystem.cs:345–384](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextShapingSystem.cs#L345) · [MetricsForRange:574–587](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextShapingSystem.cs#L574)

The renderer already optimizes width queries using prefix sums. However, each segment's metrics query traverses all shaped runs.

For a paragraph with many break opportunities and fallback fonts, the cost becomes proportional to:

`segment count × shaped run count`

**Recommendation:** Process logically sorted run intervals alongside segment boundaries. Aggregate the maximum ascent, descent and line gap of overlapping runs.

This optimization can preserve the existing metrics exactly.

<a id="hcsr-147"></a>

### HCSR-147 — High — Overflow publication repeatedly scans all glyphs and lines

[SceneTextOverflow.cs:122–151](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextOverflow.cs#L122)

For every text placement, the overflow system:

1. Searches all line boxes for the closest baseline.
2. Traverses every shaped run.
3. Traverses every glyph.
4. Discards glyphs outside the placement range.

The worst-case complexity is approximately `placements × (lines + glyphs)`.

A long document using overflow markers can pay considerable additional layout cost despite its glyphs already being shaped.

**Recommendation:** Pass the resolved line index directly from layout and publish glyph ranges alongside text placements. Build overflow boundaries as part of placement generation.

This also eliminates the approximation involved in choosing a line by its nearest baseline.

<a id="hcsr-148"></a>

### HCSR-148 — Medium — Editable text hit testing generates unnecessary allocations

[SceneEditableVisualLine.cs:61–87](thirdparty/hcsr_newest/src/Renderer.Scene/SceneEditableVisualLine.cs#L61)

`Hit()` parses grapheme boundaries for every cluster. It then calls `InCluster()` for each candidate offset, which parses the same boundaries again.

This repeatedly allocates substrings and arrays during pointer interaction.

A failed shaping span is represented by one large cluster, making this path potentially quadratic in the number of characters within that span.

**Recommendation:** Store resolved caret positions when constructing the visual line. Use a sorted visual position lookup for pointer hits while preserving logical offsets and bidirectional boundary behavior.

<a id="hcsr-149"></a>

### HCSR-149 — Medium — Text shaping cache has a complete eviction cliff

[HostTextShaper.cs:183–184](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/HostTextShaper.cs#L183)

```csharp
if (cache.Count >= 8192) cache.Clear();
```

This produces two problems:

- A workload cycling through just over 8,192 distinct requests can repeatedly discard useful results.
- The limit counts entries without accounting for text length, glyph arrays or run storage.

A short button caption and a 100,000-character document consume one entry each.

**Recommendation:** Use a bounded cache with incremental eviction and a memory budget based on retained text, glyph and run storage. Reuse the common cache infrastructure where its ownership and invalidation semantics match.

The eviction behavior is verified. Its practical frame-time impact needs measurement.

---

## Architectural recommendation

This installment reinforces an opportunity for harmonization beyond caches.

HCSR currently derives several related representations of the same text independently.

| Information | Current duplication |
|---|---|
| Character boundaries | Shaping, editable text, caret measurement |
| Glyph advance | Ordinary text, controls, annotations |
| Letter spacing | Shaping, editable text, control measurement |
| Visual offsets | Painting, password masking, hit testing |
| Line membership | Layout, overflow publication |
| Cluster boundaries | Native bridge, editable lines, grapheme carets |

I would introduce a shared immutable **shaped text representation** containing:

- Logical character and grapheme boundaries.
- Resolved bidirectional levels.
- Glyph and font-run ranges.
- Normalized advances and spacing.
- Legal line-break opportunities.
- Caret positions when required.
- Indexed run metrics.

Layout would add line-specific placement information. Painting, selection, hit testing and overflow would consume those products directly.

**This fits your same-frame architecture.** Everything can still execute synchronously, with fewer redundant calculations and fewer opportunities for different subsystems to disagree.

## What is already good

Several implementation decisions are worth preserving:

- Double-precision prefix sums for range advances.
- Native ligature caret support with proportional fallback.
- Separation of overflow layout products from GPU resource ownership.
- Scroll-dependent ellipsis adjustment without necessarily reshaping text.
- Shared visual-line logic for editable glyphs, selection and caret positioning.

## Files completely reviewed in this installment

| File | Lines |
|---|---:|
| SceneTextShapingSystem.cs | 701 |
| HostTextShaper.cs | 189 |
| SceneEditableVisualLine.cs | 114 |
| SceneGraphemeCarets.cs | 81 |
| SceneTextOverflow.cs | 179 |
| SceneTextControlGeometry.cs | 144 |
| SceneTextAnnotation.cs | 67 |
| **Total** | **1,475** |

This was a static, read-only review of the pinned HCSR revision `cb8b96f8`. No files changed, builds ran or editor processes were disturbed.

**Next priority — `SceneLayoutSystem.cs`.** I would start with inline formatting, line wrapping, intrinsic sizing, baseline resolution and bidirectional reordering. These directly consume the results examined here and are likely to expose additional accuracy issues.

---

<a id="part-12"></a>

[Finding index](#finding-index) · [Coverage](HCSR_REVIEW_PROGRESS.md)

## Part 12 — Flow, inline formatting and flex layout

**Fix the float search first.** A zero-width container can leave the search without a stopping condition. When a lower band exists, its vertical position is lost. Both problems share one helper.

Reviewed [SceneLayoutSystem.cs, lines 1–3,355](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L1) sequentially. Later helper references are spot checks. All findings are static traces. Examples are proposed regression tests. No runtime failures, screenshots or timings were collected.

Preserve same-frame layout and compare incremental results with a full layout of the identical final document. Keep the existing measurement-only eligibility checks and allocation-free LTR ordering path.

The relevant CSS rules cover [float placement](https://www.w3.org/TR/CSS22/visuren.html#floats), [overflow](https://www.w3.org/TR/css-overflow-3/#overflow-properties), [flex line collection](https://www.w3.org/TR/css-flexbox-1/#main-sizing), [automatic margins](https://www.w3.org/TR/css-flexbox-1/#auto-margins) and [flex shrink factors](https://www.w3.org/TR/css-flexbox-1/#resolve-flexible-lengths).

<a id="hcsr-150"></a>

### HCSR-150 — Zero-width float placement can exhaust the stack

**Critical** · SceneLayoutSystem.cs · [696](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L696) · [1608–1614](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L1608) · [2436–2472](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L2436)

For a zero-width block containing a 20 × 10 px left float, FindFloatPlacement passes width 0 and height 10 to ResolveFloatBand. Even with no prior floats, the width test fails. DefaultIfEmpty supplies y + 10 and the same search recurses without removing an obstacle. The outer attempt limit cannot interrupt the inner recursion. Stack exhaustion is a prediction from the trace.

**Recommendation** — Return the available band immediately when no actual obstacle remains, including an empty band. Use an iterative search bounded by distinct obstacle bottoms. Test widths 0, 0.005 and 1 px in an isolated test process.

<a id="hcsr-151"></a>

### HCSR-151 — A full-width float can overlap text and subsequent floats

**High** · SceneLayoutSystem.cs · [2268](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L2268) · [2315–2322](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L2315) · [2442–2445](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L2442) · [2467–2472](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L2467) · [2847–2850](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L2847)

A 100 × 40 px float fills a 100 px column. The recursive search finds free space at y = 40 but FloatBand returns only left and right. Both line placement and the next float can use that space at y = 0.

**Recommendation** — Return the resolved block coordinate with the band. Advance the line and float cursors before placement and include the skipped space in measured height. Check text and a second float separately.

<a id="hcsr-152"></a>

### HCSR-152 — Nested floats can multiply layout work exponentially

**High** · SceneLayoutSystem.cs · [1608–1614](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L1608)

Each float receives two complete LayoutNode calls under the same size constraints. [LayoutNode](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutReplay.cs#L28) unconditionally enters LayoutNodeCore. For a simple chain of ten nested floats this branch alone can reach the innermost box 1,024 times per outer flow pass.

**Recommendation** — Lay out once and translate the local result where only the origin changes. Keep a second pass for genuinely position-dependent descendants. Compare invocation counts and final fragments on nested floats.

<a id="hcsr-153"></a>

### HCSR-153 — Automatic scrollbars can miss overflow on the second axis

**High** · SceneLayoutSystem.cs · [892–924](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L892) · [936–937](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L936) · [6720–6741](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L6720)

In a 100 × 100 px auto scroller with a 110 × 98 px fixed child, only horizontal overflow is detected initially. Reserving its track reduces height below 98. The second layout never revisits the vertical decision. UpdateScrollGeometry updates extents, while [track creation](thirdparty/hcsr_newest/src/Renderer.Scene/SceneScrollbarSystem.cs#L62) requires a reservation. An auto-height box capped by max-height also tests against infinity before clamping.

**Recommendation** — Resolve both axes against the constrained scrollport and descendant extents until reservations settle within the frame. Test both directions of interaction and max-height alone.

<a id="hcsr-154"></a>

### HCSR-154 — Forced vertical scrolling receives no gutter when content fits

**High** · SceneLayoutSystem.cs · [803–810](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L803) · [892–911](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L892)

With ordinary gutters, overflow-y: scroll and short content, no width is reserved. The forced horizontal case is explicit at 805–806. [SceneScrollbarSystem](thirdparty/hcsr_newest/src/Renderer.Scene/SceneScrollbarSystem.cs#L65) rejects zero-width tracks. The page can shift when content grows.

**Recommendation** — Reserve enabled classic forced tracks on both axes before laying out children. Exercise thin and hidden tracks and stable both-edges.

<a id="hcsr-155"></a>

### HCSR-155 — Relative inline top and bottom percentages use width

**High** · SceneLayoutSystem.cs · [1667–1669](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L1667) · [1841](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L1841) · [2610–2612](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L2610) · [3929–3941](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L3929)

A relative span with top: 10% in a definite 400 × 100 px block gets a 40 px offset instead of 10 px. Publication passes contentWidth as both percentage bases despite receiving a height basis during layout.

**Recommendation** — Thread the containing height through fragment publication. Check positive and negative insets and an indefinite height.

<a id="hcsr-156"></a>

### HCSR-156 — Subtree and positioned layouts disagree on query container axes

**High** · SceneLayoutSystem.cs · [255–256](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L255) · [459–477](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L459) · [771–788](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L771) · [1019–1037](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L1019)

Full flow preserves the outer block axis under a horizontal inline-size container. ContextAt replaces all axes with the nearest box. RelayoutPositionedObject starts them at viewport dimensions. An element using 10cqh under a 100 px inline-size container within a 500 px size container can receive 10 or 50 px depending on the path. Which path a given edit reaches needs a runtime trace.

**Recommendation** — Use one axis-aware context builder for initial, incremental and positioned layout. Compare identical final DOMs after an edit and a full layout.

<a id="hcsr-157"></a>

### HCSR-157 — Reversed flex direction changes which items share a row

**High** · SceneLayoutSystem.cs · [2862–2878](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L2862) · [2902–2917](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L2902)

Three 50 px items A, B and C in a 100 px wrapping row-reverse container become C B on the first row and A on the next. Reversing before line collection changes membership. A and B should share the first row. RTL can trigger the same path.

**Recommendation** — Collect lines in order-modified document order. Map each completed line to the physical direction during placement. Cover RTL combined with row-reverse and unequal widths.

<a id="hcsr-158"></a>

### HCSR-158 — Indefinite column flex layout advances by unclamped sizes

**High** · SceneLayoutSystem.cs · [3118–3129](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L3118) · [3227–3235](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L3227) · [3242–3243](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L3242)

An auto-height column with a 20 px basis and 60 px minimum on its first child returns the 20 px base directly. LayoutNodeCore clamps the box to 60 px, but the next sibling starts at 20 px and the returned column height also uses the raw target.

**Recommendation** — Resolve indefinite targets from constrained hypothetical sizes and reconcile advances with used boxes. Test max-height as well as min-height.

<a id="hcsr-159"></a>

### HCSR-159 — Percentage flex bases collapse in auto-height columns

**High** · SceneLayoutSystem.cs · [3172–3198](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L3172) · [3242–3243](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L3242) · [6934–6948](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L6934)

An indefinite vertical main size becomes an available basis of zero. With flex-basis: 50%, min-height: 0 and wrapping text, a numeric zero bypasses the content measurement branch. The item can receive a forced zero height.

**Recommendation** — Preserve indefiniteness for percentage resolution and use content measurement when required. Compare 0%, 0px and 50% in definite and auto-height containers.

<a id="hcsr-160"></a>

### HCSR-160 — Cross-axis auto margins are lost in flex alignment

**High** · SceneLayoutSystem.cs · [2942–2955](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L2942) · [3061–3109](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L3061) · [3229–3236](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L3229)

In a 100 px tall row, a 20 px tall item with margin-top: auto receives zero margin and can remain at the top. Only main-axis auto flags survive measurement. Auto cross sizes can also stretch before margins are distributed.

**Recommendation** — Preserve both cross-axis auto flags, distribute available space before self alignment and suppress stretch when appropriate. Check one and two auto margins.

<a id="hcsr-161"></a>

### HCSR-161 — Flex shrink weights include borders and padding

**Medium** · SceneLayoutSystem.cs · [3170–3176](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L3170) · [3280–3294](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L3280) · [6948](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L6948)

Two equal 100 px content bases with equal shrink factors and 40 px total horizontal padding on only the first item shrink in a 140 to 100 ratio. In 200 px of space they should each surrender 20 px when minima permit.

**Recommendation** — Carry inner flex base sizes for shrink weights separately from outer contributions. Compare content-box and border-box cases.

<a id="hcsr-162"></a>

### HCSR-162 — Wrap-reverse leaves the cross-axis origin unchanged

**Medium** · SceneLayoutSystem.cs · [2874–2875](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L2874) · [2917](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L2917) · [3012–3025](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L3012) · [3105–3109](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L3105)

Reversing the list of lines does nothing for a single occupied line. With wrap-reverse, align-content: flex-start and spare vertical space in a horizontal row, that line still starts at the top.

**Recommendation** — Apply wrap reversal to the logical cross axis, including alignment and baseline margins. Check one occupied line and two lines with spare space.

<a id="hcsr-163"></a>

### HCSR-163 — Balanced line trials accumulate ruby offsets

**High** · SceneLayoutSystem.cs · [2192–2207](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L2192) · [2325–2334](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L2325) · [2561–2566](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L2561)

Every greedy trial can add a nonzero delta directly to a ruby box on a later line. Balance runs the original layout and up to 14 candidates. Rejected trials leave their offsets on the scene object even if the chosen break differs.

**Recommendation** — Keep ruby adjustments in candidate data. Commit only the chosen offset once and compare with a single pass using identical breaks.

<a id="hcsr-164"></a>

### HCSR-164 — Multiple ruby annotations share one horizontal origin

**High** · SceneLayoutSystem.cs · [1309–1324](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L1309) · [2054–2065](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L2054)

In `<ruby>東<rt>とう</rt>京<rt>きょう</rt></ruby>` the bases are collected together. Every annotation starts at originX with at least the whole base width. Later alignment only updates Y. Equal-height readings can overprint each other.

**Recommendation** — Associate each reading with its base range and compute column advances before publishing. Retain support for a single reading spanning several bases.

<a id="hcsr-165"></a>

### HCSR-165 — Empty decorated inline boxes disappear

**High** · SceneLayoutSystem.cs · [2080–2117](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L2080) · [2284–2285](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L2284)

An empty span with 8 px padding and a border between two words emits no atom. The decoration branch requires an existing descendant atom, so the box contributes neither spacing nor fragments.

**Recommendation** — Create a decoration-bearing atom for empty generated inline boxes. Check the gap, background and hit geometry while preserving collapse for plain whitespace.

<a id="hcsr-166"></a>

### HCSR-166 — Zero advance is treated as collapsible whitespace

**Medium** · SceneLayoutSystem.cs · [2243–2245](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L2243) · [2284–2285](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L2284) · [2323](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L2323) · [2655–2659](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L2655)

A zero-width inline-block with a 40 px height at line start can be discarded solely because its advance is zero. The same predicate can drop a non-spacing glyph with visible ink. This is separate from empty inline collection.

**Recommendation** — Record whether an atom is actually collapsible whitespace. Preserve height, ink and positioned descendants even at zero advance.

<a id="hcsr-167"></a>

### HCSR-167 — Fragment membership is quadratic and ambiguous

**Medium** · SceneLayoutSystem.cs · [1819–1820](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L1819) · [2624](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L2624) · [2634–2639](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L2634)

Every line scans every published fragment, then allocates a distinct-ID collection. For 5,000 lines and 5,000 fragments this performs 25 million intersection tests. Tall inline padding can also associate one fragment with adjacent lines. HCSR-147 covers a separate overflow scan.

**Recommendation** — Carry the producing line index into owner pieces and bucket fragment IDs during publication. Record ink overlap separately when needed.

<a id="hcsr-168"></a>

### HCSR-168 — Mixed inline and block runs overwrite previous line data

**Medium** · SceneLayoutSystem.cs · [1569–1575](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L1569) · [1624–1627](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L1624) · [1843–1849](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L1843) · [2634–2639](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L2634)

Text followed by a block and more text triggers two inline flushes. The last replaces the container line list and first baseline. Its baseline is measured relative to that flush origin. The first run can disappear from metadata even while child fragments remain.

**Recommendation** — Accumulate all runs using container-relative offsets. Verify first and last baselines for a mixed inline-block next to ordinary text.

<a id="hcsr-169"></a>

### HCSR-169 — RTL whitespace resolution repeatedly scans the same neighbors

**Medium** · SceneLayoutSystem.cs · [1873–1906](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L1873)

Each neutral atom searches outward in both directions. The level pass and reversal pass repeat the searches. A long run of separate preserved space atoms between RTL words can cost quadratic work.

**Recommendation** — Resolve contiguous neutral spans once and store levels in reusable scratch space. Preserve the allocation-free all-LTR path.

<a id="hcsr-170"></a>

### HCSR-170 — The direct text path skips visual ordering and disagrees on tabs

**Medium** · SceneLayoutSystem.cs · [1060–1069](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L1060) · [1216–1250](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L1216) · [1489–1518](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L1489) · [1779](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L1779)

LayoutText emits segments in increasing logical order even for two RTL words. WrapSegments measures tabs without indent while placement includes indent. A 40 px tab interval and 10 px indent can move the next word by 10 px relative to measurement. This applies only to text routed through LayoutText.

**Recommendation** — Share visual ordering and tab positioning with the inline path. Compare a directly laid out text item with equivalent wrapped inline content.

<a id="hcsr-171"></a>

### HCSR-171 — Nested vertical alignment drops outer shifts

**Medium** · SceneLayoutSystem.cs · [1972](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L1972) · [2725–2737](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L2725) · [2742–2751](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L2742)

Two nested spans with vertical-align: 5px and vertical-align: 3px retain only the nearest non-baseline value. Text in the nested span loses the outer shift relative to an unshifted sibling.

**Recommendation** — Compose parent-relative baseline shifts and resolve top and bottom against the line as groups. Verify both line bounds and glyph positions.

<a id="hcsr-172"></a>

### HCSR-172 — Shape geometry silently discards authored parameters

**Medium** · SceneLayoutSystem.cs · [2485–2506](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L2485) · [2507–2530](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L2507)

[Shape compilation](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L4491) keeps no circle radius or center, and non-percentage polygon coordinates become zero. The layout path treats non-pixel inset edges as zero. A 10 px circle at 20% 30% in a 200 px square becomes a centered 100 px circle.

**Recommendation** — Keep typed shape coordinates through compilation. Resolve each against its reference box and check the resulting line edges for percentages and mixed units.

<a id="hcsr-173"></a>

### HCSR-173 — Collapsed child margins use the wrong percentage basis

**Medium** · SceneLayoutSystem.cs · [593–615](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L593) · [696](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L696) · [1628–1644](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L1628) · [6807–6820](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L6807)

A 200 px block in a 600 px parent with a first child margin-top: 10% can propagate 60 px outward. The child later resolves against 200 px and contributes 20 px. Recursive collapse also forwards the same outer width through nested blocks.

**Recommendation** — Resolve each child margin using its actual containing inline size and share the result with placement. Test nested widths and negative margins.

<a id="hcsr-174"></a>

### HCSR-174 — Localized layout repeatedly compares every boundary

**Medium** · SceneLayoutSystem.cs · [230–253](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L230) · [494–502](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L494) · [535–540](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L535)

For many disjoint edited cards, pending.RemoveWhere compares each root with the entire set and walks ancestor chains. Completed roots get another pair of scans. The replay limit bounds individual subtrees, leaving aggregate work unbounded by that threshold.

**Recommendation** — Deduplicate boundaries using parent walks against a hash set or tree intervals. Estimate total replay work before choosing local or full layout.

<a id="hcsr-175"></a>

### HCSR-175 — Scroller sorting walks entire subtrees just to determine order

**Medium** · SceneLayoutSystem.cs · [363–377](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L363)

A leaf edit under nested scrollers counts every descendant of every scroller to sort ancestors. Large overlapping subtrees are traversed repeatedly before extent calculation even begins.

**Recommendation** — Record depth during ancestor collection and order by depth, preserving the existing ancestor-first relationship. Check offsets against a full layout.

<a id="hcsr-176"></a>

### HCSR-176 — Nested inline ownership allocates increasingly long arrays

**Medium** · SceneLayoutSystem.cs · [1937](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L1937) · [2084–2088](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L2084) · [2130–2135](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L2130)

Every nested inline owner copies the entire ancestor array. A chain of 500 wrappers copies about 125,000 references before final text publication. Decoration trimming can additionally walk those same ancestor chains at 1808.

**Recommendation** — Use a stack during collection and snapshot ownership only for emitted atoms. Reuse shared ancestry and avoid scanning parents for each edge.

---

<a id="part-13"></a>

[Finding index](#finding-index) · [Coverage](HCSR_REVIEW_PROGRESS.md)

## Part 13 — Grid, tables, columns, intrinsic sizing and replay

**Start with HCSR-177.** An empty column fragment list is indexed unconditionally. For performance, count constrained-width calls on nested grids before tuning broader caches. For correctness, compare row and column coordinates as well as screenshots.

This pass completes [SceneLayoutSystem.cs](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L3356) and covers six related helpers. These are static findings at the pinned revisions. Examples are regression test proposals. Operation counts are calculated from the loops. HCSR-188 and HCSR-204 specifically require runtime confirmation of the downstream effects.

Preserve the inverse logical and physical mappings in SceneFormattingAxes and pass-local ownership of inline scratch. The selected-child bypass for grid measurement is appropriate. Keep replay conservative around inherited floats and fragmented ancestors.

Reference rules include [grid auto-placement](https://www.w3.org/TR/css-grid-2/#auto-placement-algo), [grid sizing](https://www.w3.org/TR/css-grid-2/#algo-track-sizing), [percentage gaps](https://www.w3.org/TR/css-align-3/#gap-percent), [HTML cell spans](https://html.spec.whatwg.org/multipage/tables.html#attr-tdth-rowspan) and [collapsing margins](https://www.w3.org/TR/CSS22/box.html#collapsing-margins).

<a id="hcsr-177"></a>

### HCSR-177 — Zero-height column children can throw during layout

**Critical** · SceneLayoutSystem.cs · [4984–4997](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L4984) · [5041](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L5041) · [5554](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L5554)

In a fixed-height two-column container, an empty block with height: 0 and ordinary break-inside qualifies as fragmentableBlank. The loop executes zero times, then segments[0] indexes an empty list. A small or negative outer height can do the same.

**Recommendation** — Route nonpositive outer extents through ordinary placement without dropping anchors, margins or visible overflowing children. Test zero, fractional and negative outer heights in both writing directions.

<a id="hcsr-178"></a>

### HCSR-178 — Nested tables contribute their rows to the outer table

**High** · SceneLayoutSystem.cs · [4481–4484](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L4481) · [4647–4661](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L4647) · [5988–5996](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L5988) · [6408–6426](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L6408)

RenderedTableRows descends through every participating child even after yielding a row. A one-row table containing a two-row table measures three rows. Outer placement can then overwrite the inner row group and cell coordinates in their own parent spaces.

**Recommendation** — Restrict enumeration to the current table’s rows and row groups. Compare outer height and inner hit regions with an equivalent isolated inner table.

<a id="hcsr-179"></a>

### HCSR-179 — Table spans allocate cells outside the real row set

**High** · SceneLayoutSystem.cs · [4501–4522](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L4501) · [4592–4599](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L4592) · [4655–4660](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L4655)

Each cell reserves its entire declared rectangle in a hash set. Only later is height clipped to existing rows. A 1,000 by 1,000 span requests a million insertions even in a one-row group. [The attribute reader](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L950) applies no upper bound and turns rowspan zero into one, losing the rest-of-group meaning.

**Recommendation** — Normalize HTML spans at parse and mutation time, honor group boundaries and use active column intervals with expiry rows. Test zero, ordinary spans and a short group with a tall declared span.

<a id="hcsr-180"></a>

### HCSR-180 — Grid occupancy storage grows with area even for one item

**High** · SceneLayoutSystem.cs · [3955–3969](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L3955) · [4005–4018](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L4005)

A single definite 1,000 by 1,000 grid area materializes one million coordinate pairs. The [line resolver](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGridLines.cs#L14) accepts much larger spans. Intrinsic and final placement each construct this structure.

**Recommendation** — Represent occupied runs per row or column with interval queries. Bound implicit track expansion consistently and measure allocated bytes for sparse spanning grids.

<a id="hcsr-181"></a>

### HCSR-181 — Nested grid sizing recursively repeats both width calculations

**High** · SceneLayoutSystem.cs · [4022–4045](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L4022) · [4119–4120](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L4119) · [4339–4345](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L4339) · [4386–4420](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L4386)

For a chain of ordinary visible-overflow grids each containing one grid, every contribution requests minimum and preferred widths. Both recursively call the same constrained grid calculation, which ignores the minimum flag and rebuilds placement. The grid measurement cache at 3419 is bypassed. Ten such branching steps can issue 1,024 leaf requests in one sizing walk.

**Recommendation** — Compute both contributions together or memoize constrained widths within a pass by node, actual constraint, context and inherited tracks. Count calls and compare final geometry before and after.

<a id="hcsr-182"></a>

### HCSR-182 — Grid auto-placement ignores CSS order

**High** · SceneLayoutSystem.cs · [3425–3427](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L3425) · [3948–3979](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L3948) · [6248](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L6248) · [6867–6891](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L6867)

FormattingChildren flattens contents in tree order. PlaceGridItems iterates those indices without consulting order. Two automatic siblings with order 1 and 0 occupy the opposite cells to the expected sequence. Flex sorts at 2862–2867.

**Recommendation** — Use a stable permutation for every grid placement phase and map results back to the original children. Include intrinsic sizing and subgrids in the same fix.

<a id="hcsr-183"></a>

### HCSR-183 — Sparse row placement backfills earlier holes

**High** · SceneLayoutSystem.cs · [3974–3996](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L3974)

In row flow reserve column 2 of row 1. A row-locked two-column item then starts at column 3. The next row-locked single item restarts at zero and takes column 1 even in sparse mode. Phase zero always starts there.

**Recommendation** — Keep a per-row forward cursor for sparse locked placements and transpose it for column flow. Only dense mode should fill that hole.

<a id="hcsr-184"></a>

### HCSR-184 — Grid auto margins lose space to stretch

**High** · SceneLayoutSystem.cs · [3498–3504](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L3498) · [3714–3744](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L3714)

An auto-width short label with margin-left: auto in a 300 px track can be forced to 300 px before the code discovers the auto margin. No free space remains to move it to the end. The probe makes the same assumption.

**Recommendation** — Detect auto margins before stretch in both passes. Use fit-content sizing on the affected axis and distribute remaining space to margins first.

<a id="hcsr-185"></a>

### HCSR-185 — Percentage grid gaps resolve against the wrong axis

**High** · SceneLayoutSystem.cs · [3431–3432](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L3431) · [3666–3677](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L3666)

In a horizontal grid 600 px wide and 200 px tall, row-gap: 10% resolves to 60 px instead of 20 px. Both gap axes use contentWidth. Vertical columns have the symmetric problem. The grid cache key only includes rowExtent for auto-repeat rows.

**Recommendation** — Resolve percentages against the corresponding content dimension, keep cyclic intrinsic contributions distinct and update the measurement key when the result depends on block extent.

<a id="hcsr-186"></a>

### HCSR-186 — Vertical grids skip final baseline alignment

**High** · SceneLayoutSystem.cs · [3578–3600](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L3578) · [3602–3641](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L3602) · [3766–3774](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L3766)

The vertical path returns before ApplyGridBaselines. Even when sizing adds baseline shims, two baseline-aligned children with different font metrics miss the final group shift. First and last baseline export in that helper is skipped too.

**Recommendation** — Run the axis-aware baseline pass before either return. Compare vertical-rl and vertical-lr with asymmetric item fonts and an outer baseline-aligned container.

<a id="hcsr-187"></a>

### HCSR-187 — Relative positioning contaminates grid baseline groups

**High** · SceneLayoutSystem.cs · [3619–3629](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L3619) · [3726–3729](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L3726) · [3762–3764](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L3762)

An item 20 px tall in a 100 px grid area uses 10 px for top: 10% at placement. Baseline grouping subtracts just 2 px using the item height. An otherwise identical sibling can move by the residual 8 px.

**Recommendation** — Group unshifted positions and apply relative offsets afterwards, or preserve the exact placement offset for reuse. Check that changing one relative inset cannot move a sibling.

<a id="hcsr-188"></a>

### HCSR-188 — Grid measurement cache hits can read unrelated box geometry

**High** · SceneLayoutSystem.cs · [995–1002](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L995) · [3507–3510](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L3507) · [3590–3596](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L3590) · [3348–3355](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L3348) · [7216](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L7216)

A measurement hit restores baseline values and size but does not restore BorderBox or ContentBox. ApplyGridBaselineShims reads the live boxes. After probes A, B and cached A, the shim can combine A’s baseline with B’s dimensions. This is a cache consistency risk. A triggering document has not been run.

**Recommendation** — Store the axis-specific baseline distances and box metrics with the measurement. Test A/B/A against cache-disabled sizing without republishing probe fragments.

<a id="hcsr-189"></a>

### HCSR-189 — Explicitly constrained grid minima can grow from content

**High** · SceneLayoutSystem.cs · [4111–4117](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L4111) · [4141–4171](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L4141) · [4250–4266](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L4250)

A minmax(0px, auto) column is marked intrinsic because its maximum is auto. The deficit loop processes single-track items as well, so an unbreakable 200 px label can force the zero minimum to 200 px even in a 100 px grid with min-width: 0 on the item.

**Recommendation** — Separate eligibility for intrinsic minimum growth from maximum growth. Verify fixed-minimum tracks against auto-minimum tracks at narrow widths.

<a id="hcsr-190"></a>

### HCSR-190 — Capped spanning tracks leave growth undistributed

**Medium** · SceneLayoutSystem.cs · [4177–4197](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L4177)

Every pass divides the deficit by all candidates, including saturated tracks. With zero initial limits, a 100 px maximum contribution and caps of 10 and 100 px, the two passes distribute 10 + 50 then 0 + 20 px. The second track could still absorb 20 px.

**Recommendation** — Remove saturated tracks from the divisor after each pass. Check fit-content caps with a zero minimum contribution and start alignment.

<a id="hcsr-191"></a>

### HCSR-191 — Grid coordinate lookup repeatedly sums prefixes

**Medium** · SceneLayoutSystem.cs · [3361–3371](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L3361) · [3688–3695](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L3688) · [3809–3816](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L3809)

One item per row in 5,000 rows requests 12,497,500 preceding row entries across the Take(...).Sum() calls alone. Collapsed tracks add repeated active-count scans. Positioned children use similar lookups.

**Recommendation** — Build cumulative sizes and active counts once for the resolved track set. Preserve rounding by accumulating in double and compare fractional RTL boundaries.

<a id="hcsr-192"></a>

### HCSR-192 — Auto-fit and named track expansion perform quadratic searches

**Medium** · SceneLayoutSystem.cs · [3394–3404](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L3394)

CollapseAutoFit tests every track against placements until a match. Separately, [line expansion](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGridTrackExpansion.cs#L45) and [subgrid inheritance](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGridTrackExpansion.cs#L34) check growing lists with Contains for each repeated name. Many repeated named tracks amplify both costs.

**Recommendation** — Mark occupied spans with a difference array. Deduplicate line positions with sets or sorted runs, then publish ordered immutable arrays.

<a id="hcsr-193"></a>

### HCSR-193 — Subgrid auto-fill consumes names reserved by a later repeat

**Medium** · SceneLayoutSystem.cs · [3554–3556](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L3554)

[SubgridLines](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGridTrackExpansion.cs#L24) counts only literal brackets after auto-fill. With five lines and subgrid repeat(auto-fill, [a]) repeat(2, [b]), all five are assigned a. The accepted trailing repeat is discarded.

**Recommendation** — Count the expanded length of fixed repeats before assigning the auto-fill remainder. Test inherited names, reversed axes and two-name groups.

<a id="hcsr-194"></a>

### HCSR-194 — Table intrinsic sizing ignores outstanding row spans

**High** · SceneLayoutSystem.cs · [4509–4521](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L4509) · [6416–6444](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L6416)

A two-row first cell occupies column 1 in the second row. Real placement skips that column. Intrinsic sizing restarts each row at zero. Two wide cells in different physical columns can be measured as one maximum.

**Recommendation** — Build one reusable table slot map shared by intrinsic and final sizing. Keep collapsed-row participation and visible height separate.

<a id="hcsr-195"></a>

### HCSR-195 — Table colspan sizing disagrees between passes

**Medium** · SceneLayoutSystem.cs · [5864–5885](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L5864) · [5910–5918](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L5910) · [5966–5968](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L5966) · [6436–6444](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L6436)

For columns requiring 90 and 10 px, an additional 100 px spanning cell can raise intrinsic widths to 90 and 50 via equal shares. Final sizing instead distributes only the unmet deficit. The deficit helper also omits spacing inside the span although SpanSize adds it back.

**Recommendation** — Use one deficit algorithm that includes internal spacing in the existing span. Compare zero spacing with a 10 px gap.

<a id="hcsr-196"></a>

### HCSR-196 — Nested column hints are ignored during table sizing

**Medium** · SceneLayoutSystem.cs · [4752–4781](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L4752) · [5921–5938](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L5921)

A colgroup containing two col elements with different widths is positioned using both children. ReadTableColumnHints visits only direct children and consumes one default slot for the group. Fixed layout can consequently assign equal widths.

**Recommendation** — Flatten column definitions once, respecting child spans and group defaults. Use that sequence for measurement and structural boxes.

<a id="hcsr-197"></a>

### HCSR-197 — Table fitting can shrink tracks below explicit constraints

**Medium** · SceneLayoutSystem.cs · [5853–5861](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L5853) · [5907](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L5907) · [5970–5977](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L5970)

Two 100 px fixed columns inside a table assigned 120 px become 60 px each. The same scale-down applies to minimum-content tracks in auto layout. Text and controls can then overflow their allocated cells.

**Recommendation** — Propagate the required minimum table width to the wrapper. Resolve surplus separately and test overflow with fixed column hints.

<a id="hcsr-198"></a>

### HCSR-198 — An empty table can count its top caption twice

**Medium** · SceneLayoutSystem.cs · [4481–4499](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L4481)

A table with a top caption and no rows first lays out the caption, then passes the same table children through ordinary flow below the caption. A participating block caption can advance the cursor a second time.

**Recommendation** — Handle captions once outside the empty grid path. Test top and bottom captions with no rows and after hiding the last row.

<a id="hcsr-199"></a>

### HCSR-199 — Interior collapsed borders change outer table insets

**Medium** · SceneLayoutSystem.cs · [4528–4535](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L4528) · [4548–4558](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L4548) · [5941–5957](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L5941)

The horizontal and vertical outer insets use the largest cell border anywhere in the table. A 20 px interior divider can reserve 10 px at each outside edge even when those edges have no border. Horizontal decoration also counts full borders where vertical decoration halves them.

**Recommendation** — Resolve shared boundary winners by edge and use only perimeter boundaries for outer insets. Test an interior divider in both writing modes.

<a id="hcsr-200"></a>

### HCSR-200 — Overflow columns stop fragmenting later children

**High** · SceneLayoutSystem.cs · [4984–4991](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L4984) · [4998–5004](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L4998) · [5070–5075](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L5070)

Fixed-height columns can advance beyond the requested count. Once the current index reaches count, a subsequent long paragraph bypasses fragmentation entirely. It can overflow vertically as one block even though the earlier paragraph generated extra columns.

**Recommendation** — Continue splitting in fixed-height overflow columns. Test two long paragraphs with the first already extending into an extra column.

<a id="hcsr-201"></a>

### HCSR-201 — Column traversal rejects breaks between text-free blocks

**High** · SceneLayoutSystem.cs · [5572–5576](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L5572) · [5609–5623](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L5609) · [5650–5653](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L5650)

An auto-height wrapper containing four ordinary 40 px colored blocks with no text fails IsColumnFragmentable before sibling boundaries are examined. Two 80 px columns cannot receive two blocks each through that path.

**Recommendation** — Discover legal child boundaries independently of text presence. Keep genuinely monolithic and avoid-column boxes intact.

<a id="hcsr-202"></a>

### HCSR-202 — Column balancing rebuilds invariant break data on every trial

**Medium** · SceneLayoutSystem.cs · [5411–5422](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L5411) · [5445–5458](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L5445) · [5551–5567](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L5551) · [5628–5648](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L5628)

The 18 balancing attempts reconstruct sorted break sets and forced offsets for unchanged measured children. The block path collects forced offsets once inside ColumnBreakOffsets and again explicitly. Even equal lower and upper bounds run every trial.

**Recommendation** — Compute sorted offsets once per measured geometry and constraint policy. Stop once the interval is below the publication precision or bounds coincide.

<a id="hcsr-203"></a>

### HCSR-203 — Column splitting and relocation scan all candidate lines and segments

**Medium** · SceneLayoutSystem.cs · [5009–5016](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L5009) · [5517–5547](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L5517) · [5743–5750](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L5743) · [5783–5793](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L5783)

Each candidate break can count every line again for orphans. Relocation then counts intersections over all segments and loops over them again per fragment. A long document with many narrow columns can pay quadratic costs at both stages.

**Recommendation** — Index logical line ends for range counts. Locate the first overlapping segment by binary search and iterate only intersecting ranges. Keep disjoint paragraph constraints separate.

<a id="hcsr-204"></a>

### HCSR-204 — Restored column wrappers retain stale hit and clip bounds

**Medium** · SceneLayoutSystem.cs · [4870–4877](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L4870) · [5321–5332](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L5321) · [5679–5683](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L5679) · [979–981](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L979)

Initial one-column layout sets hit and clip bounds. Wrapper restoration and ApplyColumnFragments replace the box with a multicolumn envelope without updating those components here. Whether a hit is actually lost depends on downstream fragment tests.

**Recommendation** — Verify second-column pointer hits and gutter misses. Refresh derived bounds from final fragments while preserving gaps between them.

<a id="hcsr-205"></a>

### HCSR-205 — Preserved line breaks disappear from intrinsic text measurement

**High** · SceneLayoutSystem.cs · [6148–6169](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L6148) · [6283–6296](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L6283)

For a preformatted text node with two 80 px lines, shaping.Advance sums the lines to 160 px and intrinsic height is a single line. Explicit br children are handled separately, but mandatory breaks inside the text are not. Tabs also have zero shaped advance until placement.

**Recommendation** — Compute the widest mandatory line and accumulated line heights using the same tab stops as layout. Compare preserved newlines against equivalent explicit breaks.

<a id="hcsr-206"></a>

### HCSR-206 — Inline element boundaries introduce false minimum-width breaks

**Medium** · SceneLayoutSystem.cs · [6277–6298](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L6277)

For a word split as inter followed immediately by a bold national, the minimum is the larger child minimum. The break algorithm has no corresponding legal break at that style boundary. A min-content box can therefore be too narrow.

**Recommendation** — Accumulate unbreakable spans across inline owners until a legal boundary. Compare split and unsplit words using identical font metrics.

<a id="hcsr-207"></a>

### HCSR-207 — Intrinsic sizing loses negative margins and post-ratio limits

**Medium** · SceneLayoutSystem.cs · [6650–6687](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L6650) · [6690–6699](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L6690)

ResolveIntrinsicLength floors negative margins at zero while final layout preserves them. Separately, a 200 px wide square with max-height: 80px can report a 200 px intrinsic height because the aspect ratio overwrites the earlier clamp.

**Recommendation** — Resolve signed margins separately from nonnegative decorations. Reapply the relevant constraints after ratio transfer and compare contributions with final boxes.

<a id="hcsr-208"></a>

### HCSR-208 — Nested scroll extents skip boxless wrappers and transformations

**High** · SceneLayoutSystem.cs · [6747–6769](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L6747) · [7017–7029](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L7017)

The nested scroller walk returns when a node has no fragments. A display: contents wrapper can therefore hide a wide descendant from the scroll range. A translated child also contributes only its local position and margin bounds. Root overflow uses transformed corners.

**Recommendation** — Traverse participating boxless wrappers and accumulate scrollport-relative transforms. Test a translated child and a contents wrapper separately, retaining the nested clip boundary.

<a id="hcsr-209"></a>

### HCSR-209 — Mixed-sign margin collapse loses the original extrema

**Medium** · SceneLayoutSystem.cs · [6773–6780](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L6773) · [6815–6820](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L6815) · [6844–6852](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L6844)

Collapsing 20 and −10 gives 10. Combining that scalar with 15 gives 15, whereas the full adjoining set gives 20 − 10 = 10. The result depends on grouping, including through empty blocks.

**Recommendation** — Carry the greatest positive and most negative margins separately until the adjoining set closes. Check all permutations of the three margins.

<a id="hcsr-210"></a>

### HCSR-210 — Bottom margin collapse incorrectly depends on the top edge

**Medium** · SceneLayoutSystem.cs · [6782–6805](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L6782)

CanCollapseChildBlockEndMargin calls the start-edge predicate. A parent with only top padding loses bottom collapse with its last child. A zero min-height expressed in pixels is also rejected even though through-collapse accepts it at 6834.

**Recommendation** — Share only formatting-context eligibility. Test top and bottom borders and padding independently, including min-height: 0.

<a id="hcsr-211"></a>

### HCSR-211 — Root overflow classification repeats ancestor walks

**Medium** · SceneLayoutSystem.cs · [7013–7029](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L7013) · [7044–7049](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L7044)

Every fragment-bearing node searches its ancestor chain for clipping. An unclipped chain of depth 1,000 incurs roughly half a million ancestor visits before fragment math. Transform-driven root refreshes can repeat this work.

**Recommendation** — Propagate clipping state once in tree order or cache the nearest clip owner with structural invalidation. Retain the existing affine corner calculation.

<a id="hcsr-212"></a>

### HCSR-212 — Layout records diagnostic hash sets on every pass

**Medium** · SceneLayoutSystem.cs · [548–549](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L548) · [7152–7168](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L7152)

Even when detailed profiling is off, each layout call stores a node ID and hashes a large invocation key to count equivalent requests. Subtree restarts create new sets. These sets are separate from the measurement cache.

**Recommendation** — Measure the overhead and make detailed counts opt-in where callers permit. Keep actual measurement reuse and the layout-count signal for content visibility.

<a id="hcsr-213"></a>

### HCSR-213 — Length context construction repeatedly walks the tree

**Medium** · SceneLayoutSystem.cs · [1682–1684](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L1682) · [2731–2734](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L2731)

[SceneLengthResolver.At](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLengthResolver.cs#L14) walks to the root twice, finds the root style and allocates an ancestor stack. Inline indentation and multiple paint consumers repeat this work. It also reproduces the all-axis query-container problem in [HCSR-156](#hcsr-156).

**Recommendation** — Pass the existing context through flow and derive post-layout contexts from shared root data and per-axis container ancestry. Check edits to container size, writing mode and font metrics before enabling reuse.

<a id="hcsr-214"></a>

### HCSR-214 — Replay bookkeeping repeats recursive margin searches

**Medium** · SceneLayoutSystem.cs · [1628–1632](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L1628) · [6807–6820](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L6807) · [6823–6855](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L6823)

After normal flow evaluates collapsed margins, [LayoutNode](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutReplay.cs#L35) performs both recursive searches again to record the result. Nested empty blocks can revisit every remaining descendant at every depth and allocate child arrays repeatedly.

**Recommendation** — Return the resolved margin data from the flow calculation or memoize it within the attempt by constraint and context. Invalidate at replay restart and compare parent placement with a full pass.

---

<a id="part-14"></a>

[Finding index](#finding-index) · [Coverage](HCSR_REVIEW_PROGRESS.md)

## Part 14 — Viewport, positioning, scrolling and input

**First checks** — Click a wrapped inline link, compare cold and warm layouts at a container breakpoint, and relayout an already scrolled positioned panel. For performance, count transform traversals and allocations on root-only wheel input. All examples are static predictions. No runtime tests or timings were taken.

**Earlier findings** — The viewport retries concern the root and do not resolve HCSR-153 for nested scrollbars. Positioned relayout still receives viewport dimensions at [the caller](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePositioningSystem.cs#L86) as discussed in HCSR-156. [Scroll extent refresh](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePositioningSystem.cs#L95) receives positioned nodes, leaving HCSR-208 open for ordinary transformed overflow. Preserve the hit projection cache checks against bounds, world and camera matrices. No independent defect was established in the convex mesh clipping helper.

<a id="hcsr-215"></a>

### HCSR-215 — Painted inline links can have empty hit bounds

**High** · SceneLayoutSystem.cs · [981](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L981) · [2081–2117](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L2081) · [2588–2625](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L2588) · [4744](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L4744) · [6914](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L6914) · SceneInputSystem.cs · [66–75](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L66)

A plain text link flattened into a paragraph gets fragments but the inline publisher never sets LocalBounds. The ordinary box and table paths do. A fresh empty hit rectangle rejects the link before projection, and a text node cannot substitute for an element. A single rectangle also cannot represent the column gaps discussed in HCSR-204.

**Recommendation** — Publish hit regions from final fragments, with one broad bounding rectangle for rejection. Check hover, cursor and click on both lines of a wrapped link and in the gap.

<a id="hcsr-216"></a>

### HCSR-216 — Container styles can reflect the width before scrollbar reservation

**High** · SceneViewportSystem.cs · [170–193](thirdparty/hcsr_newest/src/Renderer.Scene/SceneViewportSystem.cs#L170)

The container query loop ends before the root scrollbar loop begins. A 600px container that narrows to 585px after vertical overflow can retain its min-width 590px style.

**Recommendation** — Recheck dependent queries whenever available size changes. Bound the combined loop and compare first paint with a clean layout at the final width.

<a id="hcsr-217"></a>

### HCSR-217 — Visibility retries can invalidate settled overflow and anchoring

**High** · SceneViewportSystem.cs · [183–213](thirdparty/hcsr_newest/src/Renderer.Scene/SceneViewportSystem.cs#L183)

If an auto placeholder expands into a tall visible section, the late pass updates content extent, transforms and snap points. It does not revisit bar reservation, query results or the earlier anchor restoration. The first frame can wrap at the wrong width or jump.

**Recommendation** — Include visibility changes in the same bounded layout loop. Restore the original sample once the geometry settles, then refresh dependent positions before publication.

<a id="hcsr-218"></a>

### HCSR-218 — Sticky positioning discards the 3D transform

**High** · SceneViewportSystem.cs · [380–393](thirdparty/hcsr_newest/src/Renderer.Scene/SceneViewportSystem.cs#L380)

The sticky branch replaces the composed 4×4 world matrix with an embedded affine matrix even for zero displacement. A sticky card under perspective loses depth and its children inherit the replacement.

**Recommendation** — Retain the original matrix and compose only the constraint displacement in the correct space. Compare static and sticky cards with rotateY before and after sticking.

<a id="hcsr-219"></a>

### HCSR-219 — Sticky children can jump into view before reaching the threshold

**High** · SceneViewportSystem.cs · [482–513](thirdparty/hcsr_newest/src/Renderer.Scene/SceneViewportSystem.cs#L482)

The parent padding clamp applies on both axes to every block sticky box. A 20px child at y=500 with top zero in a 100px scrolling parent can be moved to y=80 at offset zero. Even an axis with both insets auto is clamped.

**Recommendation** — Keep the normal position until a constraint actually moves it. Limit that movement in containing-block content coordinates and leave unconstrained axes alone.

<a id="hcsr-220"></a>

### HCSR-220 — Positioning can undo the containing scroller’s offset

**High** · ScenePositioningSystem.cs · [271–285](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePositioningSystem.cs#L271) · SceneViewportSystem.cs · [391–405](thirdparty/hcsr_newest/src/Renderer.Scene/SceneViewportSystem.cs#L391) · [410–430](thirdparty/hcsr_newest/src/Renderer.Scene/SceneViewportSystem.cs#L410)

The target uses the containing element’s world matrix while the inverse uses the parent’s scrolled child space. With the same positioned scroller as parent and container, top 100 and offset 50 yield local 150 and visible 100 after placement. Scrolling after layout instead gives visible 50.

**Recommendation** — Resolve in the containing block’s content coordinates and apply the scroll translation once. Compare relayout at a retained offset with scrolling to that offset after layout.

<a id="hcsr-221"></a>

### HCSR-221 — One-axis insets are selected in world axes

**High** · ScenePositioningSystem.cs · [277–284](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePositioningSystem.cs#L277)

Under a 90 degree rotation local X maps to world Y. Supplying only left selects world X from the positioned point and keeps world Y from the static point, losing the requested displacement.

**Recommendation** — Convert the static point into containing coordinates, replace specified axes there, then transform the complete point back.

<a id="hcsr-222"></a>

### HCSR-222 — Sibling anchors can read provisional positions

**High** · ScenePositioningSystem.cs · [62–95](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePositioningSystem.cs#L62) · [325–354](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePositioningSystem.cs#L325) · [381–397](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePositioningSystem.cs#L381)

Placement groups by out-of-flow ancestry. An absolute anchor and its absolute tooltip can share a level. Moving the anchor updates local position while its world matrix stays unchanged until after the level. The tooltip can read the old edge.

**Recommendation** — Order placement by actual anchor and containing-block dependencies. Refresh changed transforms before consumers and handle cycles explicitly. Test a three-link chain on full and partial layout.

<a id="hcsr-223"></a>

### HCSR-223 — Wheel input can scroll a covered sibling

**High** · SceneInputSystem.cs · [451–466](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L451) · SceneViewportSystem.cs · [554–575](thirdparty/hcsr_newest/src/Renderer.Scene/SceneViewportSystem.cs#L554) · [589–605](thirdparty/hcsr_newest/src/Renderer.Scene/SceneViewportSystem.cs#L589) · [754–781](thirdparty/hcsr_newest/src/Renderer.Scene/SceneViewportSystem.cs#L754)

Wheel routing scans reverse tree order using affine border rectangles, independently of the visible hit. Two overlapping panels can scroll in the wrong order or pass unused motion sideways to an unrelated panel under a modal.

**Recommendation** — Use the projected, clipped hit and walk its eligible scrolling ancestors. Keep gesture ownership explicit while an animation is active.

<a id="hcsr-224"></a>

### HCSR-224 — One-shot listeners can recursively call themselves

**High** · SceneEventSystem.cs · [297–310](thirdparty/hcsr_newest/src/Renderer.Scene/SceneEventSystem.cs#L297)

Removal follows the callback. A once listener synchronously dispatching the same event on its target can recurse until stack exhaustion. A listener removed by an earlier callback can also survive in the snapshot. See [DOM listener invocation](https://dom.spec.whatwg.org/#concept-event-listener-inner-invoke).

**Recommendation** — Check live registration before each invocation and remove once listeners before calling them. Restore passive state in a finally block. Test recursive dispatch with a depth guard.

<a id="hcsr-225"></a>

### HCSR-225 — Mouse release outside a pressed control can still activate it

**High** · SceneInputSystem.cs · [292–310](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L292) · [345–371](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L345)

Ordinary presses automatically capture the activation target. Release prefers capture over the fresh hit for activation too. Press a button, drag into empty space and release. The equality check still succeeds.

**Recommendation** — Separate drag delivery from click eligibility. Limit implicit capture by pointer type and control behavior. Test ordinary buttons, explicit capture and slider drags separately.

<a id="hcsr-226"></a>

### HCSR-226 — Secondary buttons can edit range controls

**High** · SceneInputSystem.cs · [226–230](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L226) · [299–321](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L299) · [350–354](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L350)

The press branch deliberately skips edits for non-primary buttons but retains a pressed range. Release calls UpdateRange without checking that button. A right click can move the thumb before opening a context menu.

**Recommendation** — Record whether editing began on a primary press and require that state on movement and release. Preserve secondary event delivery.

<a id="hcsr-227"></a>

### HCSR-227 — Zoomed relayout can discard a valid scroll offset

**High** · SceneViewportSystem.cs · [195–203](thirdparty/hcsr_newest/src/Renderer.Scene/SceneViewportSystem.cs#L195) · [222–232](thirdparty/hcsr_newest/src/Renderer.Scene/SceneViewportSystem.cs#L222)

Layout clamps against the unzoomed viewport first. For content 1000, viewport 500 and zoom 2, offset 700 is valid up to 750 but can be reduced to 500. The later camera clamp cannot recover it. Transforms also run before that final clamp.

**Recommendation** — Compute the effective viewport and clamp once before propagating fixed and sticky transforms. Check zoom changes at both ends of the range.

<a id="hcsr-228"></a>

### HCSR-228 — Prior scrollbars can sustain unnecessary overflow

**Medium** · SceneViewportSystem.cs · [156–172](thirdparty/hcsr_newest/src/Renderer.Scene/SceneViewportSystem.cs#L156) · [183–193](thirdparty/hcsr_newest/src/Renderer.Scene/SceneViewportSystem.cs#L183)

A 100×100 viewport previously reserving two 15px bars starts at 85×85. Fixed 95×95 content then keeps both bars even though a fresh 100×100 layout can fit it. This depends on the reported content bounds.

**Recommendation** — Probe the unreserved size when both bars may be self-sustaining. Preserve the fast path for unambiguous overflow and compare cold and warm layouts.

<a id="hcsr-229"></a>

### HCSR-229 — Partial and full sticky updates use different zoom bases

**Medium** · SceneViewportSystem.cs · [275–279](thirdparty/hcsr_newest/src/Renderer.Scene/SceneViewportSystem.cs#L275) · [315–337](thirdparty/hcsr_newest/src/Renderer.Scene/SceneViewportSystem.cs#L315)

Full propagation accounts for zoom in the root constraint. Subtree propagation starts with raw layout dimensions. A bottom-sticky footer at zoom 2 can move when only its subtree is refreshed.

**Recommendation** — Share root constraint construction. Compare final matrices after equivalent partial and full updates at fractional zoom.

<a id="hcsr-230"></a>

### HCSR-230 — Scrollbar gutters count as usable space in several consumers

**Medium** · SceneViewportSystem.cs · [403–405](thirdparty/hcsr_newest/src/Renderer.Scene/SceneViewportSystem.cs#L403) · [704–717](thirdparty/hcsr_newest/src/Renderer.Scene/SceneViewportSystem.cs#L704) · SceneScrollSnapSystem.cs · [15–16](thirdparty/hcsr_newest/src/Renderer.Scene/SceneScrollSnapSystem.cs#L15) · SceneScrollAnchoring.cs · [21–22](thirdparty/hcsr_newest/src/Renderer.Scene/SceneScrollAnchoring.cs#L21)

Nested sticky constraints, reveal, snap and anchoring start from the padding box. A reserved end track can obscure an end-aligned item. A start gutter also shifts the usable origin.

**Recommendation** — Share a local scrollport computed from the reserved start and actual viewport extent. Apply scroll padding separately where required.

<a id="hcsr-231"></a>

### HCSR-231 — Fixed overlays bypass anchor placement

**Medium** · ScenePositioningSystem.cs · [261–269](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePositioningSystem.cs#L261) · [286–288](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePositioningSystem.cs#L286)

A viewport-fixed tooltip returns after resolving ordinary insets and never enters ApplyAnchorPositioning. Moving its named trigger can leave the tooltip at its static position.

**Recommendation** — Resolve anchor coordinates for fixed boxes in viewport space before returning. Test a scrolled trigger with fixed and absolute overlays.

<a id="hcsr-232"></a>

### HCSR-232 — One global anchor entry loses eligible alternatives

**Medium** · ScenePositioningSystem.cs · [306–315](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePositioningSystem.cs#L306) · [318–329](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePositioningSystem.cs#L318)

Each later displayed name replaces the prior candidate. A consumer declaring the same name can resolve itself, and an unrelated duplicate can displace an eligible earlier trigger.

**Recommendation** — Retain ordered candidates and check scope, generated boxes, self-reference and dependency eligibility per consumer.

<a id="hcsr-233"></a>

### HCSR-233 — Anchor end edges subtract the opposite margins

**Medium** · ScenePositioningSystem.cs · [329–354](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePositioningSystem.cs#L329)

Right subtracts marginLeft and bottom subtracts marginTop. With left margin 0 and right margin 12 the anchored end misses the intended gap. Dimensions are also subtracted in local units from world positions under scale.

**Recommendation** — Use the resolved end margins and measure the anchor and overlay in one containing coordinate system.

<a id="hcsr-234"></a>

### HCSR-234 — Anchor fallback arguments are discarded

**Medium** · ScenePositioningSystem.cs · [357–369](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePositioningSystem.cs#L357)

Only the first comma group reaches the resolver. A missing trigger in anchor(--missing bottom, 12px) has no opportunity here to supply 12px.

**Recommendation** — Resolve the fallback through the normal length evaluator on lookup failure and test missing and removed anchors.

<a id="hcsr-235"></a>

### HCSR-235 — Snapping can reverse the remaining wheel delta

**Medium** · SceneViewportSystem.cs · [587–616](thirdparty/hcsr_newest/src/Renderer.Scene/SceneViewportSystem.cs#L587) · SceneScrollSnapSystem.cs · [42–69](thirdparty/hcsr_newest/src/Renderer.Scene/SceneScrollSnapSystem.cs#L42)

A request of +60 snapping a child from 0 to 100 leaves −40 for a parent already scrolled down. The extra snap movement becomes input in the opposite direction.

**Recommendation** — Compute boundary consumption from the unsnapped request per axis, then apply snap to the local destination. Never create opposite-sign residual input.

<a id="hcsr-236"></a>

### HCSR-236 — Small wheel increments can never escape a mandatory snap point

**Medium** · SceneScrollSnapSystem.cs · [52–69](thirdparty/hcsr_newest/src/Renderer.Scene/SceneScrollSnapSystem.cs#L52) · SceneViewportSystem.cs · [554–561](thirdparty/hcsr_newest/src/Renderer.Scene/SceneViewportSystem.cs#L554) · [589–600](thirdparty/hcsr_newest/src/Renderer.Scene/SceneViewportSystem.cs#L589)

With points 0 and 300, each +60 request rounds back to 0. No motion accumulates and the parent can take every step. See [CSS Scroll Snap selection](https://www.w3.org/TR/css-scroll-snap-1/#choosing).

**Recommendation** — Track unsnapped gesture intent or select the next directional point after an escape threshold. Preserve stop-always behavior.

<a id="hcsr-237"></a>

### HCSR-237 — Overscroll containment cancels both axes

**Medium** · SceneViewportSystem.cs · [558–562](thirdparty/hcsr_newest/src/Renderer.Scene/SceneViewportSystem.cs#L558) · [599–604](thirdparty/hcsr_newest/src/Renderer.Scene/SceneViewportSystem.cs#L599) · [741–743](thirdparty/hcsr_newest/src/Renderer.Scene/SceneViewportSystem.cs#L741)

Horizontal containment converts a diagonal residual into zero on both axes even if vertical chaining is allowed.

**Recommendation** — Filter the residual independently per axis on both smooth and immediate paths.

<a id="hcsr-238"></a>

### HCSR-238 — Smooth reveal can overshoot nested targets

**Medium** · SceneViewportSystem.cs · [669–698](thirdparty/hcsr_newest/src/Renderer.Scene/SceneViewportSystem.cs#L669) · [704–726](thirdparty/hcsr_newest/src/Renderer.Scene/SceneViewportSystem.cs#L704)

Animated inner movement is scheduled without changing current transforms. Outer reveal still measures the old target position. An inner panel that will reveal its own item can therefore also move the page unnecessarily.

**Recommendation** — Plan inner to outer using predicted final offsets and absolute destinations. Compare completed smooth movement with immediate reveal and repeat midway.

<a id="hcsr-239"></a>

### HCSR-239 — Immediate reveal bypasses scroll notifications and snap resolution

**Medium** · SceneViewportSystem.cs · [593–598](thirdparty/hcsr_newest/src/Renderer.Scene/SceneViewportSystem.cs#L593) · [669–701](thirdparty/hcsr_newest/src/Renderer.Scene/SceneViewportSystem.cs#L669) · SceneScrollSnapSystem.cs · [42–54](thirdparty/hcsr_newest/src/Renderer.Scene/SceneScrollSnapSystem.cs#L42)

Direct ScrollBy changes geometry without the scroll dispatch used by wheel movement. Neither reveal branch selects the target’s snap position. A section indicator driven by scroll events can stay stale.

**Recommendation** — Use a common offset commit path and resolve target-specific snap alignment before starting motion. Check event counts for unchanged and changed offsets.

<a id="hcsr-240"></a>

### HCSR-240 — Nearest reveal overscrolls large targets

**Medium** · SceneScrollMetrics.cs · [40–46](thirdparty/hcsr_newest/src/Renderer.Scene/SceneScrollMetrics.cs#L40)

For a viewport spanning 0–100 and an item spanning 150–350 the end test returns 250 instead of 150. It skips the first half of the item. See [CSSOM View alignment](https://drafts.csswg.org/cssom-view/#determine-the-scroll-into-view-position).

**Recommendation** — Compare item and viewport sizes when selecting the edge. Cover items above, below and spanning both edges.

<a id="hcsr-241"></a>

### HCSR-241 — Focused scroll containers are skipped by keyboard paging

**Medium** · SceneInputSystem.cs · [626–651](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L626)

The search begins at focused.Parent. Focus a scrollable panel itself and press PageDown. Its parent or the root receives the movement.

**Recommendation** — Start at the focused box after handling control-specific keys and apply the same root normalization as wheel input.

<a id="hcsr-242"></a>

### HCSR-242 — Keyboard and scrollbar movement can miss visibility refresh

**Medium** · SceneInputSystem.cs · [647–651](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L647) · SceneScrollbarSystem.cs · [96–103](thirdparty/hcsr_newest/src/Renderer.Scene/SceneScrollbarSystem.cs#L96) · [128–133](thirdparty/hcsr_newest/src/Renderer.Scene/SceneScrollbarSystem.cs#L128) · SceneViewportSystem.cs · [608–660](thirdparty/hcsr_newest/src/Renderer.Scene/SceneViewportSystem.cs#L608)

These paths update transforms and notify listeners without the explicit scroll geometry mark used by wheel input. If no other invalidation forces refresh, newly exposed auto content can remain a placeholder. This is a host integration risk.

**Recommendation** — Route all input through one same-frame offset commit. Compare visibility decisions after a single key, thumb drag and wheel step with no later input.

<a id="hcsr-243"></a>

### HCSR-243 — Hit testing ignores shaped clipping

**Medium** · SceneInputSystem.cs · [66–75](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L66) · [150–174](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L150)

A circular clip-path on a rectangular button leaves the square corner eligible for hits. Ancestor rectangle tests also admit rounded overflow corners. This extends the paint concerns in HCSR-082 through HCSR-084.

**Recommendation** — Reuse the applicable paint clip geometry for hit testing after broad rejection. Test a clickable object behind the cutout.

<a id="hcsr-244"></a>

### HCSR-244 — A visible descendant cannot override hidden ancestry for input

**Medium** · SceneInputSystem.cs · [134–147](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L134)

The ancestor walk rejects any hidden visibility. A child explicitly restoring visibility inside a hidden wrapper can lose hover and click.

**Recommendation** — Use the child’s resolved visibility and independently reject nonparticipating, skipped and inert subtrees. Compare paint and hit eligibility.

<a id="hcsr-245"></a>

### HCSR-245 — Flex paint order ignores the order property

**Medium** · SceneProjectedGeometry.cs · [24–39](thirdparty/hcsr_newest/src/Renderer.Scene/SceneProjectedGeometry.cs#L24) · [50–77](thirdparty/hcsr_newest/src/Renderer.Scene/SceneProjectedGeometry.cs#L50) · SceneInputSystem.cs · [62–66](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L62)

Equal stacking keys retain document order. With overlapping flex items and the second assigned order −1, both painting and reverse hit traversal can pick the wrong upper item. See [flex item painting](https://www.w3.org/TR/css-flexbox-1/#painting).

**Recommendation** — Use order-modified traversal for participating items in ordinary and promoted phases. Test opacity contexts and grid overlaps too.

<a id="hcsr-246"></a>

### HCSR-246 — Tab traversal includes hidden and negative-tabindex elements

**Medium** · SceneInputSystem.cs · [729–745](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L729)

The candidate filter accepts any tabindex and enabled controls without checking displayed ancestry or inert state. Hidden controls can swallow keyboard input and positive tabindex values remain in tree order.

**Recommendation** — Separate sequential eligibility from programmatic focus. Filter inactive subtrees and use stable positive-index ordering before ordinary stops.

<a id="hcsr-247"></a>

### HCSR-247 — Scrollbar gestures can lose ownership and retain touch records

**Medium** · SceneScrollbarSystem.cs · [74–88](thirdparty/hcsr_newest/src/Renderer.Scene/SceneScrollbarSystem.cs#L74) · SceneInputSystem.cs · [343–344](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L343) · [378–379](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L378) · [393–394](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L393)

Begin clears the existing interaction before establishing a hit. A second pointer missing the track can end the first drag. Successful scrollbar end also returns before normal touch cleanup.

**Recommendation** — Check ownership and hit before replacing a drag. Use common pointer cleanup on release and cancellation. Test distinct touch IDs across repeated drags.

<a id="hcsr-248"></a>

### HCSR-248 — Intrinsic memory marks unsampled dimensions as valid

**Medium** · SceneContainment.cs · [69–74](thirdparty/hcsr_newest/src/Renderer.Scene/SceneContainment.cs#L69) · [90–98](thirdparty/hcsr_newest/src/Renderer.Scene/SceneContainment.cs#L90)

A contained width skips sampling but the shared remembered flag can still become true. If width memory is requested, a later placeholder may use an uninitialized zero instead of its fallback.

**Recommendation** — Track validity separately for each sampled dimension. Test switching containment axes while alternating between active and skipped content.

<a id="hcsr-249"></a>

### HCSR-249 — Singular scrollers retain stale snap points

**Medium** · SceneScrollSnapSystem.cs · [13–19](thirdparty/hcsr_newest/src/Renderer.Scene/SceneScrollSnapSystem.cs#L13) · [36–39](thirdparty/hcsr_newest/src/Renderer.Scene/SceneScrollSnapSystem.cs#L36)

If the world transform becomes singular, the loop continues before replacing the old list. A panel scaled to zero while its children change can still snap to removed items.

**Recommendation** — Invalidate the old points on inversion failure and rebuild when projection becomes usable again.

<a id="hcsr-250"></a>

### HCSR-250 — Viewport and anchoring paths repeat full transform propagation

**Performance** · SceneViewportSystem.cs · [202–203](thirdparty/hcsr_newest/src/Renderer.Scene/SceneViewportSystem.cs#L202) · [211](thirdparty/hcsr_newest/src/Renderer.Scene/SceneViewportSystem.cs#L211) · [222–226](thirdparty/hcsr_newest/src/Renderer.Scene/SceneViewportSystem.cs#L222) · SceneScrollAnchoring.cs · [57–58](thirdparty/hcsr_newest/src/Renderer.Scene/SceneScrollAnchoring.cs#L57)

Each explicit transform update is immediately followed by a camera update that invokes it again. Visibility retries and anchor correction multiply the duplicate traversals.

**Recommendation** — Let one caller own propagation after clamping. Count Propagate visits and compare world matrices, dirty sets and packets before removing the redundant calls.

<a id="hcsr-251"></a>

### HCSR-251 — Smooth wheel fallback materializes the same tree twice

**Performance** · SceneViewportSystem.cs · [554–575](thirdparty/hcsr_newest/src/Renderer.Scene/SceneViewportSystem.cs#L554) · [754–764](thirdparty/hcsr_newest/src/Renderer.Scene/SceneViewportSystem.cs#L754)

When no nested candidate accepts the input, the first loop has already checked containment for each rejected candidate. The second loop repeats the checks and builds another full array even for root-only scrolling.

**Recommendation** — Eliminate the redundant pass and reuse the hit ancestry. Track allocations per wheel event on a large page.

<a id="hcsr-252"></a>

### HCSR-252 — Scroll animation ticks scan inactive objects

**Performance** · SceneViewportSystem.cs · [541–545](thirdparty/hcsr_newest/src/Renderer.Scene/SceneViewportSystem.cs#L541) · [628–658](thirdparty/hcsr_newest/src/Renderer.Scene/SceneViewportSystem.cs#L628) · [310–311](thirdparty/hcsr_newest/src/Renderer.Scene/SceneViewportSystem.cs#L310)

Advance walks the entire scene to find moving nested scrollers and may walk it again to find a known active ID. Retargeting also searches by ID despite the existing dictionary.

**Recommendation** — Use ObjectsById and maintain an active list on animation start, cancellation, completion and removal. Preserve deterministic event order and conditional refresh on otherwise idle ticks.

<a id="hcsr-253"></a>

### HCSR-253 — Positioning partial updates still rebuild global dependencies

**Performance** · ScenePositioningSystem.cs · [51–68](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePositioningSystem.cs#L51) · [93–95](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePositioningSystem.cs#L93) · [106–155](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePositioningSystem.cs#L106) · [306–315](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePositioningSystem.cs#L306)

Even a single affected tooltip triggers a global anchor map, containing block assignment and candidate filtering. Dependency expansion repeats scans, and full placement performs transform propagation for each nesting level.

**Recommendation** — Index anchor consumers and containing-block changes with explicit invalidation. Compare visited nodes on one moving tooltip and deeply nested absolute panels against full recomputation.

<a id="hcsr-254"></a>

### HCSR-254 — Snap and anchor selection revisit nested subtrees

**Performance** · SceneScrollAnchoring.cs · [13–34](thirdparty/hcsr_newest/src/Renderer.Scene/SceneScrollAnchoring.cs#L13) · SceneScrollSnapSystem.cs · [9–25](thirdparty/hcsr_newest/src/Renderer.Scene/SceneScrollSnapSystem.cs#L9) · SceneScrollMetrics.cs · [49–53](thirdparty/hcsr_newest/src/Renderer.Scene/SceneScrollMetrics.cs#L49)

Each eligible scroller traverses its descendants, then candidate checks walk ancestors to reject items owned by inner scrollers. Deep nested lists repeat the same work.

**Recommendation** — Carry nearest ownership and exclusion state during one traversal or stop at nested owners after evaluating their own box. Preserve tie ordering and compare chosen IDs.

<a id="hcsr-255"></a>

### HCSR-255 — Bounds helpers allocate arrays for four corners

**Performance** · SceneViewportSystem.cs · [516–529](thirdparty/hcsr_newest/src/Renderer.Scene/SceneViewportSystem.cs#L516) · ScenePositioningSystem.cs · [381–397](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePositioningSystem.cs#L381) · SceneScrollMetrics.cs · [56–62](thirdparty/hcsr_newest/src/Renderer.Scene/SceneScrollMetrics.cs#L56)

Sticky and anchor bounds allocate corner arrays and reduce them repeatedly. The scroll metrics helper already transforms four points directly.

**Recommendation** — Share the allocation-free affine helper after checking degenerate and nonfinite cases. Keep perspective projection separate.

<a id="hcsr-256"></a>

### HCSR-256 — Pointer misses perform ancestry checks before geometry rejection

**Performance** · SceneInputSystem.cs · [62–75](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L62) · [96–147](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L96)

Every eligible box encountered in reverse paint order can walk its ancestry twice before finding the point is outside. A pointer over empty space in a deep document pays this cost for many nodes.

**Recommendation** — Use a cheap cached bounds rejection before ancestry walks, then combine the ancestry checks. Measure cold cache allocation separately from stationary pointer movement.

---

<a id="part-15"></a>

[Finding index](#finding-index) · [Coverage](HCSR_REVIEW_PROGRESS.md)

## Part 15 — Motion, diagnostic geometry and document compilation

**First checks** — Start with the label forwarding cycle and the two unchecked parsing failures. For rendering, compare inherited color animation against a fresh style resolution on a child with a motion path. For performance, count selector visits, regenerated pseudos and registration parses before changing caches. These are static findings. No builds, runtime tests or timings were performed.

**Scope** — Three complete helpers and SceneDocumentCompiler.cs lines 1–3,700. References outside this range are targeted cross-checks. The detached fragment area helper preserves the semantic box during evaluation. I found no independent defect there. Keep off-tree fragment staging, the separation of unresolved cascade inputs from computed state, and binary search over cached path geometry.

<a id="hcsr-257"></a>

### HCSR-257 — Label activation can recurse until stack exhaustion

**Critical** · SceneDocumentCompiler.cs · [556–563](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L556) · SceneHtmlElementBehaviorSystem.cs · [24–39](thirdparty/hcsr_newest/src/Renderer.Scene/SceneHtmlElementBehaviorSystem.cs#L24)

The explicit target lookup accepts any element. A block label with id and for both set to x resolves to itself. Activation dispatches another click whose default action calls Activate on the same label. Two labels can also point at each other. A missing explicit target incorrectly falls through to a nested control. See [HTML labels](https://html.spec.whatwg.org/multipage/forms.html#the-label-element).

**Recommendation** — Restrict explicit targets to labelable elements, use implicit lookup only without for, and guard against forwarding cycles. First assert target IDs without dispatching a recursive click.

<a id="hcsr-258"></a>

### HCSR-258 — Repeated property descriptors can abort compilation

**High** · SceneDocumentCompiler.cs · [75–79](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L75) · [1117–1119](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L1117) · [2676–2685](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L2676) · [2895–2897](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L2895)

The declaration enumerator yields repeated names and registration passes them directly to ToDictionary. Two initial-value descriptors in one @property block throw ArgumentException. The compiler catches only HtmlSyntaxException. The counter-style parser already handles duplicates at 2600–2602.

**Recommendation** — Fold valid descriptors in order and issue diagnostics for invalid registrations. Test a duplicate followed by an unrelated visible rule.

<a id="hcsr-259"></a>

### HCSR-259 — Large nth coefficients can throw or misclassify siblings

**High** · SceneDocumentCompiler.cs · [3194–3206](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L3194) · SceneSelectorValidation.cs · [82–89](thirdparty/hcsr_newest/src/Renderer.Scene/SceneSelectorValidation.cs#L82)

Validation accepts arbitrary digit counts. Matching :nth-of-type(2147483648n+1) calls int.Parse on the coefficient. For 50000n-49999 at index 1 the product in the sign test is 2,500,000,000. It wraps negative in unchecked arithmetic and rejects a matching element. The matcher also strips only spaces while validation accepts tabs.

**Recommendation** — Parse the formula once with bounded conversion. Compare direction directly and use widened differences and remainder. Check 50000n-49999 at index 1 and a large negative offset. Include tabs and line breaks.

<a id="hcsr-260"></a>

### HCSR-260 — Custom properties differing only in case collapse in the cascade

**High** · SceneDocumentCompiler.cs · [1307–1323](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L1307) · [1343–1351](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L1343) · [1961–1968](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L1961) · [1989–1990](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L1989)

CssPropertyKey preserves custom spelling but the winner dictionaries use OrdinalIgnoreCase. Defining --Ink as red and --ink as blue loses one entry before var() substitution. The pseudo cascade does the same. See [CSS custom property names](https://www.w3.org/TR/css-variables-1/#defining-variables).

**Recommendation** — Canonicalize ordinary property names at parse time and use ordinal keys throughout cascade, rollback and animation. Verify both names on one element, an inheriting child and a pseudo.

<a id="hcsr-261"></a>

### HCSR-261 — Animated inheritance can erase unrelated descendant styles

**High** · SceneDocumentCompiler.cs · [1679–1707](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L1679) · [3373–3377](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L3373) · [3462–3469](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L3462) · [3543–3551](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L3543) · [3625–3647](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L3625)

The propagation path sends only inherited changes to ApplyDeclarations. That method also recomputes containing blocks, stacking, scroll margins and motion from its input. Passing only color to a child with offset-path explicitly resets motion.Path to none even though its computed map still contains the path.

**Recommendation** — Project the child’s complete updated map or provide an inherited-only updater with explicit dependencies. Animate parent color over a moving child and compare every frame to full resolution.

<a id="hcsr-262"></a>

### HCSR-262 — Paint-only recascade can clear scroll snap geometry

**High** · SceneDocumentCompiler.cs · [2480–2483](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L2480) · [3435–3469](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L3435) · [3533–3541](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L3533) · SceneMutationSystem.cs · [920](thirdparty/hcsr_newest/src/Renderer.Scene/SceneMutationSystem.cs#L920) · SceneScrollSnapSystem.cs · [13–39](thirdparty/hcsr_newest/src/Renderer.Scene/SceneScrollSnapSystem.cs#L13)

Reset replaces the component owning snap points. Style application restores policy and alignment but never restores points. A full recascade classified as paint-only can bypass both layout and the ScrollGeometry update. The next wheel event then has no points to choose from.

**Recommendation** — Keep derived points separate from resettable CSS state. Preserve them on unchanged geometry and rebuild on relevant changes. Test a color-only recascade followed immediately by wheel input.

<a id="hcsr-263"></a>

### HCSR-263 — Conditional registration bypasses the stylesheet parser

**High** · SceneDocumentCompiler.cs · [1110–1119](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L1110) · [2547–2559](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L2547) · [2676–2691](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L2676)

A separate regex searches raw CSS. An @property inside a comment or a false media query can still provide an initial value and disable inheritance. Missing syntax or inherits silently receives defaults, while universal syntax without an initial value is discarded. See [registration requirements](https://www.w3.org/TR/css-properties-values-api-1/#at-property-rule).

**Recommendation** — Collect registrations during the active rule walk and validate them once. Test a commented registration and a viewport crossing with var() fallback colors.

<a id="hcsr-264"></a>

### HCSR-264 — Generated content is evaluated before variable substitution

**High** · SceneDocumentCompiler.cs · [1723–1727](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L1723) · [1892–1899](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L1892) · [1982–2003](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L1982) · [2245–2289](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L2245)

ResolvePseudoValues returns cascaded tokens. For a before pseudo whose content is var(--badge), the text evaluator handles attr and counters but has no var branch. The later computed subtree pass receives an already constructed empty text node. The same ordering affects image runs and conditional display.

**Recommendation** — Resolve pseudo declarations against the originating style before testing display, running counters or materializing text and images. Compare a literal badge with an inherited variable and a fallback.

<a id="hcsr-265"></a>

### HCSR-265 — First-letter extraction can remove the wrong text

**High** · SceneDocumentCompiler.cs · [1892–1908](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L1892) · [2113–2137](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L2113)

The search excludes text pseudos but accepts any authored descendant with a letter, including hidden descendants. A visible before prefix is ignored. A parent block and nested block can each consume a successive letter from the same source. See [first-letter selection](https://www.w3.org/TR/css-pseudo-4/#first-letter-pseudo).

**Recommendation** — Resolve a single eligible first-line range in formatting order, including in-flow generated text. Apply nested styles to that range. Test hidden spans, nested paragraphs and generated prefixes.

<a id="hcsr-266"></a>

### HCSR-266 — Type changes leave live controls in their original mode

**High** · SceneDocumentCompiler.cs · [719–777](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L719) · [863–917](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L863) · SceneMutationSystem.cs · [394–448](thirdparty/hcsr_newest/src/Renderer.Scene/SceneMutationSystem.cs#L394)

Changing an input from text to password updates attributes and can rematch CSS but does not rebuild the control kind. A freshly compiled password field and the mutated field can therefore use different text presentation. Range and checkbox switches also retain incompatible editing state.

**Recommendation** — Centralize control mode transitions, migrate applicable value and selection state, and invalidate layout and paint together. Compare mutated and freshly loaded controls for masking, focus and intrinsic size.

<a id="hcsr-267"></a>

### HCSR-267 — Single and multiple selects initialize differently from incremental insertion

**High** · SceneDocumentCompiler.cs · [424–456](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L424)

Only the preserveSelection path collapses competing selected options to one. Initial single selects can keep several and display the first. Initial multiple selects with no selected option force index zero. A disabled first item is eligible on initial load. See [HTML select state](https://html.spec.whatwg.org/multipage/form-elements.html#the-select-element).

**Recommendation** — Share the selectedness algorithm across construction and mutation. Account for display size, multiple and disabled groups. Compare visible labels, checked styles and submitted values.

<a id="hcsr-268"></a>

### HCSR-268 — Generated text can enter editable values and selection offsets

**High** · SceneDocumentCompiler.cs · [171–207](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L171) · [460–487](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L460) · [2030–2034](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L2030) · [2127–2129](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L2127)

Editable snapshots and rebuilds enumerate every TextComponent. After initial styling this includes generated before text and first-letter copies. SourceText still contains the extracted prefix. Inserting a child into an editable heading can duplicate the first letter in its stored value or move the caret.

**Recommendation** — Use a shared authored text iterator that excludes generated subtrees. Exercise insertion and removal with a decorative prefix, a first letter and a selection spanning two nodes.

<a id="hcsr-269"></a>

### HCSR-269 — Container thresholds use a fixed root font size

**High** · SceneDocumentCompiler.cs · [2841–2843](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L2841) · [2884–2886](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L2884)

Both normalization paths supply 16 and 19.2 as root metrics. With a 20px root, a 30rem width threshold should evaluate at 600px. A 540px container can enter the wide branch using 480px.

**Recommendation** — Use the current root metrics as the computed tree does. Include changes to root font size and line height without resizing.

<a id="hcsr-270"></a>

### HCSR-270 — Logical sizes override stronger physical declarations

**High** · SceneDocumentCompiler.cs · [3223–3261](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L3223) · [4169–4178](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L4169)

Sizing writes physical fields first and then replaces them whenever a logical value exists. In horizontal text an ordinary inline-size of 100px can overwrite an important width of 200px. The same pattern covers min and max. See [logical and physical property mapping](https://www.w3.org/TR/css-logical-1/#conflict-resolution).

**Recommendation** — Compare the cascade priority for each mapped pair as the edge code does. Cover reversed order, layers, importance and vertical writing.

<a id="hcsr-271"></a>

### HCSR-271 — Identity individual transforms can lose stacking isolation

**Medium** · SceneDocumentCompiler.cs · [3348–3353](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L3348) · [3625–3647](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L3625) · SceneProjectedGeometry.cs · [89–104](thirdparty/hcsr_newest/src/Renderer.Scene/SceneProjectedGeometry.cs#L89)

Stacking checks numeric displacement, angle and scale. Explicit scale 1 or rotate 0deg looks like an absent transform. A high z-index child can escape a parent that should isolate it. See [individual transforms](https://www.w3.org/TR/css-transforms-2/#individual-transforms).

**Recommendation** — Determine isolation from the computed non-none values, independently of matrix equality. Compare overlap at the identity frame and either side of it.

<a id="hcsr-272"></a>

### HCSR-272 — Anchor fallback lists are recorded without a placement consumer

**Medium** · SceneDocumentCompiler.cs · [3564–3572](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L3564) · SceneLayoutSystem.cs · [142](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L142) · ScenePositioningSystem.cs · [318–355](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePositioningSystem.cs#L318)

The compiler stores position-try-fallbacks. The other reference to TryFallbacks checks its count for layout eligibility. Placement never evaluates the candidates. A tooltip near the bottom can stay offscreen despite flip-block. This is separate from the inline anchor() fallback in HCSR-234.

**Recommendation** — Try supported alternatives against actual available space during placement, or diagnose unsupported values. Test a flip after viewport shrink.

<a id="hcsr-273"></a>

### HCSR-273 — Motion anchors ignore the configured reference box

**Medium** · SceneDocumentCompiler.cs · [3543–3561](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L3543) · SceneViewportSystem.cs · [378–381](thirdparty/hcsr_newest/src/Renderer.Scene/SceneViewportSystem.cs#L378) · SceneMotionPath.cs · [46–76](thirdparty/hcsr_newest/src/Renderer.Scene/SceneMotionPath.cs#L46)

The compiler saves motion.TransformBox but propagation passes border dimensions. With asymmetric padding and transform-box content-box, a percentage anchor uses the wrong reference origin and extent. ResolveAnchor also ignores all tokens after the second in edge-offset positions. See [motion anchors](https://www.w3.org/TR/motion-1/#offset-anchor-property).

**Recommendation** — Resolve the reference rectangle once and use a shared CSS position resolver including edge offsets. Test right 10px bottom 5px with asymmetric borders.

<a id="hcsr-274"></a>

### HCSR-274 — Root snap state is invisible to conditional styles

**Medium** · SceneDocumentCompiler.cs · [2859–2864](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L2859) · SceneScrollMetrics.cs · [49–55](thirdparty/hcsr_newest/src/Renderer.Scene/SceneScrollMetrics.cs#L49) · SceneScrollSnapSystem.cs · [9–16](thirdparty/hcsr_newest/src/Renderer.Scene/SceneScrollSnapSystem.cs#L9) · [34–39](thirdparty/hcsr_newest/src/Renderer.Scene/SceneScrollSnapSystem.cs#L34)

NearestScroller returns null for a document snap target and the query immediately treats it as unsnapped. The snap producer stores root points on the root style owner. Nested queries also check only the start of an oversized free range.

**Recommendation** — Read root and nested snap state from the same owner used for motion. Track selected targets per axis and test a document section and a taller-than-viewport item.

<a id="hcsr-275"></a>

### HCSR-275 — A motion path can look like sticky displacement

**Medium** · SceneDocumentCompiler.cs · [2865–2871](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L2865) · SceneViewportSystem.cs · [380–389](thirdparty/hcsr_newest/src/Renderer.Scene/SceneViewportSystem.cs#L380)

The stuck query reconstructs the unconstrained matrix without motion. A stationary sticky item displaced down by its path can satisfy stuck top before scrolling.

**Recommendation** — Publish actual sticky displacement from the constraint step and query it directly. Test nonzero motion with zero sticky correction.

<a id="hcsr-276"></a>

### HCSR-276 — A style reset can invalidate the query it is applying

**Medium** · SceneDocumentCompiler.cs · [1043–1045](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L1043) · [1532–1557](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L1532) · [2482–2483](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L2482) · [2799–2805](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L2799) · [2859–2871](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L2859)

The query key is measured before Apply. The input snapshot omits snap points, then reset discards them before matching the rule. A snapped highlight can vanish even though the saved key says true, preventing a retry after layout rebuilds points.

**Recommendation** — Capture a coherent set of query inputs including scroll state, sticky displacement and font metrics before reset. Compare key outcomes with the actual applied matches.

<a id="hcsr-277"></a>

### HCSR-277 — Dynamic hyperlink behavior can disagree with link styling

**Medium** · SceneDocumentCompiler.cs · [491–511](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L491) · [719–777](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L719) · [3168–3169](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L3168) · SceneHtmlElementBehaviorSystem.cs · [53–59](thirdparty/hcsr_newest/src/Renderer.Scene/SceneHtmlElementBehaviorSystem.cs#L53)

Link selectors consult live href while activation uses the initial behavior kind. Adding href can style a link that never navigates. Removing it can leave an activation that enqueues an empty destination. Host action strings are copied only at attachment too.

**Recommendation** — Refresh the affected behavior fields on attribute changes and explicitly check live link eligibility before dispatch.

<a id="hcsr-278"></a>

### HCSR-278 — Option labels leak into submitted values

**Medium** · SceneDocumentCompiler.cs · [417–425](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L417) · [454–456](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L454)

An option with label Short and text Long without a value attribute stores Short as its value. Text comes from current presentation and is only trimmed. Rebuilding after text transformation can change the stored value.

**Recommendation** — Compute option text from authored content using option whitespace rules. Keep the display label separate from the value fallback. Test insertion before and after text transformation.

<a id="hcsr-279"></a>

### HCSR-279 — Required checkbox validity depends on its submission value

**Medium** · SceneDocumentCompiler.cs · [879–885](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L879) · [3087–3090](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L3087) · [3153–3165](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L3153)

An unchecked required checkbox with value yes bypasses the empty-value condition and can match valid. A radio without its own checked flag cannot determine group validity from this function either.

**Recommendation** — Share control-specific validation with submission and invalidate every affected group member when checkedness changes.

<a id="hcsr-280"></a>

### HCSR-280 — Fragment parsing rejects omitted end tags accepted on initial load

**Medium** · SceneDocumentCompiler.cs · [51–57](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L51) · [116–127](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L116) · [245–268](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L245) · [313–323](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L313)

Document compilation completes omitted tags. Fragment validation and insertion use a strict stack. The same two list items written as `<li>A<li>B` can load in a document and fail when replacing list content.

**Recommendation** — Keep off-tree staging and give both prepared and raw fragments context-aware omitted-tag handling. Compare equivalent list, option and row fragments.

<a id="hcsr-281"></a>

### HCSR-281 — Embedded style media conditions are lost on the legacy entry point

**Medium** · SceneDocumentCompiler.cs · [18–30](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L18) · [67–71](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L67) · [82–94](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L82)

The direct HTML overload collects every style body as unconditional author CSS. A print-only style can hide screen content. This finding concerns the legacy collector, not every supplied stylesheet path.

**Recommendation** — Carry each style element’s media condition into compilation and compare direct HTML and prepared-source rendering.

<a id="hcsr-282"></a>

### HCSR-282 — Generated text can change whether an element matches empty

**Medium** · SceneDocumentCompiler.cs · [1892–1899](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L1892) · [1918–1926](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L1918) · [2030–2034](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L2030) · [3069–3070](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L3069)

An empty element can gain a text-bearing before pseudo before the after selector is evaluated. The empty test considers that generated text. With matching :empty rules for both pseudos, creating the first can suppress the second.

**Recommendation** — Base structural matching on authored children and source text. Compare both pseudos on first application and recascade.

<a id="hcsr-283"></a>

### HCSR-283 — Viewport dependency detection misses valid unit spellings

**Medium** · SceneDocumentCompiler.cs · [1471–1483](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L1471) · [1519–1521](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L1519)

The dependency regex omits exponent notation. With font-size 1e1vw as the only viewport dependency, the matcher cannot start at the 1 after e and the resize path can return without recomputing text.

**Recommendation** — Derive unit dependencies from parsed values and store them on the compiled source and inline inputs. Compare resize with fresh compile for 10vw and 1e1vw.

<a id="hcsr-284"></a>

### HCSR-284 — Nested selector expansion can grow geometrically

**Medium** · SceneDocumentCompiler.cs · [2609–2623](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L2609) · [2649–2674](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L2649)

Each nesting level serializes the full parent list into a new :is expression for each child and every ampersand. Repeated two-way alternatives can double the text each level before selector compilation.

**Recommendation** — Represent the shared parent selector structurally. Track expanded size and compilation time by nesting depth and preserve parent specificity.

<a id="hcsr-285"></a>

### HCSR-285 — Geometry snapshots lose the location of point-sized boxes

**Medium** · SceneGeometrySnapshot.cs · [104–113](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGeometrySnapshot.cs#L104) · [135–149](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGeometrySnapshot.cs#L135)

The early return replaces a valid zero-by-zero box at a nonzero translated position with the origin. A parity test can miss a moved point anchor even though the method preserves one-dimensional boxes.

**Recommendation** — Distinguish absent layout from a positioned degenerate box and project the latter’s origin. Restrict changes to diagnostic capture.

<a id="hcsr-286"></a>

### HCSR-286 — Sibling path construction is quadratic in geometry captures

**Performance** · SceneGeometrySnapshot.cs · [54–61](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGeometrySnapshot.cs#L54) · [121–132](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGeometrySnapshot.cs#L121)

Each path recomputes sibling ordinal by rescanning the prefix at every ancestor. A flat list of 5000 same-tag entries visits 12,497,500 preceding siblings for that level alone. This is diagnostic work, not a measured frame cost.

**Recommendation** — Build tag ordinals once per parent and reuse path prefixes in one traversal. Keep capture outside renderer timing.

<a id="hcsr-287"></a>

### HCSR-287 — Bulk replacement repeatedly shifts the child list

**Performance** · SceneDocumentCompiler.cs · [125–142](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L125) · [345–383](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L345) · SceneModel.cs · [197–218](thirdparty/hcsr_newest/src/Renderer.Scene/SceneModel.cs#L197)

Removing children from the front shifts the remaining list. Moving staged nodes in order removes each from the staging list too. A wide replacement therefore performs repeated tail copies on both sides. Initial document normalization uses similar reparenting.

**Recommendation** — Provide a bulk child splice that validates first, preserves order and parent references, and invalidates affected topology once. Compare 1k and 10k siblings.

<a id="hcsr-288"></a>

### HCSR-288 — Select initialization repeatedly searches the selected list

**Performance** · SceneDocumentCompiler.cs · [411–453](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L411)

A multiple select with n selected options calls List.Contains for each option. The checks alone grow quadratically.

**Recommendation** — Keep ordered selected indices for the control and use a bitmap or ordered cursor when publishing option flags.

<a id="hcsr-289"></a>

### HCSR-289 — Form ownership walks ancestors of ordinary elements

**Performance** · SceneDocumentCompiler.cs · [305–308](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L305) · [507–511](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L507) · [535–555](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L535) · [577–590](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L577)

Every element gets a behavior component, including ordinary divs. Finalization resolves the nearest form for all of them. A deeply nested document without controls still repeats ancestor walks.

**Recommendation** — Carry the nearest form in traversal state or restrict lookup to behavior consumers. Preserve explicit form references and radio ownership changes.

<a id="hcsr-290"></a>

### HCSR-290 — Initial layout state allocates dozens of components per text node

**Performance** · SceneDocumentCompiler.cs · [283–289](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L283) · [620–669](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L620) · [2030–2034](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L2030)

Short text runs and generated labels receive grid, flex, query, snap, animation and paint state regardless of use. This is a construction and retention candidate. Actual retained cost depends on each component’s backing storage.

**Recommendation** — Measure allocations by component type in text-heavy pages. Move rarely written state to shared immutable defaults or lazy storage only where Get and mutation semantics stay equivalent.

<a id="hcsr-291"></a>

### HCSR-291 — Style metrics force an extra traversal even without detailed profiling

**Performance** · SceneDocumentCompiler.cs · [1048–1064](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L1048)

Count enumerates cascadeNodes to populate the subject metric. The immediately following projection enumerates the same tree and repeats the element test.

**Recommendation** — Increment the metric during the projection loop. Separate traversal and reset time from rule compilation in the profile.

<a id="hcsr-292"></a>

### HCSR-292 — Candidate gathering allocates and sorts before every cascade cache hit

**Performance** · SceneDocumentCompiler.cs · [1253–1305](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L1253) · [1375–1387](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L1375) · [1404–1415](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L1404) · SceneModel.cs · [450–455](thirdparty/hcsr_newest/src/Renderer.Scene/SceneModel.cs#L450)

Each subject splits classes, constructs prefixed keys, deduplicates, orders all candidates and materializes matched rules before consulting combinations. Repeated rows still pay this preparation on hits.

**Recommendation** — Reuse compiled bucket identities and merge already ordered buckets where cheaper. Probe with reusable scratch storage and copy only on insertion. Preserve exact rule identity and source order.

<a id="hcsr-293"></a>

### HCSR-293 — Animation resolution reparses property registrations per tick

**Performance** · SceneDocumentCompiler.cs · [1117–1119](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L1117) · [1156](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L1156) · [1636–1644](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L1636) · [1667–1670](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L1667)

Any animated custom property can trigger a regex pass over every stylesheet followed by regrouping registrations already owned by the active cascade cache.

**Recommendation** — Use the validated registration collection for the current source and condition generation. Measure parse counts while animating one variable for 120 frames.

<a id="hcsr-294"></a>

### HCSR-294 — Resize scans and recompiles media conditions before checking reuse

**Performance** · SceneDocumentCompiler.cs · [1471–1516](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L1471) · [2694–2700](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L2694)

Building the viewport key rescans stylesheet blocks and inline styles. CollectMedia calls MatchesMediaQuery without the cached programs, causing fresh compilation even when outcomes are unchanged.

**Recommendation** — Record viewport dependency metadata and media programs during parsing. Reevaluate current predicates on resize and account for newly activated nested conditions.

<a id="hcsr-295"></a>

### HCSR-295 — Container query checks test every rule against every element

**Performance** · SceneDocumentCompiler.cs · [1532–1556](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L1532) · [2799–2805](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L2799)

A single conditional rule triggers capture of every element. Every check walks every element against the full conditional list even when the subject index could exclude most pairs. The first empty match list also differs from a null key.

**Recommendation** — Index conditional rules by eligible subjects and restrict capture to required inputs. Preserve changes in eligibility and compare results with the full traversal.

<a id="hcsr-296"></a>

### HCSR-296 — Structural restyles recreate unrelated generated objects

**Performance** · SceneDocumentCompiler.cs · [1078–1087](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L1078) · [1717–1734](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L1717) · [2027–2044](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L2027) · [2383–2397](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L2383)

Even with structural roots supplied, reset removes all pseudos and scans every text prefix. Generation reconstructs them across the document. One row insertion can churn thousands of unchanged marker IDs and their style components.

**Recommendation** — Measure pseudo creation per insertion. Reuse unchanged generated objects keyed by origin and kind, recomputing affected counter, quote and selector scopes. Keep full regeneration as the comparison oracle.

<a id="hcsr-297"></a>

### HCSR-297 — Pseudo rule preparation repeats for each element and kind

**Performance** · SceneDocumentCompiler.cs · [1869–1903](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L1869) · [1920–1925](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L1920) · [1974–1992](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L1974)

The resolver scans for all and rollback then scans for matches. A single pseudo rule using all also triggers rebuilding the resettable property set for every relevant origin.

**Recommendation** — Group compiled rules by kind and subject, with precomputed reset sets and rollback flags. Compare generated values and allocations for marker-heavy lists.

<a id="hcsr-298"></a>

### HCSR-298 — Structural selectors repeatedly rescan sibling prefixes

**Performance** · SceneDocumentCompiler.cs · [2924–2929](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L2924) · [2942–2948](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L2942) · [3171–3206](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L3171)

Each last-of-type query reverses and filters siblings again. Even adjacent-sibling matching first locates the subject from the start. Evaluating these selectors over all rows scales quadratically.

**Recommendation** — Share element indices, type ordinals and neighboring element links per parent topology generation. Reuse them for diagnostic paths where semantics agree.

<a id="hcsr-299"></a>

### HCSR-299 — Simple relational selectors traverse unrelated subtrees

**Performance** · SceneDocumentCompiler.cs · [3111–3132](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L3111)

A failed :has(+ .selected) searches every following sibling and descendant despite the sole adjacent combinator. A direct-child test also descends to grandchildren. Repeated negative matches amplify the cost.

**Recommendation** — Compile traversal limits for simple relations. Keep the general search for chains that can reach further siblings or descendants.

<a id="hcsr-300"></a>

### HCSR-300 — Motion path polylines allocate cubic sampling structures per line

**Performance** · SceneMotionPath.cs · [79–109](thirdparty/hcsr_newest/src/Renderer.Scene/SceneMotionPath.cs#L79) · [111–123](thirdparty/hcsr_newest/src/Renderer.Scene/SceneMotionPath.cs#L111) · [156](thirdparty/hcsr_newest/src/Renderer.Scene/SceneMotionPath.cs#L156) · [176–178](thirdparty/hcsr_newest/src/Renderer.Scene/SceneMotionPath.cs#L176)

Straight lines are promoted to cubic objects with a sample list and array even when distance interpolation is linear. A long polyline pays this once per segment during parsing.

**Recommendation** — Use compact linear segments with direct position and direction sampling. Preserve the existing cached path and binary search. Compare endpoint directions, zero-length segments and parse allocations.

---

<a id="part-16"></a>

[Finding index](#finding-index) · [Coverage](HCSR_REVIEW_PROGRESS.md)

## Part 16 — Computed styles, selectors and CSS values

**First checks** — Compare rotateZ(90deg) with rotate(90deg), then compare overflow hidden auto with its two longhands. Animate an ancestor’s color over a scrolled child. Capture its offset, clip and hit bounds in the same frame. These are source-level predictions. No runtime tests, builds or benchmarks were performed.

**Coverage and prior evidence** — Completed SceneDocumentCompiler.cs lines 3,701–5,883 and 16 helpers. [Shape parsing](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L4484) confirms HCSR-172. The [document property table](thirdparty/hcsr_newest/src/Renderer.Scene/CssPropertyMap.cs#L155) already preserves custom property case. HCSR-260 occurs earlier in winner selection and also affects [incremental inline winners](thirdparty/hcsr_newest/src/Renderer.Scene/SceneIncrementalStyles.cs#L70). Retain numeric IDs, copy-on-write storage and immutable prepared inline syntax. Reuse scoped scratch data without deferring work to another frame.

<a id="hcsr-301"></a>

### HCSR-301 — Standalone rotateZ is discarded

**High** · SceneDocumentCompiler.cs · [5220–5236](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L5220) · [5297–5304](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L5297) · [5378–5381](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L5378) · ExtendedLayoutComponents.cs · [404–408](thirdparty/hcsr_newest/src/Renderer.Scene/ExtendedLayoutComponents.cs#L404)

rotateZ(90deg) produces a 3D operation but never sets the flag selecting that list. The affine parser accepts only rotate. With no other 3D function the composed matrix therefore omits the rotation. Adding an otherwise neutral translateZ(0) changes the result.

**Recommendation** — Treat rotateZ as rotate in both paths. Compare corners, hit locations and stacking with and without the neutral operation.

<a id="hcsr-302"></a>

### HCSR-302 — Two-value overflow can disable both scrolling and clipping

**High** · SceneDeclarationValidation.cs · [262–263](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDeclarationValidation.cs#L262) · [313](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDeclarationValidation.cs#L313) · SceneStyleShorthands.cs · [222–235](thirdparty/hcsr_newest/src/Renderer.Scene/SceneStyleShorthands.cs#L222) · SceneDocumentCompiler.cs · [4641–4671](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L4641)

Validation accepts hidden auto. Expansion leaves the sequence intact and ParseOverflow asks for a single keyword. It defaults to visible, so the panel can display overflowing children and lose its scroll state. The accepted overlay alias also falls through.

**Recommendation** — Expand overflow into both physical longhands at cascade time and normalize overlay to auto. Compare the shorthand with explicit axes on initial load and after mutation.

<a id="hcsr-303"></a>

### HCSR-303 — Inherited animation can remove a live scroller

**High** · SceneDocumentCompiler.cs · [1698–1707](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L1698) · [3338](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L3338) · [4641–4661](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L4641)

HCSR-261 also affects scroll state. Propagating a color-only dictionary into ApplyOverflow assigns visible on both axes and removes the child’s Scroll2DComponent. The panel can lose both its clip and current offset even while its computed overflow remains auto.

**Recommendation** — Pass the complete child map or narrowly update the affected component. Retain the same scroll object and assert stable offset and clipping on every animation sample.

<a id="hcsr-304"></a>

### HCSR-304 — Variable substitution can publish invalid winning declarations

**High** · SceneDeclarationValidation.cs · [33–41](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDeclarationValidation.cs#L33) · SceneDocumentCompiler.cs · [3606–3613](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L3606) · [4760–4782](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L4760) · SceneStyleShorthands.cs · [238–246](thirdparty/hcsr_newest/src/Renderer.Scene/SceneStyleShorthands.cs#L238)

A child inherits hidden visibility, then declares visibility using a variable containing 12px. The value passes early validation. After substitution the resolver only reclassifies tokens, so the visibility switch at 3606–3613 chooses visible. With a missing variable the resolver removes the entry after the inheritance pass, losing the inherited value too.

**Recommendation** — Validate after substitution and resolve invalid computed values using inherited or initial semantics. Compare both cases against an explicit unset and keep lower-priority declarations out of the result.

<a id="hcsr-305"></a>

### HCSR-305 — Overlapping variable cycles can resolve through a fallback

**High** · CssCustomPropertyResolver.cs · [15–45](thirdparty/hcsr_newest/src/Renderer.Scene/CssCustomPropertyResolver.cs#L15) · [63–74](thirdparty/hcsr_newest/src/Renderer.Scene/CssCustomPropertyResolver.cs#L63) · [94–101](thirdparty/hcsr_newest/src/Renderer.Scene/CssCustomPropertyResolver.cs#L94)

Visit marks only the active path suffix at a back edge. Consider declarations in order A, B, C where --A uses var(--B,var(--C)), --B uses var(--A) and --C uses var(--B,green). After B is visited, C’s edge to B is skipped. C can become green although C, B and A share a cycle including the fallback edge.

**Recommendation** — Find strongly connected components over all references, including fallbacks. Test all declaration orders and verify that var(--C,red) consistently gives red.

<a id="hcsr-306"></a>

### HCSR-306 — Registered custom properties bypass typed computation

**High** · SceneDocumentCompiler.cs · [2676–2691](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L2676) · [4992–5010](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L4992) · [5844](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L5844) · CssCustomPropertyResolver.cs · [8–14](thirdparty/hcsr_newest/src/Renderer.Scene/CssCustomPropertyResolver.cs#L8) · [33–45](thirdparty/hcsr_newest/src/Renderer.Scene/CssCustomPropertyResolver.cs#L33)

The registration syntax is stored but resolution only filters inheritance and adds missing defaults. A registered length with initial 8px can retain red and make a consuming width invalid. A registered 2em value can also be interpreted using a descendant’s font. This is separate from registration discovery in HCSR-263.

**Recommendation** — Validate and compute typed values at their defining element before inheritance. Check an invalid length, two font sizes and explicit inherit on a non-inheriting registration.

<a id="hcsr-307"></a>

### HCSR-307 — Registered defaults arrive too late for dependent variables

**High** · SceneDocumentCompiler.cs · [5002–5009](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L5002) · CssCustomPropertyResolver.cs · [31–45](thirdparty/hcsr_newest/src/Renderer.Scene/CssCustomPropertyResolver.cs#L31)

With --space registered at 8px and no local declaration, --pad using var(--space,1px) sees a missing name while the resolver runs. It can become 1px even though a direct var(--space) in padding sees 8px after the final loop.

**Recommendation** — Include registration defaults in dependency resolution, with cycle and invalid-value handling. Compare direct use and a chain of aliases.

<a id="hcsr-308"></a>

### HCSR-308 — Percentage line height is recomputed at each descendant

**High** · SceneDocumentCompiler.cs · [4421–4425](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L4421) · [4568–4577](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L4568) · [4773–4775](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L4773) · [4889–4896](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L4889) · [5145–5160](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L5145)

A 20px parent with 150% line height should pass a 30px length down. The percentage remains in the computed map and a 10px child applies it again as 15px. The same issue can affect percentage terms inside calc.

**Recommendation** — Compute percentage line height at the originating element, preserving unitless multipliers. Compare 150%, 1.5 and 30px with nested sizes and measure baseline distances.

<a id="hcsr-309"></a>

### HCSR-309 — Zero text sizes are clamped to visible metrics

**High** · SceneDocumentCompiler.cs · [4400–4403](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L4400) · [4568–4577](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L4568) · [5098–5102](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L5098) · SceneDeclarationValidation.cs · [264–267](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDeclarationValidation.cs#L264)

Zero is accepted, then TryResolveFontSize rejects it and ApplyText clamps to at least 1px. Line height is independently clamped to at least 0.1 times the font. A zero-size wrapper used to remove inline whitespace can retain gaps and line height.

**Recommendation** — Keep zero in computed and layout metrics. Guard divisions and skip zero-size glyph emission locally. Test adjacent inline blocks and a child restoring its font size.

<a id="hcsr-310"></a>

### HCSR-310 — Physical border keywords are overwritten by generic lengths

**High** · SceneDocumentCompiler.cs · [3267–3275](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L3267) · [5174–5179](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L5174) · [5192–5197](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L5192) · [5699–5723](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L5699) · SceneStyleShorthands.cs · [415–423](thirdparty/hcsr_newest/src/Renderer.Scene/SceneStyleShorthands.cs#L415) · [446–457](thirdparty/hcsr_newest/src/Renderer.Scene/SceneStyleShorthands.cs#L446)

The border shorthand supplies medium when width is omitted. Physical side longhands are then assigned through ParseLength, which cannot interpret thin, medium or thick. Even a previously parsed 3px width can be overwritten by Auto. Logical border widths use the dedicated parser.

**Recommendation** — Use the border-width parser on every physical side and retain the medium initial value before suppressing none or hidden. Compare solid red, medium solid red and 3px solid red in layout and paint.

<a id="hcsr-311"></a>

### HCSR-311 — Selector list splitting breaks quoted commas and escapes

**High** · SceneDocumentCompiler.cs · [2649–2657](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L2649) · [5599–5613](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L5599) · SceneSelectorValidation.cs · [7–11](thirdparty/hcsr_newest/src/Renderer.Scene/SceneSelectorValidation.cs#L7) · SceneCompiledSelector.cs · [51–63](thirdparty/hcsr_newest/src/Renderer.Scene/SceneCompiledSelector.cs#L51) · SceneSelectorSyntax.cs · [61–69](thirdparty/hcsr_newest/src/Renderer.Scene/SceneSelectorSyntax.cs#L61)

The string splitter tracks only parentheses. A selector such as [data-tag="a,b"] is split inside the quoted value. An escaped comma in a class can do the same. In a forgiving list the branch can disappear silently, affecting both matches and specificity.

**Recommendation** — Use a single quote, block and escape-aware selector list scanner for validation, matching, nesting and specificity. Test both direct and functional selectors.

<a id="hcsr-312"></a>

### HCSR-312 — Flex and gap shorthands bypass normal cascade order

**High** · SceneStyleShorthands.cs · [210–235](thirdparty/hcsr_newest/src/Renderer.Scene/SceneStyleShorthands.cs#L210) · SceneDocumentCompiler.cs · [4259–4298](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L4259) · [4359–4375](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L4359)

The declarations remain separate until projection. An earlier row-gap of 4px overrides a later gap of 20px because row-gap is always applied last. Conversely flex-flow can overwrite a later flex-direction, and an earlier flex-grow can beat a later flex shorthand.

**Recommendation** — Expand these families into component declarations before selecting winners. Test both orders, important declarations, variables and inline overrides.

<a id="hcsr-313"></a>

### HCSR-313 — Logical inset precedence looks up nonexistent physical keys

**High** · SceneDocumentCompiler.cs · [4101–4115](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L4101) · [4145–4175](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L4145) · [5200–5207](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L5200)

CreateEdgeNames builds inset-left and inset-top, while the actual physical properties are left and top. LogicalEdgeWins returns true when the physical key is absent. An ordinary inset-inline-start can therefore overwrite an important left in horizontal LTR.

**Recommendation** — Use the actual physical inset property IDs. Test all writing directions, layered rules and both shorthand and longhand inputs.

<a id="hcsr-314"></a>

### HCSR-314 — Element direction can disagree with its logical edges

**Medium** · SceneDocumentCompiler.cs · [3274–3289](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L3274) · [4200–4218](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L4200) · [4923–4927](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L4923) · SceneHtmlSelectorState.cs · [73–91](thirdparty/hcsr_newest/src/Renderer.Scene/SceneHtmlSelectorState.cs#L73)

Logical edge resolution sees the style map. The dir attribute override is written to the writing component after projection and is absent from the map on this path. A dir=rtl element with no direction declaration can get right-to-left text but left-side inline-start padding. Automatic direction also reads existing component state during selector matching.

**Recommendation** — Derive HTML directionality before selector matching and logical mapping, then apply CSS priority consistently. Compare attribute and CSS direction on a panel and its descendants.

<a id="hcsr-315"></a>

### HCSR-315 — Both overflow axes are treated independently even when one must scroll

**Medium** · SceneDocumentCompiler.cs · [4641–4661](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L4641) · LayoutComponents.cs · [518–525](thirdparty/hcsr_newest/src/Renderer.Scene/LayoutComponents.cs#L518)

With overflow-x hidden and overflow-y visible the vertical axis remains visible. The scroll component is omitted. A hidden-only panel also lacks programmatic scroll state for revealing a focused descendant.

**Recommendation** — Normalize the computed pair first. Separate programmatic scrollability from wheel eligibility and track painting. Compare hidden, clip and auto for keyboard reveal.

<a id="hcsr-316"></a>

### HCSR-316 — Font-relative units can collapse to one pixel or zero spacing

**Medium** · CssLengthExpressionParser.cs · [165–181](thirdparty/hcsr_newest/src/Renderer.Scene/CssLengthExpressionParser.cs#L165) · SceneDocumentCompiler.cs · [4402](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L4402) · [4426–4431](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L4426) · [5098–5115](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L5098) · [5725–5738](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L5725)

The length parser retains ex, ch, cap and related terms. EvaluateFontLength has no metric cases and ParsePixels only accepts absolute expressions. A font-size of 2ex can reach the minimum-size clamp and letter-spacing of 1ch can become zero.

**Recommendation** — Resolve font sizing against parent metrics and spacing against the current face. Include fallback fonts and compare after font loading.

<a id="hcsr-317"></a>

### HCSR-317 — Logical viewport units are hardwired to physical axes

**Medium** · SceneDocumentCompiler.cs · [5098–5101](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L5098) · [5150–5156](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L5150) · CssLengthExpressionParser.cs · [3–4](thirdparty/hcsr_newest/src/Renderer.Scene/CssLengthExpressionParser.cs#L3) · [158–159](thirdparty/hcsr_newest/src/Renderer.Scene/CssLengthExpressionParser.cs#L158)

On a vertical root in an 800×600 viewport, 10vi becomes 80px instead of 60px. The parser supports a vertical flag but font resolution leaves it at the default, and normalization maps vi directly to width.

**Recommendation** — Pass the root writing mode to both paths and include it in any shared normalization key. Compare vi and vb before and after a writing-mode change.

<a id="hcsr-318"></a>

### HCSR-318 — Functional fit-content sizing is accepted then reduced to auto

**Medium** · SceneDeclarationValidation.cs · [287–293](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDeclarationValidation.cs#L287) · SceneDocumentCompiler.cs · [3223–3229](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L3223) · [5544–5545](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L5544) · [5699–5723](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L5699)

The validator accepts fit-content(120px) for width. Only the grid track path extracts its argument. Ordinary sizing passes the function to the generic length parser and loses the limit.

**Recommendation** — Carry the function and limit through intrinsic sizing or reject unsupported declarations consistently. Compare long content with and without the limit.

<a id="hcsr-319"></a>

### HCSR-319 — Relative font weight can move in the wrong direction

**Medium** · SceneDocumentCompiler.cs · [4405–4416](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L4405) · [4453–4463](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L4453)

A parent at weight 950 produces 900 for bolder. A parent at 50 produces 100 for lighter. The legacy buckets reverse the requested direction at the ends of the supported 1–1000 range.

**Recommendation** — Keep the inherited weight when it already exceeds the outer target in the requested direction. Test variable fonts and boundary values.

<a id="hcsr-320"></a>

### HCSR-320 — Individual transforms silently drop depth and axis information

**Medium** · SceneDocumentCompiler.cs · [3348–3353](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L3348) · [5456–5475](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L5456) · ExtendedLayoutComponents.cs · [409–417](thirdparty/hcsr_newest/src/Renderer.Scene/ExtendedLayoutComponents.cs#L409)

Individual translate and scale consume only X and Y. Individual rotate expects a single angle. A card using rotate y 45deg or a third translation component can remain flat while equivalent transform functions take the 3D path.

**Recommendation** — Represent individual operations in the same typed transform pipeline. Compare equivalent declarations with perspective and nested children.

<a id="hcsr-321"></a>

### HCSR-321 — Percentage scales do not reach transform matrices

**Medium** · SceneDocumentCompiler.cs · [5277–5296](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L5277) · [5361–5376](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L5361) · [5401](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L5401) · [5469–5475](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L5469) · CssValues.cs · [18–23](thirdparty/hcsr_newest/src/Renderer.Scene/CssValues.cs#L18)

The scale parsers call numeric readers that exclude CssPercentageValue. A 150% scale can disappear while 1.5 works.

**Recommendation** — Normalize percentages to factors in scale-specific grammar. Compare function and individual forms, including separate horizontal and vertical values.

<a id="hcsr-322"></a>

### HCSR-322 — Center followed by a horizontal keyword misplaces transform origins

**Medium** · SceneDocumentCompiler.cs · [5408–5453](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L5408)

Both origin parsers swap only when the first token is top or bottom. With center right the right keyword reaches ParseLength as Y and X remains centered. This differs from right center.

**Recommendation** — Share position-axis normalization across transform and perspective origins. Compare both spellings on a nonsquare rotated box.

<a id="hcsr-323"></a>

### HCSR-323 — Pure 3D transforms can fail to isolate stacking

**Medium** · SceneDocumentCompiler.cs · [3625–3647](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L3625) · [5220–5236](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L5220) · SceneProjectedGeometry.cs · [89–104](thirdparty/hcsr_newest/src/Renderer.Scene/SceneProjectedGeometry.cs#L89)

The stacking predicate checks the affine operation list and individual numeric fields. A pure rotateY or translateZ operation can leave all of them empty or neutral even when the 3D matrix is active. A high z-index child can then cross an overlapping sibling.

**Recommendation** — Base isolation on the computed transform declaration, including pure 3D operations. Extend the HCSR-271 overlap test with a nonidentity 3D transform.

<a id="hcsr-324"></a>

### HCSR-324 — Valid and invalid transforms are combined piecemeal

**Medium** · SceneDeclarationValidation.cs · [308–313](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDeclarationValidation.cs#L308) · SceneDocumentCompiler.cs · [5224–5235](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L5224)

Transform has no dedicated validation branch. When a list contains a recognized translation and a malformed rotation, the parser can retain the translation and discard the rotation after the invalid declaration has displaced an earlier valid list.

**Recommendation** — Validate the complete operation list before cascade and again after substitution. Distinguish invalid syntax from a valid operation without an affine projection.

<a id="hcsr-325"></a>

### HCSR-325 — Grid area parsing accepts holes and invents cells

**Medium** · SceneDocumentCompiler.cs · [5567–5585](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L5567) · SceneDeclarationValidation.cs · [232–239](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDeclarationValidation.cs#L232) · [311](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDeclarationValidation.cs#L311)

A template with rows "a a" and "a ." becomes a rectangular area covering all four cells. Unequal row lengths are also accepted, and only a single dot is treated as empty. A malformed later declaration can replace a valid earlier template.

**Recommendation** — Tokenize runs of dots as null cells and verify equal widths and rectangular named areas before accepting the declaration.

<a id="hcsr-326"></a>

### HCSR-326 — Grid area shorthand requires an unnecessary slash

**Medium** · SceneStyleShorthands.cs · [354–363](thirdparty/hcsr_newest/src/Renderer.Scene/SceneStyleShorthands.cs#L354) · [379–396](thirdparty/hcsr_newest/src/Renderer.Scene/SceneStyleShorthands.cs#L379)

A grid-template made of quoted area rows alone returns no declarations because the split count must be two. The branch able to derive automatic row tracks is never reached.

**Recommendation** — Allow area rows without a column track list. Compare area placements with equivalent explicit auto columns.

<a id="hcsr-327"></a>

### HCSR-327 — Font shorthand leaves unrelated OpenType settings active

**Medium** · SceneStyleShorthands.cs · [60–63](thirdparty/hcsr_newest/src/Renderer.Scene/SceneStyleShorthands.cs#L60) · [319–351](thirdparty/hcsr_newest/src/Renderer.Scene/SceneStyleShorthands.cs#L319) · SceneDocumentCompiler.cs · [3482–3493](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L3482) · [3525–3531](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L3525)

An earlier font-variant-numeric or font-feature-settings declaration survives a later font shorthand. Expansion emits the caps variant and a small set of font properties, leaving the other settings in place. Unitless zero is also absent from size detection.

**Recommendation** — Maintain a complete set of affected font longhands and reset-only properties, shared by ordinary, CSS-wide and variable forms. Compare glyph advances before and after replacing the shorthand.

<a id="hcsr-328"></a>

### HCSR-328 — Multiple anchor names collapse to an empty string

**Medium** · SceneDocumentCompiler.cs · [3291–3296](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L3291) · [3564–3572](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L3564) · ScenePositioningSystem.cs · [306–315](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePositioningSystem.cs#L306) · CssValues.cs · [24–28](thirdparty/hcsr_newest/src/Renderer.Scene/CssValues.cs#L24)

The container path joins split names, but anchor-name calls Text on the entire value. A comma-separated --trigger, --fallback is a sequence and becomes empty before BuildNamedAnchors can split it.

**Recommendation** — Store a typed list of names on the anchor component. Resolve two overlays targeting different names on the same trigger.

<a id="hcsr-329"></a>

### HCSR-329 — Selector support queries can advertise discarded pseudo-elements

**Medium** · SceneSelectorValidation.cs · [61–66](thirdparty/hcsr_newest/src/Renderer.Scene/SceneSelectorValidation.cs#L61) · SceneDocumentCompiler.cs · [1123–1124](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L1123) · [1946–1955](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L1946) · [2007–2024](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L2007) · [2742–2743](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L2742)

The selector validator accepts first-line and placeholder. The normal cascade removes pseudo rules and preparation discards those kinds. A selector support condition can therefore enable a branch whose intended styling is absent.

**Recommendation** — Share the supported pseudo registry between parsing, feature queries and paint. Test a fallback style beside a placeholder or first-line rule.

<a id="hcsr-330"></a>

### HCSR-330 — Attribute matching loses HTML value case rules

**Medium** · SceneSelectorIdentifiers.cs · [108–151](thirdparty/hcsr_newest/src/Renderer.Scene/SceneSelectorIdentifiers.cs#L108) · SceneCompiledSelector.cs · [89–107](thirdparty/hcsr_newest/src/Renderer.Scene/SceneCompiledSelector.cs#L89)

The comparison starts as ordinal for every attribute. An input whose type is CHECKBOX can be compiled as a checkbox but miss a type=checkbox selector. The explicit i flag instead uses Unicode-wide folding.

**Recommendation** — Apply element-specific HTML defaults and ASCII folding for the i flag while preserving explicit s and case-sensitive data attributes.

<a id="hcsr-331"></a>

### HCSR-331 — Nonbreaking spaces split class and attribute tokens

**Medium** · SceneCompiledSelector.cs · [87–100](thirdparty/hcsr_newest/src/Renderer.Scene/SceneCompiledSelector.cs#L87) · SceneModel.cs · [453–468](thirdparty/hcsr_newest/src/Renderer.Scene/SceneModel.cs#L453)

The class bucket, class matcher and ~= operator use general Unicode whitespace. A class containing a nonbreaking space between two words can incorrectly match each word separately.

**Recommendation** — Use the HTML space character set in both subject indexing and matching. Include tabs, form feed and nonbreaking spaces in mutation tests.

<a id="hcsr-332"></a>

### HCSR-332 — Control selector state disagrees with editable and disabled markup

**Medium** · SceneHtmlSelectorState.cs · [5–19](thirdparty/hcsr_newest/src/Renderer.Scene/SceneHtmlSelectorState.cs#L5) · [47–55](thirdparty/hcsr_newest/src/Renderer.Scene/SceneHtmlSelectorState.cs#L47) · SceneDocumentCompiler.cs · [460–475](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L460) · [780–790](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L780) · [3059–3062](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L3059)

Invalid contenteditable text inherits in the selector helper but creates editing state in the compiler. Disabled options also store OptionState outside the form-control refresh loop. An option can fail to match :disabled even when its popup record is disabled.

**Recommendation** — Share editability and disabled-state computation with interaction and selection. Check invalid editable tokens, options and disabled option groups.

<a id="hcsr-333"></a>

### HCSR-333 — Forced palettes can leave an authored currentColor background

**Medium** · SceneColorContextSystem.cs · [23–45](thirdparty/hcsr_newest/src/Renderer.Scene/SceneColorContextSystem.cs#L23) · SceneCssColor.cs · [17–22](thirdparty/hcsr_newest/src/Renderer.Scene/SceneCssColor.cs#L17) · SceneDocumentCompiler.cs · [3694–3698](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L3694)

The context pass skips a bare currentColor. Background evaluation uses a default color context with zero alpha, so it can leave currentColor in place. Projection then uses the forced foreground for both text and background. This is a contrast risk pending runtime verification.

**Recommendation** — Resolve the original background alpha against the original foreground before applying the forced palette. Test currentColor, transparent and partially transparent backgrounds.

<a id="hcsr-334"></a>

### HCSR-334 — Background shorthand accepts conflicting layers

**Medium** · SceneStyleShorthands.cs · [256–289](thirdparty/hcsr_newest/src/Renderer.Scene/SceneStyleShorthands.cs#L256) · SceneDeclarationValidation.cs · [197–200](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDeclarationValidation.cs#L197)

A color in a nonfinal layer is saved globally. Multiple images in one layer overwrite the same local field. The validator sees only the surviving longhands, so a malformed later background can displace an earlier valid one.

**Recommendation** — Validate layer grammar and cardinality while consuming tokens. Reject the entire declaration on conflict and verify the preceding style survives.

<a id="hcsr-335"></a>

### HCSR-335 — Length parsing limits miss recursion outside primary expressions

**Medium** · CssLengthExpressionParser.cs · [89–128](thirdparty/hcsr_newest/src/Renderer.Scene/CssLengthExpressionParser.cs#L89) · [311–341](thirdparty/hcsr_newest/src/Renderer.Scene/CssLengthExpressionParser.cs#L311) · SceneDocumentCompiler.cs · [5117–5126](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L5117)

The depth guard covers nested primaries. Unary operators recurse before entering it and a long flat sum builds a left-deep expression that later evaluators walk recursively. Large generated expressions can exhaust the call stack despite the apparent depth bound. This is an untested robustness risk.

**Recommendation** — Consume unary signs iteratively, bound total expression work and evaluate deep arithmetic with an explicit stack. Preserve the original floating-point evaluation order.

<a id="hcsr-336"></a>

### HCSR-336 — CSS lengths can retain nonfinite arithmetic results

**Medium** · CssLengthExpressionParser.cs · [17–39](thirdparty/hcsr_newest/src/Renderer.Scene/CssLengthExpressionParser.cs#L17) · [250–275](thirdparty/hcsr_newest/src/Renderer.Scene/CssLengthExpressionParser.cs#L250) · [324–341](thirdparty/hcsr_newest/src/Renderer.Scene/CssLengthExpressionParser.cs#L324) · SceneDocumentCompiler.cs · [5744–5750](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L5744)

The scalar-only number entry checks finiteness. The length path can combine an undefined scalar such as sqrt(-1) with a pixel term and return a scale expression. Absolute evaluation reports success after multiplication without checking the result.

**Recommendation** — Define nonfinite handling consistently at the computed and used-value boundaries. Test invalid math in spacing, transforms and sizes and assert finite published geometry.

<a id="hcsr-337"></a>

### HCSR-337 — Computed style misses repeatedly walk to the root

**Performance** · SceneDocumentCompiler.cs · [4699–4700](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L4699) · [4846–4847](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L4846) · [4907](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L4907) · SceneColorContextSystem.cs · [9–16](thirdparty/hcsr_newest/src/Renderer.Scene/SceneColorContextSystem.cs#L9)

Every color resolution climbs the parent chain to fetch the document environment. A computed miss does this again for substitution. A chain of n distinct styled nodes can pay quadratic parent visits during one traversal.

**Recommendation** — Pass the current document environment through the existing workspace, including subtree entry points. Count parent hops and compare computed values.

<a id="hcsr-338"></a>

### HCSR-338 — Incremental and generated roots lose shared computation scratch

**Performance** · SceneIncrementalStyles.cs · [422–458](thirdparty/hcsr_newest/src/Renderer.Scene/SceneIncrementalStyles.cs#L422) · SceneDocumentCompiler.cs · [1726–1727](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L1726) · [4796–4804](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L4796) · [4948–4959](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L4948)

Each root reconstructs a parent custom-property dictionary and starts fresh normalization, color and prototype pools. A large list of markers cannot exploit the same sharing as a single tree walk. Per-root counters can also overwrite the earlier pool totals.

**Recommendation** — Share scratch for one ordered update with a single property table and environment. Borrow immutable parent custom maps. Compare generated-list allocation and reported totals.

<a id="hcsr-339"></a>

### HCSR-339 — Registered properties force repeated custom map copying

**Performance** · SceneDocumentCompiler.cs · [4941–4946](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L4941) · [4997–5009](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L4997) · CssCustomPropertyResolver.cs · [8–15](thirdparty/hcsr_newest/src/Renderer.Scene/CssCustomPropertyResolver.cs#L8)

A single registration disables the no-local-declaration shortcut. Each descendant can filter the inherited dictionary, copy it in the resolver, copy it again on return and reinsert all variables into the numeric map.

**Recommendation** — Reuse immutable inherited scopes where registration rules permit. Derive a filtered scope once per parent and materialize overrides on demand. Check explicit inherit and case-sensitive names before sharing.

<a id="hcsr-340"></a>

### HCSR-340 — Deferred shorthands expand once per winning longhand

**Performance** · SceneStyleShorthands.cs · [72–80](thirdparty/hcsr_newest/src/Renderer.Scene/SceneStyleShorthands.cs#L72) · [238–245](thirdparty/hcsr_newest/src/Renderer.Scene/SceneStyleShorthands.cs#L238) · [248–289](thirdparty/hcsr_newest/src/Renderer.Scene/SceneStyleShorthands.cs#L248) · SceneDocumentCompiler.cs · [4776–4781](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L4776)

A background variable produces pending entries for many properties. Each surviving entry substitutes the same source then rebuilds all layer lists to find one property. Mask expansion also builds border data.

**Recommendation** — Within one element resolution, group by original shorthand and substitution context. Expand once and publish only winning longhands. Verify mixed overrides and inheritance.

<a id="hcsr-341"></a>

### HCSR-341 — Grid templates repeat parsing and rescan every cell per area

**Performance** · SceneDocumentCompiler.cs · [4318–4357](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L4318) · [4907–4909](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L4907) · [5477–5527](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L5477) · [5567–5585](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L5567)

Even computed reuse invokes grid projection again. Area parsing first discovers names then scans the entire template per name, allocating tuples and an array each time. Repeated cards also expand identical track lists independently.

**Recommendation** — Accumulate bounds and counts per name in one pass. Share immutable parsed templates within the style pass and keep item placement and resolved track sizes local.

<a id="hcsr-342"></a>

### HCSR-342 — Disabled fieldsets repeatedly traverse the first legend

**Performance** · SceneHtmlSelectorState.cs · [5–18](thirdparty/hcsr_newest/src/Renderer.Scene/SceneHtmlSelectorState.cs#L5) · [59–70](thirdparty/hcsr_newest/src/Renderer.Scene/SceneHtmlSelectorState.cs#L59)

For every control under a disabled fieldset, the helper finds the first legend and traverses its subtree to test membership. A large legend is fully scanned for every control outside it.

**Recommendation** — Remember the child on the ancestor path and compare it with the first legend. Cache that legend per fieldset during bulk refresh and test nested exceptions.

<a id="hcsr-343"></a>

### HCSR-343 — Rule validation repeatedly splits the same CSS sequence

**Performance** · SceneDeclarationValidation.cs · [49–50](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDeclarationValidation.cs#L49) · [153–161](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDeclarationValidation.cs#L153) · [223–227](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDeclarationValidation.cs#L223) · [237–238](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDeclarationValidation.cs#L237) · CssValues.cs · [50–67](thirdparty/hcsr_newest/src/Renderer.Scene/CssValues.cs#L50)

Several checks repeatedly call Split for length, distinctness and membership. Each split of a multi-part value can allocate a list and slices. This work repeats during parsing and support queries.

**Recommendation** — Bind one split view per grammar level and reuse it across predicates. Measure preparation allocations on grid and containment-heavy styles.

<a id="hcsr-344"></a>

### HCSR-344 — Transform preparation builds two operation lists for affine styles

**Performance** · SceneDocumentCompiler.cs · [5220–5236](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L5220) · ExtendedLayoutComponents.cs · [404–408](thirdparty/hcsr_newest/src/Renderer.Scene/ExtendedLayoutComponents.cs#L404)

Every transform allocates two lists and decodes each function twice. For an affine list the 3D consumer embeds the affine matrix and ignores the second list. A mixed list still needs correct order in both paths.

**Recommendation** — Decode once into typed operations or lazily create the 3D list on first need. Compare matrix and projected corner parity including rotateZ before measuring allocation savings.

<a id="hcsr-345"></a>

### HCSR-345 — Custom property dependency traversal repeatedly searches the active chain

**Performance** · CssCustomPropertyResolver.cs · [17–29](thirdparty/hcsr_newest/src/Renderer.Scene/CssCustomPropertyResolver.cs#L17) · [62–74](thirdparty/hcsr_newest/src/Renderer.Scene/CssCustomPropertyResolver.cs#L62)

Every visited reference calls path.IndexOf before checking visited state. Long alias chains need quadratic string comparisons and recursive traversal. Overlapping cycles also create the correctness problem in HCSR-305.

**Recommendation** — Use indexed active state and a linear-time component traversal. Count references processed on chains and shared dependency graphs, including fallback edges.

---

<a id="part-17"></a>

[Finding index](#finding-index) · [Coverage](HCSR_REVIEW_PROGRESS.md)

## Part 17 — CSS parsing, animation, images and text editing

**First checks** — Insert one character into the middle of a full field, repeat with IME composition and compare both the text and caret. Sample a delayed transition and an alternate scroll animation immediately around their boundaries. These are source-level predictions. No runtime tests, builds or benchmarks were performed.

**Coverage and prior evidence** — Completed 34 files. SceneTextPaintEffects.cs lines 10–31 confirm HCSR-088. Animation keyframe dictionaries at SceneAnimationSystem.cs lines 618 and 634 also confirm the custom property case issue in HCSR-260, while CssAnimationOverrides.cs lines 10–16 already use the correct comparison. The EXIF coordinate permutations and basic contain, cover and scale-down arithmetic look consistent for positive dimensions. Cross-file checks outside the ledger entries do not add coverage.

<a id="hcsr-346"></a>

### HCSR-346 — Mid-field insertion can erase the untouched suffix

**High** · SceneTextEditingSystem.cs · [163–187](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextEditingSystem.cs#L163) · [223–240](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextEditingSystem.cs#L223) · SceneDocumentCompiler.cs · [904–907](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L904)

With maxlength 4, insert X after a in abcd. Replace produces aXbcd and EnforceMaximumLength keeps aXbc, deleting d even though nothing was selected. Pasting over a short selection can remove several following characters.

**Recommendation** — Budget the replacement using UTF-16 length minus the selected range. Trim only the inserted text at a safe boundary, preserve both sides and skip history and input for a refused edit.

<a id="hcsr-347"></a>

### HCSR-347 — Composition updates can overwrite text before the composition

**High** · SceneTextEditingSystem.cs · [190–203](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextEditingSystem.cs#L190) · [232–240](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextEditingSystem.cs#L232)

Start with abc at its end under maxlength 4. A composition update of XY can commit only X. The range is reconstructed as 4 minus 2 through 4, so the next update replaces cX. A longer update can produce a negative start.

**Recommendation** — Return the actual committed range from the edit. Preserve it across rejected updates and test successive IME events with a partially accepted grapheme sequence.

<a id="hcsr-348"></a>

### HCSR-348 — Managed clipboard shortcuts can copy the raw password

**High** · SceneTextEditingSystem.cs · [29–45](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextEditingSystem.cs#L29) · [273–283](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextEditingSystem.cs#L273) · SceneDocumentCompiler.cs · [897–907](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L897) · InteractiveRenderView.cs · [386–390](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderView.cs#L386) · [423–438](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderView.cs#L423) · Exports.cs · [679–699](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.cs#L679)

Password inputs receive ordinary editing state. The interactive viewer copies the real selected substring for Ctrl+C and Ctrl+X. The native SceneCopySelection export explicitly rejects password controls. This finding applies to the managed path.

**Recommendation** — Share the native eligibility rule in the editing API and reject cut before mutation too. Check that the clipboard and field remain unchanged in both hosts.

<a id="hcsr-349"></a>

### HCSR-349 — Editing one styled span moves the whole editable value into the first span

**High** · SceneTextEditingSystem.cs · [287–308](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextEditingSystem.cs#L287)

In an editable element with bold AB and italic CD, inserting E at the end writes ABCDE to the bold text node and empties the italic node. Restoring a flat value cannot restore the original style boundaries.

**Recommendation** — Map selection offsets to source runs, splice only the affected range and retain structural undo data. Compare unchanged glyph styles, selection and hit positions in the edit frame.

<a id="hcsr-350"></a>

### HCSR-350 — A finished transition can keep overriding a running animation

**High** · SceneAnimationSystem.cs · [224–258](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationSystem.cs#L224) · [503–543](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationSystem.cs#L503)

Advance always writes transition values after animation values, even after the duration. If opacity continues animating after a short opacity transition, the expired transition can pin it to the end value until another configuration pass. The scheduling test only controls the frame request.

**Recommendation** — Retire completed transitions at their end boundary and remove their overlay contribution in that sample. Verify that a longer animation takes over without a restyle.

<a id="hcsr-351"></a>

### HCSR-351 — A delayed zero-duration transition shows its destination immediately

**High** · SceneAnimationSystem.cs · [246–255](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationSystem.cs#L246) · [513–541](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationSystem.cs#L513)

A zero duration with a positive delay is intentionally admitted. During the delay local time is negative but the zero-duration branch assigns progress 1. Positive durations with step-start also sample the jump too early during the delay.

**Recommendation** — Hold the start value throughout the delay, then sample the active interval or retire the effect. Compare just before, at and after the boundary.

<a id="hcsr-352"></a>

### HCSR-352 — Zero-duration animations lose their fill styles

**High** · SceneAnimationSystem.cs · [227–234](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationSystem.cs#L227) · [325–363](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationSystem.cs#L325)

A fade with 0s duration, 1s delay and forwards fill never applies its final opacity. Progress resolution returns false for every sample and the scheduler also skips the delayed boundary. Zero iterations bypass fill handling too.

**Recommendation** — Compute before and after phases even for empty active intervals. Schedule the pending boundary and test both directions and fill modes without unrelated repaints.

<a id="hcsr-353"></a>

### HCSR-353 — Alternate scroll animations jump at internal iteration boundaries

**High** · SceneAnimationSystem.cs · [331–341](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationSystem.cs#L331) · [373–382](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationSystem.cs#L373)

With two alternate iterations at exactly 50% scroll, scaled progress is 1. Ceiling minus one picks iteration zero while the fractional part supplies progress zero. Both neighboring samples approach one.

**Recommendation** — Use floor and the matching fraction at interior boundaries. Treat only the terminal boundary specially. Check 49.9%, 50% and 50.1% on both alternate directions.

<a id="hcsr-354"></a>

### HCSR-354 — Unregistered custom properties tween as ordinary numbers or lengths

**High** · SceneAnimationValues.cs · [14–16](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationValues.cs#L14) · [52–68](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationValues.cs#L52) · SceneAnimationSystem.cs · [385–430](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationSystem.cs#L385) · [532–541](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationSystem.cs#L532)

The transition capability check accepts every dashed name, and keyframe sampling applies generic arithmetic without consulting registration. A raw --gap changing from 0px to 100px can feed intermediate widths into var(--gap). Unregistered properties should change discretely and normally receive no transition.

**Recommendation** — Use the document registration and its syntax to select interpolation. Compare unregistered, universal and length registrations with and without allow-discrete.

<a id="hcsr-355"></a>

### HCSR-355 — Color mixing drops the channels when both alphas are missing

**High** · SceneColorInterpolation.cs · [167–190](thirdparty/hcsr_newest/src/Renderer.Scene/SceneColorInterpolation.cs#L167) · SceneCssColor.cs · [106–121](thirdparty/hcsr_newest/src/Renderer.Scene/SceneCssColor.cs#L106) · [175–179](thirdparty/hcsr_newest/src/Renderer.Scene/SceneCssColor.cs#L175)

Mix red and blue in sRGB with both alphas written as none. The missing bits survive but both working alphas become zero and channels become black. An outer mix with opaque white then supplies alpha to black instead of purple.

**Recommendation** — When both alphas are missing, interpolate the channels without alpha weighting and keep the missing bit for later inheritance. Compare the nested mix to an explicit purple with missing alpha.

<a id="hcsr-356"></a>

### HCSR-356 — Matrix transforms can collapse midway through a rotation

**High** · SceneAnimationValues.cs · [37–41](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationValues.cs#L37) · [77–98](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationValues.cs#L77) · CssValueMath.cs · [46–56](thirdparty/hcsr_newest/src/Renderer.Scene/CssValueMath.cs#L46)

From none to matrix(-1,0,0,-1,0,0), the neutral matrix is identity. Arithmetic on the six entries yields a zero linear matrix at halfway. The expected intermediate transform is a quarter turn with unit scale. Different function lists can also fall back to a discrete jump.

**Recommendation** — Match compatible transform primitives, then decompose and interpolate the remaining matrices. Compare painted bounds and hit testing halfway through a half turn.

<a id="hcsr-357"></a>

### HCSR-357 — A CSS comment can introduce a descendant combinator

**High** · SceneCssRuleSyntax.cs · [9–29](thirdparty/hcsr_newest/src/Renderer.Scene/SceneCssRuleSyntax.cs#L9) · SceneDocumentCompiler.cs · [2520–2526](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L2520)

Replacing every comment character with whitespace changes .card/**/.active to a descendant selector. A single element carrying both classes loses its rule and a nested active child can gain it. Comments inside unquoted URL tokens are also treated as stylesheet comments.

**Recommendation** — Use token boundaries with source spans. Preserve actual whitespace separately from comments and keep URL contents intact. Include adjacent identifiers so removal cannot merge tokens.

<a id="hcsr-358"></a>

### HCSR-358 — Inline parsing can lose the final declaration before an unfinished comment

**Medium** · CssDeclarationSyntax.cs · [11–34](thirdparty/hcsr_newest/src/Renderer.Scene/CssDeclarationSyntax.cs#L11)

In color:red/* the comment scan increments past the synthetic final semicolon. The valid value before the comment is never yielded. The full stylesheet path handles the same tail differently.

**Recommendation** — Handle EOF as a separate finalization step and consume comments only up to the source boundary. Compare inline and stylesheet parsing.

<a id="hcsr-359"></a>

### HCSR-359 — A stray closing delimiter can hide all subsequent CSS rules

**Medium** · SceneCssRuleSyntax.cs · [32–59](thirdparty/hcsr_newest/src/Renderer.Scene/SceneCssRuleSyntax.cs#L32) · CssDeclarationSyntax.cs · [15–31](thirdparty/hcsr_newest/src/Renderer.Scene/CssDeclarationSyntax.cs#L15)

A malformed prelude such as .bad) followed by its block takes depth below zero. Subsequent opening braces are ignored, including the block of a valid .good rule. The declaration reader already guards against negative depth.

**Recommendation** — Track matching component boundaries and recover at the malformed rule. Verify that an unrelated following rule still applies.

<a id="hcsr-360"></a>

### HCSR-360 — Invalid layer blocks can apply at their parent’s priority

**Medium** · SceneCascadeLayers.cs · [19–39](thirdparty/hcsr_newest/src/Renderer.Scene/SceneCascadeLayers.cs#L19) · SceneSelectorIdentifiers.cs · [26–39](thirdparty/hcsr_newest/src/Renderer.Scene/SceneSelectorIdentifiers.cs#L26) · SceneDocumentCompiler.cs · [2537–2542](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L2537) · [2561–2565](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L2561)

For @layer bad name the path reader returns false with no segments. Register ignores the failure and returns the parent. The compiler descends into the invalid block and its rules can win at the enclosing level.

**Recommendation** — Validate nonempty names before registration as for layer statements. Skip invalid bodies and keep anonymous layers distinct.

<a id="hcsr-361"></a>

### HCSR-361 — Quoted imports without a space bypass preparation

**Medium** · SceneStyleSheetPreparation.cs · [25–40](thirdparty/hcsr_newest/src/Renderer.Scene/SceneStyleSheetPreparation.cs#L25) · SceneDocumentCompiler.cs · [2608–2612](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L2608)

In @import"theme.css" the quote already ends the at-keyword token. The explicit whitespace gate skips the resolver, so an imported theme can disappear after minification.

**Recommendation** — Recognize an import at-keyword followed by its tokenized argument. Compare quoted, spaced, escaped and lookalike names.

<a id="hcsr-362"></a>

### HCSR-362 — Godot stylesheet rebasing normalizes query text as path segments

**Medium** · SceneStyleSheetPreparation.cs · [186–216](thirdparty/hcsr_newest/src/Renderer.Scene/SceneStyleSheetPreparation.cs#L186)

With a res:// base and icon.svg?next=folder/../tile, splitting the entire reference on slashes makes .. remove the segment containing the filename and query. The resulting asset is tile.

**Recommendation** — Separate path, query and fragment before dot-segment removal. Preserve the suffix exactly and test both res:// and user://.

<a id="hcsr-363"></a>

### HCSR-363 — Overflowing numeric literals enter the typed CSS tree

**Medium** · CssValueSyntax.cs · [193–217](thirdparty/hcsr_newest/src/Renderer.Scene/CssValueSyntax.cs#L193) · SceneDeclarationValidation.cs · [41–48](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDeclarationValidation.cs#L41) · SceneDocumentCompiler.cs · [5699–5717](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L5699)

On modern .NET a successful floating parse of 1e999 can return infinity. The dimension constructor accepts it and a nonnegative test cannot exclude it. This is a direct literal path distinct from arithmetic in HCSR-335. Final layout impact depends on the consumer.

**Recommendation** — Apply a consistent finite range policy at numeric conversion, including narrowing to float. Check huge positive and negative dimensions before they reach geometry.

<a id="hcsr-364"></a>

### HCSR-364 — Logical scroll-state directions are rejected before evaluation

**Medium** · CssContainerCondition.cs · [34–50](thirdparty/hcsr_newest/src/Renderer.Scene/CssContainerCondition.cs#L34) · SceneDocumentCompiler.cs · [2846–2857](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L2846)

scroll-state(scrollable: inline-end) has an explicit writing-mode-aware evaluator but the parser whitelist lacks all four logical start and end values. A more-content indicator can stay hidden in both LTR and RTL.

**Recommendation** — Use one typed set of supported directions in both stages. Test both ends before and after scrolling in vertical and horizontal writing modes.

<a id="hcsr-365"></a>

### HCSR-365 — Boolean orientation container queries behave as landscape tests

**Medium** · CssContainerCondition.cs · [56–63](thirdparty/hcsr_newest/src/Renderer.Scene/CssContainerCondition.cs#L56) · SceneDocumentCompiler.cs · [2877–2881](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L2877)

The boolean form (orientation) carries an empty value. Evaluation treats anything other than portrait as landscape, so portrait and square boxes fail although orientation is defined for both.

**Recommendation** — Handle boolean orientation explicitly. Normalize the keyword case for valued queries and test portrait, square and landscape boxes.

<a id="hcsr-366"></a>

### HCSR-366 — Contradictory range syntax is accepted in media and container conditions

**Medium** · CssMediaQuery.cs · [51–67](thirdparty/hcsr_newest/src/Renderer.Scene/CssMediaQuery.cs#L51) · CssContainerCondition.cs · [65–81](thirdparty/hcsr_newest/src/Renderer.Scene/CssContainerCondition.cs#L65)

The halves of (400px < width > 300px) are evaluated independently. A width of 600px satisfies both, although a chained range must have a consistent direction. Equality can also be mixed into a chain.

**Recommendation** — Validate both operators and the central feature together before constructing comparisons. Share that parser across both query types.

<a id="hcsr-367"></a>

### HCSR-367 — Media bounds at exact aspect ratios can miss

**Medium** · CssMediaQuery.cs · [82–92](thirdparty/hcsr_newest/src/Renderer.Scene/CssMediaQuery.cs#L82) · [135–138](thirdparty/hcsr_newest/src/Renderer.Scene/CssMediaQuery.cs#L135)

At 400 by 300 the viewport division rounds to float before promotion. It exceeds the double value of 4/3, so max-aspect-ratio: 4/3 can fail at equality even when the equality query passes.

**Recommendation** — Compare ratio cross products in double with explicit zero cases. Include device dimensions and both inclusive bounds.

<a id="hcsr-368"></a>

### HCSR-368 — Negative media length thresholds are discarded

**Medium** · CssMediaQuery.cs · [88–92](thirdparty/hcsr_newest/src/Renderer.Scene/CssMediaQuery.cs#L88) · [134–147](thirdparty/hcsr_newest/src/Renderer.Scene/CssMediaQuery.cs#L134)

The final nonnegative check makes (width > -1px) unknown instead of true for an ordinary viewport. Negation preserves unknown, so inverted comparisons can also miss.

**Recommendation** — Separate valid negative query values from invalid units and apply feature-specific range semantics before negation.

<a id="hcsr-369"></a>

### HCSR-369 — A single viewport segment can suppress the env fallback

**Medium** · SceneEnvironmentInputs.cs · [65–76](thirdparty/hcsr_newest/src/Renderer.Scene/SceneEnvironmentInputs.cs#L65) · CssCustomPropertyResolver.cs · [91–99](thirdparty/hcsr_newest/src/Renderer.Scene/CssCustomPropertyResolver.cs#L91)

Without a supplied segment on a one-by-one display, env(viewport-segment-width 0 0, 20px) synthesizes the viewport width. Segment variables are defined for segmented viewports, so an ordinary display should use the fallback.

**Recommendation** — Keep unavailable indexed variables unresolved and let the existing fallback run. Compare an ordinary screen with a two-segment host.

<a id="hcsr-370"></a>

### HCSR-370 — Piecewise linear timing functions run at constant speed

**Medium** · SceneAnimationSystem.cs · [672–673](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationSystem.cs#L672) · SceneAnimationValues.cs · [101–145](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationValues.cs#L101)

The shorthand recognizes linear(0, 0 50%, 1). The evaluator handles the linear keyword, steps and Bézier curves, then returns unmodified progress for this function. At 25% the expected held value is zero.

**Recommendation** — Compile the stops once with omitted and repeated positions resolved. Sample that table for both transitions and animations.

<a id="hcsr-371"></a>

### HCSR-371 — Easing overshoot is clipped for transforms and lengths

**Medium** · SceneAnimationValues.cs · [7–11](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationValues.cs#L7) · [101–137](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationValues.cs#L101) · SceneAnimationSystem.cs · [421–424](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationSystem.cs#L421)

A cubic-bezier with both Y controls above one can produce progress above one. The generic interpolator immediately returns the end value, preventing a translateX overshoot. Color interpolation follows a different path.

**Recommendation** — Keep the input phase bounded and allow eased output to extrapolate. Apply limits only for properties with constrained ranges.

<a id="hcsr-372"></a>

### HCSR-372 — Default visibility transitions are suppressed

**Medium** · SceneAnimationValues.cs · [17–22](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationValues.cs#L17) · [58–62](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationValues.cs#L58) · SceneAnimationSystem.cs · [535–536](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationSystem.cs#L535)

A normal visibility transition from visible to hidden should keep the content visible while opacity fades. Eligibility explicitly rejects visibility unless allow-discrete is set, bypassing the special sampling logic.

**Recommendation** — Admit transitions with a visible endpoint under normal behavior. Cover collapse separately and verify visibility and interaction through the last sample.

<a id="hcsr-373"></a>

### HCSR-373 — Changing animation list order restarts unchanged effects

**Medium** · SceneAnimationSystem.cs · [120–152](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationSystem.cs#L120) · [591–603](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationSystem.cs#L591)

Removing the first of two animations moves the second to index zero. Comparing names at the same index loses its start time. A different paused timeline can conversely inherit held progress from the old index.

**Recommendation** — Match names from the end of the list, consuming each previous instance once. Carry clock and pause data only from the matched instance.

<a id="hcsr-374"></a>

### HCSR-374 — Animation shorthand leaves previous timeline and range bindings active

**Medium** · SceneAnimationSystem.cs · [472–485](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationSystem.cs#L472) · [588–602](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationSystem.cs#L588) · SceneStyleShorthands.cs · [44–54](thirdparty/hcsr_newest/src/Renderer.Scene/SceneStyleShorthands.cs#L44) · [175](thirdparty/hcsr_newest/src/Renderer.Scene/SceneStyleShorthands.cs#L175)

Set animation-timeline to scroll() and then assign animation: fade 1s. Expansion writes only eight longhands, leaving the scroll binding instead of resetting it to auto. Earlier range boundaries also survive.

**Recommendation** — Emit reset-only timeline and range declarations at the shorthand’s cascade position. Compare both declaration orders.

<a id="hcsr-375"></a>

### HCSR-375 — Keyframe parsing can replace a valid endpoint with an invalid one

**Medium** · SceneAnimationSystem.cs · [607–638](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationSystem.cs#L607) · [686–695](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationSystem.cs#L686)

A 120% block is clamped onto 100% and can overwrite an earlier to block. Invalid selectors in a comma list are skipped individually, leaving partial rules.

**Recommendation** — Reject invalid keyframe selector lists before merging declarations. Keep the existing source-order merge for repeated valid offsets.

<a id="hcsr-376"></a>

### HCSR-376 — Transition matching misses shorthand longhands and can repeat a property

**Medium** · SceneAnimationSystem.cs · [519–543](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationSystem.cs#L519) · [559–567](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationSystem.cs#L559)

transition-property: margin generates just a margin candidate when margin-left changes independently. Listing opacity twice instead emits two effects using the last item’s timing for both.

**Recommendation** — Expand matching shorthand names to their longhands and select the last matching list index per unique property. Verify diagnostic samples and actual offsets.

<a id="hcsr-377"></a>

### HCSR-377 — Reversing a transition restarts its full duration

**Medium** · SceneAnimationSystem.cs · [103–115](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationSystem.cs#L103) · [532–541](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationSystem.cs#L532)

Reverse a one-second linear hover fade after 200 ms. The previous effect is reused only when its end is unchanged, so the short return trip gets a fresh second. Repeated hover toggles feel progressively slower.

**Recommendation** — Retain reversal-adjusted start and shortening factor. Test interrupted linear and eased fades, including negative delays.

<a id="hcsr-378"></a>

### HCSR-378 — Additive keyframes double count implicit base values

**Medium** · SceneAnimationSystem.cs · [385–395](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationSystem.cs#L385) · [416–443](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationSystem.cs#L416)

With an underlying translateX(10px) and only a to transform in an additive animation, the missing start uses the base transform. Compose appends that start to the same base, giving 20px at time zero. Accumulate also follows the same path as add.

**Recommendation** — Use neutral missing endpoints for additive composition and implement property-specific accumulation. Check the first and last samples with a nonidentity base.

<a id="hcsr-379"></a>

### HCSR-379 — Different length expression shapes force a discrete switch

**Medium** · CssValueMath.cs · [40–56](thirdparty/hcsr_newest/src/Renderer.Scene/CssValueMath.cs#L40) · [78–84](thirdparty/hcsr_newest/src/Renderer.Scene/CssValueMath.cs#L78) · SceneAnimationValues.cs · [7–11](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationValues.cs#L7) · [67–68](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationValues.cs#L67)

A width of 10px and a surviving calc(50% + 10px) cannot combine because the length predicate excludes functions. The quarter probe then rejects the transition. Keyframes can jump at halfway.

**Recommendation** — Interpolate typed length-percentage expressions with deferred dependency bases. Compare intermediate widths while resizing the containing block.

<a id="hcsr-380"></a>

### HCSR-380 — An image-set MIME spelling can discard a supported image

**Medium** · SceneImageSelection.cs · [25–51](thirdparty/hcsr_newest/src/Renderer.Scene/SceneImageSelection.cs#L25) · SceneDeclarationValidation.cs · [101–108](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDeclarationValidation.cs#L101)

type("IMAGE/PNG") passes the syntax check but fails the exact lowercase string pattern. A sole candidate becomes none and a fallback may win at the wrong density.

**Recommendation** — Compare MIME types case-insensitively against host decoder support. Test uppercase PNG at two densities and an unsupported type.

<a id="hcsr-381"></a>

### HCSR-381 — Synthetic oblique angles collapse to a fixed slant or upright

**Medium** · SceneFontStyle.cs · [19–41](thirdparty/hcsr_newest/src/Renderer.Scene/SceneFontStyle.cs#L19) · NativeSceneTextShaper.cs · [115](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneTextShaper.cs#L115)

For a synthesis-allowed authored upright face, -15deg yields zero skew while 15deg and 45deg both yield 0.25. The requested slope survives parsing but loses direction and magnitude in the host. Static font compatibility is an explicit design choice here.

**Recommendation** — Compare a roman-only author font against the intended browser target before changing synthesis. Preserve sign and requested angle where the target does, including in glyph identity.

<a id="hcsr-382"></a>

### HCSR-382 — An edit can leave the caret inside a new grapheme

**Medium** · SceneTextEditingSystem.cs · [174–183](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextEditingSystem.cs#L174) · [223–240](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextEditingSystem.cs#L223) · SceneUnicodeText.cs · [24–40](thirdparty/hcsr_newest/src/Renderer.Scene/SceneUnicodeText.cs#L24)

Insert a base letter immediately before a standalone combining mark. The new letter and mark form one cluster but Replace publishes the offset between them. Later normalization floors it back before the inserted letter.

**Recommendation** — Normalize against the resulting text with explicit caret affinity before publishing selection. Test combining marks and joined emoji across edit boundaries.

<a id="hcsr-383"></a>

### HCSR-383 — Undo can modify a read-only editor

**Medium** · SceneTextEditingSystem.cs · [121–143](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextEditingSystem.cs#L121) · [205–220](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextEditingSystem.cs#L205) · SceneInputSystem.cs · [585–587](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L585)

If an editor retains history when switched to readonly, Ctrl+Z dispatches RestoreHistory before the read-only guard. Restoration writes directly and skips cancellable beforeinput. This depends on history surviving the state change.

**Recommendation** — Check editability before consuming either stack and dispatch a cancellable history edit. Keep selection movement enabled.

<a id="hcsr-384"></a>

### HCSR-384 — Multiline Home and End jump to document boundaries

**Medium** · SceneTextEditingSystem.cs · [127–141](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextEditingSystem.cs#L127) · SceneDocumentCompiler.cs · [897–907](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L897)

In the middle line of a textarea, unmodified Home always picks zero and End picks the full value length. Shift can therefore select several unintended lines.

**Recommendation** — Use current visual line boundaries and caret affinity. Reserve whole-value navigation for the corresponding modifier and test wrapped RTL lines.

<a id="hcsr-385"></a>

### HCSR-385 — Accessible labels use the wrong precedence and drop hidden reference text

**Medium** · SceneTextSemanticsSystem.cs · [158–178](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextSemanticsSystem.cs#L158) · [191–215](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextSemanticsSystem.cs#L191)

A button with both aria-label and valid aria-labelledby takes the former. A directly referenced display-none label is also excluded by the ordinary visibility test. These are semantic output defects, independent of pixel rendering.

**Recommendation** — Resolve valid labelled-by references first. Distinguish explicitly referenced hidden subtrees from ordinary content and protect recursive name resolution against cycles.

<a id="hcsr-386"></a>

### HCSR-386 — Combining marks split words during automatic hyphenation

**Medium** · SceneHyphenation.cs · [15–30](thirdparty/hcsr_newest/src/Renderer.Scene/SceneHyphenation.cs#L15) · [42–65](thirdparty/hcsr_newest/src/Renderer.Scene/SceneHyphenation.cs#L42) · SceneTextShapingSystem.cs · [312](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextShapingSystem.cs#L312)

Decomposed French or German accents stop the char.IsLetter scan. A single word can become two dictionary lookups with artificial word boundaries and different line breaks from its composed equivalent.

**Recommendation** — Segment by grapheme, normalize for lookup and map permitted boundaries back to original UTF-16 offsets. Compare composed and decomposed words at wrap thresholds.

<a id="hcsr-387"></a>

### HCSR-387 — Animation advancement scans the scene and unrelated keyframes

**Performance** · SceneAnimationSystem.cs · [154–161](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationSystem.cs#L154) · [214–241](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationSystem.cs#L214) · [397–416](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationSystem.cs#L397)

Every Advance walks the tree-order array. Each active effect then probes the node-wide union of properties and scans its frames for each, even if other effects own those properties. A single animated icon in a large document still pays the tree scan.

**Recommendation** — Maintain an ordered active-player list and compile per-effect property tracks with indexed intervals. Keep filled and scroll-dependent effects responsive to same-frame changes. Count visited objects and frame probes.

<a id="hcsr-388"></a>

### HCSR-388 — Named timeline lookup repeatedly scans expanded scopes

**Performance** · SceneProgressTimeline.cs · [79–108](thirdparty/hcsr_newest/src/Renderer.Scene/SceneProgressTimeline.cs#L79) · SceneAnimationSystem.cs · [331–335](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationSystem.cs#L331)

For many descendants using the same sibling timeline, each lookup can walk the same scope in full to rule out duplicate names. A list of N consumers can require quadratic visits per scroll sample.

**Recommendation** — Index definitions by scope and name, including ambiguity. Invalidate bindings on topology and relevant style changes and read live offsets during sampling.

<a id="hcsr-389"></a>

### HCSR-389 — Editable controls repeatedly rebuild the same Unicode map

**Performance** · SceneTextEditingSystem.cs · [108–140](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextEditingSystem.cs#L108) · [242–262](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextEditingSystem.cs#L242) · SceneUnicodeText.cs · [24–31](thirdparty/hcsr_newest/src/Renderer.Scene/SceneUnicodeText.cs#L24)

A plain arrow key normalizes selection, creates a movement map and normalizes again in SetSelection. Each construction segments the whole value and copies the boundary array. Long textareas pay this even for a one-cluster move.

**Recommendation** — Reuse a map for the immutable value across movement and normalization. Invalidate immediately on value changes. Measure allocations per arrow command separately from hit testing in HCSR-148.

<a id="hcsr-390"></a>

### HCSR-390 — Editable text lookup repeatedly traverses the document

**Performance** · SceneTextEditingSystem.cs · [273–276](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextEditingSystem.cs#L273) · [293–305](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextEditingSystem.cs#L293) · SceneTextSemanticsSystem.cs · [42–47](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextSemanticsSystem.cs#L42)

FocusedEditor scans the tree for a known ID. Updating a rich editor repeats that traversal for every source run. Many runs near the document end multiply the cost of one keystroke.

**Recommendation** — Use the scene ID lookup already used by semantics, check attachment, and mutate only affected runs. Compare visited nodes per edit.

<a id="hcsr-391"></a>

### HCSR-391 — Inherited semantic updates enumerate descendants repeatedly

**Performance** · SceneTextSemanticsSystem.cs · [53–74](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextSemanticsSystem.cs#L53) · [114–121](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextSemanticsSystem.cs#L114)

When language changes through a deep chain, recursion already adds each visited node. Every returning ancestor unions the entire child subtree again. The dirty-count threshold runs outside that descent. Small edits also scan all ARIA referrers.

**Recommendation** — Propagate name dirtiness in one walk and maintain a reverse reference index. Measure descendants visited on a deep language change and unrelated reference checks on one edit.

<a id="hcsr-392"></a>

### HCSR-392 — Shared shape images can rebuild identical alpha contours per float

**Performance** · SceneShapeAlphaContour.cs · [10–36](thirdparty/hcsr_newest/src/Renderer.Scene/SceneShapeAlphaContour.cs#L10) · SceneLayoutSystem.cs · [1617](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L1617)

Contour reuse is local to the shape. Repeating one image at one threshold across many floats allocates two arrays and scans every decoded pixel for each new owner even if the decoded image is shared.

**Recommendation** — Share immutable contour rows by image identity, dimensions and threshold within the raster resource lifetime. Count scans and retained bytes on repeated floats.

<a id="hcsr-393"></a>

### HCSR-393 — Nested imports have a depth cap but no aggregate expansion bound

**Performance** · SceneStyleSheetPreparation.cs · [13–21](thirdparty/hcsr_newest/src/Renderer.Scene/SceneStyleSheetPreparation.cs#L13) · [42–57](thirdparty/hcsr_newest/src/Renderer.Scene/SceneStyleSheetPreparation.cs#L42)

Two imports of the next sheet at each level produce a branching expansion without a cycle. The active set prevents recursion along a path but repeated siblings invoke the resolver and append the same expanded text again.

**Recommendation** — Share parsed sheet data per resolved identity and preserve each cascade occurrence. Track cumulative work and diagnose excessive expansion. Test a diamond and a repeated chain without changing rule order.

<a id="hcsr-394"></a>

### HCSR-394 — Comment-free stylesheets are copied during rule parsing

**Performance** · SceneCssRuleSyntax.cs · [9–29](thirdparty/hcsr_newest/src/Renderer.Scene/SceneCssRuleSyntax.cs#L9) · SceneDocumentCompiler.cs · [2520–2526](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L2520) · SceneStyleSheetPreparation.cs · [25–32](thirdparty/hcsr_newest/src/Renderer.Scene/SceneStyleSheetPreparation.cs#L25)

StripCssComments always builds a full string. Sheets with imports pass through it during preparation and rule parsing. Nested body parsing can copy the same bytes at several levels.

**Recommendation** — Return the original string when there is no comment opener. Longer term share token spans between preparation and rule parsing. Measure bytes allocated with and without nested rules.

---

<a id="part-18"></a>

[Finding index](#finding-index) · [Coverage](HCSR_REVIEW_PROGRESS.md)

## Part 18 — HTML, controls, scene state, transforms and counters

**First checks** — Resize a translated element through crossed clamp bounds. Place a disabled popup row over a button, compare keyboard highlights with the option committed by Enter and send two wheel events to different panes in one frame. Check visible pixels, focus, hit targets and offsets at the first publication. These are source-level findings. Runtime impact and performance costs remain unmeasured. No builds or tests were run.

**Coverage and prior evidence** — Completed 21 files. ApplyRenderingState confirms HCSR-065, SceneRasterDensity confirms HCSR-074 and HCSR-075, and the affine branch in ExtendedLayoutComponents confirms HCSR-301. The preload reader restores raw text mode on reused style and script tags. The scene model separates topology invalidation from drawing state, and the style prototype pool keeps canonicalization scratch local to the pass. Those choices look sound. Cross-file checks do not add coverage. In Part 17, the arithmetic cross-reference in HCSR-363 refers to HCSR-336.

<a id="hcsr-395"></a>

### HCSR-395 — A valid CSS clamp can throw during transform evaluation

**High** · SceneModel.cs · [368–398](thirdparty/hcsr_newest/src/Renderer.Scene/SceneModel.cs#L368) · SceneDocumentCompiler.cs · [5350–5356](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L5350) · CssLengthExpressionParser.cs · [293–299](thirdparty/hcsr_newest/src/Renderer.Scene/CssLengthExpressionParser.cs#L293) · SceneLengthResolver.cs · [85–87](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLengthResolver.cs#L85)

For translateX(clamp(80px, 50%, 40px)), CSS gives the minimum precedence and resolves to 80px. The percentage keeps the expression dependent on the box. The transform evaluator calls Math.Clamp with min greater than max, which throws in .NET. Layout already uses the CSS ordering.

**Recommendation** — Share the layout expression evaluator. Exercise crossed bounds before and after a resize, including transform origins and motion distance, and compare paint and hit coordinates.

<a id="hcsr-396"></a>

### HCSR-396 — Disabled popup rows can pass input to controls behind them

**High** · SceneSelectPopupSystem.cs · [40–60](thirdparty/hcsr_newest/src/Renderer.Scene/SceneSelectPopupSystem.cs#L40) · [150–155](thirdparty/hcsr_newest/src/Renderer.Scene/SceneSelectPopupSystem.cs#L150) · SceneInputSystem.cs · [59–73](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L59) · [292–305](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L292) · [462–475](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L462) · ScenePaintPacket.cs · [627–647](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L627)

The popup draws a disabled option, but HitTest skips it and falls through to ordinary scene hit testing. An underlying button can receive a press that closes the popup. The wheel path can also scroll the page through the disabled row.

**Recommendation** — Separate popup coverage from option eligibility. Consume hits on disabled rows without selecting them and route wheel input to the popup owner. Test over a button and a scroller.

<a id="hcsr-397"></a>

### HCSR-397 — Direct popup painting gives no feedback for keyboard highlighting

**High** · SceneSelectPopupSystem.cs · [100–122](thirdparty/hcsr_newest/src/Renderer.Scene/SceneSelectPopupSystem.cs#L100) · ScenePaintPacket.cs · [627–647](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L627) · SceneInputSystem.cs · [572–581](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L572)

Down in an open popup changes HighlightedIndex without committing selection. The only paint read of that index is behind the diagnostic branch of a ternary. Direct painting always uses inset 5. Pressing Enter can commit an option whose highlight was never drawn.

**Recommendation** — Pass highlight state into direct row painting and invalidate both affected rows in the input frame. Check keyboard navigation, disabled options, selected state and forced colors separately.

<a id="hcsr-398"></a>

### HCSR-398 — A short viewport leaves popup rows unreachable

**High** · SceneSelectPopupSystem.cs · [21–37](thirdparty/hcsr_newest/src/Renderer.Scene/SceneSelectPopupSystem.cs#L21) · [115–120](thirdparty/hcsr_newest/src/Renderer.Scene/SceneSelectPopupSystem.cs#L115) · [155–162](thirdparty/hcsr_newest/src/Renderer.Scene/SceneSelectPopupSystem.cs#L155)

Twelve 24px rows require 288px. On a 120px viewport top clamps to zero, height remains 288px and the scroll maximum for twelve options is zero. Lower rows cannot be reached by scrolling. Width has the same position-only clamp.

**Recommendation** — Compute the visible row count and width from available screen space and use the same count for placement, navigation and scrolling. Keep the highlighted row visible when resizing.

<a id="hcsr-399"></a>

### HCSR-399 — Adjacent wheel events can move the wrong scroller

**High** · BrowserStateComponents.cs · [344–359](thirdparty/hcsr_newest/src/Renderer.Scene/BrowserStateComponents.cs#L344) · SceneInputSystem.cs · [462–475](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L462) · [901–916](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L901) · SceneSelectPopupSystem.cs · [150–162](thirdparty/hcsr_newest/src/Renderer.Scene/SceneSelectPopupSystem.cs#L150)

Two consecutive wheel inputs at different positions are combined at the last position. Opposite deltas over separate panes can cancel. Even at one position two popup ticks collapse to one because ScrollAt takes only the sign.

**Recommendation** — Preserve ordered wheel events unless target and behavior make combination equivalent. Compare a single drain with individual dispatch for two panes, a popup and a snap container.

<a id="hcsr-400"></a>

### HCSR-400 — Queue overflow can discard releases or committed text

**High** · BrowserStateComponents.cs · [335–375](thirdparty/hcsr_newest/src/Renderer.Scene/BrowserStateComponents.cs#L335) · SceneInputSystem.cs · [897–927](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L897)

At capacity with no movement or wheel event left, Enqueue removes the oldest event unconditionally. A release pending from an earlier press can disappear during a burst of key events, leaving capture active. Text and composition boundaries are equally vulnerable.

**Recommendation** — Reserve space for gesture completion and use explicit backpressure or ordered same-frame draining for nonreplaceable events. Verify capture, focus and final input text across the 256-event boundary.

<a id="hcsr-401"></a>

### HCSR-401 — Unquoted resource paths can prevent the entire document from compiling

**High** · HtmlTokenizer.cs · [197–215](thirdparty/hcsr_newest/src/Renderer.Scene/HtmlTokenizer.cs#L197) · [221–239](thirdparty/hcsr_newest/src/Renderer.Scene/HtmlTokenizer.cs#L221) · SceneDocumentCompiler.cs · [49–57](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L49) · [75–79](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L75)

In `<img src=icons/play.png>` the slash ends the value. The next attribute read fails at the slash and tokenization aborts before BuildHierarchy, including for unrelated earlier markup. A slash is legal in an unquoted HTML attribute value.

**Recommendation** — Consume slashes inside unquoted values. Recognize self-closing syntax only in the proper tag state. Compare relative, absolute and res:// paths with quoted equivalents.

<a id="hcsr-402"></a>

### HCSR-402 — Textarea and title text can become real scene elements

**High** · HtmlTokenizer.cs · [44–47](thirdparty/hcsr_newest/src/Renderer.Scene/HtmlTokenizer.cs#L44) · [74–83](thirdparty/hcsr_newest/src/Renderer.Scene/HtmlTokenizer.cs#L74) · [216–218](thirdparty/hcsr_newest/src/Renderer.Scene/HtmlTokenizer.cs#L216) · SceneDocumentCompiler.cs · [283–307](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L283) · [388–399](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L388)

In `<textarea><b>A</b></textarea>` the literal tags become nodes and the value becomes A. An ordinary less-than sign followed by a space can instead stop tokenization. Only style and script switch readers.

**Recommendation** — Add an escapable text mode for textarea and title that decodes character references and consumes only the matching end tag. Apply identical state transitions to preloaded tags.

<a id="hcsr-403"></a>

### HCSR-403 — Valid attribute names can abort scene construction

**High** · HtmlTokenizer.cs · [109–120](thirdparty/hcsr_newest/src/Renderer.Scene/HtmlTokenizer.cs#L109) · [192–215](thirdparty/hcsr_newest/src/Renderer.Scene/HtmlTokenizer.cs#L192) · SceneDocumentCompiler.cs · [51–56](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L51) · [75–79](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L75)

A valid data attribute such as data-item.id reaches the period, which ReadName refuses. The following iteration throws an attribute-name error and the document can be blank. Non-ASCII whitespace can also split an unquoted attribute unexpectedly.

**Recommendation** — Use separate HTML tag-name and attribute-name states with HTML ASCII whitespace. Compare dotted data names and nonbreaking spaces in cold and preloaded markup.

<a id="hcsr-404"></a>

### HCSR-404 — Container and font metric units silently become zero in transforms

**High** · SceneModel.cs · [368–383](thirdparty/hcsr_newest/src/Renderer.Scene/SceneModel.cs#L368) · ExtendedLayoutComponents.cs · [341–354](thirdparty/hcsr_newest/src/Renderer.Scene/ExtendedLayoutComponents.cs#L341) · [409–421](thirdparty/hcsr_newest/src/Renderer.Scene/ExtendedLayoutComponents.cs#L409) · SceneDocumentCompiler.cs · [5145–5160](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L5145) · CssLengthExpressionParser.cs · [165–181](thirdparty/hcsr_newest/src/Renderer.Scene/CssLengthExpressionParser.cs#L165) · SceneLengthResolver.cs · [57–69](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLengthResolver.cs#L57)

A child translated by 10cqw in a 500px query container should move 50px. Normalization preserves that unit but the transform switch defaults to zero. A 2ch translation and terms inside calc have the same issue. Both transform paths share this resolver.

**Recommendation** — Pass the node’s used length context to transforms and motion. Recompute on container or font changes and compare against pixel equivalents in the same frame.

<a id="hcsr-405"></a>

### HCSR-405 — Cross-scene attachment can break the canonical object index

**High** · SceneModel.cs · [186–211](thirdparty/hcsr_newest/src/Renderer.Scene/SceneModel.cs#L186) · [242–256](thirdparty/hcsr_newest/src/Renderer.Scene/SceneModel.cs#L242) · [278–289](thirdparty/hcsr_newest/src/Renderer.Scene/SceneModel.cs#L278) · [313–318](thirdparty/hcsr_newest/src/Renderer.Scene/SceneModel.cs#L313)

Two new scenes both allocate object ID 2 for their first child. Public AddChild permits moving one child beside the other. The next ObjectCount or FindObject rebuilds the index with ToDictionary and throws on duplicate keys. This concerns direct managed callers.

**Recommendation** — Keep immutable creating-scene identity on nodes and reject foreign attachments before either tree changes, or provide an import that remaps all references. Preserve same-scene reparenting.

<a id="hcsr-406"></a>

### HCSR-406 — Escape leaves a cancelled selection as the next keyboard starting point

**Medium** · SceneSelectPopupSystem.cs · [83–92](thirdparty/hcsr_newest/src/Renderer.Scene/SceneSelectPopupSystem.cs#L83) · [100–122](thirdparty/hcsr_newest/src/Renderer.Scene/SceneSelectPopupSystem.cs#L100) · SceneInputSystem.cs · [572–581](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L572)

Open on A, highlight B and press Escape. Close leaves HighlightedIndex at B although A remains selected. Down with the popup closed can now commit C. Programmatic changes can also leave the index stale.

**Recommendation** — Clear the tentative index on close and start closed navigation from live selectedness. Reconcile open highlights by option identity when options move.

<a id="hcsr-407"></a>

### HCSR-407 — Removing the last option leaves stale popup geometry

**Medium** · SceneSelectPopupSystem.cs · [16–34](thirdparty/hcsr_newest/src/Renderer.Scene/SceneSelectPopupSystem.cs#L16) · [83–91](thirdparty/hcsr_newest/src/Renderer.Scene/SceneSelectPopupSystem.cs#L83) · ScenePaintPacket.cs · [609–627](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L609)

When an open select loses all its options the empty branch clears Items alone. The paint pass still sees IsOpen and draws the shell using the previous ScreenBounds. Hidden owners also have no visibility check in this enumeration.

**Recommendation** — Close and invalidate an empty or undisplayed owner during mutation. Reset bounds, highlight and visible range. Compare removal and display changes with a fresh scene.

<a id="hcsr-408"></a>

### HCSR-408 — Popup hit rectangles include clipped option pixels

**Medium** · SceneSelectPopupSystem.cs · [34–37](thirdparty/hcsr_newest/src/Renderer.Scene/SceneSelectPopupSystem.cs#L34) · [51–57](thirdparty/hcsr_newest/src/Renderer.Scene/SceneSelectPopupSystem.cs#L51) · ScenePaintPacket.cs · [621–645](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L621)

Direct painting intersects rows with the popup content box and applies the popup contour. Hit testing uses the full row. An option can be selected by pressing on thick select padding or a clipped rounded corner.

**Recommendation** — Share content bounds and the clip test between input and drawing. Treat visible shell padding as popup chrome and test first and last rows.

<a id="hcsr-409"></a>

### HCSR-409 — Disabled option groups do not disable their rows

**Medium** · SceneDocumentCompiler.cs · [413–436](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L413) · SceneSelectPopupSystem.cs · [35–37](thirdparty/hcsr_newest/src/Renderer.Scene/SceneSelectPopupSystem.cs#L35) · [108–114](thirdparty/hcsr_newest/src/Renderer.Scene/SceneSelectPopupSystem.cs#L108) · [125–140](thirdparty/hcsr_newest/src/Renderer.Scene/SceneSelectPopupSystem.cs#L125)

An option inside a disabled optgroup inherits no disabled state in OptionState. The popup draws and navigates using only that flag, so the option can appear active and be selected.

**Recommendation** — Derive effective disabled state from the option and its group and refresh on attribute or parent changes. Preserve independent selectedness.

<a id="hcsr-410"></a>

### HCSR-410 — Multiple-select reset and activation collapse all selections to one

**Medium** · SceneHtmlElementBehaviorSystem.cs · [239–247](thirdparty/hcsr_newest/src/Renderer.Scene/SceneHtmlElementBehaviorSystem.cs#L239) · [260–271](thirdparty/hcsr_newest/src/Renderer.Scene/SceneHtmlElementBehaviorSystem.cs#L260) · SceneSelectPopupSystem.cs · [134–144](thirdparty/hcsr_newest/src/Renderer.Scene/SceneSelectPopupSystem.cs#L134) · SceneMutationSystem.cs · [170–198](thirdparty/hcsr_newest/src/Renderer.Scene/SceneMutationSystem.cs#L170)

A multiple select with two default-selected options resets to the first eligible default. The shared SelectOption loop writes a single selected index. Reset also skips disabled defaults even when authored as selected. This extends the initialization evidence in HCSR-267.

**Recommendation** — Restore the full default-selected set on reset and support multi-selection gestures separately from scalar value assignment. Check :checked styles, visible labels and selected indices.

<a id="hcsr-411"></a>

### HCSR-411 — Validation can disagree with styling and block optional fields

**Medium** · SceneHtmlElementBehaviorSystem.cs · [153–168](thirdparty/hcsr_newest/src/Renderer.Scene/SceneHtmlElementBehaviorSystem.cs#L153) · [194–228](thirdparty/hcsr_newest/src/Renderer.Scene/SceneHtmlElementBehaviorSystem.cs#L194) · SceneHtmlSelectorState.cs · [22–30](thirdparty/hcsr_newest/src/Renderer.Scene/SceneHtmlSelectorState.cs#L22) · SceneDocumentCompiler.cs · [3087–3090](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L3087) · [3153–3165](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L3153)

An empty optional input with minlength 3 or pattern [A-Z]+ can match :valid and still block submission. Submission also checks readonly required controls that CSS excludes. A malformed email can fail submission while matching :valid.

**Recommendation** — Use one eligibility and constraint evaluator for selectors and submission. Skip irrelevant empty-value constraints, honor dirty state and focus only an eligible unhandled invalid control.

<a id="hcsr-412"></a>

### HCSR-412 — Unnamed radios share validity despite independent checkedness

**Medium** · SceneHtmlElementBehaviorSystem.cs · [199–208](thirdparty/hcsr_newest/src/Renderer.Scene/SceneHtmlElementBehaviorSystem.cs#L199) · [295–311](thirdparty/hcsr_newest/src/Renderer.Scene/SceneHtmlElementBehaviorSystem.cs#L295)

The radio group helper requires a nonempty name, but required validation compares equal names including the empty string. Checking a second unnamed radio can satisfy an unrelated required one in the same form.

**Recommendation** — Check the control’s own checked state first, then use the same nonempty group test for validation and activation. Cover separate owners and absent names.

<a id="hcsr-413"></a>

### HCSR-413 — Labels can focus disabled controls

**Medium** · SceneHtmlElementBehaviorSystem.cs · [28–39](thirdparty/hcsr_newest/src/Renderer.Scene/SceneHtmlElementBehaviorSystem.cs#L28) · SceneInputSystem.cs · [492–497](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L492) · [516–539](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L516)

A label associated with a disabled input calls ChangeFocus and dispatches click before the recursive activation sees Disabled. The previous field can blur and the disabled one can receive focus styling.

**Recommendation** — Check effective eligibility before forwarding focus and activation. Compare a direct click with a label click inside a disabled fieldset, including the first legend exemption.

<a id="hcsr-414"></a>

### HCSR-414 — A secondary summary can toggle its ancestor details

**Medium** · SceneDocumentCompiler.cs · [564–566](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L564) · SceneHtmlElementBehaviorSystem.cs · [11–20](thirdparty/hcsr_newest/src/Renderer.Scene/SceneHtmlElementBehaviorSystem.cs#L11) · [42–45](thirdparty/hcsr_newest/src/Renderer.Scene/SceneHtmlElementBehaviorSystem.cs#L42) · [273–282](thirdparty/hcsr_newest/src/Renderer.Scene/SceneHtmlElementBehaviorSystem.cs#L273) · UserAgentStyleProfile.cs · [19–25](thirdparty/hcsr_newest/src/Renderer.Scene/UserAgentStyleProfile.cs#L19) · [57](thirdparty/hcsr_newest/src/Renderer.Scene/UserAgentStyleProfile.cs#L57)

Rendering preserves only the first direct summary when closed. Behavior assigns the nearest details owner to any summary. In an open details, a second or nested summary can therefore collapse the group.

**Recommendation** — Derive disclosure behavior and default marker styling from the same first-direct-summary predicate. Re-evaluate after insertion and reordering.

<a id="hcsr-415"></a>

### HCSR-415 — Reset can leave the document selection out of sync

**Medium** · SceneHtmlElementBehaviorSystem.cs · [248–256](thirdparty/hcsr_newest/src/Renderer.Scene/SceneHtmlElementBehaviorSystem.cs#L248) · BrowserStateComponents.cs · [548–562](thirdparty/hcsr_newest/src/Renderer.Scene/BrowserStateComponents.cs#L548) · SceneTextEditingSystem.cs · [242–255](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextEditingSystem.cs#L242) · [265–270](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextEditingSystem.cs#L265)

The reset handler directly changes the editor range without publishing the root range. If a focused editor is reset while its value already equals the default, SetFormValue may also report no change. The caret can move in state without invalidating the visible selection.

**Recommendation** — Route reset through the shared selection update and publish the root range only for the focused editor. Test a selection-only reset and an active composition.

<a id="hcsr-416"></a>

### HCSR-416 — Range resets can show a different value from the live control

**Medium** · SceneDocumentCompiler.cs · [869–881](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L869) · SceneHtmlElementBehaviorSystem.cs · [248–255](thirdparty/hcsr_newest/src/Renderer.Scene/SceneHtmlElementBehaviorSystem.cs#L248) · SceneRangePaint.cs · [61–67](thirdparty/hcsr_newest/src/Renderer.Scene/SceneRangePaint.cs#L61)

An input range without a value starts at its midpoint but stores an empty default. After reset the live value is empty while paint independently substitutes the midpoint. The host can read or submit an empty value for a visible 50% slider.

**Recommendation** — Use one range sanitization routine for initial state, mutation and reset, including step alignment. Paint the resulting value and compare with host readback.

<a id="hcsr-417"></a>

### HCSR-417 — Vertical sliders still paint and respond horizontally

**Medium** · SceneRangePaint.cs · [12–18](thirdparty/hcsr_newest/src/Renderer.Scene/SceneRangePaint.cs#L12) · [52–71](thirdparty/hcsr_newest/src/Renderer.Scene/SceneRangePaint.cs#L52) · [79–82](thirdparty/hcsr_newest/src/Renderer.Scene/SceneRangePaint.cs#L79) · SceneInputSystem.cs · [761–768](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L761)

For a vertical writing mode the painter always changes thumb X and the pointer path reads local.X. Dragging along a tall slider’s Y axis leaves the value unchanged. RTL merely reverses the X ratio.

**Recommendation** — Derive the physical axis, start edge and usable travel once. Use that geometry for track fill, thumb and pointer mapping in each writing mode.

<a id="hcsr-418"></a>

### HCSR-418 — Slider percentage heights resolve against width

**Medium** · SceneRangePaint.cs · [24–31](thirdparty/hcsr_newest/src/Renderer.Scene/SceneRangePaint.cs#L24) · [52–56](thirdparty/hcsr_newest/src/Renderer.Scene/SceneRangePaint.cs#L52) · [79–82](thirdparty/hcsr_newest/src/Renderer.Scene/SceneRangePaint.cs#L79) · SceneDocumentCompiler.cs · [4930–4939](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L4930)

PartLength uses bounds.Width for every property. A 50% track height on a 200 by 20 control can resolve to 100px. The same issue affects thumb height, and only the first radius component is retained.

**Recommendation** — Resolve against the appropriate part containing box and axis. Check asymmetric bounds and compare equivalent pixel and percentage styles.

<a id="hcsr-419"></a>

### HCSR-419 — Image submit inputs bypass image loading and activation

**Medium** · SceneDocumentCompiler.cs · [680–712](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L680) · [920–930](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L920) · SceneHtmlElementBehaviorSystem.cs · [71–106](thirdparty/hcsr_newest/src/Renderer.Scene/SceneHtmlElementBehaviorSystem.cs#L71) · SceneNativeControlPaint.cs · [45](thirdparty/hcsr_newest/src/Renderer.Scene/SceneNativeControlPaint.cs#L45)

An input of type image is attached as FormControl with an Other reference and no ImageResourceState. The native control whitelist excludes it and activation has no Image branch. A graphical submit button can lose both its picture and normal action.

**Recommendation** — Route its image through the existing replaced-image resource path while retaining form behavior. Test intrinsic sizing, alt fallback and activation coordinates.

<a id="hcsr-420"></a>

### HCSR-420 — Enter can submit a form through the wrong default action

**Medium** · SceneInputSystem.cs · [587–592](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L587) · SceneHtmlElementBehaviorSystem.cs · [118–130](thirdparty/hcsr_newest/src/Renderer.Scene/SceneHtmlElementBehaviorSystem.cs#L118) · [142–145](thirdparty/hcsr_newest/src/Renderer.Scene/SceneHtmlElementBehaviorSystem.cs#L142) · SceneDocumentCompiler.cs · [863–866](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L863) · [920–923](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L920)

ImplicitSubmit searches for the first enabled Submit, skipping a disabled first submitter and ordinary buttons with omitted type. If none matches it submits directly even with multiple blocking text fields. A default button’s click handler can be skipped.

**Recommendation** — Determine the first default submitter in tree order using effective button type, then test disabledness. Apply the blocking-field rule only when none exists.

<a id="hcsr-421"></a>

### HCSR-421 — A form intent can lose the activated submitter and selected values

**Medium** · SceneHtmlElementBehaviorSystem.cs · [171–177](thirdparty/hcsr_newest/src/Renderer.Scene/SceneHtmlElementBehaviorSystem.cs#L171) · [322–335](thirdparty/hcsr_newest/src/Renderer.Scene/SceneHtmlElementBehaviorSystem.cs#L322) · BrowserStateComponents.cs · [487–505](thirdparty/hcsr_newest/src/Renderer.Scene/BrowserStateComponents.cs#L487) · SceneDocumentCompiler.cs · [454–456](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L454)

Two named submit buttons with different values produce the same serialized fields because all submitters are excluded. A multiple select emits only control.Value, and a select with no selected options can emit a spurious empty field. Submitter action and method overrides are ignored.

**Recommendation** — Build an ordered successful-entry list using the actual submitter and selected enabled options. Check duplicate keys, disabled groups and per-button overrides in the host intent.

<a id="hcsr-422"></a>

### HCSR-422 — Leading line feeds alter preformatted text and textarea values

**Medium** · HtmlTokenizer.cs · [49–54](thirdparty/hcsr_newest/src/Renderer.Scene/HtmlTokenizer.cs#L49) · [242–250](thirdparty/hcsr_newest/src/Renderer.Scene/HtmlTokenizer.cs#L242) · SceneDocumentCompiler.cs · [283–290](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L283) · [388–399](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L388) · UserAgentStyleProfile.cs · [72–73](thirdparty/hcsr_newest/src/Renderer.Scene/UserAgentStyleProfile.cs#L72) · [105](thirdparty/hcsr_newest/src/Renderer.Scene/UserAgentStyleProfile.cs#L105)

A newline immediately after a pre or textarea start tag survives as text. It can add a blank first line, shift the caret and become part of the default control value. HTML ignores that first line feed.

**Recommendation** — Drop exactly one immediately following line feed in the relevant HTML construction states. Test CRLF normalization, two leading newlines and a preceding space.

<a id="hcsr-423"></a>

### HCSR-423 — Raw text terminates on an end-tag prefix

**Medium** · HtmlTokenizer.cs · [252–263](thirdparty/hcsr_newest/src/Renderer.Scene/HtmlTokenizer.cs#L252) · SceneDocumentCompiler.cs · [313–318](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L313)

A style string containing the literal text `</stylesheet>` stops the raw reader at `</style`. The resulting end tag mismatches the stack and can prevent the remaining document from being styled.

**Recommendation** — Require a legal delimiter after the matching name and keep searching on a prefix mismatch. Test mixed case and near matches in both style and script bodies.

<a id="hcsr-424"></a>

### HCSR-424 — HTML character reference decoding uses a smaller legacy vocabulary

**Medium** · HtmlTokenizer.cs · [239–249](thirdparty/hcsr_newest/src/Renderer.Scene/HtmlTokenizer.cs#L239) · [269–275](thirdparty/hcsr_newest/src/Renderer.Scene/HtmlTokenizer.cs#L269)

The tokenizer delegates all references to WebUtility.HtmlDecode. Modern HTML names such as `&ThinSpace;` and `&NotEqualTilde;` can remain literal, changing glyph widths and wrapping. The same decoder is used inside attributes and ordinary text.

**Recommendation** — Use a complete HTML named-reference table with context-specific rules and numeric replacement handling. Compare glyphs, attribute strings and line breaks for multi-code-point entities.

<a id="hcsr-425"></a>

### HCSR-425 — Omitted-tag repair can change unrelated balanced subtrees

**Medium** · HtmlOmittedTags.cs · [28–49](thirdparty/hcsr_newest/src/Renderer.Scene/HtmlOmittedTags.cs#L28) · [55–65](thirdparty/hcsr_newest/src/Renderer.Scene/HtmlOmittedTags.cs#L55) · [91–112](thirdparty/hcsr_newest/src/Renderer.Scene/HtmlOmittedTags.cs#L91) · [116–127](thirdparty/hcsr_newest/src/Renderer.Scene/HtmlOmittedTags.cs#L116) · SceneDocumentCompiler.cs · [313–318](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L313)

The global balance shortcut leaves `<p><div>X</div></p>` nested. Append an unrelated list with an omitted li end tag and the repair path closes p before div. The original closing p can then abort hierarchy building. This is inconsistent recovery for nonconforming nesting.

**Recommendation** — Use the same local repair rules regardless of unrelated omissions, or consistently diagnose unsupported nesting. Compare the prefix with and without the trailing list.

<a id="hcsr-426"></a>

### HCSR-426 — Subpixel perspective distances can produce excessive projection

**Medium** · ExtendedLayoutComponents.cs · [376–384](thirdparty/hcsr_newest/src/Renderer.Scene/ExtendedLayoutComponents.cs#L376) · SceneDocumentCompiler.cs · [3357–3364](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L3357) · [5327–5331](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L5327) · SceneViewportSystem.cs · [438–448](thirdparty/hcsr_newest/src/Renderer.Scene/SceneViewportSystem.cs#L438)

A 0.25px perspective uses an M34 of -4. CSS requires an effective minimum of 1px for rendering. A zero distance can instead disable perspective. Both the transform function and parent property have independent handling.

**Recommendation** — Keep none distinct from zero and clamp valid distances at projection time. Compare 0px, 0.25px and 1px with a small Z translation.

<a id="hcsr-427"></a>

### HCSR-427 — Tiny nonzero rotation axes are discarded

**Medium** · SceneDocumentCompiler.cs · [5305–5312](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L5305) · ExtendedLayoutComponents.cs · [363–366](thirdparty/hcsr_newest/src/Renderer.Scene/ExtendedLayoutComponents.cs#L363)

rotate3d(0,0,0.0001,90deg) has a normalizable Z axis. Its squared length is below the parser cutoff, so the rotation is dropped. Scaling a direction vector should preserve orientation.

**Recommendation** — Normalize finite nonzero axes robustly by scaling with the largest absolute component. Handle a zero vector separately and compare against a unit Z axis.

<a id="hcsr-428"></a>

### HCSR-428 — Projected popup corners behind the viewer enter the screen bounds

**Medium** · ExtendedLayoutComponents.cs · [450–455](thirdparty/hcsr_newest/src/Renderer.Scene/ExtendedLayoutComponents.cs#L450) · SceneSelectPopupSystem.cs · [175–189](thirdparty/hcsr_newest/src/Renderer.Scene/SceneSelectPopupSystem.cs#L175)

Project divides by negative W and substitutes 1 near zero. The popup takes extrema of four such points. A transformed select crossing the perspective plane can acquire a mirrored or extreme popup anchor. Visual extent depends on the surrounding clipping path.

**Recommendation** — Clip the owner polygon in homogeneous coordinates before projection and skip a fully clipped owner. Compare popup bounds and pointer targets while rotating through the near plane.

<a id="hcsr-429"></a>

### HCSR-429 — One valid filter function can erase an entire effect chain

**Medium** · SceneBackdropEffect.cs · [52–75](thirdparty/hcsr_newest/src/Renderer.Scene/SceneBackdropEffect.cs#L52) · [79–92](thirdparty/hcsr_newest/src/Renderer.Scene/SceneBackdropEffect.cs#L79) · ScenePaintPacket.cs · [286](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L286) · [726](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L726) · [1469](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L1469)

Backdrop drop-shadow is admitted only for foreground filters. In backdrop-filter: blur(4px) drop-shadow(1px 2px black), the second operation returns an empty list and removes the blur too. Foreground drop-shadow also rejects a length expressed as calc even though blur uses the length parser.

**Recommendation** — Share typed filter validation and support across foreground and backdrop execution. Resolve calculated offsets before building operations. If a capability is unavailable, preserve the earlier supported declaration at cascade time.

<a id="hcsr-430"></a>

### HCSR-430 — Column rules consume unresolved length magnitudes

**Medium** · SceneDocumentCompiler.cs · [3997–4004](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L3997) · [5192–5197](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L5192) · SceneModel.cs · [565–576](thirdparty/hcsr_newest/src/Renderer.Scene/SceneModel.cs#L565) · SceneLayoutSystem.cs · [4855–4858](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L4855) · SceneColumnRulePaint.cs · [11–20](thirdparty/hcsr_newest/src/Renderer.Scene/SceneColumnRulePaint.cs#L11)

A column-rule-width of 1ch can become 1px. An expression retained as SceneLength.Expression has a numeric Value of zero, causing layout to omit the rule entirely. The rasterizer receives only the resulting physical box.

**Recommendation** — Retain the typed rule width until font and container metrics are available. Compare 1ch and calc(1ch + 1px) to measured pixel equivalents after font changes.

<a id="hcsr-431"></a>

### HCSR-431 — Dashed column rules can fail to advance at float precision

**High** · SceneColumnRulePaint.cs · [27–42](thirdparty/hcsr_newest/src/Renderer.Scene/SceneColumnRulePaint.cs#L27) · SceneLayoutSystem.cs · [4855–4858](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutSystem.cs#L4855) · SceneModel.cs · [590–594](thirdparty/hcsr_newest/src/Renderer.Scene/SceneModel.cs#L590)

The mark loop uses repeated float addition. For a very thin positive rule the step can be smaller than half an ULP of the current offset before reaching the end. For example, a dotted thickness of 0.000001px advances by about 0.000003px and can stall by 64px. Geometry allocation can exhaust memory sooner. This is a numerical risk, not a measured hang.

**Recommendation** — Use bounded index-based generation over visible tile extents and an analytic coverage path for subpixel periods. Check termination, memory and integrated opacity at low and high zoom.

<a id="hcsr-432"></a>

### HCSR-432 — Quoted list markers can be interpreted as counter style names

**Medium** · SceneCounterStyles.cs · [17–22](thirdparty/hcsr_newest/src/Renderer.Scene/SceneCounterStyles.cs#L17) · [123–146](thirdparty/hcsr_newest/src/Renderer.Scene/SceneCounterStyles.cs#L123) · SceneGeneratedContentGrammar.cs · [5–10](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGeneratedContentGrammar.cs#L5) · SceneDocumentCompiler.cs · [2188–2199](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L2188) · CssValues.cs · [24–26](thirdparty/hcsr_newest/src/Renderer.Scene/CssValues.cs#L24)

The formatter looks up CounterWord before checking for a string literal. A quoted list-style-type of "decimal" can resolve the built-in numeric format when the marker builder calls FormatCounter. The same collision is possible with a named author style.

**Recommendation** — Dispatch literal strings before looking up identifiers. Compare quoted built-in names, quoted custom names and unquoted styles through the marker entry point.

<a id="hcsr-433"></a>

### HCSR-433 — Extending an algorithmic counter style can discard the custom style

**Medium** · SceneCounterStyles.cs · [210–218](thirdparty/hcsr_newest/src/Renderer.Scene/SceneCounterStyles.cs#L210) · [299–305](thirdparty/hcsr_newest/src/Renderer.Scene/SceneCounterStyles.cs#L299) · [364–375](thirdparty/hcsr_newest/src/Renderer.Scene/SceneCounterStyles.cs#L364)

The built-in Ethiopic and Chinese formats use a special algorithm with empty numeric symbols. An author style extending ethiopic-numeric with a custom suffix inherits that format, then fails the ordinary two-symbol validation and disappears from the compiled dictionary.

**Recommendation** — Validate symbol counts only for algorithms that consume those arrays. Test extensions of Ethiopic and Chinese styles with prefix, suffix and range overrides.

<a id="hcsr-434"></a>

### HCSR-434 — Every pointer hit checks the entire tree for open popups

**Performance** · SceneSelectPopupSystem.cs · [40–60](thirdparty/hcsr_newest/src/Renderer.Scene/SceneSelectPopupSystem.cs#L40) · [69–80](thirdparty/hcsr_newest/src/Renderer.Scene/SceneSelectPopupSystem.cs#L69) · [94–98](thirdparty/hcsr_newest/src/Renderer.Scene/SceneSelectPopupSystem.cs#L94) · SceneInputSystem.cs · [59–63](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L59) · [292–297](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L292) · [462–475](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L462)

HitTest walks every scene object even when no select exists. Wheel dispatch performs this search in the initial hit test and again in ScrollAt. A pointer press also calls CloseAll across the full scene.

**Recommendation** — Maintain the active popup owner in scene state, updated on open, close and detach. Preserve ordering if several owners are permitted. Measure pointer misses on pages without selects.

<a id="hcsr-435"></a>

### HCSR-435 — An open popup rebuilds every option list for small input changes

**Performance** · SceneSelectPopupSystem.cs · [16–37](thirdparty/hcsr_newest/src/Renderer.Scene/SceneSelectPopupSystem.cs#L16) · [100–144](thirdparty/hcsr_newest/src/Renderer.Scene/SceneSelectPopupSystem.cs#L100) · [150–167](thirdparty/hcsr_newest/src/Renderer.Scene/SceneSelectPopupSystem.cs#L150) · SceneMutationSystem.cs · [170–186](thirdparty/hcsr_newest/src/Renderer.Scene/SceneMutationSystem.cs#L170) · ScenePaintPacket.cs · [609–613](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L609)

Only twelve rows can appear, yet geometry materializes every descendant option. A wheel step re-collects options for the maximum and for updated geometry. Closed movement through Select and SelectOption repeats collection again.

**Recommendation** — Share one ordered option index per select topology. Read live flags and calculate only the visible rows. Reuse geometry until viewport, owner placement or visible range changes.

<a id="hcsr-436"></a>

### HCSR-436 — Element ID references can turn semantic updates quadratic

**Performance** · SceneModel.cs · [258–265](thirdparty/hcsr_newest/src/Renderer.Scene/SceneModel.cs#L258) · SceneTextSemanticsSystem.cs · [24–33](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextSemanticsSystem.cs#L24) · [176–188](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextSemanticsSystem.cs#L176) · SceneDocumentCompiler.cs · [556–562](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L556)

FindElementById scans tree order on each call. A page with many labels pointing to controls near its end repeatedly traverses the same prefix. Accessibility setup resolves the same reference lists for dependency tracking, text and IDs.

**Recommendation** — Build a first-in-tree-order ID map for the pass or topology revision and update it on ID changes. Share resolved references within the pass. Test duplicate IDs and same-frame moves.

<a id="hcsr-437"></a>

### HCSR-437 — Required radio checks rescan the document per group member

**Performance** · SceneHtmlElementBehaviorSystem.cs · [155–156](thirdparty/hcsr_newest/src/Renderer.Scene/SceneHtmlElementBehaviorSystem.cs#L155) · [199–206](thirdparty/hcsr_newest/src/Renderer.Scene/SceneHtmlElementBehaviorSystem.cs#L199) · [295–301](thirdparty/hcsr_newest/src/Renderer.Scene/SceneHtmlElementBehaviorSystem.cs#L295)

Submitting a form with many required radios and no checked member runs a whole-scene search for every required radio. Selecting one also visits every object, even across unrelated forms.

**Recommendation** — Group by current form owner and nonempty name after ownership resolution. Compute checkedness once per group in the validation pass. Measure nodes visited before and after a group move.

<a id="hcsr-438"></a>

### HCSR-438 — Text history is bounded by edit count alone

**Performance** · BrowserStateComponents.cs · [564–609](thirdparty/hcsr_newest/src/Renderer.Scene/BrowserStateComponents.cs#L564) · SceneTextEditingSystem.cs · [173–185](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextEditingSystem.cs#L173) · [194–201](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextEditingSystem.cs#L194) · [223–229](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextEditingSystem.cs#L223)

Each remembered edit retains an entire previous string. A million UTF-16 code units across 100 distinct snapshots can retain roughly 200 MB of character data alone. Composition updates add further history entries. This estimate excludes explicit sharing and object overhead.

**Recommendation** — Coalesce one composition into one edit, bound retained bytes and use range deltas or shared immutable text for large controls. Verify undo selection and composition cancellation.

<a id="hcsr-439"></a>

### HCSR-439 — Counter style extension chains can take cubic compilation work

**Performance** · SceneCounterStyles.cs · [239–246](thirdparty/hcsr_newest/src/Renderer.Scene/SceneCounterStyles.cs#L239) · [264–277](thirdparty/hcsr_newest/src/Renderer.Scene/SceneCounterStyles.cs#L264) · [288–305](thirdparty/hcsr_newest/src/Renderer.Scene/SceneCounterStyles.cs#L288)

Each selected name starts a fresh recursive resolution. At every extends edge, CounterExtensionCycle walks the remaining chain with a fresh dictionary. For N names in one chain the summed suffix walks are cubic. Deep fallback resolution also consumes the call stack.

**Recommendation** — Classify cycles once and memoize resolved formats in dependency order. Preserve the decimal fallback for cycle members. Count descriptor visits on long chains and shared bases.

<a id="hcsr-440"></a>

### HCSR-440 — Mixed image and text counters repeatedly copy growing strings

**Performance** · SceneCounterStyles.cs · [99–121](thirdparty/hcsr_newest/src/Renderer.Scene/SceneCounterStyles.cs#L99) · [165–180](thirdparty/hcsr_newest/src/Renderer.Scene/SceneCounterStyles.cs#L165) · [337–343](thirdparty/hcsr_newest/src/Renderer.Scene/SceneCounterStyles.cs#L337)

One image symbol enables run construction for every symbol. Consecutive text symbols are then merged by string concatenation alongside the existing StringBuilder. Long padding followed by an image suffix repeatedly copies the entire text prefix.

**Recommendation** — Accumulate contiguous text with a builder and flush once per image boundary. Avoid grapheme measurement when padding is zero. Compare mixed marker runs and allocated bytes.

<a id="hcsr-441"></a>

### HCSR-441 — Built-in counter symbols are reconstructed per marker

**Performance** · SceneCounterStyles.cs · [85–100](thirdparty/hcsr_newest/src/Renderer.Scene/SceneCounterStyles.cs#L85) · [138–140](thirdparty/hcsr_newest/src/Renderer.Scene/SceneCounterStyles.cs#L138) · [187–205](thirdparty/hcsr_newest/src/Renderer.Scene/SceneCounterStyles.cs#L187) · [226–236](thirdparty/hcsr_newest/src/Renderer.Scene/SceneCounterStyles.cs#L226)

For non-fast-path styles such as lower-greek or hiragana, each marker can rebuild an immutable format and one symbol object per alphabet character. The static additive catalog already avoids this work for other styles.

**Recommendation** — Reuse immutable built-in formats by canonical name after checking author definitions. Measure allocations on a long ordered list and retain per-document overrides.

<a id="hcsr-442"></a>

### HCSR-442 — Fieldset legend clipping allocates for individual triangles and clip planes

**Performance** · SceneFieldsetGeometry.cs · [15–54](thirdparty/hcsr_newest/src/Renderer.Scene/SceneFieldsetGeometry.cs#L15)

Each border triangle creates an array even on the outside fast path. Intersecting triangles also create four region copies and replacement lists for each clip plane. Rounded fieldsets make the cost sensitive to tessellation.

**Recommendation** — Test coordinates directly before allocating and reuse two bounded polygon buffers for clipping. Compare interpolated border colors, corners and allocations on repeated legend changes.

<a id="hcsr-443"></a>

### HCSR-443 — Deep tree construction repeatedly walks the ancestor chain

**Performance** · SceneModel.cs · [98–102](thirdparty/hcsr_newest/src/Renderer.Scene/SceneModel.cs#L98) · [186–210](thirdparty/hcsr_newest/src/Renderer.Scene/SceneModel.cs#L186) · [234–238](thirdparty/hcsr_newest/src/Renderer.Scene/SceneModel.cs#L234) · SceneDocumentCompiler.cs · [283–309](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L283)

Inserting each fresh child walks its parent chain for cycle prevention and again to locate the scene owner. Building a chain of N nested elements performs quadratic ancestor work before style resolution. The cycle check remains important for general reparenting.

**Recommendation** — Use a checked construction path for newly created detached leaves and invalidate topology once per construction batch. Keep cycle and ownership checks on general moves. Measure ancestor steps at increasing depth.

---

<a id="part-19"></a>

[Finding index](#finding-index) · [Coverage](HCSR_REVIEW_PROGRESS.md)

## Part 19 — Scene state, native submission, profiling and managed rendering

**First checks** — Switch between two selects in one publication and close the second. Move a radio out of a parent before clearing it. Compare each incremental result to a fresh scene within the same frame. In the managed viewer, load two same-named fonts from different directories and retry the previous packet after atlas exhaustion. These are static findings. No builds, runtime tests or timing measurements were performed.

**Coverage** — Completed 33 files. The managed viewer and validation paths have separate labels because their behavior does not establish a Godot runtime defect. The submission input comparison checks the memory slices, and the surface transfer checks exclusive ownership. Both are useful safeguards to preserve. Cross-file checks do not add coverage.

<a id="hcsr-444"></a>

### HCSR-444 — Switching popups can leave the next appearance edit pointing past its range

**High, conditional** · SceneSubmissionPlan.cs · [35–47](thirdparty/hcsr_newest/src/Renderer.Scene/SceneSubmissionPlan.cs#L35) · [63–66](thirdparty/hcsr_newest/src/Renderer.Scene/SceneSubmissionPlan.cs#L63) · ScenePaintPacket.cs · [400–414](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L400) · [424–434](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L424) · [450–478](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L450) · [551–557](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L551)

If a local update accepts closing A and opening B together, both edits have ordinal int.MaxValue. With 100 document surfaces and four for A, B records start 104. Removing A moves B to 100. ShiftSurface counts only strictly earlier ordinals, so the saved start stays 104. A later close can address the wrong surface or exceed DrawForSurface. The arithmetic is verified. Whether the combination survives all structural fallback guards needs a trace.

**Recommendation** — Rebuild the popup suffix ranges together or rebuild the packet synchronously on multiple popup edits. Compare a switch followed by a highlight and close against fresh packets.

<a id="hcsr-445"></a>

### HCSR-445 — Queued radio reads can lose a surviving moved control

**High** · QueuedRadioGroups.cs · [23–25](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/QueuedRadioGroups.cs#L23) · [44–45](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/QueuedRadioGroups.cs#L44) · [60–68](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/QueuedRadioGroups.cs#L60) · [111–119](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/QueuedRadioGroups.cs#L111) · Exports.cs · [1120–1132](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.cs#L1120) · [1216–1220](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.cs#L1216)

Move an unchecked radio from P to Q, replace the contents of P, then check the radio before stepping. The preview updates a parent overlay but walks the original P.Children when marking removals. It drops the moved radio, ignores its check and can return its old live value.

**Recommendation** — Enumerate effective children in transaction order. Test moving both into and out of a cleared parent and compare reads immediately before and after commit.

<a id="hcsr-446"></a>

### HCSR-446 — Separate stylesheet directories can share the wrong font

**High, managed viewer** · NativeSceneTextShaper.cs · [26–29](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneTextShaper.cs#L26) · [380–406](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneTextShaper.cs#L380) · [409–419](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneTextShaper.cs#L409)

Two sheets define different families using the relative URL font.ttf. Discovery resolves distinct paths but registration keys only on the original reference. The second family reuses the first face including its metrics. Collection indices are also absent from that key.

**Recommendation** — Key the physical face by resolved asset identity and face index. Keep descriptor metadata separate and test both load orders.

<a id="hcsr-447"></a>

### HCSR-447 — Failed atlas preparation can invalidate the last successful packet

**High, managed viewer** · InteractivePaintAtlas.cs · [53–95](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractivePaintAtlas.cs#L53) · [103–106](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractivePaintAtlas.cs#L103) · [180–196](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractivePaintAtlas.cs#L180) · RasterAtlas.cs · [79–82](thirdparty/hcsr_newest/src/Renderer.Scene/RasterAtlas.cs#L79) · [122](thirdparty/hcsr_newest/src/Renderer.Scene/RasterAtlas.cs#L122)

Prepare A, then prepare B with disjoint assets that exceed capacity. A can lose allocations and the draw array can already belong to B when Pack throws. The packet field still says A. With no pending work, retrying A can hit the identity shortcut and retain partial B state.

**Recommendation** — Invalidate reuse before mutation and reset partial state on failure, or commit a staged set atomically. Force a failed replacement then render A again with a fresh atlas as control.

<a id="hcsr-448"></a>

### HCSR-448 — Queued form lookup can choose the wrong radio owner

**Medium** · QueuedRadioGroups.cs · [88–108](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/QueuedRadioGroups.cs#L88) · SceneModel.cs · [258–265](thirdparty/hcsr_newest/src/Renderer.Scene/SceneModel.cs#L258)

Give a later form the same ID as an earlier form. Staged attributes win before live lookup, regardless of tree order. If the first match is removed or renamed, lookup can also stop without trying the second. An explicit form reference then changes which peer is unchecked.

**Recommendation** — Resolve the first surviving match in effective document order. Include a duplicate ID that exists only during a queued edit.

<a id="hcsr-449"></a>

### HCSR-449 — Vertical orientation can split an emoji from its variation selector

**Medium** · SceneVerticalOrientation.g.cs · [60–62](thirdparty/hcsr_newest/src/Renderer.Scene/SceneVerticalOrientation.g.cs#L60) · [72–75](thirdparty/hcsr_newest/src/Renderer.Scene/SceneVerticalOrientation.g.cs#L72) · [102–112](thirdparty/hcsr_newest/src/Renderer.Scene/SceneVerticalOrientation.g.cs#L102) · SceneTextShapingSystem.cs · [651–672](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextShapingSystem.cs#L651)

In mixed vertical text U+2764 is upright while U+FE0F falls between upright ranges. The orientation change creates two shaping spans inside one heart emoji. A selector isolated from the base cannot choose its emoji presentation.

**Recommendation** — Choose orientation per grapheme cluster and keep selectors and joiners with the base. Inspect both glyph IDs and advance.

<a id="hcsr-450"></a>

### HCSR-450 — Kana transforms silently leave text unchanged

**Medium** · LayoutComponents.cs · [376–384](thirdparty/hcsr_newest/src/Renderer.Scene/LayoutComponents.cs#L376) · SceneDocumentCompiler.cs · [4432–4441](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L4432) · SceneTextShapingSystem.cs · [524–537](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextShapingSystem.cs#L524) · [561–571](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextShapingSystem.cs#L561)

The compiler selects full-size-kana but the shaper falls through to the source string. Small ぁ stays small. Full-width converts ASCII and space only, leaving halfwidth ｶ unchanged. A single enum also cannot represent uppercase combined with full-width.

**Recommendation** — Represent compatible transforms independently and apply Unicode width and kana mappings before measuring, preserving source offsets.

<a id="hcsr-451"></a>

### HCSR-451 — Capitalization restarts inside words at inline boundaries

**Medium** · SceneTextShapingSystem.cs · [115–118](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextShapingSystem.cs#L115) · [540–557](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextShapingSystem.cs#L540)

With capitalize on a parent, hel<span>lo</span> can shape as HelLo. Every call starts a new word and only whitespace resets the flag. Changing markup can change glyphs and widths without changing the text.

**Recommendation** — Determine word starts across the inline text stream with Unicode boundaries and reuse them during node shaping.

<a id="hcsr-452"></a>

### HCSR-452 — Native and managed language-sensitive casing can disagree

**Medium** · SceneTextShapingSystem.cs · [524–535](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextShapingSystem.cs#L524)

[Native project](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Hcsr.Scene.Native.csproj#L9) enables invariant globalization. A Turkish language request can fall back to invariant casing, producing I for i where a culture-enabled viewer produces İ. Language tags can also trigger repeated exception handling.

**Recommendation** — Use the same language-aware case mapping in both hosts. Test Turkish casing and measure the resulting line breaks in the published native library.

<a id="hcsr-453"></a>

### HCSR-453 — Property normalization strips characters from decoded custom names

**Medium** · CssDeclarationSyntax.cs · [35–40](thirdparty/hcsr_newest/src/Renderer.Scene/CssDeclarationSyntax.cs#L35) · StyleSchema.cs · [8–19](thirdparty/hcsr_newest/src/Renderer.Scene/StyleSchema.cs#L8)

The parser passes the decoded identifier into Trim. A name ending in an escaped space such as --theme\20 can collapse onto --theme. A nonbreaking space is also valid identifier content and lies outside CSS syntax whitespace.

**Recommendation** — Trim syntax whitespace only before tokenization and preserve the decoded custom name exactly. Test distinct values and var references.

<a id="hcsr-454"></a>

### HCSR-454 — Font fallback can split combining and emoji sequences

**Medium, managed viewer** · NativeSceneTextShaper.cs · [181–216](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneTextShaper.cs#L181) · [220–248](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneTextShaper.cs#L220) · [274–275](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneTextShaper.cs#L274) · [289–298](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneTextShaper.cs#L289)

The viewer selects faces by individual code point and shapes each face span independently. A primary covering a base but missing its accent can leave the mark in a separate run. The whole supplementary range 1F000–1FAFF receives special treatment while presentation selectors do not influence base selection.

**Recommendation** — Resolve coverage per cluster with sequence-aware fallback. Compare a combining accent, a joined emoji and text versus emoji presentation.

<a id="hcsr-455"></a>

### HCSR-455 — Font family lists lose quoted commas and generic fallback mappings

**Medium, managed viewer** · NativeSceneTextShaper.cs · [229–240](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneTextShaper.cs#L229) · [252–260](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneTextShaper.cs#L252) · [345–375](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneTextShaper.cs#L345)

Splitting on every comma breaks a quoted family such as "Studio, Sans" if passed intact. Primary matching maps monospace to Consolas, but missing glyph lookup sends the literal generic to a different resolver. The intended fallback can be skipped.

**Recommendation** — Pass a parsed family list through both paths with one generic mapping routine and verify the selected face for a glyph absent from the first family.

<a id="hcsr-456"></a>

### HCSR-456 — Vertical size adjustment can magnify a fallback glyph excessively

**Medium, managed viewer** · NativeSceneTextShaper.cs · [80–84](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneTextShaper.cs#L80) · [165–178](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneTextShaper.cs#L165) · [280–281](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneTextShaper.cs#L280) · [311–313](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneTextShaper.cs#L311)

The width probe for ch-width and ic-width inherits vertical shaping but sums absolute X advances. A normal vertical run with zero X advance yields the minimum aspect 0.0001. At 16 px and an explicit aspect of 0.5 the computed size reaches the 65,536 cap if this request reaches the shaper.

**Recommendation** — Measure the CSS metric along its defined axis using an explicit probe direction and a meaningful missing-metric fallback. Check vertical zero and water glyphs before rasterization.

<a id="hcsr-457"></a>

### HCSR-457 — Binary data URLs can be corrupted by text conversion

**Medium, managed viewer** · NativeSceneImageMetadataLoader.cs · [63–74](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneImageMetadataLoader.cs#L63)

A percent-encoded PNG starts with %89. Unescaping as a Unicode string then encoding UTF-8 cannot preserve that arbitrary byte. Percent escapes in Base64 payloads are passed directly to the Base64 decoder.

**Recommendation** — Percent-decode to bytes first, then apply Base64 when requested. Compare the same tiny PNG through both encodings and a local file.

<a id="hcsr-458"></a>

### HCSR-458 — Relative resource URLs can include the query in the filename

**Medium, managed viewer** · NativeSceneImageMetadataLoader.cs · [20–32](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneImageMetadataLoader.cs#L20) · [76–86](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneImageMetadataLoader.cs#L76) · NativeSceneTextShaper.cs · [389–399](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneTextShaper.cs#L389)

A relative icon.svg?v=2 or theme.css?v=2 goes through a filesystem combine with the suffix intact. An absolute file URI uses LocalPath. The same asset can fail only in relative form, including relative author fonts.

**Recommendation** — Resolve against a file base URI before converting to a path. Preserve resource fragments separately and keep encoded filename characters intact.

<a id="hcsr-459"></a>

### HCSR-459 — Temporary image errors can outlive the failed request

**Medium, managed viewer** · InteractiveImageResources.cs · [41–47](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveImageResources.cs#L41) · [70–85](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveImageResources.cs#L70) · InteractivePaintAtlas.cs · [142–158](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractivePaintAtlas.cs#L142)

A temporarily missing file leaves an error in the natural metadata entry. Further resolves return that error and the atlas can also cache the empty result. Restoring the file under the same name within the document may never restore its pixels.

**Recommendation** — Invalidate negative entries and dependent atlas keys on resource version changes or explicit reload. Avoid retrying every draw.

<a id="hcsr-460"></a>

### HCSR-460 — CPU comparisons skip backdrop effects

**Medium, validation** · InteractivePaintAtlas.cs · [180–193](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractivePaintAtlas.cs#L180) · [248–320](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractivePaintAtlas.cs#L248) · SceneAreaRenderer.cs · [5–13](thirdparty/hcsr_newest/src/Renderer.Interactive/SceneAreaRenderer.cs#L5)

Preparation packs backdrop coverage but the reference draw loop never processes the backdrop list at its draw indices. Two packets that differ only by a backdrop blur can compare equal. This limits the reference renderer as a correctness oracle.

**Recommendation** — Implement ordered backdrop evaluation or mark such comparisons unsupported and check presenter pixels instead.

<a id="hcsr-461"></a>

### HCSR-461 — Local GPU geometry can be mistaken for screen geometry

**Medium, validation** · SceneSurfaceVertices.cs · [23–37](thirdparty/hcsr_newest/src/Renderer.Scene/SceneSurfaceVertices.cs#L23) · InteractivePaintAtlas.cs · [303–313](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractivePaintAtlas.cs#L303) · [323–334](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractivePaintAtlas.cs#L323)

The CPU loop reads GPU opacity but passes local quad corners straight to the triangle rasterizer. Feeding it a GPU packet with a translated clipped box cannot validate the final position and clipping. Already projected packets avoid this particular problem.

**Recommendation** — Enforce projected input for this method or evaluate GPU states and clips before drawing. Include a translated box in contract tests.

<a id="hcsr-462"></a>

### HCSR-462 — The CPU bitmap cache returns a disposable object it still owns

**Medium, validation** · InteractivePaintAtlas.cs · [248–254](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractivePaintAtlas.cs#L248) · [320](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractivePaintAtlas.cs#L320) · [401–405](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractivePaintAtlas.cs#L401) · VerticalTextTests.cs · [112–119](thirdparty/hcsr_newest/src/Renderer.Interactive/VerticalTextTests.cs#L112)

RenderCpu returns the same cache object for an unchanged generation. Callers already dispose results. Disposing then rendering the same packet can return a disposed bitmap, and requesting another generation disposes a previously retained result.

**Recommendation** — Define borrowed and owned APIs separately. Clone only for callers that retain or dispose snapshots and exercise a repeated same-packet read.

<a id="hcsr-463"></a>

### HCSR-463 — A failing group filter can leave a bitmap locked

**Medium, validation** · InteractivePaintAtlas.cs · [264–277](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractivePaintAtlas.cs#L264) · [299](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractivePaintAtlas.cs#L299) · [315–319](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractivePaintAtlas.cs#L315) · ReferenceGroupFilters.cs · [15–18](thirdparty/hcsr_newest/src/Renderer.Interactive/ReferenceGroupFilters.cs#L15) · [85–86](thirdparty/hcsr_newest/src/Renderer.Interactive/ReferenceGroupFilters.cs#L85)

The layer leaves the stack before filtering. If scratch allocation or radius conversion throws, the outer cleanup can no longer find that locked bitmap.

**Recommendation** — Keep the layer on the cleanup stack until successful release or unlock and dispose in a local finally block.

<a id="hcsr-464"></a>

### HCSR-464 — Intrinsic size inspection broadens future layout work

**Performance** · LayoutComponents.cs · [344–360](thirdparty/hcsr_newest/src/Renderer.Scene/LayoutComponents.cs#L344) · SceneLayoutReplay.cs · [114–126](thirdparty/hcsr_newest/src/Renderer.Scene/SceneLayoutReplay.cs#L114)

Outside measurement, even reading MinimumContent.X marks both axes as dependencies. A diagnostic read alone can change where replay stops on a height-only change.

**Recommendation** — Separate observation from dependency tracking and record the precise axis at layout consumers. Compare replay roots with inspection on and off.

<a id="hcsr-465"></a>

### HCSR-465 — Equivalent math expressions can defeat pooled box styles

**Performance** · CssLengthExpressionParser.cs · [292–304](thirdparty/hcsr_newest/src/Renderer.Scene/CssLengthExpressionParser.cs#L292) · SceneModel.cs · [525–538](thirdparty/hcsr_newest/src/Renderer.Scene/SceneModel.cs#L525) · LayoutComponents.cs · [59–75](thirdparty/hcsr_newest/src/Renderer.Scene/LayoutComponents.cs#L59) · SceneStyleInstances.cs · [33–50](thirdparty/hcsr_newest/src/Renderer.Scene/SceneStyleInstances.cs#L33)

Independently parsed min, max and hypot nodes carry fresh arrays in record properties. Default equality compares those arrays by identity. Repeated equivalent expressions that survive simplification can therefore miss prototype sharing.

**Recommendation** — Use immutable structurally comparable operands or intern the expression once per compiled declaration. Measure pool hits for mixed percentage and pixel widths.

<a id="hcsr-466"></a>

### HCSR-466 — Each pending radio read reconstructs the group simulation

**Performance** · Exports.cs · [1216–1220](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.cs#L1216) · QueuedRadioGroups.cs · [34–45](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/QueuedRadioGroups.cs#L34) · [68–108](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/QueuedRadioGroups.cs#L68)

With even one queued check, polling 100 radios performs 100 scene walks. Structural changes also recompute every radio owner and can scan peers repeatedly.

**Recommendation** — Reuse one overlay per pending mutation revision, index members by owner and name and invalidate on commit. Preserve immediate read semantics.

<a id="hcsr-467"></a>

### HCSR-467 — Atlas upgrades can rasterize obsolete sizes and rebuild every draw

**Performance, managed viewer** · InteractivePaintAtlas.cs · [85–96](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractivePaintAtlas.cs#L85) · [161–179](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractivePaintAtlas.cs#L161) · [215–219](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractivePaintAtlas.cs#L215)

A zoom reversal keeps queued work by face and glyph before determining the new level. Up to 32 old requests run before current demand is known. Each batch also allocates full draw and mask arrays even for a stationary packet.

**Recommendation** — Determine required levels first, drop superseded jobs and update affected draw slots. Keep first-use and required-quality work synchronous.

<a id="hcsr-468"></a>

### HCSR-468 — Multiple image levels can decode the same source repeatedly in one frame

**Performance, managed viewer** · InteractivePaintAtlas.cs · [142–155](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractivePaintAtlas.cs#L142) · InteractiveImageResources.cs · [39–56](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveImageResources.cs#L39) · [79–85](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveImageResources.cs#L79)

Draw one PNG as a thumbnail and a large image. On separate level misses the first transfer clears natural pixels. The next one must load and decode the file again before downsampling.

**Recommendation** — Group misses by source, produce required levels from one decode and release the temporary pixels after the last consumer.

<a id="hcsr-469"></a>

### HCSR-469 — Metadata discovery retains full rasters for unpainted images

**Performance, managed viewer** · NativeSceneImageMetadataLoader.cs · [36–59](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneImageMetadataLoader.cs#L36) · InteractiveImageResources.cs · [41–68](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveImageResources.cs#L41) · [79–85](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveImageResources.cs#L79)

Compilation visits every replaced image. Resolving dimensions decodes and copies the full raster even for hidden content. Images that never reach atlas transfer can retain those pixels for the document lifetime. An SVG may also rasterize again at its requested size.

**Recommendation** — Read intrinsic size and orientation from headers where possible and rasterize on first paint. Track decoded bytes after loading a hidden gallery.

<a id="hcsr-470"></a>

### HCSR-470 — Unsupported characters repeat the entire fallback search

**Performance, managed viewer** · NativeSceneTextShaper.cs · [220–249](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneTextShaper.cs#L220) · [409–419](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneTextShaper.cs#L409)

Successful matches are cached. A scalar absent from every face returns primary without caching the miss, so repeated occurrences sort and probe the catalog again and failed registrations can reread files.

**Recommendation** — Cache unresolved results per catalog generation and reuse candidate order for equivalent ranking classes.

<a id="hcsr-471"></a>

### HCSR-471 — Shaping repeats metric probes and allocates per span

**Performance, managed viewer** · NativeSceneTextShaper.cs · [80–115](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneTextShaper.cs#L80) · [165–178](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneTextShaper.cs#L165) · [284–314](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneTextShaper.cs#L284)

Alternating fallback runs reuse a metrics dictionary but call ActualSize and decorationMetrics each time. Size adjustment can reshape the same probe repeatedly. Features are copied per span and every glyph performs a separate extents call when available.

**Recommendation** — Cache adjusted size and decorations per variant within the request, prepare features once and reuse repeated glyph extents under identical metrics.

<a id="hcsr-472"></a>

### HCSR-472 — Animated font settings can retain variation instances until disposal

**Performance, managed viewer** · NativeSceneTextShaper.cs · [19–20](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneTextShaper.cs#L19) · [98–104](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneTextShaper.cs#L98) · [141–162](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneTextShaper.cs#L141) · [333–342](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneTextShaper.cs#L333)

Exact size when optical sizing is enabled, stretch and slant enter the key before axis support is checked. A continuous animation can grow the variation dictionary throughout the session. Distinct native IDs also grow raster mappings. Native deduplication may reduce the physical cost.

**Recommendation** — Normalize unsupported axes and measure distinct native IDs against request count. Reclaim variants only after all published face references retire.

<a id="hcsr-473"></a>

### HCSR-473 — Small groups pay for viewport-sized filter passes

**Performance, validation** · InteractivePaintAtlas.cs · [264–299](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractivePaintAtlas.cs#L264) · ReferenceGroupFilters.cs · [15–35](thirdparty/hcsr_newest/src/Renderer.Interactive/ReferenceGroupFilters.cs#L15) · [85–106](thirdparty/hcsr_newest/src/Renderer.Interactive/ReferenceGroupFilters.cs#L85)

A tiny filtered badge in a 4K reference image allocates a viewport bitmap, scans the viewport and rents two full Vector4 planes. A shadow adds a third, about 380 MiB of vector payload in total before pool rounding. Blur visits taps beyond the image even though they contribute zero.

**Recommendation** — Bound temporary layers to projected coverage plus filter support. Keep the full kernel normalization but clip tap iteration to the valid interval.

<a id="hcsr-474"></a>

### HCSR-474 — A packetless step can prematurely finish transition profiling

**Diagnostics** · SceneTransitionProfileComponent.cs · [20–35](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTransitionProfileComponent.cs#L20) · Exports.cs · [793–800](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.cs#L793) · [1181–1197](thirdparty/hcsr_newest/src/Hcsr.Scene.Native/Exports.cs#L1181)

A step with wantsPacket false calls StoreProfile with zero packet time. That can mark the transition reported before the first actual submission. A later publication disappears from the transition total.

**Recommendation** — Keep distinct input-complete and first-publication markers and report the latter when the corresponding packet is built.

<a id="hcsr-475"></a>

### HCSR-475 — The census misses retained contiguous surface copies

**Diagnostics** · SceneMemoryCensus.cs · [137–151](thirdparty/hcsr_newest/src/Renderer.Scene/SceneMemoryCensus.cs#L137) · SceneSurfaceVertices.cs · [15–21](thirdparty/hcsr_newest/src/Renderer.Scene/SceneSurfaceVertices.cs#L15) · ScenePaintPacket.cs · [128–132](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L128)

Accessing SurfaceInstances on fragmented pages can cache a full array alongside the pages. The census visits only page storage, so a host can incur a second retained copy without a corresponding increase in this category.

**Recommendation** — Expose the already materialized array for identity-deduplicated accounting. Avoid forcing materialization from the census.

<a id="hcsr-476"></a>

### HCSR-476 — Computed map totals omit separate animation state

**Diagnostics** · SceneMemoryCensus.cs · [102–116](thirdparty/hcsr_newest/src/Renderer.Scene/SceneMemoryCensus.cs#L102) · SceneAnimationSystem.cs · [105–117](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationSystem.cs#L105) · [169–176](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAnimationSystem.cs#L169) · BrowserStateComponents.cs · [827–844](thirdparty/hcsr_newest/src/Renderer.Scene/BrowserStateComponents.cs#L827)

The census walks computed properties but does not independently visit animated base and resolved maps. Distinct backing storage retained while a transition runs can be missed. Shared backing storage should count once.

**Recommendation** — Visit animation maps through the same storage identity accounting and check before, during and after a transition.

<a id="hcsr-477"></a>

### HCSR-477 — Allocation sampling adds work even on excluded events

**Diagnostics** · SceneAllocationProfiling.cs · [135–165](thirdparty/hcsr_newest/src/Renderer.Scene/SceneAllocationProfiling.cs#L135) · SceneTransitionProfileComponent.cs · [36–41](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTransitionProfileComponent.cs#L36) · [69–83](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTransitionProfileComponent.cs#L69)

Each allocation tick creates an activity byte array before the exclusion check. Accepted samples flush under a shared lock. Separately, nested transition scope objects can enter parent allocation totals. This affects instrumented runs.

**Recommendation** — Use stack storage for the activity ID, batch sample writes and measure empty nested scopes. Compare frame timings with instrumentation disabled.

---

<a id="part-20"></a>

[Finding index](#finding-index) · [Coverage](HCSR_REVIEW_PROGRESS.md)

## Part 20 — Native presentation, Windows input, fonts and validation

**First checks** — Put a shadowed child inside a top-level backdrop-filter panel and compare both native backends before and after the shadow appears. Exercise a Windows resize followed by a forced paint before idle. Type a space, switch editing targets and paste within one message burst. Inspect the first presented frame in each case. Findings are static. No builds, runtime tests or measurements were performed.

**Coverage** — Completed 30 files. The native presenters here are standalone D3D12 and Vulkan paths. The Windows viewer has its own event and resource handling. These reports do not establish the same defects in the Godot host. InteractiveGpuSceneTests checks retained placement, ABI sizes and slot reclamation well. GlyphQualityTests lines 28–40 and InteractiveTextAtlasTests lines 37–42 reinforce HCSR-015 because convergence and any usable glyph do not establish first-frame quality for all glyphs. The clipboard path confirms HCSR-348. Cross-checks in individual backend files do not count as complete coverage.

<a id="hcsr-478"></a>

### HCSR-478 — A nested shadow can overwrite a pending backdrop

**High, native presenters** · hcsr_scene_frame.hpp · [123–128](thirdparty/hcsr_newest/native/renderers/common/hcsr_scene_frame.hpp#L123) · [188–192](thirdparty/hcsr_newest/native/renderers/common/hcsr_scene_frame.hpp#L188) · [209–223](thirdparty/hcsr_newest/native/renderers/common/hcsr_scene_frame.hpp#L209) · [275–279](thirdparty/hcsr_newest/native/renderers/common/hcsr_scene_frame.hpp#L275) · hcsr_render_d3d12.cpp · [852–857](thirdparty/hcsr_newest/native/renderers/d3d12/hcsr_render_d3d12.cpp#L852) · [877](thirdparty/hcsr_newest/native/renderers/d3d12/hcsr_render_d3d12.cpp#L877) · hcsr_render_vulkan.cpp · [1378–1392](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L1378) · [1417](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L1417)

For maximum group depth D, the backdrop underlay of a depth-one group goes to D + 1 − 1, or slot D. It stays live until the outer merge. A child drop-shadow clears and writes its horizontal blur into slot D before that merge. Both presenters use this index. The slot overlap is verified. Pixel corruption depends on the regions touching.

**Recommendation** — Reserve separate shadow scratch while an underlay is live. Compare a top-level glass panel containing a shadowed child against the same panel without the child, especially around the shadow edges.

<a id="hcsr-479"></a>

### HCSR-479 — Foreground filter lengths ignore the element transform

**High, native presenters** · SceneBackdropEffect.cs · [60–70](thirdparty/hcsr_newest/src/Renderer.Scene/SceneBackdropEffect.cs#L60) · [77–80](thirdparty/hcsr_newest/src/Renderer.Scene/SceneBackdropEffect.cs#L77) · ScenePaintPacket.cs · [726](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L726) · [825](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L825) · NativeGpuPresenters.cs · [496–503](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeGpuPresenters.cs#L496) · hcsr_scene_frame.hpp · [165](thirdparty/hcsr_newest/native/renderers/common/hcsr_scene_frame.hpp#L165) · [175](thirdparty/hcsr_newest/native/renderers/common/hcsr_scene_frame.hpp#L175) · [224–231](thirdparty/hcsr_newest/native/renderers/common/hcsr_scene_frame.hpp#L224) · [365–369](thirdparty/hcsr_newest/native/renderers/common/hcsr_scene_frame.hpp#L365)

Foreground blur and shadow offsets are serialized as CSS lengths. Native foreground passes scale them only by target versus viewport dimensions. At 1:1 output, scale(2) can still give a 4 px blur from blur(4px), and rotating an element does not rotate a horizontal shadow offset. Backdrop blur already carries a transform binding.

**Recommendation** — Carry the relevant local transform through the foreground passes or filter in local coordinates before projection. Test scaled blur and a 90 degree rotation with an asymmetric shadow, including coverage bounds.

<a id="hcsr-480"></a>

### HCSR-480 — Windows can paint before queued input and resize are applied

**High, managed viewer** · InteractiveRenderView.cs · [215–247](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderView.cs#L215) · [273–309](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderView.cs#L273) · [317–340](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderView.cs#L317) · [470–474](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderView.cs#L470)

OnResize marks work pending. Only the idle loop advances the interactive frame. A paint delivered before idle can submit the new client dimensions with the old layout and presenter size, and omit queued input. A busy message queue can delay advancement further. The test helper explicitly drains input and bypasses this ordering.

**Recommendation** — Prepare the frame once at the start of every actual paint, including resize and queued input, before building the packet. Make idle request paints. Test a resize and click followed by immediate Update without an intervening idle callback.

<a id="hcsr-481"></a>

### HCSR-481 — Cut and paste can throw with no focused editor

**High, managed viewer** · InteractiveRenderView.cs · [383–394](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderView.cs#L383) · [423–446](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderView.cs#L423) · SceneTextEditingSystem.cs · [18–24](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextEditingSystem.cs#L18) · [29–41](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextEditingSystem.cs#L29) · SceneInputSystem.cs · [450–456](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L450)

Ctrl+X on a focused button gets an empty copy result and still calls CutSelection. Ctrl+V with text also calls the editor directly. Both editor methods throw InvalidOperationException without a focused editor, while the host catches only ExternalException. The paste path also bypasses single-line input normalization.

**Recommendation** — Check edit eligibility before clipboard access, route paste through SceneInputSystem and make ineligible cut a no-op. Include button focus and multiline paste into a single-line input.

<a id="hcsr-482"></a>

### HCSR-482 — Clipboard and undo shortcuts can overtake earlier input

**High, managed viewer** · InteractiveRenderView.cs · [305–308](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderView.cs#L305) · [349–362](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderView.cs#L349) · [383–399](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderView.cs#L383) · [414–419](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderView.cs#L414) · SceneInputSystem.cs · [897–921](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L897)

Click field B while A has focus and press Ctrl+V before idle. The click waits in the queue while the shortcut runs against A immediately. Typing then pressing Ctrl+Z can likewise undo the previous edit before the new character arrives.

**Recommendation** — Process keyboard commands and clipboard actions in input order. If clipboard access must be immediate, drain prior events first and respect cancellation before executing the action.

<a id="hcsr-483"></a>

### HCSR-483 — Space is consumed without inserting text

**High, managed viewer** · InteractiveRenderView.cs · [395–399](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderView.cs#L395) · [414–420](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderView.cs#L414) · [485](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderView.cs#L485) · SceneInputSystem.cs · [585–592](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L585) · SceneTextEditingSystem.cs · [108–161](thirdparty/hcsr_newest/src/Renderer.Scene/SceneTextEditingSystem.cs#L108)

Space is mapped to a key event and SuppressKeyPress prevents the character event. The editor key handler has no insertion case for Space. Typing two words can yield one joined word while buttons still activate normally.

**Recommendation** — Allow normal text input for Space in an editor while keeping button activation and preventing double insertion. Check the actual Windows key sequence.

<a id="hcsr-484"></a>

### HCSR-484 — A rejected hierarchy can leave cached native data from a different packet

**High, managed viewer** · NativeGpuPresenters.cs · [327–349](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeGpuPresenters.cs#L327) · [414–428](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeGpuPresenters.cs#L414) · [541–548](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeGpuPresenters.cs#L541) · [584–591](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeGpuPresenters.cs#L584)

Update writes geometry before checking hierarchy ownership. After a successful A, a changed B with the wrong hierarchy can replace currentView and reallocate buffers then throw while currentPacket still names A. Retrying A with the original atlas and matching generation can take the shortcut and return B data. The normal view supplies matching inputs, so this is a failure recovery case.

**Recommendation** — Validate hierarchy identity first. Invalidate reuse before any fallible buffer mutation and force a complete rewrite after failure. Compare A, rejected B, A against a new marshaller.

<a id="hcsr-485"></a>

### HCSR-485 — A failed atlas switch can leave the wrong pixels marked resident

**Medium, managed viewer** · NativeGpuPresenters.cs · [39–66](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeGpuPresenters.cs#L39) · hcsr_atlas_updates.hpp · [27–31](thirdparty/hcsr_newest/native/renderers/common/hcsr_atlas_updates.hpp#L27)

Switching A to B resets native storage before B has uploaded successfully. If a patch fails, uploadedAtlas and uploadedRevision still identify A. Returning to unmodified A can skip all uploads even though its pixels were cleared. This failure occurs downstream of HCSR-447.

**Recommendation** — Clear the uploaded owner before resetting native storage. Require a full upload on recovery and test failure after the first page.

<a id="hcsr-486"></a>

### HCSR-486 — Shared atlas dirty regions are consumed by the first presenter

**Medium, conditional** · NativeGpuPresenters.cs · [43–61](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeGpuPresenters.cs#L43) · RasterAtlas.cs · [34–47](thirdparty/hcsr_newest/src/Renderer.Scene/RasterAtlas.cs#L34)

If two active presenters share an atlas, the first acknowledges and clears each page’s dirty list. The second sees a revision change, finds no patches and records the new revision anyway. The current backend menu destroys the prior presenter, which avoids this scenario in normal use.

**Recommendation** — Keep exclusive upload ownership explicit or track changes per consumer with a full refresh on missing history. Exercise two consumers before introducing shared caches.

<a id="hcsr-487"></a>

### HCSR-487 — Native row reuse compares only the first mask plane

**Medium, conditional** · NativeGpuPresenters.cs · [435–460](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeGpuPresenters.cs#L435) · [514–523](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeGpuPresenters.cs#L514) · [548](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeGpuPresenters.cs#L548) · InteractivePaintAtlas.cs · [107–113](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractivePaintAtlas.cs#L107)

The row skip compares Masks[i], which represents plane zero, but serialization reads every plane. If a retained packet is re-prepared after intervening atlas activity and a later plane moves while plane zero stays put, the old payload can point at a reused slot. Normal stable allocations limit exposure.

**Recommendation** — Compare every dependent binding or use a per-mask binding revision. Rebind the second plane alone and compare serialized material bytes with a fresh submission.

<a id="hcsr-488"></a>

### HCSR-488 — Capture and focus loss can leave interaction state active

**Medium, managed viewer** · InteractiveRenderView.cs · [343–372](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderView.cs#L343) · SceneInputSystem.cs · [384–413](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L384) · [480–504](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L480) · [913–914](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L913) · [928–929](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L928)

The view starts capture on press and clears it on a normal release. It does not forward unexpected loss of capture or window focus. Switching windows during a resize or drag can leave a pressed target or focus styling active after return.

**Recommendation** — Forward cancellation and focus loss in queue order. Distinguish deliberate release from capture theft and verify that no click fires on cancellation.

<a id="hcsr-489"></a>

### HCSR-489 — Cursor selection uses the previous hover state

**Medium, managed viewer** · InteractiveRenderView.cs · [332–340](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderView.cs#L332) · [366–372](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderView.cs#L366) · SceneInputSystem.cs · [190–204](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L190) · [250–268](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L250)

The viewer asks for the cursor before draining the move that updates hover. A cursor set only by :hover can remain stale until another move. Leaving the view sends a synthetic move to negative coordinates even though the scene has a dedicated leave event.

**Recommendation** — Resolve the cursor after the hover mutation and on changes beneath a stationary pointer. Send PointerLeft on actual exit.

<a id="hcsr-490"></a>

### HCSR-490 — Character input splits supplementary characters into separate edits

**Medium, managed viewer** · InteractiveRenderView.cs · [414–420](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderView.cs#L414) · SceneInputSystem.cs · [442–447](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L442) · [920–924](thirdparty/hcsr_newest/src/Renderer.Scene/SceneInputSystem.cs#L920) · NativeSceneTextShaper.cs · [188–191](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneTextShaper.cs#L188)

Each Windows KeyPress becomes a one-char string. A surrogate pair can reach editing as two independent replacements. The first is malformed alone and may reach code such as ConvertToUtf32 before the second half arrives. The view also does not forward the existing composition events.

**Recommendation** — Deliver complete Unicode input and route IME composition through the scene lifecycle. Verify one emoji insertion, undo and Japanese composition without exposing incomplete text.

<a id="hcsr-491"></a>

### HCSR-491 — Viewport presets size the whole client including menu and status bars

**Medium, managed viewer** · InteractiveRenderForm.cs · [47–51](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderForm.cs#L47) · [70–83](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderForm.cs#L70) · [154–160](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderForm.cs#L154) · [176–177](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderForm.cs#L176)

The 1280 × 720 preset adds only the nonclient border. Docked controls consume part of that client area, leaving a shorter render viewport. Height media queries and bottom-aligned content can disagree with the labeled preset.

**Recommendation** — Adjust the form by the difference between requested and actual renderView.ClientSize after layout. Check each preset at two DPI settings.

<a id="hcsr-492"></a>

### HCSR-492 — Stylesheet discovery can apply inactive or commented styles

**Medium, managed viewer** · InteractiveRenderDemoCatalog.cs · [15–20](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderDemoCatalog.cs#L15) · [65–102](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderDemoCatalog.cs#L65) · NativeSceneImageMetadataLoader.cs · [7–11](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneImageMetadataLoader.cs#L7) · SceneDocumentCompiler.cs · [67–71](thirdparty/hcsr_newest/src/Renderer.Scene/SceneDocumentCompiler.cs#L67)

The regex can find a style tag inside an HTML comment or script string. It also collects print-only links for a screen document without carrying their media condition. Supplied sheets become the compiler input. With no matches, even an unlinked adjacent CSS file can affect an ordinary file opened in the viewer.

**Recommendation** — Discover styles using the HTML parser and preserve media and disabled state. Restrict adjacent-file conventions to demos that explicitly request them.

<a id="hcsr-493"></a>

### HCSR-493 — Font discovery ignores CSS rule context and source fallback

**Medium, managed viewer** · InteractiveAuthorFontSources.cs · [33–69](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveAuthorFontSources.cs#L33) · NativeSceneTextShaper.cs · [380–406](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneTextShaper.cs#L380)

A commented or inactive @font-face can still register. Only the first URL is considered, so a missing first file hides a usable second file. Data URLs are excluded, and the descriptor regex can stop inside a quoted value.

**Recommendation** — Use parsed active rules and an ordered source list. Try the next supported source after an unavailable or undecodable candidate. Cover quoted punctuation and differing media conditions.

<a id="hcsr-494"></a>

### HCSR-494 — An empty font family can abort document loading

**Medium, managed viewer** · InteractiveAuthorFontSources.cs · [13–26](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveAuthorFontSources.cs#L13) · [51–65](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveAuthorFontSources.cs#L51) · NativeSceneTextShaper.cs · [43–63](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneTextShaper.cs#L43) · [380–388](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneTextShaper.cs#L380) · InteractiveRenderView.cs · [64–82](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderView.cs#L64)

A font-face with an empty quoted family and a URL reaches Normalize and throws. The shaper constructor has already loaded the native library and the caller’s cleanup block starts after Attach. Repeated failures can retain library references.

**Recommendation** — Skip invalid face descriptors with a diagnostic. Give constructor failure a cleanup path for every acquired native resource.

<a id="hcsr-495"></a>

### HCSR-495 — Equal-style author faces cannot select by Unicode coverage

**Medium, managed viewer** · InteractiveAuthorFontSources.cs · [5–11](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveAuthorFontSources.cs#L5) · [36–38](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveAuthorFontSources.cs#L36) · [62–69](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveAuthorFontSources.cs#L62) · NativeSceneTextShaper.cs · [229–234](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneTextShaper.cs#L229) · [252–259](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneTextShaper.cs#L252) · [351–357](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneTextShaper.cs#L351)

Two same-weight subsets of a family can carry different unicode-range descriptors. Discovery discards the ranges and both primary and specified fallback pick the same first matching face. A missing character can go to an unrelated system family even when the second author file contains it.

**Recommendation** — Preserve ranges, apply CSS face precedence and check coverage across eligible faces within the family before platform fallback.

<a id="hcsr-496"></a>

### HCSR-496 — Registry name heuristics can erase a real family name

**Medium, managed viewer** · InteractiveSystemFontCatalog.cs · [132–149](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveSystemFontCatalog.cs#L132) · [270–297](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveSystemFontCatalog.cs#L270)

Arial Black is treated as Arial at weight 900. A request for the distinct family Arial Black may fail and a heavy Arial request may unexpectedly choose it. Blackadder can also match the substring weight heuristic.

**Recommendation** — Use font family and style metadata as for collections, retaining Windows aliases and treating suffix parsing as a fallback.

<a id="hcsr-497"></a>

### HCSR-497 — DirectWrite fallback scale is discarded

**Medium, managed viewer** · WindowsFontFallback.cs · [21–46](thirdparty/hcsr_newest/src/Renderer.Interactive/WindowsFontFallback.cs#L21) · NativeSceneTextShaper.cs · [93–98](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneTextShaper.cs#L93) · [240–244](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneTextShaper.cs#L240)

MapCharacters returns a scale along with the matched font. Only its family name survives. A non-unit platform recommendation is lost when the catalog reselects the face, so advances and baseline fit can differ from platform fallback.

**Recommendation** — Carry the matched face and scale through shaping and rasterization where platform matching is intended. Test a non-unit recommendation with and without CSS size adjustment.

<a id="hcsr-498"></a>

### HCSR-498 — Regional fallback can select simplified glyphs for traditional Chinese

**Medium, managed viewer** · WindowsFontFallback.cs · [67–76](thirdparty/hcsr_newest/src/Renderer.Interactive/WindowsFontFallback.cs#L67) · NativeSceneTextShaper.cs · [235–244](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneTextShaper.cs#L235)

The traditional Chinese branch recognizes exact zh-TW, zh-HK and zh-MO or a zh-Hant prefix. A valid tag such as zh-TW-u-nu-hanidec falls through to simplified Chinese. Preferred families are tried before DirectWrite.

**Recommendation** — Parse language, script and region subtags before selecting regional candidates. Compare the same Han character under base and extended tags.

<a id="hcsr-499"></a>

### HCSR-499 — CPU-only atlas use accumulates upload history

**Performance, CPU viewer** · RasterAtlas.cs · [43–56](thirdparty/hcsr_newest/src/Renderer.Scene/RasterAtlas.cs#L43) · [119](thirdparty/hcsr_newest/src/Renderer.Scene/RasterAtlas.cs#L119) · [187–194](thirdparty/hcsr_newest/src/Renderer.Scene/RasterAtlas.cs#L187) · InteractivePaintAtlas.cs · [248–255](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractivePaintAtlas.cs#L248) · [315–320](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractivePaintAtlas.cs#L315) · NativeGpuPresenters.cs · [52–61](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeGpuPresenters.cs#L52)

Every pack adds a dirty rectangle. Reclamation and dirty-list clearing require acknowledgement, which the GPU presenter supplies but CPU rendering does not. Repeated CPU image replacements can grow the list even while live asset counts stay flat, and empty large pages can remain allocated.

**Recommendation** — Make tracking consumer-aware. A CPU-only owner can discard upload history after use when a later GPU attachment always performs a full upload. Measure pending regions and resident bytes over repeated replacements.

<a id="hcsr-500"></a>

### HCSR-500 — Small atlas growth can copy all resident pages into every frame slot

**Performance, native presenters** · hcsr_atlas_updates.hpp · [39–51](thirdparty/hcsr_newest/native/renderers/common/hcsr_atlas_updates.hpp#L39) · [54–72](thirdparty/hcsr_newest/native/renderers/common/hcsr_atlas_updates.hpp#L54) · hcsr_render_d3d12.cpp · [715–723](thirdparty/hcsr_newest/native/renderers/d3d12/hcsr_render_d3d12.cpp#L715) · hcsr_render_vulkan.cpp · [1213–1226](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L1213)

Extending even the last page by one row changes the layout revision. Each slot then uploads all pages, including unchanged pages at unchanged offsets. A tiny patch after a full 4096-square page can copy that page’s 64 MiB again per slot.

**Recommendation** — Track the first displaced page and refresh the header, changed ranges and relocated suffix when the buffer survives. Keep full copies for actual buffer replacement.

<a id="hcsr-501"></a>

### HCSR-501 — Pending atlas copies can repeat identical regions

**Performance, native presenters** · hcsr_atlas_updates.hpp · [43–51](thirdparty/hcsr_newest/native/renderers/common/hcsr_atlas_updates.hpp#L43) · [67–72](thirdparty/hcsr_newest/native/renderers/common/hcsr_atlas_updates.hpp#L67)

Every patch is appended to every slot. Replacing the same rectangle several times before a slot returns causes repeated copies from the same final CPU pixels. A slot never used by a host can also accumulate work indefinitely.

**Recommendation** — Coalesce overlapping regions per slot or mark a bounded list for full refresh once cheaper. Keep the final pixels visible on first slot use.

<a id="hcsr-502"></a>

### HCSR-502 — Sparse appearance updates still scan the entire draw table repeatedly

**Performance, managed viewer** · NativeGpuPresenters.cs · [414–441](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeGpuPresenters.cs#L414) · [450–461](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeGpuPresenters.cs#L450) · [555–557](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeGpuPresenters.cs#L555)

A one-row edit can run two sums over all draws, compare every row’s effect size and then visit every row again for page and binding checks. AppearanceRecordsWritten counts only rows that pass those checks.

**Recommendation** — Cache byte totals and effect layouts per immutable page. Skip stable page spans with unchanged atlas bindings and measure visited as well as written rows.

<a id="hcsr-503"></a>

### HCSR-503 — Compact surfaces still expand six corners for validation

**Performance, native presenters** · hcsr_scene_frame.hpp · [283–321](thirdparty/hcsr_newest/native/renderers/common/hcsr_scene_frame.hpp#L283)

Each compact rectangle goes through six vertex index and coordinate evaluations before emitting one surface instance. This cost recurs when the geometry generation changes, even when a large list is entirely rectangular.

**Recommendation** — Validate compact surface extents, finite derived corners, state and index alignment directly. Retain the general loop for indexed meshes and compare rebuild time on a large list.

<a id="hcsr-504"></a>

### HCSR-504 — Static documents are continuously resubmitted

**Performance, managed viewer** · InteractiveRenderView.cs · [226–247](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderView.cs#L226) · [273–309](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderView.cs#L273) · NativeGpuPresenters.cs · [39–82](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeGpuPresenters.cs#L39)

The idle loop invalidates and updates a visible document whenever the queue is empty. Even an unchanged packet still reaches RenderCore. Static views can consume CPU and GPU continuously, particularly with an uncapped swapchain.

**Recommendation** — Make continuous submission an explicit benchmark mode. In normal viewing request frames on damage, input, pending upgrades and animation deadlines. Preserve immediate redraw for new events and expose requests.

<a id="hcsr-505"></a>

### HCSR-505 — Font lookup repeatedly probes the filesystem

**Performance, managed viewer** · InteractiveSystemFontCatalog.cs · [70–103](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveSystemFontCatalog.cs#L70) · [303–308](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveSystemFontCatalog.cs#L303) · NativeSceneTextShaper.cs · [199–204](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneTextShaper.cs#L199) · [229–248](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeSceneTextShaper.cs#L229)

ResolveFamilyFaces checks file existence and length while allocating a filtered array. Each new weight and italic fallback list rechecks the full catalog. Animating weight through many values can repeat filesystem work on the rendering thread.

**Recommendation** — Cache admissibility per snapshot with explicit invalidation and revalidate on actual open. Reuse family candidates and measure file probes during weight animation.

<a id="hcsr-506"></a>

### HCSR-506 — Font collections are read repeatedly before deduplication

**Performance, managed viewer** · InteractiveSystemFontCatalog.cs · [54–67](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveSystemFontCatalog.cs#L54) · [118–130](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveSystemFontCatalog.cs#L118) · [188–226](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveSystemFontCatalog.cs#L188)

Both registry views and user entries can identify the same TTC. The catalog reads and parses each full file before grouping by face identity. This increases cold startup allocations before the first document can render.

**Recommendation** — Deduplicate resolved collection paths before reading and preserve all discovered family aliases for each face.

<a id="hcsr-507"></a>

### HCSR-507 — The native marshalling benchmark measures a different placement path

**Diagnostics** · NativeMarshallingTests.cs · [18–35](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeMarshallingTests.cs#L18) · NativeGpuPresenters.cs · [345–361](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeGpuPresenters.cs#L345) · InteractiveRenderView.cs · [143–148](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderView.cs#L143) · SceneGpuPacket.cs · [44–55](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGpuPacket.cs#L44)

The benchmark passes no hierarchy, so it materializes and copies resolved states. The actual viewer passes local hierarchy inputs. Warmup can hide initial resolution while the measured loop retains the per-frame state copy.

**Recommendation** — Keep the reference benchmark labeled separately and time a sequential hierarchy stream with matching revisions, clips, copied bytes and allocations.

<a id="hcsr-508"></a>

### HCSR-508 — Cursor percentiles combine input frames with nine quiet hover frames

**Diagnostics** · NativeCursorBenchmark.cs · [41–59](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeCursorBenchmark.cs#L41) · [62–79](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeCursorBenchmark.cs#L62) · InteractiveRenderView.cs · [138–149](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderView.cs#L138)

Only three of each twelve frames receive an event. Nine quiet frames dominate the median and all ten hover frames share a label. The direct render helper also drains synchronously, bypassing normal Windows queue delay. The measured FPS cannot establish same-frame response.

**Recommendation** — Report move, quiet hover, press and release separately. Add an actual event-to-first-correct-paint measurement with a visible response assertion and separate presentation timing.

<a id="hcsr-509"></a>

### HCSR-509 — The viewer frame display excludes most input and layout work

**Diagnostics** · InteractiveRenderView.cs · [226–230](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderView.cs#L226) · [251–269](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderView.cs#L251) · [279–283](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderView.cs#L279) · [296–309](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderView.cs#L296) · InteractiveRenderForm.cs · [179–186](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderForm.cs#L179)

DrawMilliseconds starts inside OnPaint after AdvanceFrame has already handled input, animation and resize. The status shows this duration next to FPS. A slow interaction can appear cheap in the displayed milliseconds. RectangleCount is also the packet draw count including group markers.

**Recommendation** — Label the existing draw interval and report the full frame and input preparation separately. Identify the count as draws or compute actual rectangles.

<a id="hcsr-510"></a>

### HCSR-510 — The compositing probe misses secondary mask images

**Diagnostics** · CompositingUpdateProfile.cs · [46–63](thirdparty/hcsr_newest/src/Renderer.Interactive/CompositingUpdateProfile.cs#L46) · [96–102](thirdparty/hcsr_newest/src/Renderer.Interactive/CompositingUpdateProfile.cs#L96) · ScenePaintPacket.cs · [797–812](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L797) · [826](thirdparty/hcsr_newest/src/Renderer.Scene/ScenePaintPacket.cs#L826)

Images collects GroupMask.Image only. For a plane list that is the first plane. Replacing an image on another plane can leave NewAppearanceImages at zero despite raster work.

**Recommendation** — Enumerate all plane images with reference deduplication. Use a fixture that changes only the second plane and assert the counter changes.

<a id="hcsr-511"></a>

### HCSR-511 — GPU text recovery checks draw counts without checking displayed pixels

**Validation** · InteractiveTextAtlasTests.cs · [88–109](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveTextAtlasTests.cs#L88) · InteractiveRenderView.cs · [138–149](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderView.cs#L138)

The GPU loop verifies a minimum managed draw count after document replacement and failed opens. A blank swapchain or stale glyph atlas with the same draw count can pass. The CPU pixel tests and native residency tests cover other properties.

**Recommendation** — Capture the first presented frame after each transition and compare distinctive text and image samples. Repeat across all frame slots and both backends.

<a id="hcsr-512"></a>

### HCSR-512 — Scale tests can pass when raster demand remains too low

**Validation** · InteractiveGpuSceneTests.cs · [276–288](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveGpuSceneTests.cs#L276) · SceneGpuPacket.cs · [37–43](thirdparty/hcsr_newest/src/Renderer.Scene/SceneGpuPacket.cs#L37)

The shear case correctly forces a geometry change, but checks only the generation. For the supplied symmetric matrix the largest stretch is 1.3 while both axis lengths are about 0.943. A rebuild alone does not establish that the chosen glyph or image level accounts for that stretch.

**Recommendation** — Assert the resulting raster demand and representative first-frame samples against a suitably oversampled reference. Keep the existing reuse assertions for contractions.

---

<a id="part-21"></a>

[Finding index](#finding-index) · [Coverage](HCSR_REVIEW_PROGRESS.md)

## Part 21 — Native presenters, coverage and shared GPU shaders

**First checks** — Compare a perspective-transformed checkerboard across Godot and native paths. Test nested groups, resize and allocation failure. Static review only.

**Coverage** — Completed 41 files including grayscale_texture.frag by exact diff against grayscale.frag. Confirms HCSR-478 in both standalone paths and HCSR-041 hierarchy cost.

<a id="hcsr-513"></a>

### HCSR-513 — Perspective projection flattens texture interpolation

**High, shared GPU shaders** · hcsr_scene_vertex.inc · [26–37](thirdparty/hcsr_newest/native/include/hcsr_scene_vertex.inc#L26) · hcsr_shader_sources.h · [1814](thirdparty/hcsr_newest/native/include/hcsr_shader_sources.h#L1814) · [1879](thirdparty/hcsr_newest/native/include/hcsr_shader_sources.h#L1879) · [2958](thirdparty/hcsr_newest/native/include/hcsr_shader_sources.h#L2958) · [3007](thirdparty/hcsr_newest/native/include/hcsr_shader_sources.h#L3007) · grayscale.vert · [71–81](thirdparty/hcsr_newest/native/renderers/vulkan/shaders/grayscale.vert#L71) · [109–111](thirdparty/hcsr_newest/native/renderers/vulkan/shaders/grayscale.vert#L109)

The vertex shader divides position by w and exports clip w equal to one. For a tilted checkerboard the projected corners can be correct while the UVs between them interpolate affinely across each triangle. A diagonal distortion can appear. Both Godot shader strings contain the same division.

**Recommendation** — Emit homogeneous clip coordinates with xy equal to twice projected xy divided by viewport minus w, and preserve w. Verify grid intersections, glyphs and gradients through a tilt. Keep compositor quads in screen space.

<a id="hcsr-514"></a>

### HCSR-514 — Geometry crossing the eye plane can flip into view

**High, shared GPU shaders** · hcsr_scene_vertex.inc · [31–35](thirdparty/hcsr_newest/native/include/hcsr_scene_vertex.inc#L31) · hcsr_scene_coverage.inc · [37–44](thirdparty/hcsr_newest/native/include/hcsr_scene_coverage.inc#L37) · backdrop_region.glsl · [19–27](thirdparty/hcsr_newest/native/renderers/common/shaders/backdrop_region.glsl#L19)

A negative w still gets divided and exported with positive clip w. Near zero, the code substitutes one. The coverage reduction uses the same shortcut. A rotating panel that crosses the eye plane can mirror into the viewport or have visible portions excluded by corner-only bounds.

**Recommendation** — Clip in homogeneous space and conservatively cover mixed-sign groups until their clipped extent is known. Compare frames immediately before and after the crossing.

<a id="hcsr-515"></a>

### HCSR-515 — Failed recording can make an unsubmitted hierarchy look current

**High, native presenters** · hcsr_render_d3d12.cpp · [640–674](thirdparty/hcsr_newest/native/renderers/d3d12/hcsr_render_d3d12.cpp#L640) · [710–720](thirdparty/hcsr_newest/native/renderers/d3d12/hcsr_render_d3d12.cpp#L710) · hcsr_render_vulkan.cpp · [1138–1160](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L1138) · [1198–1218](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L1198) · [1264–1268](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L1264)

Both recorders commit placement and coverage revisions when recording GPU commands. Later pipeline, buffer or framebuffer creation can fail. If the owner discards that command list, a retry of the same slot and revision can skip work the GPU never executed. D3D12 also advances its tracked resource states.

**Recommendation** — Allocate fallible resources before issuing commands. Stage revision and layout changes until success, restore or invalidate them on abort and test a failed first submission followed by a same-slot retry.

<a id="hcsr-516"></a>

### HCSR-516 — Present failure bypasses the fence protecting submitted work

**High, D3D12** · hcsr_render_d3d12.cpp · [568–572](thirdparty/hcsr_newest/native/renderers/d3d12/hcsr_render_d3d12.cpp#L568) · [590–596](thirdparty/hcsr_newest/native/renderers/d3d12/hcsr_render_d3d12.cpp#L590) · hcsr_render.h · [121–126](thirdparty/hcsr_newest/native/include/hcsr_render.h#L121)

ExecuteCommandLists precedes Present. A failed Present returns before signaling and storing the new fence. A caller retrying the slot can reset its allocator while the submitted list is still using it.

**Recommendation** — Fence submitted commands on every exit after execution. Mark the slot unusable if signaling fails. Test a recoverable present failure with outstanding work.

<a id="hcsr-517"></a>

### HCSR-517 — Resuming an attachment can miss its previous color writes

**High, Vulkan** · hcsr_render_vulkan.cpp · [575–586](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L575) · [865–872](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L865) · [1315–1327](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L1315) · [1378–1395](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L1378)

The texture path ends a pass, renders a child and resumes the parent with LOAD. There is no explicit render-pass dependency and same-layout barriers return immediately. Transitioning the sampled child does not establish visibility for the parent attachment. This can affect nested opacity groups or repeated writes to one snapshot.

**Recommendation** — Order attachment stores before the next load and write of that attachment, including same-layout reuse. Run synchronization validation on overlapping siblings and compare pixels on tile-based hardware.

<a id="hcsr-518"></a>

### HCSR-518 — Presentation semaphore reuse follows the frame slot instead of the acquired image

**High, Vulkan** · hcsr_render_vulkan.cpp · [473–485](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L473) · [1058–1064](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L1058) · [1078–1090](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L1078)

The slot fence covers graphics submission. It does not by itself prove the presentation engine has consumed the render-finished semaphore. Reusing the slot while acquiring a different image can signal a semaphore still associated with a previous present.

**Recommendation** — Use a render-finished semaphore per swapchain image and select it by acquired index, or track presentation completion explicitly. Keep acquire semaphores tied to fenced slots.

<a id="hcsr-519"></a>

### HCSR-519 — Concurrent resize can invalidate an acquired target before recording

**High, both swapchain paths** · hcsr_render_d3d12.cpp · [535–549](thirdparty/hcsr_newest/native/renderers/d3d12/hcsr_render_d3d12.cpp#L535) · [566–588](thirdparty/hcsr_newest/native/renderers/d3d12/hcsr_render_d3d12.cpp#L566) · hcsr_render_vulkan.cpp · [1042–1046](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L1042) · [1055–1076](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L1055)

Each presenter drops its lock between acquisition and recording. Resize can then release D3D12 back buffers while a raw pointer is in use, or replace Vulkan views and the swapchain before the acquired index is consumed. This requires concurrent entry, which the single-thread viewer normally avoids.

**Recommendation** — Serialize acquisition through submission and resize per presenter with a private recording helper. Document any host serialization requirement.

<a id="hcsr-520"></a>

### HCSR-520 — First use of an attached swapchain assumes every image was presented

**High, Vulkan** · hcsr_render_vulkan.cpp · [1004–1016](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L1004) · [1070–1074](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L1070) · hcsr_render_vulkan.h · [36–51](thirdparty/hcsr_newest/native/include/hcsr_render_vulkan.h#L36)

The attached path initializes every image as PRESENT_SRC. An application can attach a freshly created swapchain whose images have never been presented. The first transition then assumes a layout the host has not established.

**Recommendation** — Define the handoff contract and track first use per image. Accept initial states or discard previous contents on a full clear.

<a id="hcsr-521"></a>

### HCSR-521 — Swapchain recreation can retain pipelines for the old format

**High, Vulkan** · hcsr_render_vulkan.cpp · [419–427](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L419) · [448–469](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L448) · [575–588](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L575) · [1042–1046](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L1042)

Recreation can choose a different surface format and update the presenter format. The existing render passes, pipelines and equal-size cached groups still describe the previous format. This can surface after output changes.

**Recommendation** — Require format compatibility or rebuild all dependent objects before accepting a new frame. Handle unsupported group formats explicitly.

<a id="hcsr-522"></a>

### HCSR-522 — Failed blend allocation can be reused as a valid target

**High, Vulkan** · hcsr_render_vulkan.cpp · [823–830](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L823) · [1232–1244](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L1232)

The blend dimensions are set before buffer creation, allocation and binding. A failed allocation followed by an identical-size retry skips creation and can bind a null or unbound buffer.

**Recommendation** — Construct the complete replacement in temporary storage and publish dimensions after successful binding. Force failure at each allocation stage.

<a id="hcsr-523"></a>

### HCSR-523 — Resize failure can leave presentation unusable

**Medium, native presenters** · hcsr_render_d3d12.cpp · [540–549](thirdparty/hcsr_newest/native/renderers/d3d12/hcsr_render_d3d12.cpp#L540) · [571–577](thirdparty/hcsr_newest/native/renderers/d3d12/hcsr_render_d3d12.cpp#L571) · hcsr_render_vulkan.cpp · [448–469](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L448) · [1042–1046](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L1042)

D3D12 drops the old views before resizing. A failed resize leaves an empty buffer list, and a subsequent render can return after opening the command list. Vulkan publishes the replacement before all image views exist. Failure can leave only part of the view table usable.

**Recommendation** — Restore views on recoverable resize failures, finish or reset open recording state and block presentation until all replacement views are valid.

<a id="hcsr-524"></a>

### HCSR-524 — A normal out-of-date result can terminate painting

**Medium, Vulkan viewer** · hcsr_render_vulkan.cpp · [1061–1064](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L1061) · [1085–1091](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L1085) · NativeGpuPresenters.cs · [174–178](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeGpuPresenters.cs#L174) · [215–218](thirdparty/hcsr_newest/src/Renderer.Interactive/NativeGpuPresenters.cs#L215) · InteractiveRenderView.cs · [241–247](thirdparty/hcsr_newest/src/Renderer.Interactive/InteractiveRenderView.cs#L241)

The native presenter returns HCSR_BUSY for out-of-date acquisition or presentation. The managed adapter throws for every nonzero result. A resize race can therefore fail the paint callback without attempting swapchain recovery.

**Recommendation** — Translate this result into a resize and bounded retry for the current packet. Skip zero-sized targets and distinguish device loss.

<a id="hcsr-525"></a>

### HCSR-525 — Fractional shadow offsets and angled blur taps snap to whole pixels

**Medium, shared shaders** · grayscale_texture.frag · [32](thirdparty/hcsr_newest/native/renderers/vulkan/shaders/grayscale_texture.frag#L32) · [220–252](thirdparty/hcsr_newest/native/renderers/vulkan/shaders/grayscale_texture.frag#L220) · hcsr_shader_sources.h · [1983](thirdparty/hcsr_newest/native/include/hcsr_shader_sources.h#L1983) · [2184](thirdparty/hcsr_newest/native/include/hcsr_shader_sources.h#L2184) · [2206](thirdparty/hcsr_newest/native/include/hcsr_shader_sources.h#L2206) · [3091](thirdparty/hcsr_newest/native/include/hcsr_shader_sources.h#L3091) · [3292](thirdparty/hcsr_newest/native/include/hcsr_shader_sources.h#L3292) · [3314](thirdparty/hcsr_newest/native/include/hcsr_shader_sources.h#L3314)

The group reader converts UV times texture size to integer coordinates. A fractional shadow offset or rotated blur axis samples nearest pixels, causing steps as the offset animates and uneven weights on diagonals. The Godot group readers do the same.

**Recommendation** — Interpolate premultiplied samples for fractional positions with transparent taps outside the valid region. Preserve exact integer fetches on aligned paths.

<a id="hcsr-526"></a>

### HCSR-526 — Clipping uses an absolute determinant threshold across scales

**Medium, shared shaders** · grayscale.frag · [73–81](thirdparty/hcsr_newest/native/renderers/vulkan/shaders/grayscale.frag#L73) · [264–279](thirdparty/hcsr_newest/native/renderers/vulkan/shaders/grayscale.frag#L264)

A scale of 0.0005 on both axes makes the determinant 0.00000025. A large source can still cover several output pixels yet the clip path discards it and the mask solver returns zero coverage.

**Recommendation** — Use a scale-relative degeneracy check and test very large local geometry under small transforms against an equivalent small unscaled rectangle.

<a id="hcsr-527"></a>

### HCSR-527 — Large atlases can exceed the storage buffer descriptor range

**Medium, Vulkan** · hcsr_render_vulkan.cpp · [751–779](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L751) · [1213–1234](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L1213) · hcsr_render.h · [47–52](thirdparty/hcsr_newest/native/include/hcsr_render.h#L47)

Eight logical pages can occupy over 512 MiB with the address header. The descriptor range uses the whole packed size without checking device limits. Even two full pages plus the header exceed a 128 MiB limit on a device with that bound.

**Recommendation** — Check device limits at admission and split large bindings or provide a supported fallback before recording. Verify two full pages and sparse high indices.

<a id="hcsr-528"></a>

### HCSR-528 — Coverage dispatch width can exceed device limits

**Medium, native presenters** · hcsr_render_d3d12.cpp · [695–698](thirdparty/hcsr_newest/native/renderers/d3d12/hcsr_render_d3d12.cpp#L695) · hcsr_render_vulkan.cpp · [1185–1189](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L1185) · hcsr_gpu_coverage.h · [47–50](thirdparty/hcsr_newest/native/include/hcsr_gpu_coverage.h#L47)

One workgroup is dispatched per group at a depth in a single X dimension. A very wide set of sibling groups can exceed the allowed dispatch width. The push constants already carry a starting offset.

**Recommendation** — Split large levels into legal ranges and retain the dependency barrier between levels. Check the first item of the second range.

<a id="hcsr-529"></a>

### HCSR-529 — Preserving the current frame can require undeclared transfer-source usage

**Medium, Vulkan engine adapter** · hcsr_render_vulkan.h · [63–85](thirdparty/hcsr_newest/native/include/hcsr_render_vulkan.h#L63) · hcsr_render_vulkan.cpp · [1113–1118](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L1113) · [1280–1288](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L1280) · [1371–1376](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L1371)

A borrowed color attachment without transfer-source usage can render ordinary content. Introducing a document backdrop or blend without clearing triggers a copy from that target. The public flags only describe optional transfer destination support.

**Recommendation** — Declare and validate source capability or accept a sampled host snapshot. Reject unsupported paths before modifying recording state.

<a id="hcsr-530"></a>

### HCSR-530 — Allocation exceptions can escape the renderer result API

**Medium, native presenters** · hcsr_render_d3d12.cpp · [115–127](thirdparty/hcsr_newest/native/renderers/d3d12/hcsr_render_d3d12.cpp#L115) · [674–679](thirdparty/hcsr_newest/native/renderers/d3d12/hcsr_render_d3d12.cpp#L674) · hcsr_render_vulkan.cpp · [694–717](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L694) · [831–860](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L831) · [1254–1267](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L1254)

Several vector growth operations sit outside the exception handling for frame preparation. A failed push after allocating a Vulkan group can also lose plain handles. Callers expecting an error code cannot safely recover from an exception crossing the native boundary.

**Recommendation** — Reserve scratch containers before GPU allocation, wrap temporary resources in scoped owners and translate failures consistently at each ABI entry.

<a id="hcsr-531"></a>

### HCSR-531 — Group memory follows peak depth across all frame slots

**Performance, native presenters** · hcsr_render_d3d12.cpp · [104–135](thirdparty/hcsr_newest/native/renderers/d3d12/hcsr_render_d3d12.cpp#L104) · [623–629](thirdparty/hcsr_newest/native/renderers/d3d12/hcsr_render_d3d12.cpp#L623) · hcsr_render_vulkan.cpp · [783–792](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L783) · [823–861](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L823) · [1113–1119](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L1113) · hcsr_scene_frame.hpp · [123–128](thirdparty/hcsr_newest/native/renderers/common/hcsr_scene_frame.hpp#L123)

With backdrops the common plan reserves twice the maximum group depth plus three targets before extra scratch and document storage. Both adapters allocate full output-sized textures per slot and keep them after demand drops to zero. At 4K one BGRA8 layer alone occupies about 31.6 MiB before alignment.

**Recommendation** — Retain a bounded warm set and release excess targets after safe slot reuse. Allocate only required roles and measure steady navigation after one unusually deep document.

<a id="hcsr-532"></a>

### HCSR-532 — GPU-only intermediate buffers use mapped host memory

**Performance, Vulkan** · hcsr_render_vulkan.cpp · [751–779](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L751) · [1162–1166](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L1162) · [1191–1197](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L1191)

The same allocator chooses the first host-visible coherent memory type for coverage bounds, controls and indirect arguments, even though compute produces them and the GPU consumes them. On discrete hardware this can place repeated reads off device.

**Recommendation** — Separate CPU upload and GPU scratch allocation. Prefer device-local memory for GPU-only buffers and compare on integrated and discrete adapters.

<a id="hcsr-533"></a>

### HCSR-533 — Unchanged frame slots rewrite scene descriptors

**Performance, Vulkan** · hcsr_render_vulkan.cpp · [1201–1211](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L1201) · [1228–1234](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L1228) · [1235–1245](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L1235)

The region, geometry, state, mask and blend descriptors are updated every record even if all handles and ranges are unchanged. The atlas already has a slot-local revision guard.

**Recommendation** — Track buffer lifetime and range per safe slot. Batch changed writes and invalidate bindings on allocation replacement.

<a id="hcsr-534"></a>

### HCSR-534 — First use of group effects creates pipelines during recording

**Performance, native presenters** · hcsr_render_d3d12.cpp · [249–289](thirdparty/hcsr_newest/native/renderers/d3d12/hcsr_render_d3d12.cpp#L249) · [673–674](thirdparty/hcsr_newest/native/renderers/d3d12/hcsr_render_d3d12.cpp#L673) · [713](thirdparty/hcsr_newest/native/renderers/d3d12/hcsr_render_d3d12.cpp#L713) · hcsr_render_vulkan.cpp · [648–748](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L648) · [1103–1108](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L1103) · [1158–1161](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L1158) · [1235–1236](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L1235)

A first hover introducing groups or blending can compile D3D shaders or create Vulkan pipelines while the current frame waits. The D3D creation path also compiles common shaders separately per presenter.

**Recommendation** — Prepare the required variants when the device or document is initialized. Cache compatible binaries and measure first-use and warm latency separately without delaying the visible effect.

<a id="hcsr-535"></a>

### HCSR-535 — Blur recalculates the entire Gaussian kernel for every pixel

**Performance, shared shaders** · grayscale.frag · [219–243](thirdparty/hcsr_newest/native/renderers/vulkan/shaders/grayscale.frag#L219) · hcsr_shader_sources.h · [2184–2199](thirdparty/hcsr_newest/native/include/hcsr_shader_sources.h#L2184) · [3292–3307](thirdparty/hcsr_newest/native/include/hcsr_shader_sources.h#L3292)

Each pixel evaluates exp and normalizes every tap out to three sigma. Even taps completely outside the image still enter the normalization loop. Large blur radii can dominate a frame.

**Recommendation** — Reuse weights and normalization per effective sigma and axis. Clip sample iteration while preserving the original transparent-edge normalization and compare fractional radii pixel by pixel.

<a id="hcsr-536"></a>

### HCSR-536 — Appending derived regions repeatedly shifts the coverage order

**Performance, coverage** · hcsr_gpu_coverage.h · [80–107](thirdparty/hcsr_newest/native/include/hcsr_gpu_coverage.h#L80) · hcsr_scene_frame.hpp · [323–339](thirdparty/hcsr_newest/native/renderers/common/hcsr_scene_frame.hpp#L323)

Each appended region inserts into the middle of the order array and increments all later level offsets. Many parallel multi-pass backdrop chains can shift a growing suffix repeatedly. Packing then grows another vector for each table.

**Recommendation** — Collect derived nodes in level buckets and flatten once after dependencies are known. Reserve the final packed word count.

<a id="hcsr-537"></a>

### HCSR-537 — Every snapshot candidate repeats the same overlap proof

**Performance, Godot** · document_region.comp · [21–44](thirdparty/hcsr_newest/native/renderers/common/shaders/document_region.comp#L21)

Every member tests every rectangle pair before deciding its own role. A disjoint set of 16 therefore performs 1,920 pair tests for the same 120 pairs before prefix checks. The host bounds each set at 16.

**Recommendation** — Assign one workgroup per set and share the disjointness decision, or use one invocation to write all decisions. Preserve the repair tests for earlier foreground paint.

<a id="hcsr-538"></a>

### HCSR-538 — Every coverage level copies the whole group table

**Performance, Godot OpenGL** · opengl_coverage.frag · [17–24](thirdparty/hcsr_newest/native/renderers/common/shaders/opengl_coverage.frag#L17) · [35–42](thirdparty/hcsr_newest/native/renderers/common/shaders/opengl_coverage.frag#L35)

Each fragment first reads its previous record even when the current level replaces it. Unrelated records are copied for every dependency level and active groups reduce their points serially. Deep groups mixed with many siblings amplify this work.

**Recommendation** — First move the previous-value read to the inactive branch. Profile packed level outputs or incremental updates while retaining the existing dependency ordering.

<a id="hcsr-539"></a>

### HCSR-539 — Axis-aligned area sampling can fetch zero-weight neighbors

**Performance, shared shaders** · grayscale.frag · [181–205](thirdparty/hcsr_newest/native/renderers/vulkan/shaders/grayscale.frag#L181) · [374–382](thirdparty/hcsr_newest/native/renderers/vulkan/shaders/grayscale.frag#L374)

For a footprint spanning exactly [0,2] in one direction, floor of the upper edge includes texel 2 even though its contribution is zero. Integer-aligned reductions repeat the extra reads across large images.

**Recommendation** — Use an exclusive upper edge or ceil of the high coordinate minus one. Retain the current edge-clamp weighting and compare exact and fractional footprints.

<a id="hcsr-540"></a>

### HCSR-540 — Frame upload totals exclude atlas traffic

**Diagnostics, native presenters** · hcsr_render_d3d12.cpp · [715–723](thirdparty/hcsr_newest/native/renderers/d3d12/hcsr_render_d3d12.cpp#L715) · [891–895](thirdparty/hcsr_newest/native/renderers/d3d12/hcsr_render_d3d12.cpp#L891) · hcsr_render_vulkan.cpp · [1213–1226](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L1213) · [1443–1447](thirdparty/hcsr_newest/native/renderers/vulkan/hcsr_render_vulkan.cpp#L1443) · hcsr_atlas_updates.hpp · [54–73](thirdparty/hcsr_newest/native/renderers/common/hcsr_atlas_updates.hpp#L54) · hcsr_render.h · [140–151](thirdparty/hcsr_newest/native/include/hcsr_render.h#L140)

Atlas upload returns copied bytes, but both callers discard them. A full multi-page upload can coincide with a tiny reported upload_bytes value. Validation time is also hardcoded to zero with validation inside preparation.

**Recommendation** — Report atlas bytes separately and include them in total traffic. Split the timing boundaries or explicitly label validation as included.

---

<a id="part-22"></a>

## Part 22 — Godot surfaces, font lifetime, image codecs and Metal

[Finding index](#finding-index) · [Coverage by file](HCSR_REVIEW_PROGRESS.md)

Static inspection at the pinned revisions. The raw CPU receiver, Godot host and standalone Metal presenter have distinct callers. Cost estimates describe work requested by the code. No timing, runtime reproduction or build was performed. The strided BGRA conversion test usefully exercises both vector and scalar tails. Metal explicitly rejects unsupported compositing modes and includes atlas upload bytes in its profile.

<a id="hcsr-541"></a>

### HCSR-541 — Frame byte counts overflow before allocation

**High, CPU frame receiver** · html_frame_types.h · [52–64](modules/html_css/bridge/html_frame_types.h#L52) · html_surface_cpu_backend.cpp · [109–135](modules/html_css/backend/html_surface_cpu_backend.cpp#L109)

The stride check computes width times four in int. The output allocation multiplies row bytes by height in int even though the input length check uses 64 bits. A 32768 square RGBA frame needs 4 GiB. Allocation can wrap or fail and the row loop still writes. This concerns the raw receiver, subject to caller size limits.

**Recommendation** — Use one checked layout calculation for both paths, cap dimensions before narrowing and check resize success before obtaining the pointer. Test boundary arithmetic without allocating the image.

<a id="hcsr-542"></a>

### HCSR-542 — Invalid table spans can reach decoration metrics

**High, native font codec** · hcsr_font_engine.cpp · [176–191](thirdparty/hcsr_newest/native/codecs/hcsr_font_engine.cpp#L176) · [577–584](thirdparty/hcsr_newest/native/codecs/hcsr_font_engine.cpp#L577)

The table finder assigns offset and length before verifying their range. The decoration path ignores its return and trusts length alone. A damaged OS/2 entry in an otherwise accepted font can therefore direct metric reads outside the registered bytes.

**Recommendation** — Read the validated HarfBuzz table blob or require successful lookup and a checked span before constructing any pointer. Exercise truncated assets with a safe fallback.

<a id="hcsr-543"></a>

### HCSR-543 — Reopening the same font can lose a live variation

**High, font lifetime** · hcsr_font_engine.cpp · [329–350](thirdparty/hcsr_newest/native/codecs/hcsr_font_engine.cpp#L329) · [442–448](thirdparty/hcsr_newest/native/codecs/hcsr_font_engine.cpp#L442) · [473–501](thirdparty/hcsr_newest/native/codecs/hcsr_font_engine.cpp#L473) · hcsr_newest_text.cpp · [298–315](modules/html_css/backend/hcsr_newest_text.cpp#L298) · [515–531](modules/html_css/backend/hcsr_newest_text.cpp#L515)

Create a variation, release its base registration and keep the variation for carets. Register identical bytes again and request the same axes. The base ID is reproducible but its new HarfBuzz face has a different address. The live variation lookup rejects that address, so the second metrics or caret request can fail.

**Recommendation** — Keep a canonical root alive and discoverable through its last variation. Compare stable root identity and canonical axes. Test two overlapping views in both release orders.

<a id="hcsr-544"></a>

### HCSR-544 — Resetting the last axis can keep the old variation

**High, font accuracy** · hcsr_font_engine.cpp · [451–490](thirdparty/hcsr_newest/native/codecs/hcsr_font_engine.cpp#L451)

Create a width variation at 80 then derive one at the default 100. Removing the last non-weight override leaves an empty vector. The ID remains the supplied parent ID and comparison is bypassed. The old 80 instance is returned. Identical nonempty settings reached through different parents also fragment the cache.

**Recommendation** — Derive every key from the original base and the final normalized overrides. Check equivalent direct and nested requests, reset to default and explicit weight precedence.

<a id="hcsr-545"></a>

### HCSR-545 — A 3D surface has no driver for follow-up frames

**High, Godot 3D** · html_surface_3d.cpp · [76–95](modules/html_css/html_surface_3d.cpp#L76) · [127–138](modules/html_css/html_surface_3d.cpp#L127) · html_surface_3d.h · [39–72](modules/html_css/html_surface_3d.h#L39) · html_render_target.cpp · [146–175](modules/html_css/html_render_target.cpp#L146) · html_surface_hcsr_newest_backend.cpp · [538–565](modules/html_css/backend/html_surface_hcsr_newest_backend.cpp#L538) · [938](modules/html_css/backend/html_surface_hcsr_newest_backend.cpp#L938) · [1131–1140](modules/html_css/backend/html_surface_hcsr_newest_backend.cpp#L1131)

The 3D wrapper forwards setters and a changed signal but has no process callback to poll publication or drive requested steps. A CSS animation, pending glyph upgrade or retry can stall after the initial render even when the underlying backend requests another step.

**Recommendation** — Share the render target scheduler with the 3D wrapper. Wake on pending work, poll on the current frame and sleep once idle. Check animation, first glyph and injected recovery on a mesh.

<a id="hcsr-546"></a>

### HCSR-546 — Ordinary text can suppress the whole document

**High, Godot validation** · html_source_validator.cpp · [37–69](modules/html_css/bridge/html_source_validator.cpp#L37) · [87–127](modules/html_css/bridge/html_source_validator.cpp#L87) · html_document.cpp · [75–81](modules/html_css/html_document.cpp#L75) · html_surface_hcsr_newest_backend.cpp · [574](modules/html_css/backend/html_surface_hcsr_newest_backend.cpp#L574) · [1113](modules/html_css/backend/html_surface_hcsr_newest_backend.cpp#L1113)

The event check searches all text. The paragraph <p>one=1</p> matches an event name. A CSS comment mentioning .wasm also adds an error. The backend gates rendering on source validity.

**Recommendation** — Validate actual tag attributes and resource tokens with the parser. Keep unsupported script and URL restrictions and test harmless examples beside real disallowed constructs.

<a id="hcsr-547"></a>

### HCSR-547 — Authored fonts jump ahead of earlier system families

**High, Godot text** · hcsr_newest_text.cpp · [128–150](modules/html_css/backend/hcsr_newest_text.cpp#L128) · [169–177](modules/html_css/backend/hcsr_newest_text.cpp#L169) · [226–240](modules/html_css/backend/hcsr_newest_text.cpp#L226)

For Arial, Brand with Arial installed and Brand supplied by the page, the authored list is emitted first and the system stack is appended last. Brand can replace Arial for the entire Latin run. The split also repeats the quoted-comma problem in HCSR-455.

**Recommendation** — Build a single ordered family sequence with matched author and system candidates in place. Test distinctive advances and missing glyphs.

<a id="hcsr-548"></a>

### HCSR-548 — Input to visible stops at recording and sums unrelated views

**High, diagnostics** · hcsr_newest_performance_monitor.cpp · [77–112](modules/html_css/backend/hcsr_newest_performance_monitor.cpp#L77) · html_surface_hcsr_newest_backend.cpp · [529–569](modules/html_css/backend/html_surface_hcsr_newest_backend.cpp#L529) · [1695](modules/html_css/backend/html_surface_hcsr_newest_backend.cpp#L1695)

The timestamp is consumed at recording success. There is no display completion in that interval. Monitor reads sum the last values from every surviving view. A dormant view with a previous 6 ms result can add 6 ms to a new 2 ms sample. Scene and recording values can also describe different frames.

**Recommendation** — Label this input to recording. Associate samples with view, input sequence and host frame. Track activation and actual presentation separately where available without inserting a blocking wait.

<a id="hcsr-549"></a>

### HCSR-549 — Document reload retains old font configurations

**Medium-high, Godot text** · hcsr_newest_text.cpp · [60–65](modules/html_css/backend/hcsr_newest_text.cpp#L60) · [111–127](modules/html_css/backend/hcsr_newest_text.cpp#L111) · [171–197](modules/html_css/backend/hcsr_newest_text.cpp#L171) · [254–256](modules/html_css/backend/hcsr_newest_text.cpp#L254) · [459–472](modules/html_css/backend/hcsr_newest_text.cpp#L459) · hcsr_newest_text.h · [18–37](modules/html_css/backend/hcsr_newest_text.h#L18) · html_surface_hcsr_newest_backend.cpp · [590](modules/html_css/backend/html_surface_hcsr_newest_backend.cpp#L590)

Configure increments a generation and clears only authors. Font stacks, optical support and face-file entries keyed by previous generations cannot hit again. Metrics, shared ownership and lazily registered caret faces can stay until destruction. Repeated theme reloads grow a long-lived view.

**Recommendation** — Retire superseded entries when no pending packet or atlas user needs their RIDs. Reuse unchanged stacks by immutable font configuration. Track live bytes after 100 reloads.

<a id="hcsr-550"></a>

### HCSR-550 — Font resolution serializes file access and rebuilds long keys on hits

**Medium-high, Godot text** · hcsr_newest_text.cpp · [20–35](modules/html_css/backend/hcsr_newest_text.cpp#L20) · [101–125](modules/html_css/backend/hcsr_newest_text.cpp#L101) · [156–165](modules/html_css/backend/hcsr_newest_text.cpp#L156) · [180–193](modules/html_css/backend/hcsr_newest_text.cpp#L180) · [475–499](modules/html_css/backend/hcsr_newest_text.cpp#L475)

Every shape request builds axis data and serializes every author face before lookup. A miss runs the factory including asset loading under a process-wide mutex. One large first-use font can delay another view resolving an unrelated face.

**Recommendation** — Compute the configuration identity once per stylesheet change, probe a typed key before creating dictionaries and publish per-key results under a short lock. Preserve immediate resolution.

<a id="hcsr-551"></a>

### HCSR-551 — New metric RIDs repeatedly process the entire font

**Medium-high, font cost** · hcsr_newest_text.cpp · [290–315](modules/html_css/backend/hcsr_newest_text.cpp#L290) · [515–529](modules/html_css/backend/hcsr_newest_text.cpp#L515) · hcsr_font_engine.cpp · [279–296](thirdparty/hcsr_newest/native/codecs/hcsr_font_engine.cpp#L279) · [329–360](thirdparty/hcsr_newest/native/codecs/hcsr_font_engine.cpp#L329) · [495–501](thirdparty/hcsr_newest/native/codecs/hcsr_font_engine.cpp#L495)

A new optical size or variation RID registers all source bytes to obtain metrics, then drops the base. Registration hashes every byte and on a hit compares the bytes under the global mutex. Caret initialization does the work again.

**Recommendation** — Own one base registration per immutable file and face, derive variants from it and release with resource retirement. Measure bytes hashed and copied during a size animation.

<a id="hcsr-552"></a>

### HCSR-552 — A filename can decide whether a face is italic

**Medium, Godot text** · hcsr_newest_text.cpp · [67–94](modules/html_css/backend/hcsr_newest_text.cpp#L67) · [142–148](modules/html_css/backend/hcsr_newest_text.cpp#L142) · [219–225](modules/html_css/backend/hcsr_newest_text.cpp#L219) · [415–419](modules/html_css/backend/hcsr_newest_text.cpp#L415)

The whole declaration body is searched for italic. An upright face in a folder named italic can be marked italic and suppress skew. Only the first URL is captured, repeating the fallback gap in HCSR-493. Equal-ranked Unicode subsets also collapse to one candidate as in HCSR-495.

**Recommendation** — Consume parsed active font descriptors, ordered source candidates and Unicode ranges. Test a misleading filename and an unavailable first URL.

<a id="hcsr-553"></a>

### HCSR-553 — Raster failures look like successful blank glyphs

**Medium, native text** · hcsr_font_engine.cpp · [948–955](thirdparty/hcsr_newest/native/codecs/hcsr_font_engine.cpp#L948) · [1032–1059](thirdparty/hcsr_newest/native/codecs/hcsr_font_engine.cpp#L1032) · [1109–1113](thirdparty/hcsr_newest/native/codecs/hcsr_font_engine.cpp#L1109)

Missing outline support and draw failure both return success with an empty bitmap. The static path tests dimensions but never checks the bitmap pointer before indexing it for positive dimensions. The latter is a conditional allocation-failure risk.

**Recommendation** — Separate intentional empty glyphs from unsupported formats and failed drawing. Check the pointer, try the other outline path where valid and avoid caching failed pixels as blank.

<a id="hcsr-554"></a>

### HCSR-554 — Cold monochrome glyphs pay for color lookup every time

**Medium, native text** · hcsr_font_engine.cpp · [176–199](thirdparty/hcsr_newest/native/codecs/hcsr_font_engine.cpp#L176) · [872–919](thirdparty/hcsr_newest/native/codecs/hcsr_font_engine.cpp#L872) · [1037–1053](thirdparty/hcsr_newest/native/codecs/hcsr_font_engine.cpp#L1037)

Even an ordinary static monochrome font incurs a table-directory search and a temporary HarfBuzz font, variation setup and PNG probe before the ordinary outline raster. Codepoint support also creates a font per query at lines 619–634.

**Recommendation** — Cache immutable color capabilities and table spans at registration. Reuse immutable nominal lookup state and benchmark unique glyphs, retaining color fallback.

<a id="hcsr-555"></a>

### HCSR-555 — Shaping exceptions leak native resources

**Medium, native text** · hcsr_font_engine.cpp · [666–708](thirdparty/hcsr_newest/native/codecs/hcsr_font_engine.cpp#L666) · [715–720](thirdparty/hcsr_newest/native/codecs/hcsr_font_engine.cpp#L715) · [740–744](thirdparty/hcsr_newest/native/codecs/hcsr_font_engine.cpp#L740) · [1168–1172](thirdparty/hcsr_newest/native/codecs/hcsr_font_engine.cpp#L1168)

The feature vector can throw after raw font and buffer handles are acquired. The catch clears the count but releases neither. This matters when transient memory pressure causes repeated retries.

**Recommendation** — Use scoped handles as the caret path does. Validate finite, bounded sizes before conversion in shaping, metrics and raster paths.

<a id="hcsr-556"></a>

### HCSR-556 — Raster buckets miss both very small and very large assets

**Medium, SVG** · hcsr_svg_codec.cpp · [176–197](thirdparty/hcsr_newest/native/codecs/hcsr_svg_codec.cpp#L176) · hcsr_image_codec.h · [78–82](thirdparty/hcsr_newest/native/include/hcsr_image_codec.h#L78)

A 16px icon displayed at 1024px stops at 256px due to the 16× cap. An ordinary 8192px SVG displayed at 32px stays at 8192 because only non-scaling strokes enter the reduction loop. These are selector outputs before downstream limits.

**Recommendation** — Bound both paths using actual demand and storage limits. Retain buckets for reuse with an explicit quality policy for oversized content.

<a id="hcsr-557"></a>

### HCSR-557 — Mask wrapper changes the source selector context

**Medium, SVG** · hcsr_svg_codec.cpp · [88–110](thirdparty/hcsr_newest/native/codecs/hcsr_svg_codec.cpp#L88)

The source is nested in a new root and a synthetic rectangle is added. A source rule such as rect { display:none } can affect the carrier, and :root now addresses a different element. This is a risk dependent on codec selector handling.

**Recommendation** — Isolate the carrier from author rules or evaluate the mask against a separate reference box. Compare a mask made from paths with and without that unrelated rect rule.

<a id="hcsr-558"></a>

### HCSR-558 — Changing effect depth repeatedly reallocates full-view storage

**Medium, Metal** · hcsr_render_metal.mm · [195–212](thirdparty/hcsr_newest/native/renderers/metal/hcsr_render_metal.mm#L195) · [235–241](thirdparty/hcsr_newest/native/renderers/metal/hcsr_render_metal.mm#L235) · [274–303](thirdparty/hcsr_newest/native/renderers/metal/hcsr_render_metal.mm#L274)

Each depth owns a full-size texture and padded pixel buffer per slot. At 3840×2160 that pair takes about 63 MiB before overhead. Shrinking destroys surplus entries and dropping blend frees its buffer, so intermittent effects can recreate them on the next visit to that slot.

**Recommendation** — Use bounded reuse with a byte budget and short retention. Where possible allocate region-sized storage with explicit origin and filter padding. Preserve clears and draw order.

<a id="hcsr-559"></a>

### HCSR-559 — A clear still asks for the previous target contents

**Medium, Metal** · hcsr_render_metal.mm · [235–241](thirdparty/hcsr_newest/native/renderers/metal/hcsr_render_metal.mm#L235) · [258–267](thirdparty/hcsr_newest/native/renderers/metal/hcsr_render_metal.mm#L258)

Even with CLEAR_TARGET the owned encoder opens with Load then overwrites the target with a triangle. This requests unnecessary preservation, especially costly on tiled GPUs. An existing host encoder does need the draw.

**Recommendation** — Use a clear load action with the correct color on newly created encoders and retain the draw for borrowed encoders. Compare translucent clears across formats.

<a id="hcsr-560"></a>

### HCSR-560 — Each presenter compiles the same shader library

**Medium, Metal** · hcsr_render_metal.mm · [79–119](thirdparty/hcsr_newest/native/renderers/metal/hcsr_render_metal.mm#L79) · [351–357](thirdparty/hcsr_newest/native/renderers/metal/hcsr_render_metal.mm#L351) · [382–385](thirdparty/hcsr_newest/native/renderers/metal/hcsr_render_metal.mm#L382) · [419–422](thirdparty/hcsr_newest/native/renderers/metal/hcsr_render_metal.mm#L419)

Creating multiple presenters on one device recompiles the same source and recreates three pipelines synchronously. Driver caching may mitigate the actual delay.

**Recommendation** — Share immutable libraries per device and pipelines per format and sample count. Measure creation separately from steady-state frames.

<a id="hcsr-561"></a>

### HCSR-561 — Raw frames copy and allocate even when already tightly packed

**Medium, CPU** · html_surface_cpu_backend.cpp · [100–150](modules/html_css/backend/html_surface_cpu_backend.cpp#L100) · [170–177](modules/html_css/backend/html_surface_cpu_backend.cpp#L170) · html_frame_types.h · [45–65](modules/html_css/bridge/html_frame_types.h#L45)

The owning vector is reduced to a raw pointer and copied row by row to a fresh vector even for tight RGBA8. A 4K frame copies about 31.6 MiB before upload. Destruction also requests a global rendering sync off the render thread.

**Recommendation** — Pass through an exact-sized copy-on-write vector where ownership permits. Preserve strided and BGRA conversion. Trace outstanding GPU references before narrowing teardown synchronization.

<a id="hcsr-562"></a>

### HCSR-562 — A partial background alpha can be lost when properties are replayed

**Medium, Godot properties** · html_document.cpp · [70–72](modules/html_css/html_document.cpp#L70) · [239–263](modules/html_css/html_document.cpp#L239)

Both background color and the derived transparency toggle are stored properties. Setting alpha to 0.4, reading the toggle and writing that true value back resets alpha to zero. A serializer that emits both in registration order can reproduce it.

**Recommendation** — Serialize one canonical color. Make the convenience toggle non-stored and idempotent for a matching state. Test an actual resource round trip.

<a id="hcsr-563"></a>

### HCSR-563 — Metal is absent from two backend pickers

**Low, Godot properties** · html_render_target.cpp · [37–52](modules/html_css/html_render_target.cpp#L37) · [109](modules/html_css/html_render_target.cpp#L109) · [200–205](modules/html_css/html_render_target.cpp#L200) · html_surface_3d.cpp · [36–51](modules/html_css/html_surface_3d.cpp#L36) · [71](modules/html_css/html_surface_3d.cpp#L71) · [117–121](modules/html_css/html_surface_3d.cpp#L117)

The conversion and range checks accept six choices while both property hints list only five. A user configuring a target or 3D surface cannot select Metal through those pickers.

**Recommendation** — Use one shared enum hint and verify all six entries in the Inspector.

<a id="hcsr-564"></a>

### HCSR-564 — Placeholder color is stored but ignored

**Low, raw fallback** · html_surface_cpu_backend.cpp · [40–44](modules/html_css/backend/html_surface_cpu_backend.cpp#L40) · [61–68](modules/html_css/backend/html_surface_cpu_backend.cpp#L61) · html_surface_unsupported_backend.cpp · [33–40](modules/html_css/backend/html_surface_unsupported_backend.cpp#L33) · html_surface_3d.cpp · [131–137](modules/html_css/html_surface_3d.cpp#L131)

Changing placeholder_background on the raw or unsupported backend still fills with background_color. The explicit 3D placeholder color has no effect on that path.

**Recommendation** — Define separate placeholder and document clear behavior and test with visibly distinct colors.

<a id="hcsr-565"></a>

### HCSR-565 — Nested-rule lookahead can miscolor CSS and repeatedly scan long lines

**Low, editor only** · html_css_syntax_highlighters.cpp · [117–130](modules/html_css/editor/html_css_syntax_highlighters.cpp#L117) · [222–239](modules/html_css/editor/html_css_syntax_highlighters.cpp#L222) · [556–584](modules/html_css/editor/html_css_syntax_highlighters.cpp#L556) · [600–625](modules/html_css/editor/html_css_syntax_highlighters.cpp#L600)

A brace inside a quoted content value can make the property look like a nested selector. A long incomplete line of separate identifiers rescans the suffix for every token. Jumping ahead also builds discarded color maps for intervening lines.

**Recommendation** — Use lexical lookahead that skips strings and comments, cache the next delimiter and support state-only traversal for skipped lines.

---

<a id="part-23"></a>

## Part 23 — What the regression and performance tools can miss

[Finding index](#finding-index) · [Coverage by file](HCSR_REVIEW_PROGRESS.md)

Keep the steady-state tests and benchmark summaries. They answer different questions from first-draw correctness. Run pixel checks separately from timing and correlate both by input sequence, host frame and generation.

<a id="hcsr-566"></a>

### HCSR-566 — A failed interaction capture can reuse an old trace

**High, regression coverage** · compare-chromium-scene.ps1 · [38–51](thirdparty/hcsr_newest/tools/compare-chromium-scene.ps1#L38) · [102–113](thirdparty/hcsr_newest/tools/compare-chromium-scene.ps1#L102)

The PowerShell driver checks the geometry commands but launches Node immediately after the HCSR interaction command. A failed HCSR run followed by successful Node execution replaces the exit code. An earlier hcsr-interaction.json in the output directory can still match.

**Recommendation** — Check each exit code immediately. Require a fresh run identifier and both new trace files before comparison.

<a id="hcsr-567"></a>

### HCSR-567 — Hidden elements and case-only text changes can escape enforcement

**Medium-high, regression coverage** · compare-chromium-scene.ps1 · [19–36](thirdparty/hcsr_newest/tools/compare-chromium-scene.ps1#L19) · [59–79](thirdparty/hcsr_newest/tools/compare-chromium-scene.ps1#L59) · [105–118](thirdparty/hcsr_newest/tools/compare-chromium-scene.ps1#L105)

Reference comparison excludes display:none but the extra-element test uses all reference paths. If a hidden element exists there and acquires a visible actual box, neither test rejects it. PowerShell -eq also considers Foo and foo equal for edited text and selected values.

**Recommendation** — Check rendered state in both directions separately from semantic presence. Use case-sensitive value comparisons. Include a hidden-to-visible mutation and a case-only text edit.

<a id="hcsr-568"></a>

### HCSR-568 — Resize checks miss transient stale frames

**Medium-high, regression coverage** · verify-godot-region-resize.gd · [10–18](thirdparty/hcsr_newest/tools/verify-godot-region-resize.gd#L10) · [36–52](thirdparty/hcsr_newest/tools/verify-godot-region-resize.gd#L36) · hcsr_static_idle_smoke.gd · [33–52](modules/html_css/tests/hcsr_static_idle_smoke.gd#L33)

The region test waits eight frames after each change. Correct pixels on frame eight would pass even with seven stale frames. The idle test correctly checks 180 idle frames but deliberately starts after settling.

**Recommendation** — Keep steady-state assertions. Add a first eligible draw check of old and new regions and generation on both outputs, with a frame-indexed capture that does not change scheduling.

<a id="hcsr-569"></a>

### HCSR-569 — A frozen transformed blur can satisfy reuse checks

**Medium-high, regression coverage** · verify-godot-transformed-blur.gd · [39–61](thirdparty/hcsr_newest/tools/verify-godot-transformed-blur.gd#L39)

The test alternates rotations and demands unchanged geometry, instance and atlas upload counters. A renderer that ignores rotation can satisfy all three. It saves endpoint images but never checks a changed pixel or an expected transform on each frame.

**Recommendation** — Assert a changed transform and a discriminating sample for each angle in a correctness run, then measure reuse separately without readback.

<a id="hcsr-570"></a>

### HCSR-570 — The seam test passes a blank image

**Medium, regression coverage** · verify-godot-surface-seams.gd · [25–45](thirdparty/hcsr_newest/tools/verify-godot-surface-seams.gd#L25)

The expected interior color is the image’s own center pixel. Uniform background everywhere yields zero broken boxes at both output sizes.

**Recommendation** — Assert publication and a known foreground/background contrast before comparing the full interior. Include a vertical scan.

<a id="hcsr-571"></a>

### HCSR-571 — The cursor summary accepts malformed click sequences

**Medium, benchmarks** · cursor-benchmark-pass.gd · [55–82](thirdparty/hcsr_newest/tools/cursor-benchmark-pass.gd#L55) · summarize-cursor-benchmarks.py · [20–45](thirdparty/hcsr_newest/tools/summarize-cursor-benchmarks.py#L20) · [69–73](thirdparty/hcsr_newest/tools/summarize-cursor-benchmarks.py#L69)

Twelve frames containing ten hover and two press frames pass the count check. Repeated indices also pass. The reported update metric takes a maximum with combined press and release dispatch time, so it cannot locate the frame when a click was displayed.

**Recommendation** — Require the exact phase sequence, unique ordered indices and expected coordinates. Keep the documented cost proxy and separately pair each input with its first affected output.

<a id="hcsr-572"></a>

### HCSR-572 — An interrupted run can compare stale normalized screenshots

**Medium, benchmarks** · compare-paint-catalog.py · [6–25](thirdparty/hcsr_newest/tools/compare-paint-catalog.py#L6) · [37–38](thirdparty/hcsr_newest/tools/compare-paint-catalog.py#L37)

The Godot index is checked, then only existing PNGs are normalized into a reusable directory. If one indexed raw PNG is missing, an old normalized image can still satisfy the later file check. Array arithmetic can also broadcast a one-pixel dimension.

**Recommendation** — Validate both raw captures, exact image sizes and run identity for every entry. Composite in memory or use a clean per-run destination.

<a id="hcsr-573"></a>

### HCSR-573 — Unavailable counters are shown as zero work

**Medium, diagnostics** · hcsr_newest_performance_monitor.cpp · [22–50](modules/html_css/backend/hcsr_newest_performance_monitor.cpp#L22) · [95–116](modules/html_css/backend/hcsr_newest_performance_monitor.cpp#L95) · register_types.cpp · [101–103](modules/html_css/register_types.cpp#L101) · cursor-benchmark-pass.gd · [21–27](thirdparty/hcsr_newest/tools/cursor-benchmark-pass.gd#L21)

GPU submit, hit test and several stage-allocation counters are registered without switch cases. Their zeros are indistinguishable from measured idle values. Registration itself is conditional on a debug-enabled build.

**Recommendation** — Expose support metadata or omit unavailable counters. Have the capture harness verify monitor availability and store missing measurements explicitly.

---

<a id="part-24"></a>

## Part 24 — Scene ABI and shader generation

[Finding index](#finding-index) · [Coverage by file](HCSR_REVIEW_PROGRESS.md)

The scene ABI requires host face IDs to remain valid through runtime teardown ([hcsr_scene.h lines 176–178](thirdparty/hcsr_newest/native/include/hcsr_scene.h#L176)). For [HCSR-549](#hcsr-549), first separate lookup keys and temporary metric registrations from RID owners. Keep owners alive for the runtime even after lookup eviction. Discarding every old font immediately on reconfiguration would violate this contract.

The pinned generator was checked using read-only Git blobs in memory. All 14 source outputs, including all 30 embedded programs, matched exactly. This establishes that the shared source below reaches the generated adapters.

<a id="hcsr-574"></a>

### HCSR-574 — A shifted shadow cuts off at the viewport edge

**Medium, shared GPU shaders** · [hcsr_paint_shader.inc 55–88](thirdparty/hcsr_newest/native/include/hcsr_paint_shader.inc#L55) · [hcsr_scene_frame.hpp 223–231](thirdparty/hcsr_newest/native/renderers/common/hcsr_scene_frame.hpp#L223) · [Godot shader 2176](thirdparty/hcsr_newest/native/include/hcsr_shader_sources.h#L2176) · [OpenGL shader 3284](thirdparty/hcsr_newest/native/include/hcsr_shader_sources.h#L3284)

The shadow pass subtracts its offset before the vertical blur. The blur returns transparent whenever its center is outside the viewport, before evaluating the taps. For an opaque box at y=0 with a downward 4px shadow offset and 4px sigma, the first output row samples around y=−3.5. Taps from y=0.5 onward should still contribute. The guard removes them all. Use a horizontal offset too so the shadow is observable beside the box. This is separate from fractional sampling in [HCSR-525](#hcsr-525).

**Recommendation** — For positive sigma, reject only if the entire kernel misses the valid source. Keep per-tap bounds checks, transparent padding and the full normalization weight. For zero sigma retain the center check. Compare the first eight rows against a padded reference cropped to the viewport.

---

<a id="part-25"></a>

## Part 25 — Native rendering fixtures and coverage validation

The asymmetric GPU fixture checks every pixel. The hierarchy fixture deliberately poisons the CPU reference to expose accidental fallback. Both are useful patterns. The coverage generator includes deep trees, mixed transforms and backdrop commands. The following gaps concern what the test results establish.

<a id="hcsr-575"></a>

### HCSR-575 — The translated mask test also passes without translation

**Medium, validation** · group_fixture.h · [116–134](thirdparty/hcsr_newest/native/renderers/tests/group_fixture.h#L116)

The mask spans x=0 to 32 and is translated eight pixels. Samples at 20 and 50 fall inside and outside respectively with either transform. The group starts at x=8 so even checking its left edge cannot distinguish them.

**Recommendation** — Also sample x=36 and both sides of the translated x=40 boundary. Change the transform without changing mask identity.

<a id="hcsr-576"></a>

### HCSR-576 — Unwritten coverage can look like a correct empty group

**Medium, validation** · verify-gpu-coverage.gd · [33–45](thirdparty/hcsr_newest/tools/verify-gpu-coverage.gd#L33) · [59–63](thirdparty/hcsr_newest/tools/verify-gpu-coverage.gd#L59) · [82–98](thirdparty/hcsr_newest/tools/verify-gpu-coverage.gd#L82) · coverage_contract_test.cpp · [149–156](thirdparty/hcsr_newest/native/renderers/tests/coverage_contract_test.cpp#L149)

The output starts with repeated 0xcd bytes. As a float that is a large negative finite number. Clamping all four values yields an empty origin rectangle, so a skipped store can pass for that expected result. The same buffer survives 24 repeated dispatches. An empty manifest also passes.

**Recommendation** — Require the expected case set. Check writes and finiteness before clamping. Poison outputs for an independent first-dispatch correctness run before measuring steady-state timings.

<a id="hcsr-577"></a>

### HCSR-577 — A vertical shadow displacement can be ignored without failing the fixture

**Medium, validation** · group_fixture.h · [156–173](thirdparty/hcsr_newest/native/renderers/tests/group_fixture.h#L156)

Both samples are at y=32 well inside the tall filled region. Removing the four-pixel vertical offset leaves the right-hand shadow sample in the same uniform vertical band. Neither probe covers the top-edge clipping in HCSR-574.

**Recommendation** — Add asymmetric samples above and below the box and an edge-touching case with a padded reference.
