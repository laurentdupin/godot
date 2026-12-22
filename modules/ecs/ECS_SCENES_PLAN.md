# ECS scenes in Godot: draft plan (revision 3)

Status: draft for review. Nothing is implemented. Written 2026-12-22 against engine commit `258e83e743` and the prototype in `flxc/c-prototype` (commit `753f044`).

Revision 3 replaces the design of revisions 1 and 2. Those asked the author to declare components, systems and bindings, and placed an ECS world inside a normal scene. The owner rejected that as convoluted. The author now writes ordinary scripts, and an ECS scene replaces a normal scene.

Audience: the project owner, and Astra as reviewer. No other document is needed. Section 14 lists the questions where a second opinion matters most.

Claims about existing code were read in the source or measured. Everything about the new system is a proposal.

---

## 1. Summary

**Goal.** A new kind of scene that is used like a normal one and does what a normal one can, but runs much faster because its data and code are laid out better.

**What the author does:** the same as today. Place objects in a scene, attach scripts with variables, `_ready` and `_process`, press Play.

**What the engine does behind it**

1. Variables of all objects using the same script are stored together in columns, not inside separate objects.
2. The script is compiled to native code, as one loop over all those objects.
3. The compiler sees what each function reads and changes. From that, the engine builds the schedule and spreads the work over the cores.
4. A function the compiler cannot prove safe runs as it does today: on the main thread, one object at a time. The editor says why.

Point 4 is what makes this transparent. **The default is correct behaviour. Speed is added where it can be proven.**

**The scene file** contains the objects, the list of systems derived from their scripts, and a graph with the scene's states. The graph is connected to Godot's own steps.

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

### 2.4 Normal scripts against a compiled loop

The script of section 3 without its attack, on 20,000 `Node3D` objects, compared with the same arithmetic as one hand-written C loop over packed data:

| Version | Time per frame | Threads |
|---|---:|---:|
| 20,000 scripted nodes (CGD on Godot's script VM) | 6.83 ms | 1 |
| One compiled loop over the same values | 0.025 ms | 1 |

That is about 270 times faster **without any parallelism**. It is the best case: simple arithmetic, compact data that fits in the CPU cache, and no rendering in either version. The loop also leaves out the test that removes dead objects. Real scripts will gain less. It still shows where the time goes: calling a script 20,000 times and reaching scattered objects, not the arithmetic.

### 2.5 What follows

- **Layout and compilation come first, parallelism second.** Even one core gains a lot, which matters on Quest.
- Handing results to the engine then becomes the bottleneck: about 0.12 µs per separate render instance, on one thread.
- HCSR costs follow the size of a document that changed, not the number of changes.
- Splitting work costs in the order of 16 µs, so short work stays on one thread.

---

## 3. What the author sees

```c
extends MeshInstance3D;
class_name Enemy;

@export float speed = 3.0;
@export float health = 100.0;
Player target;

void _ready() {
    target = get_node("../Player");
}

void _process(float delta) {
    Vector3 dir = position.direction_to(target.position);
    position += dir * speed * delta;

    if (position.distance_to(target.position) < 1.0) {
        target.health -= 10.0 * delta;
    }
    if (health <= 0.0) {
        queue_free();
    }
}
```

This is an ordinary CGD script. It works in a normal scene today. In an ECS scene the same file runs for all enemies at once. There are no components, systems, queries, locks or messages to write.

Three things are new in the editor:

1. **Scene type.** *New Scene* offers "ECS Scene". An existing scene can be converted, and the original is kept.
2. **A mark next to each function:** *parallel*, or *main thread* with the reason and line, for example "line 14 calls `OS.execute`".
3. **The graph** (section 6). It is generated, and needs to be opened only to change it.

Tree, inspector, prefabs, signals, groups, `get_node`, `instantiate` and `queue_free` keep their names and meaning.

`.gd` files can work the same way, because CGD is translated to GDScript and both use one analyzer. Scripts need types to be fast. Untyped code still works, on the main thread.

---

## 4. The rules that make it safe

Running objects in parallel means some effects cannot be instant. These rules are the whole contract:

| # | Situation | What happens |
|---|---|---|
| 1 | A script changes **its own** variables | Immediate, as today |
| 2 | A script reads **another** object | It sees the latest finished value. For objects running the same script, that is the value from the start of the step |
| 3 | A script changes **another** object, or calls a method on it without using the result | Applied as soon as this script's step ends, in scene order. Several `+=` or `-=` add up, so no hit is lost |
| 4 | A script creates or removes objects | Applied at the end of the step. `queue_free` already works this way |
| 5 | The compiler cannot prove that rules 1 to 4 give the expected result | The function runs on the main thread, in tree order, with today's exact behaviour |

In the example, 500 enemies can hit the player in the same frame. Each subtracts from `target.health`, and the engine adds up the subtractions. The author did not have to think about it.

**Rule 5 is applied when a function, for example:**

- changes another object, then reads back the value it changed;
- uses the result of another object's method when that method also changes something;
- uses `await`, untyped values or a `Dictionary`;
- calls an engine function not marked as safe for this use.

**One difference from a normal scene remains.** Godot runs nodes in tree order, so different scripts are interleaved: A1, B1, A2, B2. Here all A run, then all B. A script relying on the order between individual objects may behave differently. `process_priority` is respected, and a scene or script can be switched to *tree order*, which means main thread.

**Check mode.** Because the script VM still exists, the editor can run the same scene both ways with the same input and report the first difference. This tests the compiler, and gives the author a way to trust it.

---

## 5. How it works behind the scene

### 5.1 Data

- Each combination of object type and script gets a table. Every variable is a column. `position`, `speed` and `health` above are three columns.
- Tables are made of pages of 1,024 rows. Pages never move, so pointers stay valid while a table grows.
- A reference to another object, such as `target`, is stored as a handle with a generation. A removed object is detected, never followed into freed memory.
- Resources such as meshes are stored as numbers pointing to a table that holds the real references.
- Strings and arrays are kept in side storage. Arrays of plain values are usable in parallel code. A `Dictionary` is not.
- Each page records which columns changed, so unchanged data is neither recomputed nor sent again.

### 5.2 Compiler

The analyzer already resolves the type of every expression in a typed script, including which class a member such as `target.health` belongs to. That is the information needed to list what a function reads and writes. The compiler would also follow calls to other script functions.

The list for `_process` above:

| Data | Access | Consequence |
|---|---|---|
| own `position`, `health`, `speed`, `target` | read or write own row | Safe to split over cores |
| `Player.position` | read other | Must run after anything that moves the player earlier in the step |
| `Player.health` | subtract on other | Recorded per job, added up afterwards |
| `queue_free` | remove | Recorded |

It then produces C, simplified here:

```c
for (int i = first; i < last; i++) {
    const Vector3 target_pos = lookup_position(target[i]);
    Vector3 dir = direction_to(position[i], target_pos);
    position[i] = add(position[i], mul(dir, speed[i] * delta));
    if (distance(position[i], target_pos) < 1.0f)
        record_add(job, target[i], PLAYER_HEALTH, -10.0f * delta);
    if (health[i] <= 0.0f)
        record_remove(job, i);
}
```

The author never sees this unless they ask for it.

**What exists already.** CGD has the compiler toolchain, cache, error positions, hot reload and export for native code on Windows, Linux, macOS and Android. What it compiles today is C written by hand inside `native` blocks. Ordinary CGD code runs on the script VM.

**What is missing.** A translator from analysed CGD to C. This is the largest new piece of the project. `GDScriptCodeGenerator` is an abstract interface with one implementation, for bytecode, which shows the compiler is already separated from its output. Whether to reuse that interface or translate from the analysed syntax tree is to be decided in M1.

**Handwritten `native` functions** remain possible inside a script for special cases. Compiled code calls them directly with plain values. They run on the main thread unless marked safe by the author.

### 5.3 Schedule

- Each function of each script is a system. The engine builds a dependency graph from the lists above. If two systems conflict, they run in scene order. Otherwise they may overlap.
- A system is split into jobs of whole pages. Job size comes from measured time per object. Under about 50 µs in total, it is not split.
- Jobs run on Godot's existing worker threads. Every pool task takes one shared lock, and waiting for a group makes the caller sleep. So the engine starts one runner per worker for each step, and runners share jobs through atomic counters. The main thread helps instead of waiting.
- Results do not depend on the number of cores, because recorded changes are applied in scene order.

---

## 6. The scene file and its graph

### 6.1 Contents

`.ecscn` is a text file, converted to a compact binary form on export. It holds:

- objects, their parents, scripts and changed values, as in `.tscn`;
- the systems, derived from the scripts and stored so that changes to the order show up in a diff;
- the graph: states, transitions, and which systems run in each state.

```
[ecs_scene format=1]

[object name="Player" type="CharacterBody3D" script="res://player.cgd"]
[object name="Enemies/Enemy1" type="MeshInstance3D" script="res://enemy.cgd"]
position = Vector3(10, 0, 4)

[state name="Playing" start=true]
physics = ["Player._physics_process"]
process = ["Enemy._process", "Hud._process"]
to = { "Paused": "input:pause", "GameOver": "Player.died" }

[state name="Paused"]
process = ["Hud._process"]
to = { "Playing": "input:pause" }

[state name="GameOver"]
process = ["Hud._process"]
```

### 6.2 Connection to Godot's steps

| Godot step | In the graph | Script function |
|---|---|---|
| Scene enters the tree | Start | `_ready` |
| Input | Input | `_input` |
| Before each physics tick | Physics | `_physics_process` |
| Physics results available | Physics results | `body_entered` and similar signals |
| Each frame | Process | `_process` |
| Before drawing | Prepare drawing | Engine only: transforms, render data, HCSR |
| Scene leaves the tree | End | `_exit_tree` |

All work of a step finishes before Godot continues, and the main thread takes part. The picture always shows the current frame. HCSR and OpenXR keep their present latency.

### 6.3 States

A new scene has one state in which everything runs, so nothing needs to be configured. Adding states such as *Playing*, *Paused* and *GameOver* is done in the graph. A system that is not in the current state costs nothing. Scripts can change it with `scene.state = "GameOver"`, and may have `_enter_state` and `_exit_state` functions.

**Assumption to confirm:** the state machine describes the *scene*. The same tool could later give each *object* a state, such as an enemy that is idle, chasing or dead. Objects in the same state would be stored together, and each state would have its own `_process`.

---

## 7. Doing everything a normal scene can

`scene/register_scene_types.cpp` registers more than 400 classes. Rewriting them all is not realistic, and it is not needed. There are two kinds of object, and the author sees no difference except speed:

| Kind | How it works | First version |
|---|---|---|
| **Native** | Built-in properties are columns. No `Node` exists | `Node3D`, `MeshInstance3D`, then `RigidBody3D`, `CharacterBody3D`, `Area3D`, `CollisionShape3D` |
| **Hosted** | The engine keeps the real node behind the object. Script variables are still columns, and the script can still be parallel. Changes to built-in properties are collected, compared, and applied once on the main thread | Everything else: cameras, lights, sounds, particles, skeletons, animation, controls, `HTMLView`, add-ons |

So an ECS scene can contain any node from the start. Types become native one by one, chosen by profiling.

Scripts in C# or GDExtension run as they do today, on hosted objects.

**The hard part.** Engine code and add-ons hold direct pointers to `Node`. A native object has none. If something outside the compiled scripts asks for one, the object must switch to hosted, or be represented by a temporary node. How often this happens decides how fast real projects get. M0 measures it.

---

## 8. Engine integration

Current bottlenecks:

| Place | What happens today |
|---|---|
| `scene/main/scene_tree.cpp:1193` | Each processing node is visited through a virtual notification |
| `scene/3d/node_3d.cpp:112` | Moving a parent recurses through its children, then notifies them one by one |
| `renderer_scene_cull.cpp:4385` | Changed render instances are updated one by one |
| `servers/server_wrap_mt_common.h:267` | A server call from a worker is copied into a shared queue |
| `jolt_body_3d.cpp:1076` | Each moved body calls a script-style callback |
| `html_render_surface.cpp:711` | HTML documents are prepared one after another |

### 8.1 Rendering

The engine chooses the method; the author does not.

- **Separate instances** keep Godot's exact behaviour for culling, sorting and lights. A new bulk call accepts all changed transforms at once and computes bounds in parallel. The update of the shared spatial tree stays serial.
- **Batches** are used when many objects share mesh and material and the result is the same. They are divided into spatial cells so that culling still works. Transparent objects, lightmaps, and lights per object on the Mobile and Compatibility renderers are excluded at first.

Rendering accuracy is a requirement. Any batching rule must pass image comparison before it becomes automatic.

### 8.2 Physics

Native bodies create Jolt bodies directly. After the step, workers read Jolt's list of active bodies into the columns (`jolt_space_3d.cpp:78` already uses that list). Contact signals keep their names, and the receiving script function runs like any other system. Ray casts from a script are possible in parallel once pending changes are flushed beforehand; today every query does that itself.

### 8.3 HCSR

An `HTMLView` is placed in the scene and used from a script exactly as now:

```c
extends Node;

HTMLView view;
Player player;

void _ready() {
    view = get_node("../HTMLView");
    player = get_node("../Player");
}

void _process(float delta) {
    view.set_element_text("hp", str(int(player.health)));
    view.set_element_style("arrow", "transform:rotate(%ddeg)" % int(player.heading));
}
```

Behind it, the engine:

1. collects these calls instead of executing them one by one;
2. drops a call if the value is the same as last time, and keeps only the last value per element and property;
3. sends the rest to HCSR in one native call;
4. prepares changed documents on workers, beside the render preparation, and waits for all of them before drawing.

So writing the text on every frame costs almost nothing unless the visible text changes. That is what the binding syntax of revision 2 was for, without the syntax.

HCSR's interface documents that different scenes may be stepped at the same time. This has not been tried here. A shared font lock in `hcsr_newest_text.cpp` may limit the gain.

Two limits come from HCSR and not from this design:

- **Large documents.** One changed text rebuilds the draw data of the whole document (2.3). Separate views for a HUD and a menu reduce this now. Rebuilding only changed elements would solve it for all projects, as separate work in HCSR.
- **Hundreds of labels above units.** One element per unit is too slow. A new node type could draw one HTML design many times with a few changing values. It would be used like any other node.

---

## 9. Editor and debugging

- Opening an ECS scene shows normal nodes in the tree, the 3D view and the inspector, so existing tools work. Saving writes `.ecscn`. Running does not create nodes for native objects. Scenes with many thousands of hand-placed objects have today's editing cost.
- A breakpoint in a script moves that script to the VM for the debugging session.
- Changed scripts are swapped between frames. Variables are kept by name.
- The profiler lists each script function with total time, time per object, and what it waited for.
- Compiling takes time. Until it finishes, the scene can run on the VM.

---

## 10. Out of scope for the first version

2D native types, networking, GPU simulation, web export, making every node type native, and parallel execution of untyped scripts. All except web still work, as hosted or main-thread code. Web has no CGD native support today, so an ECS scene there would run on the VM.

---

## 11. Milestones

| # | Content | Done when |
|---|---|---|
| **M0** | Benchmarks. A tool that runs the analysis on real projects, without generating code | It reports, for the owner's projects, how many script functions could be parallel, compiled but serial, or neither, and why. **If most real code falls in the last group, the design changes before anything is built** |
| **M1** | Translator from typed CGD to C, one thread, normal scenes and tables in a test harness | Same results as the VM on the existing CGD tests that use the supported subset. The section 3 script at least 20 times faster than on nodes |
| **M2** | Tables, rules 1 to 5, schedule, workers. Native `Node3D` and `MeshInstance3D` | 20,000 enemies in one scene, drawn correctly. Same result with 1 to 16 workers over 10,000 random scripts and scenes. Every defect in appendix A has a test |
| | **Go or no-go** | At least 5 times faster than the same scene with nodes, *including drawing*, with unchanged scripts. A scene with 50 objects is not slower |
| **M3** | Scene file, editor, conversion, hosted nodes including `HTMLView` | An existing scene with a HUD, sounds and an animated character is converted, plays the same, and can be edited, saved and exported |
| **M4** | Graph and states | The states of 6.1 work without code. The graph explains why a function waits |
| **M5** | Physics types | 4,000 bodies: cost beyond the physics step under 0.2 ms per tick |
| **M6** | HCSR: collected calls, documents on workers | A HUD of 125 elements changing every frame adds under 1 ms. Every value shown belongs to the current frame. HCSR image tests unchanged |
| **M7** | More native types, hot reload, check mode in the editor | Chosen from profiles of real projects |

M1 has value on its own: faster scripts in normal scenes, even if the rest is never built.

---

## 12. Risks

| Risk | Response |
|---|---|
| **The translator is a large project**, and must match the script VM exactly, including number conversion and errors | Start with a small typed subset. Everything else falls back to the VM. Compare both automatically |
| **Real scripts mostly need the main thread**, because they call nodes all the time | M0 measures it first. Collected calls (rule 3) cover the usual case, which is setting something without reading a result |
| **The rules surprise people**: a value changed on another object is not visible at once | Reading it back is detected and handled by rule 5. Check mode finds the rest |
| **Speed is hard to predict**, because one line can move a function to the main thread | The mark and reason are shown while typing |
| **Add-ons and engine code need real nodes** | Hosted objects |
| **Batching changes the picture** | Separate instances by default until proven identical |
| **Compile time slows down iteration** | Run on the VM until the native version is ready |
| **Merging new Godot versions** | New code in its own module. Small, listed hooks in the engine |

---

## 13. Why not simply improve normal scenes?

Compiling scripts helps normal scenes too, and M1 delivers that. The rest needs a different scene, because a `Node` is a separate object with its own memory, reachable by any code at any time. That prevents both columns and safe parallel execution. A new scene type can state the five rules without breaking existing projects.

---

## 14. Questions for Astra

1. **The five rules.** Are they enough to feel like normal scripting, and is there a common gameplay pattern where they give a wrong result that rule 5 does not catch?
2. **Script by script instead of tree order (section 4).** Right default, or should the engine detect scripts that depend on the order?
3. **Translate CGD to C, or something else?** The alternatives are translating GDScript bytecode, or generating LLVM code directly.
4. **Rule 2 for objects with the same script.** Reading the value from the start of the step needs a copy of that column. Is there a better default?
5. **Hosted nodes (section 7).** Is this a sound route to full compatibility, or will it hide most of the gain?
6. **Native objects with no `Node`.** What should happen when an add-on asks for one?
7. **The graph.** Should it be stored in the scene file, or be a separate resource shared by several scenes?
8. **Whole functions.** A function is parallel or not as a whole. Is it worth splitting one so that only the problematic line runs on the main thread?
9. **Are the go or no-go targets strict enough?**

## 15. Decisions for the owner

- Is the state machine about the scene, each object, or both (6.3)?
- Which project should M0 analyse first?

---

## Appendix A. The prototype

It proved that data in columns with known access scales: 7.1 times faster with 16 workers (2.1). Its hand-written declarations become the *output* of the compiler here, so its ideas remain while its syntax goes.

Defects found, to avoid in the new runtime:

| # | Problem | Evidence | Answer |
|---|---|---|---|
| D1 | **Conflicting systems can run in the wrong order.** Launch only checks what is running *now*, not what is still waiting earlier in the list. | Reproduced. Systems A (writes X), B (reads X, writes Y), C (reads Y): C ran before B in 100 of 100 frames. `scheduler.c:241`. `Tree3D` has the same shape: `ComputeWorld` can run before `Animate`, giving transforms one frame late. The README promises declaration order. | Build a fixed graph: for each conflicting pair, the earlier one points to the later one. |
| D2 | **A full job queue silently loses jobs, and the step then waits forever.** | By reading. `q_push` returns 0 at 4,096 entries, both callers ignore it and still count the job. A `parallel_for` over more than about one million rows can reach it. | Jobs are index ranges claimed from a counter, so there is no queue to fill. |
| D3 | **A system can race with itself.** Writing component T while also using `QUERY(T)` or `LOOKUP(T)` is accepted. One chunk then reads rows another chunk is writing. | By reading. The load check in `world.c:618` only rejects the `_MUT` forms. | Reject at load. Here the compiler does it (rule 2). |
| D4 | **Creating objects can move the slot table while other workers read it.** | By reading. `world.c:100` reallocates under `create_lock`, but `api_lookup` takes no lock. | A paged slot table whose pages never move. |
| D5 | **`Tree3D` rebuilds its hierarchy only when the row count changes.** Reparenting, or one destroy plus one create, is missed. Depth stops at 32 without an error. | By reading. The first part is acknowledged in a comment. | A structure version number, plus cycle detection with an error. |
