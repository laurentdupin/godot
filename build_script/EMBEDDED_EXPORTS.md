# Godot fork, HCSR and portable exports

## Overall scope and decisions

The goal is a single editor executable with a choice of export targets at
build time. Every compatible project shares those targets. The exported
Windows application has its own small executable and loads Godot as a DLL.
The editor still runs independently. This work builds on three earlier changes.

| Workstream | Decisions and evidence |
| --- | --- |
| HCSR rendering and caches | Keep input, layout, paint and presentation on the current frame. Share sparse upload handling and immutable submission data. Patch surface tables in place only under exclusive ownership. Scope animation snapshots to the owners of the overlays. See Godot `a3c14a287a` and `46e7ad1411`, HCSR `8b4537c9` and `7d8fc4dc`. |
| Upstream integration | Merge Godot 4.8 stable `6b1d9928da` in `2cb7101a62`. Keep the fork's CGD, HTML/CSS and platform integration. Recheck the diff against the upstream tag during future upgrades. |
| Fork cleanup | Retire the two transitional HCSR submodules, backends and exporter in `32aa45fc02`. Remove obsolete presentation holds, next-frame callbacks and a Vulkan define in `3325e298cf`. Complete the frame budget on unchanged generations in `86e47ddad5`. Keep `thirdparty/hcsr_newest` as the active source. |

For changes to these systems, compare the same scenes and backend against
the known baseline, check the first visible frame after a mutation and review
timings separately. Matching screenshots alone cannot prove latency parity.
Keep commits on the current branches under the configured Git identity.

## Portable export design

The plan below covers build selection, distribution, runtime discovery,
Steam compatibility, application migration and validation. It records
the technical decisions and traceable changes, not a verbatim transcript
of the original eight-point review.

## Delivery plan and status

1. **Windows player** — build one launcher and engine DLL per configuration.
   Static HCSR in the DLL is the default. Keep the existing frame loop.
   Debug and release started from a separate directory. D3D12 and Vulkan
   passed first-frame probes. All 137 D3D12 reference images matched.
2. **Portable editor** — bundle selected runtimes before signing. An isolated
   copy exported a third project with embedded PCK and repaired a damaged
   cache. Repeat these tests against the final committed build.
3. **Application migration** — use the same Windows player for DeepDesktopGodot
   and ExtractAndTranslate. Both editor exports completed their packaging
   checks. SteamCMD wrapped staging launchers for both applications and the
   code-section checks passed. No publishing or Steam launch was authorized.
4. **Android, Linux and macOS** — add their native formats to the same
   archive. See the status table and the platform decisions below.
5. **Retire application templates** — remove a script only after its
   replacement has exported and started the same application.

### Status

*Implemented* means the code exists. *Verified* names what was run.

| Area | Implemented | Verified |
| --- | --- | --- |
| Windows x86_64 player, debug and release | Yes | Export, start from another directory, D3D12 and Vulkan first frame, 137 reference images. The images predate the export checks, which did not change the player's code. |
| Packed editor, cache, signing layout | Yes | Eight exports at once, repair of a damaged cache, removal of old caches. Synthetic certificate table only. A real certificate has not been tried. |
| Precision, ABI and configuration checks | Yes | A missing architecture and a missing ABI. Double precision was not built. |
| Runtime list in the export dialog | Yes | Built in and missing runtimes |
| No custom or installed templates | Yes | Old template settings are ignored, a platform that is not built in reports what the editor contains, and a plugin can cancel an export before anything is written (`--only errors`). |
| Export profiles: shared settings, differences per platform, one export button | Yes | The export window of a development build, with a copy of the DeepDesktop presets: values unchanged after migration, differences, one version in each platform's format, several profiles. In the finished editor, `test_portable_editor.py --only export_window` shares and overrides settings, duplicates, deletes and renames profiles, builds a checked Windows preset from the window and exports it by name. DeepDesktop's Windows export has the same files and an identical PCK as before. Windows and Linux were also built together with one click. |
| Export steps: scripts before and after an export, unchanged files, replacement only on success | Yes | `test_portable_editor.py --only steps` on Windows and macOS: arguments and environment, a failure in the first or the last script, a file in use, removal of old files only, skipped scripts, a missing unchanged file. `--only export_window` sets shared scripts in the window and exports two platforms to their own folders. One-click deploy uses the same code but was not run. Cancelling a running script was not tried. |
| Android ARM64 engine | Yes | NDK 29, 16 KB pages, no HCSR symbols exposed. ARMv7 was not rebuilt. |
| Android APK, Gradle and OpenXR exports | Yes | Signatures and contents. Debug and release APKs ran in an x86_64 emulator that translates ARM64. An HCSR page rendered and changed there. |
| Quest hardware | Yes | Debug and release Gradle exports of a generic OpenXR project with the Meta vendor extension ran on a Quest 3S. The session reached focus at 72 Hz, and 90 of 90 HCSR changes were drawn in the same frame. Passthrough, controllers and hands were not exercised. |
| Linux x86_64, static and dynamic HCSR | Yes | Exported from Linux and Windows, ran in WSL. Both linkages rendered identical images with Vulkan and with OpenGL. |
| macOS arm64, debug and release, in an editor app | Yes | Built on an Apple Silicon Mac. The packed editor app passes `codesign --verify --deep --strict` with an ad-hoc signature. Exported apps are signed, start from another directory and report the right runtime. A Developer ID and notarization were not tried. |
| macOS universal bundle | Yes | Merge logic only, with synthetic files. |
| ExtractAndTranslate on Windows | Yes | Its export plugins are gone. The export steps package it with the same files as before. |
| ExtractAndTranslate on macOS | Yes | Its packager uses the runtime inside the editor. Only that part ran, on an unrelated app. A complete export needs the dictionary and models on the Mac. |
| DeepDesktop on Windows | Yes | Its export plugin is gone. The export steps package it with the same files as before. |
| DeepDesktop on Quest | Yes | The full application, with its rebuilt InferBridge components, exported as a debug APK and ran in VR on a Quest 3S for an hour at 72 fps with no stale frames, idle in its menu. Its HCSR menu loaded and InferBridge found its bundled model. In a short session the right controller was detected as a Touch controller and used to operate the menu, and ZipDepth computed one frame on the GPU. Continuous depth is not verified: the model installation reported an error because its warm-up looks for the library outside the APK, and the app never recorded that frame as finished, so it sent no other. The first is an older InferBridge bug; the cause of the second was not found. Both are left alone at the owner's request. A release-signed export is not verified. |
| DeepDesktop on Linux and macOS | No | The export steps are in its presets but did not run there. Its own template scripts no longer have any effect on exports. Linux releases need a runtime built for the Steam Runtime (Sniper, glibc 2.31). The one built on Ubuntu 22.04 needs glibc 2.35. |
| Steam | Wrapping | Not launched through the Steam client. |

### Platform decisions

* **Windows** splits the launcher from the engine because the Steam wrapper
  rewrites the executable, which breaks embedded NativeAOT code.
* **Linux** keeps the conventional executable. That wrapper only handles
  Windows files, so a launcher would add a file without a benefit. HCSR can
  still be linked statically or placed in shared libraries beside it.
* **Android** already loads the engine as `libgodot_android.so` from a small
  Java activity. Ready-made APKs and the Gradle source come from one build.
* **macOS** keeps the standard application bundle, which signing and
  notarization expect. Receipts for both architectures merge into one. A signed
  Mac executable cannot carry appended data, so the Mac editor holds its runtimes
  in `Contents/Resources/export_runtimes.bin`, covered by the app signature.
* **One editor per computer** is the normal use: the Windows, Linux and Mac
  editors each contain their own platform. Combining them stays possible.
* The Linux runtime needs the C library of its build host or newer. Build in
  the Steam Runtime container for wide distribution. A build on Ubuntu 22.04
  requires glibc 2.35.
* An Android export needs the SDK packages that Godot checks: platform-tools,
  build-tools 36.1.0, platforms/android-36 and cmdline-tools/latest.
* Android builds use `swappy=no`, since the library is a separate download.

NativeAOT and the NDK each carry a libunwind. NDK 29 no longer links when both
use the same names, and older versions silently mixed the two. The build now
renames NativeAOT's copy, so each runtime unwinds with its own code. This is
done for ARM64. ARMv7 uses another unwinder and was not rebuilt with NDK 29.

Build a Windows editor with both configurations from the repository root:

```powershell
python build_script/build.py --non-interactive --no-mono --windows-exports both
```

Test a finished editor with new projects that have no template settings:

```powershell
python build_script/test_portable_editor.py --editor bin/godot.windows.editor.x86_64.exe --gradle --wsl Ubuntu-22.04
```

There is one editor file. The build appends the runtimes to it under its usual
name and replaces those of an earlier build. The console wrapper is optional.

The script copies the editor alone into an empty directory. It covers normal
and embedded packs, ZIP archives, concurrent exports, a damaged cache, error
messages, APKs and Gradle. Add `--keep-apk out` to keep the APKs for a device.

The sections below describe the design and acceptance criteria. Items listed
there are test goals unless confirmed above.

## Intended workflow

Select platforms, architectures and debug or release configurations when
building the editor. Distribute one editor executable containing the chosen
runtime bundles. A new project can export with a standard platform preset
without compiling a runtime, downloading templates or provisioning project
directories. Each target and configuration has one general-purpose runtime.
Project names never enter the runtime selection logic.

## 1. Prototype the Windows player first

Export `MyApp.exe` (small native launcher), `godot_runtime.dll` (engine and
CGD runtime), `MyApp.pck` (project data) and required native dependencies.
Keep the editor itself statically linked to HCSR. Link HCSR into the player DLL by default.
Keep dynamic HCSR available as a build option. Keep NativeAOT out of the launcher in both cases.

* Start with `library_type=shared_library` in [Windows SCons](../platform/windows/SCsub).
  Compare [libgodot](../platform/windows/libgodot_windows.cpp) with the
  [standalone startup path](../platform/windows/godot_windows.cpp). The current
  instance API expects a host. Prefer a versioned C entry point in the DLL
  that reuses standalone startup, runs the normal main loop and returns its
  exit code. Keep the existing embedding API available.
* Keep CPU checks, executable resources, manifest and any required driver
  exports on the launcher. Resolve the DLL from the executable directory,
  validate its ABI and report missing or mismatched files before startup.
  Preserve Unicode arguments, executable-relative pack discovery, console
  behavior, crash reporting and shutdown. Test from another working directory.
* Keep rendering, input and HCSR in the same process and frame loop. No
  per-frame launcher callbacks, worker process or deferred presentation.
* Test D3D12 and Vulkan, native CGD, GDExtensions, OpenXR and accessibility.
  Compare first-frame mutations, the 137-page paint catalog, startup time
  and frame timings with a conventional export from the same sources.

## 2. Validate Steam compatibility separately from publishing

Finish executable resource edits before wrapping. Keep the PCK external.
Wrap a staging copy of the launcher only with the existing Steam compatibility
settings. Preserve the pristine launcher. Verify the wrapped build starts
through Steam, loads its DLLs and pack, initializes HCSR, and exits cleanly.
Test both HCSR linkage options. Keep publishing separate from ordinary export.
Run authorized Steam tests separately from local builds. File inspection alone
cannot establish compatibility. Keep conventional exports available until
the player passes these checks.

## 3. Package selected runtimes into the editor

Extend the build helper to build or import matching target artifacts. Cache
by source identity, target, toolchain and build options. Record engine and
HCSR revisions, CGD ABI, precision, modules, dependencies and file hashes.
Compress and deduplicate by content. Embed before signing the editor.
Read the index without unpacking at startup. Extract only on demand into
an atomic, content-addressed cache. Test concurrent exports and stale caches.

## 4. Integrate the export dialog and command line

Resolve only compatible embedded bundles. Custom and installed templates were
removed: the options, the template manager and its downloads no longer exist,
and old preset values are ignored.
Expose the selected bundle and capabilities to plugins before preflight.
Use the same resolution for validation, export and dependency copying.
Show missing features and targets clearly. Keep stock export paths working.

## 5. Migrate and prove reuse

* Export a fresh unrelated project with no custom template settings on a
  clean offline machine. Repeat with debug and release builds.
* Migrate DeepDesktopGodot and ExtractAndTranslate to the same Windows
  runtime. Replace hardcoded template paths, staging and DLL copies in both
  editor plugins and build scripts. Preserve application packaging, rollback
  and integrity checks. Update bundled licenses for the shared feature set.
* Verify both packaged applications outside their repositories, including
  DeepDesktop's XR controller textures and ExtractAndTranslate's native CGD
  and text rendering. Retire manual provisioning only after parity.
* Add Linux and macOS bundles using their native formats. For Quest, validate
  the Gradle source archive and APKs. Track SDK and signing prerequisites separately for each platform.
