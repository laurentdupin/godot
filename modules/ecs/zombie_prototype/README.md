# Zombie Escape

A small game to judge the [ECS scene plan](../ECS_SCENES_PLAN.md). Reach the green light. The closest zombie loses health all the time, and every zombie has an HTML health bar.

The root of `main.tscn` is an `ECSScene`. That is all it takes: no script starts a batch. For comparison, the game has three versions of the same zombies:

| Version | File | What it is |
|---|---|---|
| Normal scripts | `zombie.cgd` | The same scene with `batching` off. One node and one ordinary script per zombie, plus a node for the bar |
| Batch VM | `zombie.cgd`, the same file | The `ECSScene` runs that script for all zombies at once and draws them together. The game starts with this version |
| Hand-written C | `packed_zombies.cgd` | The same rules written by hand in C over packed values, on one core. It shows how fast the batch VM could become |

Keys: WASD or arrows to run, TAB to switch version during play, + and - for the number of zombies, R to restart.

The batch VM needs an engine built with `modules/ecs`. The native part needs a C compiler that CGD can find.

## Health bars

`ui/health_bar.css` styles the bars. `health_bars.cgd` makes one HTML page with a bar for each value from 0 to 100, and each zombie shows the part of the page it needs. The page does not change during play, so the number of zombies does not matter to HCSR. This works because the bars differ only by a value from 0 to 100. A name above each zombie would need another method.

## Checks

```
godot --path . --script check.gd -- report
godot --path . --script check.gd -- exact
godot --path . --script check.gd -- language
godot --path . --script check.gd -- semantics
godot --path . --script check.gd -- loops seed=1 count=150
godot --path . --script check.gd -- loop_speed
godot --path . --script check.gd -- outside
godot --path . --script check.gd -- members seed=1 count=40
godot --headless --fixed-fps 60 --path . --script check.gd -- frames seed=1 count=18
godot --headless --fixed-fps 60 --path . --script check.gd -- review
godot --path . --script check.gd -- spawn
godot --path . --script check.gd -- looks
godot --path . --script check.gd -- used
godot --path . --script check.gd -- compare
godot --path . --script check.gd -- measure
godot --path . --script check.gd -- crowd
godot --path . --script check.gd -- bot
godot --headless --path . --script vm_tests/process_order.gd
godot --headless --fixed-fps 60 --path . --script vm_tests/thread_groups.gd
godot --headless --fixed-fps 60 --path . --script vm_tests/thread_cost.gd
godot --headless --path . --script vm_tests/lifecycle.gd
godot --headless --fixed-fps 60 --path . --script vm_tests/engine_trace.gd -- seed=1 [ecs]
godot --headless --path . --script vm_tests/plain_speed.gd
```

`report` tells how `zombie.cgd` was compiled. `exact` runs it in the normal VM and in the batch VM and compares every bit. `language` does the same for the scripts in `vm_tests`. `semantics` runs short scripts, in `vm_tests/cases`, that give another result if anything happens in another order. It ends with the number of failures. The errors about an index outside of an array are part of it. `loops` does the same for every kind of loop, and then for random scripts: another `seed` gives others. `loop_speed` measures loops. `outside` uses batched objects from other scripts, in every way that Godot offers, and compares each answer. `used` measures what that costs. `members` adds, removes and changes objects at random, and frees or switches whole scenes in the middle of a frame. Its errors about freed lambda captures are part of it. `frames` does the same through the frame loop of the engine, with the changes made in the middle of a frame. `review` has a test for each defect of the second, third and fourth reviews. The word in brackets after a test is what the batches did: `batch`, `normal`, `returns` or `stops`, and `redone` when steps were undone. Another word than the expected one is a failure too. `only=` followed by a part of its name runs one test of `review` or `looks`. `spawn` measures objects that come and go. `looks` compares every pixel of pictures. `compare` compares with the C version, which rounds differently. `crowd` measures a player who is being bitten. `measure` turns vertical sync off. `process_order.gd` checks the order in which Godot itself calls `_process`. `thread_groups.gd` has nodes in other threads that read objects of a batch, change their own nodes, or take objects over. `thread_cost.gd` measures what that costs. `lifecycle.gd` takes nodes out of the tree while the engine changes them. `engine_trace.gd` changes an ordinary scene at random and prints a fingerprint of every call: two engines, or one with and without `ecs`, must print the same. `plain_speed.gd` measures ordinary scenes, to compare two engines. All tests end with a failing exit code when one of them fails. `bot` lets two simple players try to escape.
