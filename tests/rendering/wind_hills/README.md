# Wind Hills

Open project.godot in this fork or run the following from the repository root in PowerShell.

```powershell
bin/godot.windows.editor.x86_64.exe --path tests/rendering/wind_hills --rendering-driver vulkan
```

The scene builds at runtime from a fixed seed. Forward+ selects hardware ProbeGI with full-length screen rays when Vulkan ray queries are available. The fallback uses compute ProbeGI. Both paths use full-resolution GI.

Controls use physical key positions. On French AZERTY, fly with Z Q S D, rise with E and descend with A.

| Key (US QWERTY positions) | Action |
| --- | --- |
| Right mouse drag | Look around |
| W A S D | Fly |
| E / Q | Rise / descend |
| R | Restore the starting view |
| Space | Freeze or resume the wind and clouds |
| G | Toggle ProbeGI |
| C | Toggle clouds and their shadows |
| F1 / F2 / F3 / F4 | Native / FSR 4 / DLSS 4.5 / XeSS |
| Esc | Exit |

The interactive window starts at 1280 × 720. Resizing it changes the render resolution and horizontal field of view while preserving the vertical field of view.

For a repeatable still, capture mode uses a fixed resolution, freezes the weather and allows 96 frames of lighting history to accumulate.

```powershell
bin/godot.windows.editor.x86_64.console.exe --path tests/rendering/wind_hills --rendering-driver vulkan -- capture 4k
```

Use one option after `capture`. Omit the option for a 1920 × 1080 hardware or fallback capture. Output goes to the project directory.

| Option | File |
| --- | --- |
| Default | hills.png |
| 4k | hills_4k.png |
| compute | compute.png |
| no-gi | direct.png |
| clear | clear.png |
| later | later.png at 7.5 seconds |

Add `fsr4`, `dlss45` or `xess` to start with an upscaler, at 2/3 of the resolution. Its name is added to the captured file. This needs the libraries from `misc/upscalers`. Without them, or if the GPU doesn't support it, FSR 2 is used.

The grass uses instanced tapered ribbons with terrain normals, root-to-tip color and coherent gusts. The camera pushes nearby blades aside. The initial viewpoint has the highest grass density. The hills, trunks and canopies contribute to GI. Individual blades and flowers are omitted from the acceleration structure.

The sky marches through 3D noise. Surface shaders integrate the same density along the sun direction for moving shadows. This attenuates direct lighting only. The sky cubemap uses a clear sky, and the engine's secondary rays do not trace the cloud volume. Ambient fill is disabled to make ProbeGI's contribution visible when toggling G.
