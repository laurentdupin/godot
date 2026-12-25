# Upscalers

FSR 4, DLSS 4.5 and XeSS, as temporal upscalers for the Forward+ renderer with Vulkan on Windows x64. DLSS 4.5 also has a Linux x64 version, which has not been tested on an RTX GPU yet.

The engine doesn't contain any of these SDKs. It loads a small adapter for the selected one from the folder of the executable, or from the editor if it was built with embedded exports. Without it, or if the GPU doesn't support it, FSR 2 is used.

`build_script/build.py` builds them with the editor. To build only these, use:

```
python misc/upscalers/build.py
```

This downloads the SDK files that are listed in `sdk.sha256`, builds the adapters, and copies everything to `bin`. It needs a C++ compiler, but not the Vulkan SDK. Use `--provider` for only one of them.

| Upscaler | GPUs | Files |
| --- | --- | --- |
| `fsr4` | AMD, if its driver supports FSR 4 | `godot_fsr4_vk.dll`, `amd_fidelityfx_loader_vk.dll`, `amd_fidelityfx_upscaler_vk.dll` |
| `dlss45` | NVIDIA RTX | `godot_dlss45_vk.dll`, `nvngx_dlss.dll`, or on Linux `libgodot_dlss45_vk.so`, `libnvidia-ngx-dlss.so.310.9.16` |
| `xess` | Any that supports the features it needs | `godot_xess_vk.dll`, `libxess.dll` |

## Licenses

An export has the license of each upscaler that it includes. Read them before you distribute it. NVIDIA also asks for its marks on the splash screen, and in the about box and the credits, of an application with DLSS.

All of them use the same directions for the jitter and the motion as FSR 2. `tests/rendering/upscalers` checks this, for those that the GPU supports, and `run_failure_test.py` there checks the picture when one fails.
