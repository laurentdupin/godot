# Upscalers

FSR 4, DLSS 4.5 and XeSS, as temporal upscalers for the Forward+ renderer with Vulkan on Windows x64.

The engine doesn't contain any of these SDKs. It loads a small adapter for the selected one, `godot_<name>_vk.dll`, from the folder of the executable. Without it, or if the GPU doesn't support it, FSR 2 is used.

From an x64 Visual Studio Native Tools prompt:

```
python misc/upscalers/build.py --vulkan C:/VulkanSDK/<version>
```

This downloads the SDK files that are listed in `sdk.sha256`, builds the adapters, and copies everything to `bin`. Use `--provider` for only one of them.

Exported projects need the same files next to their executable. Check the license of each SDK before distributing them.

| Upscaler | GPUs | Files |
| --- | --- | --- |
| `fsr4` | AMD, if its driver supports FSR 4 | `godot_fsr4_vk.dll`, `amd_fidelityfx_loader_vk.dll`, `amd_fidelityfx_upscaler_vk.dll` |
| `dlss45` | NVIDIA RTX | `godot_dlss45_vk.dll`, `nvngx_dlss.dll` |
| `xess` | Any that supports the features it needs | `godot_xess_vk.dll`, `libxess.dll` |

All of them use the same directions for the jitter and the motion as FSR 2. `tests/rendering/upscalers` checks this, for those that the GPU supports.
