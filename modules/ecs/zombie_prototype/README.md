# Zombie Escape

A small game to judge the [ECS scene plan](../ECS_SCENES_PLAN.md). Reach the green light. The closest zombie loses health all the time, and every zombie has an HTML health bar.

**ECS scenes do not exist yet.** The game has three versions of the same zombies:

| Version | File | What it is |
|---|---|---|
| Normal scripts | `zombie.cgd` | One node and one ordinary script per zombie, plus a node for the bar |
| Batch VM | `zombie.cgd`, the same file | `ECSScriptBatch` runs that script for all zombies at once and draws them together. A first test of how an ECS scene would run scripts |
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
godot --path . --script check.gd -- looks
godot --path . --script check.gd -- used
godot --path . --script check.gd -- compare
godot --path . --script check.gd -- measure
godot --path . --script check.gd -- crowd
godot --path . --script check.gd -- bot
```

`report` tells how `zombie.cgd` was compiled. `exact` runs it in the normal VM and in the batch VM and compares every bit. `language` does the same for the scripts in `vm_tests`. `semantics` runs short scripts, in `vm_tests/cases`, that give another result if anything happens in another order. It ends with the number of failures. The errors about an index outside of an array are part of it. `loops` does the same for every kind of loop, and then for random scripts: another `seed` gives others. `loop_speed` measures loops. `outside` uses batched objects from other scripts, in every way that Godot offers, and compares each answer. `used` measures what that costs. `looks` compares pictures. `compare` compares with the C version, which rounds differently. `crowd` measures a player who is being bitten. `measure` turns vertical sync off. `bot` lets two simple players try to escape.
