# ECS scenes in Godot: draft plan (revision 2)

Status: draft for review. Nothing is implemented. Revision 2 makes the integration with nodes and HCSR a central part of the design (2.3, 7.5, 7.6) and tests it from M2. Written 2026-12-22 against engine commit `258e83e743` and the prototype in `flxc/c-prototype` (commit `753f044`).

Audience: the project owner, and Astra as reviewer. The reviewer needs no other document. Section 13 lists the decisions where a second opinion matters most.

Each claim about existing code was read in the source or measured. Proposals and untested expectations are written as proposals. Syntax and names are placeholders.

---

## 1. Summary

**Goal.** Add a second kind of scene to Godot, in which every object is plain data in tables instead of a `Node`. Game code is written as systems: functions that state what they read and write. The engine uses those statements to run systems across all cores. The author never writes a lock, a thread or a job.

**Proposal in brief**

1. An ECS scene is a new resource (`.ecscn`), edited in the Godot editor with the usual tree, inspector and 3D view. At run time no `Node` is created for its objects.
2. An ECS scene runs inside a normal Godot scene through one host node, `EcsWorld3D`. Existing nodes and HCSR documents stay what they are, and are connected to the data by bindings that send only what changed (7.5, 7.6).
3. Systems are written in `.cgd` files and compiled to native code by the CGD pipeline the fork already has. C++, or any language with a C ABI, can register the same systems.
4. The schedule is a dependency graph built once from the declared reads and writes. Conflicting systems run in written order. Everything else may overlap.
5. All work finishes before the frame is drawn. There is no added latency and no asynchronous rendering.
6. The renderer and physics get bulk entry points, because per-object server calls would cancel the gain.

**Why the engine must change too.** On the test PC, the prototype updates 206,671 animated hierarchical objects in 3.8 ms. Extrapolating a measurement at 20,000 objects, Godot's renderer would then need about 25 ms on one thread just to accept that many new transforms, if each were a separate render instance. The simulation is not the bottleneck. The hand-over to the engine is.

**First decision point.** Milestones M0 to M2 build only the runtime and its connection to rendering, nodes and HCSR. If they miss the targets in section 11, the project stops before any language or editor work.

---

## 2. Measurements

PC: Ryzen 7 7800X3D (8 cores, 16 threads), Radeon RX 9070, Windows 11, Forward+, vsync off.

### 2.1 The prototype

`Tree3D.dll`, Release build, 206,671 nodes, drawing disabled, average of 240 frames:

| Workers | Frame | Speed-up |
|---:|---:|---:|
| 1 | 26.9 ms | 1.0 |
| 2 | 14.7 ms | 1.8 |
| 4 | 7.9 ms | 3.4 |
| 8 | 4.8 ms | 5.6 |
| 16 | 3.8 ms | 7.1 |

The basic idea works. Data in columns plus declared access scales well up to the number of physical cores.

### 2.2 Godot

Editor build `7adddbabd`, temporary project, medians of 30 to 40 frames except where noted:

| Operation, 20,000 objects | Time | Runs on |
|---|---:|---|
| Renderer accepts 20,000 moved instances | 2.44 ms (0.12 µs each) | one thread |
| Same instances, not moving | 0.01 ms | one thread |
| Whole frame with moved instances, GDScript loop included | 7.06 ms | |
| MultiMesh upload, engine computes the bounds | 0.29 ms | one thread |
| MultiMesh upload, bounds supplied | 0.04 ms | one thread |
| Whole frame with that MultiMesh | 0.34 ms | |
| Moving the root of 20,000 `MeshInstance3D` nodes, whole frame | 6.37 ms | mostly one thread |

| Other | Time |
|---|---:|
| Worker pool: start and wait for 16 empty jobs, median | 16 µs |
| Same, 99th percentile | 51 µs |
| Physics tick, 4,000 falling boxes, bodies only | 0.79 ms |
| Same boxes as `RigidBody3D` nodes | 2.86 ms |

**Limits of these numbers.** One run on one PC, with the user's own Godot editor open. The script is GDScript, so script-side costs are inflated, including the pool figure. "Renderer accepts" comes from the engine's own CPU setup timer and excludes script cost. The boxes were falling freely, so contacts are not represented. The physics figures come from Godot's monitor, which reports a one-second maximum. M0 replaces all of this with a repeatable benchmark.

### 2.3 HCSR and controls

Same PC and build. One `HTMLView` of 1280x720 on Vulkan, with absolutely positioned boxes each holding a number. Medians of 20 to 30 frames. "Prepare" is HCSR's own timer for one frame of one document, on the main thread.

| Elements in the document | Change 1 text | Move 1 element |
|---:|---:|---:|
| 25 | 0.6 ms | 0.14 ms |
| 125 | 1.4 ms | 0.18 ms |
| 500 | 5.4 ms | 0.41 ms |
| 1,000 | 10.7 ms | 0.82 ms |
| 2,000 | 25.4 ms | 1.6 ms |

- **An unchanged document costs nothing.** Its frame is reused.
- **Document size matters more than the number of changes.** With 1,000 elements, the whole frame takes 13.4 ms for 1 changed text and 16.1 ms for 100.
- **It is not layout.** For one changed text, HCSR's profile shows no layout calls: about 4 ms applying the change and 7 ms rebuilding the draw data of the whole document. A move skips that rebuild.
- **CSS grouping does not help.** Fixed panels, `contain: strict` and `overflow: hidden` gave the same time.
- **Splitting into views helps only if they do not all change.** Eight views of 125 elements, one text changed in each, take 12.0 ms in total because they are prepared one after another.
- **Sending many changes has a cost that grows faster than their number:** 0.2 ms for 100 and 15.7 ms for 1,000. Each change searches the document from the start for its `id` (`SceneModel.cs:259`).

For comparison, 1,000 Godot `Label` nodes: moving all of them does not measurably change the frame time. Changing all their texts adds about 9 ms, and changing 100 adds 0.2 ms.

### 2.4 What follows

- Moving separate render instances costs about 0.12 µs each and cannot use more cores today.
- For many copies of a mesh, a batched path is about 60 times cheaper to submit than separate instances when the bounds are supplied.
- Synchronising physics bodies to nodes costs about 0.5 µs per body per tick here, more than twice the simulation itself.
- The existing UI is not slow to *talk to*. It is slow when a large document is touched every frame. The integration must therefore control what is touched, not only how.
- Splitting work costs in the order of 16 µs. Work shorter than about 50 µs should stay on one thread.

---

## 3. What the prototype gets right

Keep these:

- **Data and code are separate.** The host owns all state. The game library holds only functions and descriptions. This also makes hot reload possible.
- **Access is part of the function signature.** The author writes `READ(Position, p)` and receives a typed pointer. There is no separate registration to forget.
- **Per-object systems and whole-world tasks are different things.** Systems are split over cores. Tasks run once.
- **Structural changes are deferred**, so spawning never blocks a parallel system.
- **Handles have generations**, so a stale reference reads as "gone".
- **Thread-bound APIs are isolated** in main-thread tasks.
- **`explain`** prints why things do or do not run together.

---

## 4. Design holes in the prototype, and proposed answers

### 4.1 Defects

These matter even if the Godot work never happens.

| # | Problem | Evidence | Answer |
|---|---|---|---|
| D1 | **Conflicting systems can run in the wrong order.** Launch only checks what is running *now*, not what is still waiting earlier in the list. | Reproduced. Systems A (writes X), B (reads X, writes Y), C (reads Y): C ran before B in 100 of 100 frames. `scheduler.c:241`. `Tree3D` has the same shape: `ComputeWorld` can run before `Animate`, giving transforms one frame late. The README promises declaration order. | Build a fixed graph: for each conflicting pair, the earlier one points to the later one. |
| D2 | **A full job queue silently loses jobs, and the step then waits forever.** | By reading. `q_push` returns 0 at 4,096 entries, both callers ignore it and still count the job. A `parallel_for` over more than about one million rows can reach it. | Jobs are index ranges claimed from a counter, so there is no queue to fill. |
| D3 | **A system can race with itself.** Writing component T while also using `QUERY(T)` or `LOOKUP(T)` is accepted. One chunk then reads rows another chunk is writing. | By reading. The load check in `world.c:618` only rejects the `_MUT` forms. | Reject at load. Offer the two alternatives in 5.4. |
| D4 | **Creating objects can move the slot table while other workers read it.** | By reading. `world.c:100` reallocates under `create_lock`, but `api_lookup` takes no lock. | A paged slot table whose pages never move. |
| D5 | **`Tree3D` rebuilds its hierarchy only when the row count changes.** Reparenting, or one destroy plus one create, is missed. Depth stops at 32 without an error. | By reading. The first part is acknowledged in a comment. | A structure version number, plus cycle detection with an error. |

### 4.2 Missing concepts

| # | Hole | Answer |
|---|---|---|
| H1 | `QUERY`, `FIRST` and `register_of` see only the first table containing a component. A system is tied to one prefab. | Systems match every object type having the required components. |
| H2 | Conflicts are per component for the whole world. Two systems writing `Position` of unrelated types cannot overlap. | Conflicts are per component *and* object type. |
| H3 | 64 components and 8 clauses per system. | Variable-size sets. They are only used when building the graph, so size does not affect frame time. |
| H4 | Every step is a full barrier, even with nothing to apply. | Synchronise only where a later system needs the structural changes. |
| H5 | No way to change another object from a system, for example "this bullet damages that enemy". | Messages (5.4). This is the most important addition for keeping code simple. |
| H6 | No change detection, so everything is recomputed and resent. | A version number per page and column. |
| H7 | The row macro calls the host through a function pointer to compute `ctx->self` for every row. That blocks vectorisation. | Generate `self` only when the body uses it. |
| H8 | Fixed job sizes of 512 and 256 rows, whatever the cost per row. | Size jobs from measured cost (6.3). |
| H9 | One global lock, and wake-ups of all waiting threads. | Atomic counters inside the ECS runner (6.2). |
| H10 | No strings, arrays or references to engine resources. | Asset handles, interned names, and slices into pools (5.2). |
| H11 | Command order depends on which worker ran which chunk. | Apply commands in the order (system, page, position), which does not depend on workers. |
| H12 | No fixed step, pause or time scale. | Phases tied to Godot's main loop (6.1). |
| H13 | No scene file, editor, save format or data migration. | Sections 8 and 9. |
| H14 | Undeclared access is trusted. | The generated signature is the only way to reach data, plus debug checks (7.4). |

---

## 5. Data model

### 5.1 Terms

| Term | Meaning | Nearest Godot idea |
|---|---|---|
| Component | A small struct of plain data | A group of properties |
| Object type | A fixed list of components | A node class, or a scene used as a prefab |
| Object | One row in the table of its type | A node |
| Resource | One instance per world, such as `Wind` or `Time` | An autoload |
| System | Code that runs for each matching object | `_process`, for all objects at once |
| Task | Code that runs once | A manager's `_process` |
| World | All tables of one running ECS scene | A scene instance |

### 5.2 Components

Components are plain data, copyable with `memcpy`. Allowed fields:

- numbers, booleans, enums, the Godot math structs, and fixed-size arrays of these;
- `Entity`: a handle to another object;
- `Asset<T>`: a 32-bit index into a world table holding the real `Ref<Mesh>`, `Ref<Material>` and so on. Workers never touch reference counts;
- `Name`: an interned string number;
- `Slice<T>`: a variable-length list in a pool owned by the world.

A schema (name, type, offset, default) is stored for every field. The inspector, scene file, hot reload, debugger and save games all use the same schema.

### 5.3 Storage

- One table per object type.
- A table is a list of pages. A page holds 1,024 rows, and each column is contiguous and cache-line aligned within its page.
- Pages never move, so growth cannot invalidate a pointer and has no copy spike.
- A page is also the unit for jobs, change versions and culling cells.
- Removal moves the last row into the hole, as in the prototype.
- Handles are 64 bits: slot and generation, in one table for the whole world.

**Object types stay fixed in version 1.** There is no "add component" at run time. That is the main source of complexity in other ECS designs, because it moves rows between tables. The replacement is a cheap *enabled* bit per optional component, for example `Burning`, which systems skip when off. An explicit "become another type" operation can come later if a real game needs it.

### 5.4 Reaching other objects

| Need | Tool | Safe because |
|---|---|---|
| Read another object | `lookup T` | Rejected if the same system writes T |
| Read T of others while writing own T | `previous T` | Reads a copy from before the system. It costs memory and is declared explicitly |
| Change another object | `send Message` to a handle | Messages are stored per job, then handled by a normal system |
| Create or destroy | `create`, `destroy` | Deferred |
| Total, minimum or count | `reduce` into a resource | One partial result per job, combined in page order |
| Anything else | A task | Runs alone on its data |

Messages are grouped by target object before the receiving system runs. The receiver can therefore run in parallel, with each object processing its own messages.

```c
message Damage { float amount; }

system bullet_hit(Bullet; read Hit hit; send Damage out) {
    if (hit.target) { send(out, hit.target, { 10.0f }); }
}

system take_damage(Enemy; write Health hp; receive Damage list) {
    for (int i = 0; i < list.count; i++) { hp->value -= list.items[i].amount; }
    if (hp->value <= 0) { destroy(self); }
}
```

This covers the usual reason ECS code needs locks.

### 5.5 Determinism

The same build, input and step sizes give the same data and row order, whatever the number of workers. Two things are excluded: the numeric value of handles created in parallel, and identical results across different CPUs or compilers. Handles must not be used as random seeds, which the prototype's demos do through `self.slot`. A stable `Id` component serves that purpose.

---

## 6. Execution

### 6.1 Where it runs in the frame

Hooks follow the order of `Main::iteration` and `SceneTree::process`:

| Phase | When | Typical content |
|---|---|---|
| `fixed` | Each physics tick, before the physics step | Forces, AI, gameplay |
| `fixed_results` | Start of the next tick, where nodes get physics results | Read moved bodies |
| `update` | Each frame, after the nodes' `_process` | Animation, visual effects |
| `transforms` | After `update` | World transforms from the hierarchy |
| `present` | After `update`, alongside `transforms` and `extract` | Send changed values to nodes, prepare HCSR documents |
| `extract` | Last, before `RenderingServer::draw` | Fill the render buffers |

Every phase finishes before the main loop continues, and the main thread works on jobs while it waits. What is drawn is therefore always the current frame, so HCSR and OpenXR keep the same-frame behaviour they have now. The plan does not use or need Godot's separate render thread.

**Later option.** `update` could start before the nodes' `_process` and finish after it, so that both really overlap. It needs strict rules on what scripts may read meanwhile, so it is not in version 1.

### 6.2 Using Godot's worker pool

Creating a second set of threads would compete with Godot, Jolt and the renderer for the same cores. The ECS uses the existing `WorkerThreadPool`, with one constraint learned from its code: every task goes through one mutex, and `wait_for_group_task_completion` makes the caller sleep instead of help.

So the ECS posts one *runner* per worker at the start of a phase. Runners then take jobs from the ECS graph with atomic counters and never touch the pool until the phase ends. The main thread runs the same loop. If every pool thread is busy loading resources, the main thread still completes the phase alone, only slower.

No change to the pool is needed for version 1.

### 6.3 What is worth running in parallel

This is decided from measured cost, not by the author. For each system the engine keeps a moving average of time per row:

- expected total under about 50 µs: run on one thread, no split;
- otherwise: size jobs to about 50 to 100 µs, rounded to whole pages;
- systems that do not conflict overlap even when each is too small to split.

The two constants are starting guesses, to be tuned in M1 on the PC and on the Quest 3S.

| Work | Parallel? | Reason |
|---|---|---|
| Per-object movement, animation, timers, AI state | Yes, by page | Independent rows |
| World transforms | Yes, by depth level | Siblings are independent. Small levels stay serial |
| Preparing render data | Yes, by page | Writes to separate ranges |
| Computing bounds | Yes, by page | One result per page |
| Neighbour searches | Yes, after building a grid | Building is a parallel sort, queries only read |
| Ray casts | Yes, in batches | Read-only between physics steps |
| Reading physics results | Yes, by body | Independent bodies |
| Physics step | Already is | Jolt uses the pool internally |
| Applying creates and destroys | Serial at first | Usually few. Split by table if M1 shows a cost |
| Renderer's spatial index update | Serial | Shared tree. Avoid it by batching (7.2) |
| Resource creation, windows, input, audio, nodes, scripts | Main thread | Existing engine rules |
| Long chains where each step needs the last | No | Nothing to split |

A long list of small systems that all write the same component also cannot overlap. The explain panel shows this as the *critical path*: the shortest possible frame with unlimited cores. That number tells the author whether splitting a component would help.

### 6.4 Explain

A panel in the editor, extending the prototype's text output, answers three questions:

1. What ran, when, and on which worker?
2. Why did B wait for A? For example "both use `Velocity` of `Zombie`; A writes it".
3. What is the critical path, and which system limits it?

---

## 7. Engine integration

### 7.1 Current bottlenecks

| Place | What happens today | Consequence |
|---|---|---|
| `scene/main/scene_tree.cpp:1193` | Each processing node is visited through a virtual notification | Poor use of the CPU cache. Node threading works on whole groups |
| `scene/3d/node_3d.cpp:112` | A parent's move recurses through all children. Notifications are then flushed one by one | Serial |
| `renderer_scene_cull.cpp:4385` | Dirty instances are updated one by one: bounds, spatial tree, light pairing | Serial, 0.12 µs each |
| `servers/server_wrap_mt_common.h:267` | A server call from another thread is copied into a shared queue | Workers must not call servers per object |
| `mesh_storage.cpp:2154` | A MultiMesh needs a complete `Vector<float>`, and computes bounds from all rows when none are given | An extra copy and a serial loop |
| MultiMesh in general | One bounding box for all rows | No culling inside the group |
| `html_render_surface.cpp:711` | HTML documents are prepared one after another on the main thread | Costs add up |
| `jolt_body_3d.cpp:1076` | Each moved body calls a script-style callback with a `Variant` | About 0.5 µs per body |

### 7.2 Rendering

**Path A: batches, the default.** Objects sharing mesh, material and render settings are drawn through MultiMesh-style buffers. The ECS computes transforms, previous transforms for motion vectors, colours and bounds in parallel, then submits each batch with one call.

One batch per mesh would lose culling, so batches are divided into spatial cells, each with its own bounds. Cell size and assignment are the main open problem of this path. Known differences from separate instances:

- culling, shadow culling and mesh detail level are decided per cell, not per object;
- transparent objects do not sort correctly between cells;
- the Mobile and Compatibility renderers limit lights per instance, which would become per cell.

Changes needed in the engine: submit from a raw pointer with supplied bounds, and update only changed ranges.

**Path B: separate instances**, for objects that need exact culling, sorting, light limits or lightmaps. A new bulk call takes arrays of handles and transforms. The bounds and per-instance data are computed in parallel. The spatial tree and pairing remain serial, but can be skipped where an object's padded box did not change. That shortcut must be proven not to alter shadows or lighting, since rendering accuracy is a requirement. The bulk call can ship without it.

The author picks a path per object type. The default is A for opaque meshes and B for everything else.

**Interpolation.** For objects moved in `fixed`, the ECS keeps the previous transform and interpolates in `extract`, in parallel. It does not use the scene tree's interpolation.

### 7.3 Physics (Jolt)

- `Body` and `Collider` components create Jolt bodies directly, without nodes.
- Before the step, forces, velocities and kinematic targets are sent in bulk.
- After it, the ECS reads Jolt's list of active bodies in parallel straight into the transform columns. `jolt_space_3d.cpp:78` already uses that list.
- Contacts become messages.
- Ray casts are sent in batches. Godot's current ray query calls `flush_pending_objects()` on every call (`jolt_physics_direct_space_state_3d.cpp:455`). The batch must flush once first, then run read-only.

ECS bodies and node bodies share one physics space, so they collide normally. Only Jolt is supported in version 1.

### 7.4 Native code

**How native works today.** A `.cgd` script can contain `native` functions. The editor extracts them, compiles them with Clang, MSVC, GCC or the NDK, and loads the library. On export, all scripts are linked into one library per target. A script calls one native function at a time. Arguments are numbers, strings, or read-only views of packed arrays, and arrays come back as new arrays.

That is right for occasional calls and wrong for this use. A system needs writable pointers to many columns, called from any worker, with no `Variant` involved.

**What to add.** The compiler, cache, diagnostics, completion, hot reload and export steps are reused. New parts:

1. New declarations at file level: `component`, `message`, `resource`, `object`, `system`, `task`, `schedule`.
2. The transpiler turns each `system` into a C function containing the loop over a page, with the body inlined, and a description of what it accesses.
3. Each file exposes one entry point returning a table of descriptions, very close to the prototype's `EcsModuleDesc`.
4. The engine loads that table and calls the functions directly with raw pointers.

```c
ecs;   // this .cgd file declares ECS code

component Velocity { Vector3 value = {0, 0, 0}; }
resource  Wind     { Vector3 direction; float strength; }

object Leaf { Transform; Velocity; RenderMesh; }

system drift(all; write Velocity v; read Wind wind) {
    v->value = vec3_add(v->value, vec3_scale(wind->direction, wind->strength * dt));
}

system move(all; write Transform xf; read Velocity v) {
    xf->origin = vec3_add(xf->origin, vec3_scale(v->value, dt));
}

schedule update { drift; move; }
```

`all` means every object type with these components. A type name restricts it.

A body is ordinary C or C++ working on plain structs. It has no access to nodes, scripts or `Variant`. A small math header mirrors Godot's `Vector3`, `Quaternion` and `Transform3D`, with sizes and offsets checked at load for both float and double builds.

**Safety.**

- The body only receives what its signature lists. `read` gives `const` pointers.
- At load, the engine rejects invalid combinations such as D3.
- The editor warns about writable `static` or global variables in ECS files.
- Debug builds check handles and detect writes to read-only pages by checksum.
- C cannot be made fully safe. Bad pointer arithmetic can still corrupt memory.

**Other languages.** The description table is a C ABI, so a GDExtension in C++, Rust or another language can register systems the same way.

**GDScript and ordinary CGD** can create a world, spawn objects, read and write components by handle, and send and receive messages, on the main thread only. They do not run as parallel systems, because the script VM's values and reference counts would cancel the benefit.

**Targets.** Windows, Linux, macOS and Android, the ones CGD native supports. Web is not covered.

### 7.5 Working with existing nodes

A game is mostly existing nodes: cameras, lights, audio, particles, animated characters, controls. The ECS must drive them, not replace them.

**Principle.** Nodes and documents are *outputs* and *inputs* of the data, never part of it. Systems never touch a node. They write components, and the engine carries changes across at one point in the frame.

**Which side an object belongs to**

| Object | Where it lives |
|---|---|
| Many similar things: units, bullets, leaves, props | ECS object, drawn by the ECS |
| Something that needs a node's features: a character with a skeleton, a light, a sound, particles | ECS object with a *companion node* |
| One-off things: camera, environment, menus, level logic | Node, connected by a binding if needed |

**Companion nodes.** An object type can name a normal `.tscn`, for example `companion "res://enemy_visual.tscn"`. The engine creates it on the main thread, reuses it from a pool, and removes it with the object. The skeleton, animation tree, sounds and particles inside work unchanged.

**Bindings** connect a component field to a node property, and are set in the inspector or in code:

```c
bind Enemy.Transform      -> companion.global_transform;
bind Enemy.Health.value   -> companion/Bar.value;
```

1. A system writes `Health`. That marks the page as changed.
2. In `present`, workers compare changed pages with the last value sent and collect real differences.
3. The main thread applies that short list through the setter's direct pointer, without `Variant` conversion where the type allows it.

So 10,000 enemies of which 30 were hit cause 30 property writes. The main-thread cost follows the number of *visible changes*. If every companion moves every frame, there is still a cost per node (about 0.25 µs for a plain mesh node, from 2.2), which is why large crowds should be drawn by the ECS.

**The other direction**

- Signals become messages: a button's `pressed` or an area's `body_entered` can be bound to a message type.
- A `FollowNode` component copies a node's transform into the data before `update`.
- Scripts use `world.spawn(...)`, `world.send(...)` and `world.get(...)` on the main thread.
- Messages marked `export` arrive as signals, in one batch per frame.
- Pausing, visibility and removal follow the host node.

### 7.6 HCSR

HCSR already has the right shape: changes are queued, and each document is prepared once per frame just before drawing (`frame_pre_draw`). What is missing is control over how much is touched, and use of more than one core. There are four parts, in order of importance.

**1. Bind values, and send only visible changes.**

```c
bind Player.Health.value -> hud "#hp"    text "%d";
bind Player.Speed.value  -> hud "#speed" text "%.0f km/h" every 0.1s;
bind Player.Heading      -> hud "#arrow" rotate;
```

The formatted result is compared, not the raw value, so speed going from 87.31 to 87.34 sends nothing. Several writes to one element in a frame become one. `every` limits values nobody can read at 120 Hz. Formatting and comparing run on workers. Everything goes to HCSR in one native call, without the array of dictionaries scripts use today. Elements are found once and kept as handles, which removes the search measured in 2.3.

Movement, rotation, scale and opacity use transforms and never a layout property. That is the cheap path in 2.3.

**2. Prepare documents on workers, in the same frame.** HCSR's interface documents that different scenes may be stepped at the same time, and each view here already has its own runtime. Today they run one after another on the main thread. The proposal:

- after all scripts and `update` are finished, each changed document becomes a job;
- these jobs run *alongside* `transforms` and `extract`, on other cores;
- all of them finish before drawing starts.

The picture contains this frame's data, as it does now. No latency is added and rendering stays synchronous. A 5 ms document would then cost frame time only if it takes longer than the ECS work beside it. The cost of a frame becomes that of the slowest document instead of the sum.

This has not been tried. Points to verify: text shaping calls back into Godot, and `hcsr_newest_text.cpp` holds a shared font lock in places, which could limit the gain. Image loading callbacks and view signals must stay on the main thread. A script that edits a document from its own `frame_pre_draw` handler would miss the cut-off, so views opt in.

**3. Split documents by how often they change.** A static menu, a HUD and a scoreboard should be separate views, because cost follows the size of a document that changed. The editor can warn when a large document changes every frame, and name the binding responsible.

**4. Do not use one document element per world object.** For 500 health bars or name tags above units, moving elements one by one is the wrong tool. Instead, HCSR draws a *template* once into a texture and the ECS draws it as instanced quads, with position, fill amount and colour from components. The author keeps designing in HTML and CSS. Limit: parts that differ per object must be simple values such as a fill, a colour, a number from a digit strip, or one of a set of prepared images.

**Lists** such as an inventory or a scoreboard bind a query to a parent element and a row template. Rows are matched by object handle, so the engine sends only insertions, removals, moves and changed cells. Only visible rows exist in the document.

**Input.** HCSR reports the element that was clicked. Bound rows and templates know their object, so a click becomes a message with that object's handle. Clicks on instanced templates are found by an ECS query, since HCSR does not know their positions.

**A possible fix in HCSR itself.** The largest single gain is probably there: rebuild only the draw data of changed elements instead of the whole document. It would help every project using HCSR, with or without ECS, and is separate work. This plan does not depend on it. Finding elements through an index is a much smaller fix of the same kind.

**Example budget: a HUD of 125 elements changing every frame, two static menus, and 300 health bars**

| Part | Cost on this PC | Basis |
|---|---:|---|
| Two unchanged menus | about 0 | Measured |
| HUD, several texts per frame | 1.4 to 2.1 ms, on a worker beside other jobs | Time measured on the main thread. Worker use is untested |
| 300 health bars | One instanced batch | Batch cost measured with cubes, not with this template |
| Same content as one large document | about 5 to 11 ms on the main thread | Measured for 500 to 1,000 elements |

---

## 8. Scene file and editor

### 8.1 File

`.ecscn` is text, for readable diffs. It stores object types used, objects with parent and changed values only, nested ECS scenes with their overrides, and external resources. Export writes a binary form laid out by column, which loads by copying pages and patching handles and asset numbers. Component values are stored by field name, so a changed struct can still load an older file.

It is a new resource type, `EcsScene`, not a variant of `PackedScene`. Many editor and engine checks compare against `"PackedScene"` by name, for example `editor_node.cpp:1814` and `:6702` and `filesystem_dock.cpp:1605`. Each must be reviewed. The extension must not be `.escn`, which Godot already uses for Blender exports.

An ECS scene can be the project's main scene. The engine then creates the host node itself.

### 8.2 Editing

Godot's scene tree, inspector, undo, selection and gizmos all operate on nodes. Rewriting them would cost more than the rest of this plan.

**Proposal:** while an ECS scene is open in the editor, each authored object is represented by a lightweight editor-only node, `EcsObjectProxy3D`. The inspector shows its components as sections, using the schema. Saving converts proxies to `.ecscn`. Running the game never creates them.

- For: the standard tools work, and users keep the workflow they know.
- Against: editing has node costs. Scenes with a few thousand hand-placed objects are fine by design. Hundreds of thousands are not, and should be generated by a task or a scatter tool.

The editor view previews static data. Systems run only when the game runs, or on an explicit *Simulate* button that works on a copy.

### 8.3 Hierarchy

`Parent` is an optional component. Types without it have no hierarchy cost. The derived order, grouped by depth, is rebuilt only when the structure version changes. Destroying a parent destroys its children, as in Godot, with an explicit *detach* alternative. The prototype turns the children into roots instead.

---

## 9. Hot reload and debugging

- State lives in the engine, so changed code is swapped between frames.
- If a component changed, its columns are converted by field name. New fields get their default. A change that cannot be converted is reported and the old code keeps running.
- The remote debugger gets a world view: types, row counts, one object's values, and the graph.
- Each system appears by name in the profiler.

---

## 10. Out of scope for version 1

Adding components at run time, networking, skeletal animation and `AnimationPlayer` on ECS objects, navigation agents, particles, audio sources as objects, 2D, script systems on workers, GPU simulation, worlds running concurrently with each other, and conversion of existing node scenes. An object needing one of these uses a companion node (7.5).

---

## 11. Milestones

Each one ends with something measurable. Later ones are not started if an earlier target fails.

| # | Content | Done when |
|---|---|---|
| **M0** | Repeatable benchmark in the repository: moving instances, hierarchy, physics, spawn and destroy. Node version, *best hand-written version* (MultiMesh plus CGD native), and prototype | Numbers reproduce within 10% over 5 runs, on the PC and the Quest 3S |
| **M1** | `modules/ecs`: tables, handles, commands, messages, graph, runners. Systems in C++ only, no rendering | Tree workload within 10% of the prototype at 1, 8 and 16 workers. A randomised test shows identical data for 1 to 16 workers over 10,000 generated schedules. D1 to D5 each have a test |
| **M2a** | Rendering path A, and the host node | 200,000 moving objects: main-thread submission under 1 ms and whole CPU frame under 8 ms on the PC. Image comparison with the node version. Same-frame check with HCSR and OpenXR |
| **M2b** | Bindings, companion nodes, HCSR preparation on workers (C++ interface only) | The scene of M2a plus a changing HUD of 125 elements, 300 HTML-designed health bars and 200 companion nodes. The UI adds under 1 ms to the frame. Every displayed value belongs to the current frame, checked for each frame. HCSR image tests unchanged |
| | **Go or no-go** | At least 3 times faster than nodes, *and* no slower than the hand-written version, *with the UI and companion nodes running* |
| **M3** | CGD declarations, math header, diagnostics, export on all four targets | The tree demo is written only in `.cgd`, and is shorter than the prototype's `tree3d.c` without its GL code |
| **M4** | Scene file, proxies, inspector, main scene support | Create, edit, undo, save, reopen, run and export an ECS scene without writing setup code |
| **M5** | Jolt bodies, contacts, ray batches | 4,000 bodies: cost beyond the physics step itself under 0.2 ms per tick |
| **M6** | Explain panel, hot reload with migration, debugger | Change a component's fields while running and keep the state |
| **M7** | Bulk separate instances (path B), then the overlap option of 6.1 | 20,000 separate instances accepted in half the present time, with identical images |

M3 comes before M4 on purpose. The editor needs the schema that the declarations produce.

The comparison with the hand-written version matters. MultiMesh plus one native function is available today. If ECS scenes are only as fast, their value must come from being simpler to write and from running unrelated systems together, and the M3 demo has to show that.

---

## 12. Risks

| Risk | Effect | Response |
|---|---|---|
| Batching loses culling or changes the image | Fast demo, unusable in real scenes | M2 includes a wide scene with most objects off-screen. Path B remains available |
| Real games have hundreds of objects, not 200,000 | Little gain for the added concept | The small-work rule keeps overhead low. M0 includes a 500-object case, where ECS must not be slower than nodes |
| HCSR does not scale across workers because of shared font or memory locks | A large HUD stays a main-thread cost | Measure first in M2b with two views. Fallbacks: smaller documents, and the draw-data fix in HCSR |
| Memory bandwidth limits scaling | More cores bring no gain | Small components, page skipping by version. Seen already: 8 to 16 workers gained only 25% |
| Quest has few cores and heat limits | PC targets do not transfer | Measure there from M0, and tune the job sizes per device |
| Fork maintenance | Conflicts at each Godot update | Keep the code in `modules/ecs`. Engine edits are limited to new functions and a few hooks |
| Two ways to build a scene | Users unsure which to use | Clear rule: many similar moving things use ECS, everything else uses nodes |
| A native error crashes the game or editor | Lost work | Systems do not run in the editor process unless *Simulate* is pressed |

---

## 13. Questions for Astra

Current recommendation first. Objections are most useful on 1 to 4, 10 and 11.

1. **Fixed object types.** Is dropping "add component at run time", with an enabled bit instead, an acceptable limit, or will real gameplay code run into it quickly?
2. **Batches in spatial cells (7.2).** Is that the right default, or should bulk separate instances come first because they keep Godot's exact rendering behaviour?
3. **Editor proxies (8.2).** Accept node costs while editing, or build dedicated ECS editing tools?
4. **Order from the written schedule.** Conflicting systems run in the order listed. The alternative is explicit `before` and `after` rules. The list is simpler, but does it hold up when several files add systems?
5. **Messages as the only way to change another object.** Is one extra stage per interaction chain acceptable?
6. **Native bodies in C or C++.** They are fast and reuse existing tooling, but are not memory-safe. Is a restricted, checked CGD subset compiled to C worth its cost?
7. **Pages of 1,024 rows for every type.** Or a fixed byte size per page, so that large and small components behave alike?
8. **ECS `update` after nodes' `_process`.** Scripts then see their own changes applied in the same frame, but see ECS results one frame later unless they read after `update`. Is the opposite order better?
9. **Is anything in section 6.3 classified wrongly?**
10. **HCSR on workers (7.6).** Is starting the documents beside `extract` and joining before drawing sound, or does something in Godot's frame order prevent it?
11. **Bindings.** Is a declared link from field to property enough for real UI code, or will people need custom code between them so often that a main-thread `present` task should be the main tool?
12. **Is the go or no-go test in section 11 strict enough?**

---

## 14. Decisions for the project owner

- Is the first target a real project, or a general engine feature? A real scene would replace the tree as the main benchmark.
- 3D first and 2D later is assumed. Is that right?
- Should the defects D1 to D5 be fixed in the prototype too, or is it now only a reference?
