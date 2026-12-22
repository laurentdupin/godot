# Zombie Escape

A small game to judge the [ECS scene plan](../ECS_SCENES_PLAN.md). Reach the green light. The closest zombie loses health all the time, and every zombie has an HTML health bar.

**ECS scenes do not exist yet.** The game holds the same zombies twice:

| Version | File | What it is |
|---|---|---|
| Normal scripts | `zombie.cgd` | One node and one ordinary script per zombie, plus a node for the bar |
| Packed data | `packed_zombies.cgd` | The same rules written by hand in C over packed values, on one core. It stands in for what an ECS scene would prepare by itself |

Keys: WASD or arrows to run, TAB to switch version during play, + and - for the number of zombies, R to restart.

The native part needs a C compiler that CGD can find.

## Health bars

`ui/health_bar.css` styles the bars. `health_bars.cgd` makes one HTML page with a bar for each value from 0 to 100, and each zombie shows the part of the page it needs. The page does not change during play, so the number of zombies does not matter to HCSR. This works because the bars differ only by a value from 0 to 100. A name above each zombie would need another method.

## Checks

```
godot --path . --script check.gd -- compare
godot --path . --script check.gd -- measure
godot --path . --script check.gd -- bot
```

`compare` runs both versions from the same start. `measure` turns vertical sync off. `bot` lets two simple players try to escape.
