# Embedded export runtimes

This is a design and validation plan. The first target is Windows x86_64.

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
Keep the editor itself statically linked to HCSR. Start with the existing
dynamic HCSR bundle for the player, then test linking HCSR into the engine
DLL to reduce the file count. Keep NativeAOT out of the launcher in both cases.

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

## 2. Validate Steam publishing before adopting the DLL by default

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

Resolve explicit custom templates first, then compatible embedded bundles,
then compatible installed templates. Reject an invalid explicit override.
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
* Add Linux and macOS bundles using their native formats. For Quest, first
  restore HCSR Android ARM64 support and validate the Gradle source archive
  and APKs. Track SDK and signing prerequisites separately for each platform.
