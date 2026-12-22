# ECS scenes in Godot: draft plan (revision 18)

Status: draft for review. A first version of the scene type exists (2.8). It runs on one thread: workers are not implemented. Written 2026-12-22 against engine commit `258e83e743` and the prototype in `flxc/c-prototype` (commit `753f044`).

Revision 18 follows a fourth review, about transforms in threads, objects that are recycled, and what tells a batch about changes (14.3). Revision 17 followed a third review, which looked at threads, scripts that change, and what the tests prove (14.2). Revision 16 followed a second review, which looked for damage to ordinary projects (14.1). Revision 15 added the scene type, `ECSScene` (2.8). It is an ordinary `.tscn` file with that node as its root, so the separate `.ecscn` format is gone (6.1). Revision 14 added loops (2.7). Revision 13 added references: other scripts always see the current values (2.7). Revision 12 followed Astra's review. The five rules, which could change how a game behaves, are replaced by one: the same result as a normal scene (4). Objects keep a real `Node` (7). Correctness and references now come before workers (11). Revision 11 added a first batch VM that runs the zombie script unchanged (2.7). Revision 10 added a playable test game (2.6). Revision 9 added a scan of a real project (2.5). Revision 8 added the labels for engine functions, and how much of the engine must change (5.6, 8.4). Revision 7 added how engine functions and transforms are represented (5.5). Revision 6 added the rules for native code (5.4). Revision 5 ran scripts on an adapted script VM instead of translating them to C (5.2). Revision 4 removed the state machine and schedule: Godot's own steps already provide the order. Revision 3 replaced the design of revisions 1 and 2. Those asked the author to declare components, systems and bindings, and placed an ECS world inside a normal scene. The owner rejected that as convoluted. The author now writes ordinary scripts, and an ECS scene replaces a normal scene.

Audience: the project owner, and Astra as reviewer. No other document is needed. Section 14 lists the questions where a second opinion matters most.

Claims about existing code were read in the source or measured. Everything about the new system is a proposal.

---

## 1. Summary

**Goal.** A new kind of scene that is used like a normal one and does what a normal one can, but runs much faster because its data and code are laid out better.

**What the author does:** the same as today. Place objects in a scene, attach scripts with variables, `_ready` and `_process`, press Play.

**What the engine does behind it**

1. Variables of all objects using the same script are stored together in columns, not inside separate objects.
2. The script VM is adapted to run each instruction for a whole block of objects, instead of running the whole script for one object at a time.
3. The script compiler sees what each function reads and changes. From that, the engine works out what can overlap and spreads the work over the cores.
4. A function that cannot be proven safe runs as it does today: on the main thread, one object at a time. The editor says why.

**The result is always the same as in a normal scene.** The engine may change the order of work only when nobody can notice.

**Order of execution** comes from Godot's existing steps: `_ready`, `_physics_process`, `_process` and so on. There is no schedule to write. The prototype needed one only because it had no engine around it.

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

### 2.4 Ways to run a script

The movement and health part of the script in section 3, on 20,000 objects, without drawing:

| Version | Time per frame | Threads |
|---|---:|---:|
| 20,000 scripted nodes, as today | 6.83 ms | 1 |
| Today's VM, one call looping over packed arrays | 3.04 ms | 1 |
| The same, split into 16 tasks | 0.53 ms | 16 |
| **Batch VM (model):** each instruction runs over 1,024 objects | 0.066 ms | 1 |
| Compiled C loop | 0.035 ms | 1 |

- Better data layout alone gives about 2 times. The VM then remains the limit, because it interprets every instruction again for every object.
- Running each instruction over a block shares that cost between 1,024 objects. The model is about 100 times faster than nodes, and about half the speed of C.
- All of this is before using more cores.

**Limits.** The batch VM is a hand-written model in C with six instructions called through a table. It is not a real VM. The script is simple arithmetic whose data fits in the CPU cache, and its only branch is never taken, so it is a best case for both the model and C. The two VM rows come from an editor build, which includes debug checks a release build does not have.

### 2.5 A real project: DeepDesktop

The scripts of the DeepDesktop application were scanned without running it: 136 CGD files outside its tests, about 41,700 lines.

| Question | Result |
|---|---|
| Scripts with `_process` | 18. None has `_physics_process` |
| Objects per such script | One each for the services and the main script. A handful at most for models and controllers |
| Script functions using `Dictionary`, `Variant`, `get()`, calls by name or `await` | 814 of 1,966 (41%) |
| Different engine function names called anywhere | about 360 |
| The same, in code that `_process` can reach | about 200 |

- **An ECS scene would not make this application noticeably faster.** Its scripts are single services that react to events. Nothing is repeated over many objects.
- Its many-object parts, stars and Gaussian splats, already use MultiMesh written by hand, and sorting on a worker. An ECS scene would aim to make that kind of code unnecessary, but there is nothing left to gain here.
- **The label list is realistic.** A large application uses a few hundred engine functions, not 15,600.
- Untyped code is common. In a game with the same style, 4 functions in 10 would stay on the main thread until typed.

**Limits.** Names were matched as text, without resolving types. Some, such as `get` and `size`, also belong to built-in values, so the counts are approximate. Calls by name were not followed. How long the scripts take per frame was not measured.

DeepDesktop is therefore a test of *compatibility*: it should run unchanged and not slower. It cannot show whether ECS scenes are worth building. That needs a game with many active objects.

### 2.6 A test game: thousands of zombies

`modules/ecs/zombie_prototype` is a small game in which every zombie follows the player, keeps apart from the others and carries an HTML health bar. It has the zombies twice: as nodes with an ordinary script, and as packed data with a hand-written C loop on one core. The second stands in for an ECS scene. Both end in nearly the same places: after 600 equal steps, 99% of 5,000 zombies are within 4 mm.

Median time of the whole frame, drawing included, 1600 x 900, without vertical sync:

| Zombies | Normal scripts | Packed data | Packed loop alone |
|---:|---:|---:|---:|
| 1,000 | 2.8 ms | 1.8 ms | 0.02 ms |
| 5,000 | 12.2 ms | 1.8 ms | 0.05 ms |
| 10,000 | 39.6 ms | 1.8 ms | 0.10 ms |
| 20,000 | 80.3 ms | 1.8 ms | 0.26 ms |
| 50,000 | not measured | 2.2 ms | 0.92 ms |

With zombies standing still and their scripts off, the node version also takes 1.8 ms. Its cost is running the scripts and moving the nodes, not drawing.

**Limits.** One run on one PC. The packed version is C and MultiMesh, so it shows what is possible, not what the batch VM of 5.2 will reach.

**What it teaches**

- **"The closest one" needs special care** (solved in 2.7). Every zombie calls `horde.moved(self, distance)`, which keeps the smallest distance. Called one by one, this means 5,000 calls on one thread. The compiler must recognise *smallest*, *largest* and *count* like it does sums, or the engine must offer them as functions.
- **Drawing one HTML page many times works** (8.3). A page holds a bar for each value from 0 to 100, and each zombie shows one. It fits values with few variants, not free text such as names.
- One value per node for a shader (`instance uniform`) stops at 4,096 objects with Godot's default settings. An ECS scene must not depend on it.

### 2.7 A first batch VM, running `zombie.cgd` unchanged

`ECSScriptBatch`, in `modules/ecs`, takes over nodes that share a script and runs their `_process` as a batch, on one thread. A script had to start it by hand. Since revision 15 `ECSScene` does so by itself (2.8). It starts from the syntax tree of the normal analyzer. The zombie game uses it as a third version. `zombie.cgd`, `horde.cgd` and `player.cgd` did not change.

**Same results.** Both VMs ran the same 900 steps, with moving, shooting, kills and bites. Player health, kills, the closest zombie and a fingerprint of the crowd map are compared after every step, positions and rotations every 30 steps. All are identical, for 1, 255, 256, 257 and 3,000 zombies. A second script, with uneven branches, early returns and values that each object reads from the one before, is identical too.

**The examples of Astra's review.** The first version got ten of the cases tried wrong: wrong results, a freed object still in use, and a large object that disappeared. They are now permanent tests (`check.gd -- semantics` and `looks`), with 3 and 300 objects, and with the merging of instructions on and off. Each one now gives the same result, or the batch refuses it and says why. The tests cover shared decisions, signals, conditions that change while in use, shared arrays, invalid indexes, objects removed during a step, a script that runs in between, and pictures of large, hidden and moved objects.

**Speed.** Median time of the whole frame, drawing included:

| Zombies | Normal scripts | Batch VM | C by hand | Batch VM: script | C loop |
|---:|---:|---:|---:|---:|---:|
| 1,000 | 3.6 ms | 1.9 ms | 1.9 ms | 0.08 ms | 0.03 ms |
| 5,000 | 13.1 ms | 1.9 ms | 1.9 ms | 0.29 ms | 0.06 ms |
| 10,000 | 44.3 ms | 1.9 ms | 1.9 ms | 0.57 ms | 0.10 ms |
| 20,000 | 94.1 ms | 2.5 ms | 1.9 ms | 1.13 ms | 0.26 ms |
| 50,000 | not measured | 6.2 ms | 2.5 ms | 3.05 ms | 1.03 ms |

- **Keeping the exact order costs about 0.05 ms at 5,000 zombies**, and the frame is as fast as before. The first version took 0.24 ms for the script.
- **Up to 10,000 zombies the frame is as fast as with the hand-written C.** The batch VM itself is 3 to 6 times slower than C. The C loop is not a translation of the script: it was written by hand, stores the direction directly and adds up the damage. Filling the buffer for the renderer costs another 0.13 ms at 5,000 and 2.6 ms at 50,000.
- **Undoing a step costs one ordinary frame.** With a crowd of 5,000 around the player, the frame in which the player dies takes 13.1 ms. All others take 1.9 ms.
- A crowd biting a player who stands still takes 1.9 ms, against 17.2 ms with normal scripts. The bites no longer go through the normal VM.
- **The script with uneven branches gains 4.2 times** for 5,000 objects (5.4 to 1.3 ms), below the target of 5 in M1. Its two shared functions need the result of the object before, so 99 of its 221 instructions run one object at a time.

**What it teaches**

- **Calls belong at their place in the script.** Saving them up and running them after the script caused most of the wrong results. Copied into the caller, they are both correct and fast.
- **"The closest one" needs no new rule.** The compiler finds the instructions that depend on the object before, and runs only those one object at a time. `counts[cell] += 1` and "keep the smallest" are recognised as single instructions. In the zombie game 17 of 131 instructions are left, all for the player's health.
- **A rare effect does not need a slow script.** Undoing the step is enough (4).
- **References need no copying** (see below). The first version copied each zombie that was ever handed out, in both directions, on every step. A script that found a zombie another way read old values.
- **One shader value per node does not carry over to a batch.** The health bar needed a second shader, chosen by hand. The engine must do this itself.

**References.** The columns hold the only current values. The first time anything else uses a node, that node gets its values back and keeps them until the next step, which takes them in again. `Node3D` and GDScript make one short check before they use stored values. This works for scripts, signals, tweens, native calls and children of the node, because all of them go through those functions. `sync_to_nodes()` is gone.

- **Same results** for 38 ways to use an object from outside, for 19,000 random uses of 300 objects over 60 steps, for a `_physics_process` on the batched objects, and for two batches that read each other (`check.gd -- outside`). Nine pictures are identical, also when an object moves after the batch ran. Moving, adding or removing a child, or replacing the script, does not change the result either.
- **Normal scenes did not measurably slow down.** Reading or setting a position, and calling a script function, take 35 to 59 ns with and without the check. Differences are within 2 ns, except one of 4 ns in favour of the new build.
- **The gain shrinks with the share of objects used from outside.** Time for a small script and for reading two values from each used object, without drawing, for 5,000 objects:

| Used from outside in each step | Normal scripts | Batch VM |
|---:|---:|---:|
| 0% | 3.2 ms | 0.04 ms |
| 1% | 2.5 ms | 0.06 ms |
| 10% | 2.1 ms | 0.33 ms |
| 50% | 3.4 ms | 1.7 ms |
| 100% | 3.5 ms | 4.5 ms |

The normal version should only get slower down this table. That it does not shows how rough these numbers are, as other programs kept the PC busy. At 100% the batch is slower than normal scripts in this test, because each handed-out object costs about 0.6 µs. Two scripts that both visit all objects should therefore both be batches, which M2 must make fast.

**Loops.** Each turn of a loop runs for all objects that still need one. `break`, `continue` and `return` leave objects out. A loop that changes shared values runs completely for one object before the next one starts. Only counting whole numbers in an array does not need this, because the order cannot change the sum. Supported: `while`, the `for (;;)` of CGD, `range()`, a number, a shared packed array, and `size()` of such an array.

- **Same results** for 41 written loops with 1, 3 and 300 objects, and for 1,000 random scripts with nested loops, functions and shared values (`check.gd -- loops`). All 1,000 ran as a batch. The random scripts found one error, which had nothing to do with loops: a batch could turn `-0.0` into `0.0` when it handed a node back.
- **The gain depends on how equal the loops are.** Script time for 5,000 objects, two runs that agree within 7%:

| Loop | Normal scripts | Batch VM | Gain |
|---|---:|---:|---:|
| 8 turns over a shared array | 5.4 ms | 0.25 ms | 22 times |
| 8 x 8 turns, with `continue` | 28.4 ms | 1.0 ms | 28 times |
| 0 to 25 turns, uneven | 4.0 ms | 0.31 ms | 13 times |
| 8 turns that count in an array | 4.4 ms | 0.10 ms | 43 times |
| 8 turns that change a shared sum | 4.7 ms | 2.8 ms | 1.7 times |
| 1 turn, but 100 turns for one object in 100 | 1.6 ms | 1.2 ms | 1.3 times |

The last two are the weak cases. In the last one, every object of a block is computed again for each turn that a single one needs. Packing the remaining objects together, as 5.2 proposes, would help there. A shared sum of decimal numbers must keep its order, so it cannot become much faster.

**Limits of references.** A node in a batch can only be used on the main thread and from other thread groups. For those, the batch gives all values back in every frame before they run. From any other thread, it reports an error and gives an old value. Refused: physics interpolation, a script with `_notification`, and a reference from an object to one of its own children or to another object of the same batch.

**Limits.** One PC, one run of each, in an editor build. The normal version is unsteady: 12 to 21 ms at 5,000 in most runs, and 35 ms in one. The value above is the highest of three repeats. The versions also draw differently, so the table compares whole solutions, not only the VM. No workers. Supported: numbers, vectors, `if`, early returns, script functions, packed arrays and a few maths functions. Not supported yet: loops over objects or other arrays, whole-number division and `%`, strings, creating objects inside a batched script, references that differ per object or point into the same batch, and scripts that extend a script. Objects are ordinary nodes that hand their work over, so they still cost their memory and loading time.

### 2.8 A first version of the scene type

`ECSScene` is a `Node3D`. Make it the root of a scene, and everything below it works as in any other scene. In each frame it finds neighbours, in Godot's own order, that share a parent and a script. From 16 on, they run as a batch. Everything else runs normally. The zombie game now is such a scene, and its scripts no longer mention batches.

- **Objects can come, go and move.** The batch goes on with the others. `queue_free()` on the object itself works inside a batch.
- **Drawing needs no setup.** Objects with the same mesh, material, layers and shadows are drawn together. `instance uniform` values, such as those of the health bars, are converted without a second shader. What cannot be drawn together safely, such as transparent or unevenly scaled objects, keeps its own instance.
- **The debugger has an "ECS" tab.** It lists each script with its number of nodes, whether it runs as a batch, its time, and the reason if it does not.

**Same results** with and without batches (`check.gd -- members`): 60 steps each of hundreds of random scenes, in which objects are added, removed, moved, hidden, paused, given another script, mesh or parent, or get another script in between. A shared sum shows whether the order is still the same. 42 pictures are identical in the Forward+ and Mobile renderers. The earlier tests (2.7) pass as well.

**Speed.** Median time of the whole frame, drawing included:

| Zombies | Normal scripts | ECS scene | C by hand |
|---:|---:|---:|---:|
| 1,000 | 2.8 ms | 1.8 ms | 1.9 ms |
| 5,000 | 18.0 ms | 1.8 ms | 1.8 ms |
| 10,000 | 42.0 ms | 1.7 ms | 1.8 ms |
| 20,000 | 78.2 ms | 2.6 ms | 1.8 ms |
| 50,000 | not measured | 5.9 ms | 2.3 ms |

At 5,000 zombies, normal scripts took 12 to 18 ms from run to run. With 5,000 small objects of which 20 are replaced in each frame, a frame takes 1.5 ms instead of 4.5 ms. With 100 it is 3.4 to 4.0 ms instead of 4.9 to 5.8 ms.

**Limits**

- One thread.
- Starting a batch takes about 10 ms per 1,000 objects, in one frame: 0.4 s for 50,000.
- Only neighbours form a batch. Other processing nodes between them, or a parent for every few objects, split it.
- With the Mobile and Compatibility renderers, each object keeps its own instance. The Quest therefore gains from the scripts only.
- Only `_process` runs in batches, not `_physics_process`. The limits on scripts are those of 2.7.
- Exporting was tested for Windows only, in debug and release. In both, the exported zombie game runs its zombies as a batch.

### 2.9 What follows

- **Layout and batch execution come first, parallelism second.** Even one core gains a lot, which matters on Quest.
- Handing results to the engine then becomes the bottleneck: about 0.12 µs per separate render instance, on one thread.
- HCSR costs follow the size of a document that changed, not the number of changes.
- Splitting work costs in the order of 16 µs, so short work stays on one thread.
- **Nodes in other threads cost a batch all that it gains** (14.3). They should read the columns directly, before batches themselves use several threads.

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

Two things are new in the editor:

1. **Scene type** (done). A new scene offers "ECS Scene". An existing 3D scene is converted with *Change Type* on its root.
2. **A mark next to each function** (so far only the debugger tab of 2.8)**:** *parallel*, or *main thread* with the reason and line, for example "line 14 calls `OS.execute`".

Tree, inspector, prefabs, signals, groups, `get_node`, `instantiate` and `queue_free` keep their names and meaning.

`.gd` files can work the same way, because CGD is translated to GDScript and both use one analyzer. Scripts need types to be fast. Untyped code still works, on the main thread.

---

## 4. The one rule

> **An ECS scene gives the same result as a normal scene that runs the same scripts in Godot's own order.** The engine may group, reorder and overlap work only where it knows that the result stays the same.

Revisions 3 to 11 had five rules instead. They said when a change to another object becomes visible. Astra's review showed ordinary scripts that they break, and running those on both VMs confirmed it:

| Script | Normal scene | Under the five rules |
|---|---|---|
| `if (supply.ammo > 0) { supply.consume_one(); ammo += 1; }`, with one bullet left and 3 enemies | One enemy gets it | All 3 get it |
| `target.take_damage(10.0); if (killed) { ... }`, where a signal sets `killed` | Reacts at once | Reacts one frame late |
| `score.add_point(); display.capture_score();` | Total 6 | Total 0 |

A chain of followers would also have moved one link per frame instead of all at once.

**How the engine keeps the rule**

| Situation | What it does |
|---|---|
| Each object uses its own values, and reads others that nobody changes meanwhile | Runs as a batch, and can be split over cores |
| An object needs what the one before it wrote, such as `supply.ammo` | Runs only those instructions one object at a time, in scene order (2.7) |
| Many objects change one value in a way that allows it: counting, smallest, largest | One instruction. On several cores each worker keeps its own part, joined in scene order |
| A **rare** branch does something the batch cannot, such as emitting a signal | **Undoes the step for this batch and runs it the normal way.** See below |
| Every object does something the batch cannot | Runs the function normally: main thread, one object at a time |
| Two scripts share data and their objects are mixed in the scene | Keeps the mixed order: A1 A2, B1, A3 A4. Large batches remain when the scripts share nothing |

**Undoing a step.** `take_damage()` emits `died` when the player has no health left. Refusing the whole script for this would lose the speed on every frame, for something that happens once. Instead, the batch runs until an object really gets to the signal. Nothing outside of the columns has changed at that point, so the engine restores the columns and runs all objects of the batch normally. The signal is then emitted at the right moment, by the right object. That one frame costs as much as today. If it happens on many steps in a row, the script stays with the normal VM.

This only works as long as a batch has no effect that cannot be undone. Native calls, files and sound are therefore never part of a batch.

**Sums of `float` values are not reordered**, because `(a + b) + c` can round differently from `a + (b + c)`. They run in scene order.

**Not promised:** the order between scripts that share no data, and how much is gained. Neither can be seen in the result.

**Check mode.** The one-object-at-a-time VM still exists, so the editor can run the same scene both ways with the same input and report the first difference. Scripts that save files or send messages must not do so twice, so those calls are left out of the second run.

---

## 5. How it works behind the scene

### 5.1 Data

- Each combination of object type and script gets a table. Every variable is a column. `position`, `speed` and `health` above are three columns.
- Tables are made of pages of 1,024 rows. Pages never move, so pointers stay valid while a table grows.
- A reference to another object, such as `target`, is stored as a handle with a generation. A removed object is detected, never followed into freed memory.
- Resources such as meshes are stored as numbers pointing to a table that holds the real references.
- Strings and arrays are kept in side storage. Arrays of plain values are usable in parallel code. A `Dictionary` is not.
- Each page records which columns changed, so unchanged data is neither recomputed nor sent again.

### 5.2 Running scripts: a batch VM

**Finding what a function uses.** The analyzer already resolves the type of every expression in a typed script, including which class a member such as `target.health` belongs to. From that, the script compiler lists what each function reads and writes, following calls to other script functions. For `_process` in section 3:

| Data | Access | Consequence |
|---|---|---|
| own `position`, `health`, `speed`, `target` | read or write own row | Safe to split over cores |
| `Player.position` | read other | The same for all enemies, as long as nothing moves the player between them |
| `Player.health` | subtract on other | These instructions run in scene order |
| `queue_free` | remove | The object is marked at once and removed at the end of the frame, as today |

**Running it.** Today the VM runs all instructions for object 1, then all for object 2. The batch VM runs instruction 1 for a block of objects, then instruction 2 for the same block:

```
direction_to   tmp1[0..1023] = position[0..1023], target position
multiply       tmp2[0..1023] = tmp1, speed[0..1023]
multiply       tmp1[0..1023] = tmp2, delta
add            position[0..1023] = position, tmp1
```

Each line is a small typed loop written once in the engine and compiled with it.

**What can be reused.** The tokenizer, parser, analyzer, and the walk through the syntax tree. The first version (2.7) walks the analyzed syntax tree itself instead of adding a second `GDScriptCodeGenerator`, because it must copy called functions into the caller and know which object each value belongs to.

**What must be new.** The execution part. Today's instructions work on `Variant` values, which carry a type and are reached through one object's pointers. For example, reading a built-in property goes through a lookup by name in `ClassDB` (`gdscript_vm.cpp:1299`). Batch instructions need plain typed columns. So this is a second VM beside the current one, sharing its front end, not a small change to it.

**Branches and loops** are the difficult part, because objects in a block may go different ways:

- `if`: both sides run with a mask of the objects that take them. A side with no objects is skipped. Calculations that are only valid for some objects must not harm the others.
- `for` and `while`: objects leave the list when their loop ends.
- Very uneven code gains less. The worst case is close to running objects one by one, but still on packed data and several cores.

**Why not translate to C?**

| | Batch VM | Translate to C |
|---|---|---|
| Speed in the test above | 0.066 ms | 0.035 ms |
| C compiler needed on the developer's PC | No | Yes |
| Waiting after a script change | None expected | A compile |
| Platforms | Expected on all that Godot supports | Windows, Linux, macOS and Android |
| Matching today's behaviour | Same front end, value rules must be matched | Same, plus C's own rules |
| Uneven branches | Weaker | Stronger |

A factor of two on the script itself rarely decides a frame, since handing results to the renderer then costs more. The batch VM is therefore the first choice.

**C remains possible later**, for example only on export and only for scripts the profiler shows to be limiting. It would start from the same analysis, so choosing the VM now closes no door. A JIT compiler is not proposed: iOS does not allow it, and it would be as much work as C with fewer tools.

### 5.3 Running the work

- The engine starts from the exact order in which Godot would run the objects. Neighbours with the same script form a batch. Batches of one script are joined when nothing between them shares data with them. Each batch then waits only for earlier batches that it shares data with, including those that have not started yet.
- A system is split into jobs of whole pages. Job size comes from measured time per object. Under about 50 µs in total, it is not split.
- Jobs run on Godot's existing worker threads. Every pool task takes one shared lock, and waiting for a group makes the caller sleep. So the engine starts one runner per worker for each step, and runners share jobs through atomic counters. The main thread helps instead of waiting.
- Results do not depend on the number of cores. Parts that need scene order run in it, one job after another.
- The compiled program does not change while it runs. Everything that changes, such as temporary values, belongs to the worker. The first version does not separate them yet.

### 5.4 Native code

The engine can read a script and know what it touches. It cannot do that with native code, which may write files, call the operating system, keep hidden state, start threads, or use a library that only works on one thread. **So native code runs on the main thread by default**, and so does any script function that calls it, directly or through another function.

How much else must stop meanwhile depends on what the native code can reach:

| Native code | What it can reach | Rule |
|---|---|---|
| `native` function in a CGD script | Only the values passed to it: numbers, strings, read-only views of arrays. It receives no nodes and no scene data | Main thread. Other scripts may keep running on the workers |
| GDExtension, C# and add-ons | Any object, through engine pointers, and it can call back into scripts | Main thread, **and alone**: nothing else runs until it returns |
| Godot's own functions | Known, because the engine is ours | Each has a label (5.6). Without a label: main thread, **and alone** |

Calls run in the same order as today, one at a time.

**Keeping the rest parallel.** One native call puts the whole function on the main thread. The usual fix is to move it to its own function or script:

```c
// Batch and parallel: 10,000 enemies
void _process(float delta) {
    position += direction * speed * delta;
    if (health <= 0.0) { stats.kills += 1; queue_free(); }
}

// stats.cgd, one object. Main thread, because it calls native code
void _process(float delta) {
    if (kills != sent_kills) {
        sent_kills = kills;
        steam_set_stat(kills);
    }
}
```

**Opting in.** A pure calculation in C can be marked:

```c
@parallel_safe
static native float noise(float x, float y) { ... }
```

This is a promise by the author that the function uses only its arguments, keeps no state between calls and calls nothing that is unsafe. The engine cannot verify it. The editor can warn about obvious problems, such as writable `static` variables. FLX used the same idea with `parallel stdio.printf;`.

**Protecting scene data**

- Native code never receives a pointer to a column. It gets copies, or views that are valid only during the call, as CGD native does today.
- Threads started by native code must not call into the scene. Results come back through `call_deferred`, as in Godot today.
- Native code that corrupts memory can still crash the game. Nothing here changes that.

### 5.5 Engine functions and transforms

A script line such as `rotate_y(0.1)` or `global_position` calls engine code. The script compiler cannot see from the call what that code reads or changes.

**What Godot records today is not enough.** Each function exposed to scripts carries a `const` flag. `Node3D` itself has 26 functions marked `const` and 45 that are not. The flag has two problems:

- It does not say *which* data is read or changed.
- `const` does not mean that nothing is written. `Node3D` keeps the same transform in several forms (`node_3d.h:113`): local, global, and Euler rotation with scale. All are `mutable`, with bits marking which are out of date. Reading `rotation` or `global_transform` can therefore recompute and **write** the stored value. Reading a global transform can also do this for every parent (`node_3d.cpp:640`).

**A new representation for the values of native objects**

| Column | Contains | Written by |
|---|---|---|
| Position | Local position | Scripts and engine functions |
| Orientation | Local basis, Euler rotation and scale, and which form was set last | Scripts and engine functions |
| Global transform | Result of the parents and the local values | **Only the engine** |

- **Reading never writes.** If the requested form is not the one stored, it is computed into a temporary value and not saved.
- Position and orientation are separate, so a script that turns objects does not conflict with one that reads positions.
- Names in scripts do not change. `position`, `rotation`, `transform`, `global_position` and the others become views on these columns. Setting `transform` writes the first two. Setting `global_position` reads the parent's global transform and writes the position.

**Global transforms.** A script always sees the current value, as today. After scripts change local values, the engine recomputes the affected global transforms, parents first, in parallel. It does this before drawing, and also between two scripts when the second one reads global values that the first may have changed. Inside a function, an object's own `global_position` is computed from its parent's global transform and its own current local values, so reading it after a move gives the new value, as today. If the parent runs the same script, the parents must run before their children, so the batch is split by depth.

**Each engine function declares its access.** For example:

| Function | Reads | Changes |
|---|---|---|
| `get_position` | position | nothing |
| `translate` | position, orientation | position |
| `rotate_y` | orientation | orientation |
| `look_at` | position, orientation, parent's global transform | orientation |
| `get_global_position` | position, parent's global transform | nothing |

Today `look_at` sets the whole global transform (`node_3d.cpp:1250`), so it also writes back the same position with possible rounding. The new version would leave the position untouched.

The functions of native types need a version that works on columns. The declaration is written with that version. In test builds, the columns a function does not declare are made inaccessible to it, so a wrong declaration fails a test instead of causing a rare race. A function without a declaration is handled as in 5.6.

**Values are simpler.** `Vector3`, `Basis` and `Transform3D` are copied in Godot scripts. `var t = transform; t.origin.x = 5` changes only the copy. `transform.origin.x = 5` is compiled as read, change, write back, so the write is visible to the script compiler. `Array` and `Dictionary` are shared by reference, and are treated as changed when passed to code that is not known.

Hosted objects keep their real node and today's representation. Their transforms are read before the step, and changes are applied on the main thread.

### 5.6 Labels: the complete list

Everything a script can do must have one of these labels. The system depends on it.

| Label | Meaning | Examples |
|---|---|---|
| **Pure** | Uses only its arguments | `Vector3` math, `sin`, `str` of a number |
| **Columns** | Reads or changes the listed columns | `position`, `rotate_y` |
| **Recorded** | Noted now, done later in scene order. Only for functions that return nothing, call no scripts, and whose effect no script can see before the end of the step | Changing a material, HUD text that nobody reads back |
| **Main thread** | Known not to touch scene data | Some system calls |
| **No label** | Unknown | Main thread, and nothing else runs until it returns |

**A missing label costs speed, not correctness.** An unknown function is given the whole scene to itself. Work can therefore start with a short list and grow. But one unlabeled call in a script that runs every frame makes all other scripts wait, so the common functions must be labeled early.

**A wrong label is the real danger.** It gives rare, random errors. Protection:

- A *Columns* function receives only the columns it declared. In test builds the others cannot be accessed.
- A new or changed engine function has no label until someone adds one. Merging a new Godot version therefore cannot silently create a wrong label for a new function. For functions whose code changed, a stored fingerprint of the source marks the label for review.
- Check mode compares results with the ordinary VM.

**Anything that could show the difference applies the record first**, for example reading back the HUD text. Calls to script functions are never recorded. They are compiled into the caller, at their own place.

**Signals** can call anything connected at run time, so `emit` is not part of a batch unless every connected function is a script whose access is known. A rare `emit` undoes the step (4).

**How many functions**

| Group | Functions |
|---|---:|
| All that scripts can see, without editor classes | about 15,600 |
| First version: `Object`, `Node`, `Node3D` and `MeshInstance3D` with its parents | 310 |
| Physics types of section 7, added later | 210 |
| Functions of built-in values such as `Vector3` and `String` | about 890 |

For built-in values, Godot already knows which functions change the value. The other 15,000 belong to resources, servers and node types that stay hosted. Common ones, such as `Input` and `set_shader_parameter`, get labels in the order real projects use them.

`Node` already has a partial set of labels from Godot's own threading work: 841 checks stating that a function needs the main thread, its own thread group, or only reads. They are a starting point, but they cover few files and do not say which data is used.

---

## 6. Scene file and order of execution

### 6.1 Scene file

An ECS scene is a `.tscn` file whose root is an `ECSScene`. Earlier revisions planned a format of its own, `.ecscn`. It would have held exactly what a `.tscn` holds, so it would only have broken every tool that reads scenes. There are no systems and no schedule in the file, because both follow from the scripts.

```
[gd_scene format=3]

[node name="Level" type="ECSScene"]

[node name="Player" type="CharacterBody3D" parent="."]
```

An `ECSScene` can be placed in a normal scene, and in another `ECSScene`. Each one takes care of its own nodes.

### 6.2 Godot's steps

The scene plugs into the steps Godot already runs, in their present order:

| Godot step | Script function |
|---|---|
| Scene enters the tree | `_enter_tree` (parents first), `_ready` (children first), as today |
| Input | `_input`, `_unhandled_input` |
| Start of each physics tick | `body_entered` and similar signals, from the previous physics step |
| Each physics tick, before the physics step | `_physics_process` |
| Each frame | `_process` |
| Before drawing | No script. The engine updates transforms, render data and HCSR |
| Scene leaves the tree | `_exit_tree` |

All work of a step finishes before Godot continues, and the main thread takes part. The picture always shows the current frame. HCSR and OpenXR keep their present latency.

Pausing uses Godot's `process_mode`, as today.

### 6.3 Order inside a step

The order is Godot's: `process_priority`, then the position of **each object** in the scene tree.

- **Scripts that share no changing data** may run at the same time.
- **Scripts that do** keep that order, object by object where they are mixed.

The author does nothing, and `process_priority` works as it does now. The profiler shows the resulting order, and why one script waited for another. It is a view, not something to edit.

---

## 7. Doing everything a normal scene can

`scene/register_scene_types.cpp` registers more than 400 classes. Rewriting them all is not realistic, and it is not needed. There are two kinds of object, and the author sees no difference except speed:

| Kind | How it works | First version |
|---|---|---|
| **Native** | The node is real, but its values are kept in columns | `Node3D`, `MeshInstance3D`, then `RigidBody3D`, `CharacterBody3D`, `Area3D`, `CollisionShape3D` |
| **Hosted** | The engine keeps the real node behind the object. Script variables are still columns, and the script can still be parallel. Changes to built-in properties are collected, compared, and applied once on the main thread | Everything else: cameras, lights, sounds, particles, skeletons, animation, controls, `HTMLView`, add-ons |

So an ECS scene can contain any node from the start. Types become native one by one, chosen by profiling.

Scripts in C# or GDExtension run as they do today, on hosted objects, on the main thread and alone (5.4).

**Every object keeps a real `Node`.** Earlier revisions removed it for native objects and planned temporary nodes for add-ons. That cannot work well: signals, groups, paths, animations and add-ons may keep a pointer for as long as they like. Now the node stays, and it no longer holds the values itself. It knows its table and row.

- The batch VM uses the columns directly.
- A script or add-on that reads `enemy.health` or `enemy.position` goes through the node to the same column. There is no second copy to keep up to date.
- Engine functions that use internal values of `Node3D` must follow the same path. This is the largest change to existing engine code, and M2 starts with it.

The cost is memory and loading time per object, as today. The zombie game reaches its frame times with every node still in place, so removing them is not needed for speed so far. It can be reconsidered if measurements ask for it.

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

### 8.4 How much of the engine must change

The engine does assume one thread almost everywhere. The design does not try to remove that. **Scripts run in parallel only on columns. No parallel script ever calls into the renderer, the physics server or a node.** At fixed points, the engine passes the results on.

```
scripts (parallel, columns only) -> transforms (parallel) -> one hand-over -> renderer, unchanged inside
```

**Rendering** is less entangled with scripts than it looks:

- `RenderingServer` is already a closed door. All calls belong to one thread, and calls from other threads go into a queue (`rendering_server_default.h:117`).
- Culling already runs on Godot's workers (`renderer_scene_cull.cpp:3366`, `:3472`).
- *Inside*, it is entangled. Moving one instance can touch lights, lightmaps, probes, particles, the list of changed objects and the spatial tree. Making that part parallel is not planned.

| Area | Change | Size |
|---|---|---|
| Renderer: GPU code, shaders, materials, shadows | None planned | - |
| Renderer: moved instances | One new call that takes many transforms. Bounds are computed in parallel, then the existing update runs on one thread | Small |
| Renderer: batches of equal objects | New, uses the existing MultiMesh | Medium |
| Lights, cameras, particles, probes, decals | None. Hosted nodes | - |
| Physics | Read moved bodies in bulk, keep the node and its Godot body at first | Large |
| `Node3D`, script variables | A check before stored values are used. Done (2.7) | Small |
| `Node3D` and mesh types | New versions on columns: 310 functions | Large |
| Scene tree: groups, signals, paths, `instantiate` | Unchanged. The nodes are real | Small |
| Script VM | New batch execution (5.2) | Large |
| HCSR | Collected calls, documents prepared on workers | Medium |

The sizes are estimates from reading the code.

**The price** is that the hand-over stays on one thread. For 20,000 separately moving objects the measured cost is 2.4 ms per frame in a simple scene, and lights and probes add to it. This, not the scripts, becomes the limit, and batches are the way around it. If batches cover too few real scenes, the instance update inside the renderer would have to be reworked, which is a much harder project. M2 must answer this.

---

## 9. Editor and debugging

- Opening an ECS scene shows normal nodes in the tree, the 3D view and the inspector, so existing tools work. Scenes with many thousands of hand-placed objects have today's editing cost.
- A breakpoint in a script makes that script run one object at a time for the debugging session.
- Changed scripts are swapped between frames. Variables are kept by name.
- The profiler lists each script function with total time, time per object, and what it waited for.

---

## 10. Out of scope for the first version

2D native types, networking, GPU simulation, testing on the web, making every node type native, and parallel execution of untyped scripts. The rest still works, as hosted or main-thread code.

---

## 11. Milestones

| # | Content | Done when |
|---|---|---|
| **M0** | Benchmarks. A tool that runs the analysis on real projects, without generating code | It reports, for the owner's projects, how many script functions could be batch and parallel, batch on one thread, or neither, and why. It also lists which engine functions the projects call and how often, and how many objects share each script. DeepDesktop has a first rough scan (2.5). The zombie game (2.6) is the second subject. **If most code of that game is in the "neither" group, the design changes before anything is built** |
| **M1**, started (2.7) | Batch VM for a typed subset, one thread, on tables in a test harness | Same results as today's VM on the existing CGD tests that use the supported subset. The section 3 script at least 20 times faster than on nodes. A second script with many uneven branches at least 5 times faster. **If the branching script misses its target, translating to C is reconsidered here** |
| **M1a**, done (2.7) | The same result as a normal scene for everything the batch VM accepts | Each example of the review gives the same result or is refused, with and without optimizations (2.7) |
| **M1b**, done on one thread (2.7) | References: real nodes whose values live in columns | Scripts, signals and add-ons see the current value without copying. Speed measured with 0 to 100% of the objects used from outside |
| **M1c**, done (2.7) | Loops | Same results with uneven counts, nested loops, `break`, `continue` and `return` |
| **M2a**, done (2.8) | The scene type on one thread: finds batches by itself, objects come and go, drawing, debugger tab | Same results for random scenes. The zombie game runs without a line about batches |
| **M2** | Tables, ordering between scripts, creating and removing objects, then workers: first independent work, then shared counts and smallest values. `Node3D` and `MeshInstance3D` | 20,000 enemies in one scene, drawn correctly. Same result with 1 to 16 workers over 10,000 random scripts and scenes. Every defect in appendix A has a test |
| | **Go or no-go** | At least 5 times faster than the same scene with nodes, *including drawing*, with unchanged scripts. A scene with 50 objects is not slower |
| **M3** | Editor marks, conversion with checks, hosted nodes including `HTMLView` | An existing scene with a HUD, sounds and an animated character is converted, plays the same, and can be edited, saved and exported |
| **M4** | Order view in the profiler | For each script function it shows when it ran, on how many workers, and what it waited for |
| **M5** | Physics types | 4,000 bodies: cost beyond the physics step under 0.2 ms per tick |
| **M6** | HCSR: collected calls, documents on workers | A HUD of 125 elements changing every frame adds under 1 ms. Every value shown belongs to the current frame. HCSR image tests unchanged |
| **M7** | More native types, hot reload, check mode in the editor | Chosen from profiles of real projects |

M0 and M1 are small enough to stop after, if the results disappoint.

---

## 12. Risks

| Risk | Response |
|---|---|
| **The batch VM must match today's VM exactly**, including number conversion and errors | Start with a small typed subset. Everything else falls back to today's VM. Compare both automatically |
| **Branching scripts gain little** | Measured in 2.7: uneven branches are cheap. Functions where each object needs the one before are what costs |
| **Real scripts mostly need the main thread**, because they call nodes all the time | M0 measures it first. Rare calls only undo a step (4) |
| **A game silently behaves differently** | One rule (4): the same result, or the normal VM. Every known example is a permanent test. Check mode finds the rest |
| **Undoing a step makes one frame slow** | It costs about as much as a frame today. The profiler names the line. A script that does it often stays with the normal VM |
| **Speed is hard to predict**, because one line can move a function to the main thread | The mark and reason are shown while typing |
| **Add-ons and engine code need real nodes** | Hosted objects |
| **A function marked `@parallel_safe` is not** | Off by default. Check mode runs it both ways, which finds some mistakes but not all |
| **Batching changes the picture** | Separate instances by default until proven identical |
| **Merging new Godot versions** | New code in its own module. Small, listed hooks in the engine |

---

## 13. Why not simply improve normal scenes?

A faster VM alone would help normal scenes, but the test in 2.4 shows it needs packed data to work on. That needs a different scene, because a `Node` is a separate object with its own memory, reachable by any code at any time. That prevents both columns and safe parallel execution. A new scene type lets the engine keep values in columns and choose the order of work without touching existing projects. Since the result is now the same as in a normal scene, parts of it may later help normal scenes too.

---

## 14. Astra's review

Astra reviewed revision 11 by reading the code. Its examples were then run on both VMs. All that could be tested were real, except one: a division by zero in a skipped branch already gave the right result.

| Subject | Outcome |
|---|---|
| The five rules | Replaced by one: the same result (4) |
| Script by script, or tree order | Tree order, object by object where scripts share data (6.3) |
| Batch VM or C | Batch VM. C stays possible later, on export |
| Native code | As planned (5.4). Calls to add-ons are barriers |
| Renderer on one thread | Yes. Prepare the data in parallel, hand it over once |
| Global transforms | Always the current value (5.5) |
| Hosted nodes | Yes. Measure the time spent going between hosted and batched code |
| Objects without a `Node` | Dropped. Every object keeps its node, with its values in columns (7) |
| Whole functions | Splitting one is worth it later |
| Order of work | Correctness, references, loops, then workers (11) |

**Not followed.** Astra would run a function normally whenever it calls something with unknown effects. That puts `zombie.cgd` back on the slow path, because `take_damage()` can emit a signal. Undoing the step in the rare case keeps both the exact result and the speed (4, 2.7).

**Still open**

1. Is undoing a step sound in every case, or is there an effect that escapes it?
2. How much of `Node3D` has to change so that every reader finds the values in the columns (7)?
3. Loops keep most of the gain when objects need a similar number of turns (2.7). Is packing the remaining objects worth it for the uneven ones?

### 14.1 Second review: the code itself

It read the commits up to `13490a6feb` and asked to fix risks before adding anything. Each defect marked as fixed was reproduced with a test that fails on the engine from before the fix.

| Finding | Outcome |
|---|---|
| A node that leaves the tree while its process mode or place changes crashed the engine, also without an ECS scene | Fixed. `lifecycle.gd` |
| The faster sorting of the process list replaces Godot's own | Now only for the `_process` list, and only while an `ECSScene` is in the tree. `engine_trace.gd` compares every call with the engine from before this work |
| A reference is read from an object whose script has changed | Fixed. It is only followed while the script has the same variable at the same place |
| A node below an object of one batch is in another batch itself | No wrong result was found. Forbidden all the same: a parent with something below it that has its own `_process()` runs normally |
| A disabled node between the objects starts during the frame | Fixed. The batch then runs in the normal order |
| Reading a property may run a script | Fixed. A batch reads a short list of engine properties itself. An object with `_get()`, or from an extension, is refused |
| A material, shader or mesh changes in place | Fixed. What decided how to draw is compared in every frame |
| Handing an object back may run a script | Only through `_get()` and `_set()`. Fixed: the engine's setters are called directly |
| `range()` with a step of 0 | Not a defect. It gives no turns, as in the normal VM |
| Tests report failures but return success | Fixed. Pictures are compared as a whole, and `frames` uses the frame loop of the engine |

Found while testing: a mesh that others use as their visibility parent was drawn with the rest, which hid them. It is now drawn by itself.

**Ordinary projects, before and after.** The engine from before this work (`258e83e743`) and the current one were built with the same settings and compared without any `ECSScene`:

| Check | Result |
|---|---|
| Every call in 36 random scenes, about 350,000 each | Identical. In 33 of them also checked with an empty `ECSScene` next to them |
| 137 HCSR example pages | Identical in every byte |
| HCSR same-frame test, in OpenGL, Vulkan and D3D12 | Passes in both |
| All 116 HCSR tests, with each of the three drivers | Same result, after running the few that differed again without other windows. Many need a driver, file or setting that was missing, and fail in both |
| DeepDesktop: 148 tests without and 18 with a window | Same result. 128 of the 148 pass |
| ExtractAndTranslate: 99 tests without and 66 with a window | Same result, except for one that failed only in the old engine. 93 of the 99 pass. Of the 66, 41 fail in both, many because the copy had no packaged models |
| Windows exports of both and of the zombie game, debug and release | They export, start and quit. The scripts of both projects that package their own libraries were left out |
| Memory for each node | 8 bytes more, 24 for a `Node3D`, 40 for a `MeshInstance3D` or a `Node3D` with a script: 0.2 to 3% |
| Time in a scene of 20,000 nodes | 0 to 4% more, close to what changes from run to run |

### 14.2 Third review: threads, changing scripts and the tests

It read the commits up to `3298f2d654`. Again, each defect marked as fixed was reproduced first, except for the first two, which were found by reading: their effect depends on memory and timing.

| Finding | Outcome |
|---|---|
| A batch that stops keeps a pointer to its parent, which may be freed before the next frame | Fixed. The parent is kept as an ID |
| `set_process_mode()` in sub-thread groups changes a shared counter from several threads | Fixed. Nodes of other groups no longer touch anything that belongs to batches. The second counter, for moved children, was not affected: Godot only allows that on the main thread |
| An object that changes its thread group keeps its batch | Fixed. It leaves its batch on the main thread before it moves, and so do objects above and below the node that changes. Batches only run for the main group |
| Another script with the same layout keeps the old code | Fixed, and worse than described: other functions, constants, getters, signals and a reloaded script all gave wrong results. A batch now remembers each script it was made from and how often it was compiled. If the text of a script differs from its file, it runs normally |
| Nothing checks the nodes that a batch skips | Added in debug builds. It found a real defect at once: an object whose internal processing starts between two frames, such as an `AnimatedSprite3D` that starts to play, stayed in its batch. Fixed |
| A visibility parent set after the object was used is not noticed | Fixed. The picture was wrong |
| `MODEL_MATRIX` hidden in a function, macro or include | Not a defect. Godot does not allow the word in other functions, and the check sees the code after macros and includes. All the same, only words and render modes known to be safe are now accepted, so what Godot adds later is refused |
| Tests do not show whether a batch was used | Fixed. Each test states whether objects run in a batch, fall back, have steps undone or come back, and how many meshes are drawn together |

Found while testing:

- **Threads that read objects of a batch** got old values and an error. Godot allows such reads, so batches now give all values back before other groups run. This costs time in each frame, but only in scenes that have both.
- **Godot itself could rotate a matrix twice** when several thread groups asked for it at once. In the engine from before this work, up to 24% of the matrices in the test were wrong. Fixed for all scenes.
- **Physics interpolation** switched on for an object in a batch was not noticed. Fixed.

Known limit: a constant that a script takes from another script is read again when the batch is made again. The normal VM keeps the old one until the script itself is reloaded. This only matters when scripts are reloaded while the game runs.

**Ordinary projects, before and after.** Compared again with the engine from before this work (`258e83e743`):

- 36 random scenes, now with nodes in other thread groups that change their own children: every call is the same, with and without an `ECSScene`.
- 137 HCSR pages: identical, byte for byte. The same-frame test passes on OpenGL, Vulkan and D3D12.
- 116 HCSR tests on each of the three drivers, 99 unit tests of ExtractAndTranslate, 148 tests of DeepDesktop, and 84 tests with a window from both: the same results. Many fail in both engines, for example because a test is made for another driver, so those prove little. Three HCSR tests differed while the PC was busy, in both directions. Alone, they passed in the new engine three times out of three.
- Time: nine runs of each engine in turn. The medians of the new engine are between 2.4% faster and 0.7% slower. Two halves of the runs of the old engine differ by up to 3.8% from each other, so no cost can be measured. The "0 to 4%" of 14.1 was within this noise too. A `Node3D` takes 24 bytes more (2%).

The zombie game in batches takes 1.8 ms per frame for 5,000 and 10,000 zombies, 2.8 ms for 20,000 and 7.5 ms for 50,000. The last was 5.9 ms in 2.8. The new checks of debug builds may be the reason, but that was not measured.

The last fix, for internal processing, came after the comparison of pages, tests and projects. It only changes code of `ECSScene`. The random scenes, the times and all ECS tests ran with it.

### 14.3 Fourth review: transforms in threads, recycled objects and listeners

It read the commits up to `0a9644ae7a`. All three defects were reproduced before anything was changed.

| Finding | Outcome |
|---|---|
| The fix for the matrix that was rotated twice is still a data race | Correct, and fixed for all scenes. ThreadSanitizer found 36 races with the old code, although every value in the test was right. While thread groups run, each thread now computes a dirty transform for itself. At most one stores it, and nobody waits. A change that comes in the meantime is no longer lost. Outside of thread groups the code is as before this work. With the new code, no race in `Node3D` is left. One or two reports in the script VM of Godot remain, in code that this work does not touch |
| An object that is removed and added again in an earlier process group gets an extra turn | Correct, fixed. Such an object now joins its batch in the next pass, as in a normal scene |
| A script or setting below an object that listens for moves is not noticed | Correct, fixed: `script_changed` below an object, `set_notify_transform()`, `set_notify_local_transform()`, and a mesh that is told not to hear about moves. A script that comes later also does not hear about moves from before it came |
| The concurrent matrix test only looks at the end result | Each thread now keeps all four values that it saw, with turns, uneven scales and parents. They must be right, and equal to the bit in every thread. Another thread changes its own nodes at the same time |
| The rules for batches are spread over many functions | They are in `ecs_batch_rules.h` now, with a table of what tells a batch about each of them. In debug builds, a batch checks 16 of its objects in each step, and reports an error when something changed that nothing told about |

That check found one more gap: a script below an object that is reloaded, and listens from then on. Fixed. The tests also missed errors that Godot reports in another way. They count them now.

**What thread groups cost.** Before nodes in other threads run, a batch gives all values back, because they may read them. `vm_tests/thread_cost.gd` measures this. Milliseconds per frame in a debug build, script and transforms only, without drawing. With 50,000 objects the times vary much, so both runs are given:

| Other thread groups | 10,000 normal | 10,000 batch | 50,000 normal | 50,000 batch |
|---|---|---|---|---|
| none | 3.2 | **0.13** | 43, 52 | **0.6** |
| one worker, reads nothing | 3.4 | 3.3 | 33, 54 | 63, 36 |
| one worker, reads 1 object | 4.2 | 3.4 | 38, 41 | 70, 34 |
| one worker, reads all | 6.4 | 5.6 | 52, 60 | 118, 52 |
| two workers, orders 1 and 2 | 3.5 | 3.5 | 39, 35 | 66, 45 |
| two workers, orders -1 and 1 | 3.6 | 3.6 | 35, 38 | 63, 40 |
| one worker in the physics step | 3.5 | 3.3 | 41, 39 | 55, 38 |
| physics and ordinary, read nothing | 3.4 | 3.3 | 38, 34 | 62, 39 |

In every row but the first, all objects are given back and taken again once per frame. Of the time, 1.1 ms (10,000) or 16 to 31 ms (50,000) is giving, and 2.0 ms or 16 to 37 ms is taking.

A single worker that reads nothing is enough. All objects get their values back in each frame (`given_to_threads`), and the batch takes them all again (`used_outside`). More workers, or another order, change little, because the values are only given back once per step. So an `ECSScene` with many objects and any other thread group is no faster than a normal scene, and can be slower. The results are right, so this can stay until threads can read the columns directly.

**50,000 zombies, 5.9 or 7.5 ms.** Measured with the version that gave 5.9 ms (`ff077f0ffa`) and the current one, in turn, ten runs each. The current debug build has eight. Medians in ms per frame:

| | `ff077f0ffa` | now |
|---|---|---|
| Debug build | 6.27 | 7.33 |
| Release build | 5.89 | 6.23 |
| Release, script only | 3.04 | 3.22 |
| Release, the C version, as a control | 2.27 | 2.25 |

- The slowdown is mostly in debug builds. It comes from the check that looks at each node a batch skips (14.2). A build without that check takes 6.0 ms. The check stays, because it found real defects. Release builds do not have it.
- Release builds are about 0.3 ms (6%) slower, of which 0.2 ms is in the script part. The runs overlap (5.4 to 6.9 and 5.6 to 6.6 ms). The cause was not looked for.
- With 10,000 zombies there is no difference in either build.
- **Not new, and not fixed:** starting 50,000 zombies freezes the game once, for about 4 seconds. A normal scene does that too (3.4 s), and the batch adds about 0.7 s. The C version, without nodes, takes 0.1 s. With 10,000 it is 0.4 s, and 0.6 s in a batch.

**Ordinary projects, before and after.** Compared with the engine from before this work (`258e83e743`):

- 36 random scenes: every call is the same, with and without an `ECSScene`.
- 137 HCSR pages: identical, byte for byte.
- 148 tests of DeepDesktop and 99 unit tests of ExtractAndTranslate: the same results, except for one test of audio capture. Alone, it fails now and then in both engines (2 of 6 runs in the old one, 1 of 6 in the new).
- 116 HCSR tests on each of three drivers, and 84 tests with a window of both projects: the same results, but many fail in both engines, so those prove little. The same-frame test passes on OpenGL, Vulkan and D3D12. Three tests differed at first, and were repeated alone. `hcsr_hidden_output_low_processor_smoke` on D3D12 failed in 2 of 20 more runs of the old engine and in none of 20 of the new, after 2 of 5 of the new before that. `gpu_html_overlay_smoke` failed once in each engine. `rendering_screen_composition_smoke` on Vulkan failed once in the old engine and never in the new.
- Time: nine runs of the new engine and eighteen of the old, in turn. The new engine is between 0.2% faster and 3.3% slower. The two halves of the old runs differ by up to 2.3%, but in several rows by less than 1%. So a cost of about 2% is likely real. The 14.2 measurement did not show it. A `Node3D` takes 24 bytes more (2%).

## 15. Decision for the owner

- Is the zombie game (2.6) enough as the test for the go or no-go decision, or should a real game be added?

---

## Appendix A. The prototype

It proved that data in columns with known access scales: 7.1 times faster with 16 workers (2.1). Its hand-written declarations become what the script compiler works out here, so its ideas remain while its syntax goes.

Defects found, to avoid in the new runtime:

| # | Problem | Evidence | Answer |
|---|---|---|---|
| D1 | **Conflicting systems can run in the wrong order.** Launch only checks what is running *now*, not what is still waiting earlier in the list. | Reproduced. Systems A (writes X), B (reads X, writes Y), C (reads Y): C ran before B in 100 of 100 frames. `scheduler.c:241`. `Tree3D` has the same shape: `ComputeWorld` can run before `Animate`, giving transforms one frame late. The README promises declaration order. | Build a fixed graph: for each conflicting pair, the earlier one points to the later one. |
| D2 | **A full job queue silently loses jobs, and the step then waits forever.** | By reading. `q_push` returns 0 at 4,096 entries, both callers ignore it and still count the job. A `parallel_for` over more than about one million rows can reach it. | Jobs are index ranges claimed from a counter, so there is no queue to fill. |
| D3 | **A system can race with itself.** Writing component T while also using `QUERY(T)` or `LOOKUP(T)` is accepted. One chunk then reads rows another chunk is writing. | By reading. The load check in `world.c:618` only rejects the `_MUT` forms. | Here the compiler finds it and keeps scene order (4). |
| D4 | **Creating objects can move the slot table while other workers read it.** | By reading. `world.c:100` reallocates under `create_lock`, but `api_lookup` takes no lock. | A paged slot table whose pages never move. |
| D5 | **`Tree3D` rebuilds its hierarchy only when the row count changes.** Reparenting, or one destroy plus one create, is missed. Depth stops at 32 without an error. | By reading. The first part is acknowledged in a comment. | A structure version number, plus cycle detection with an error. |
