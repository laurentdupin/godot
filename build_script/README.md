# Desktop build helper

### Portable editors

From a Windows x86_64 checkout, build the native editor with both players.

```powershell
python build_script/build.py --non-interactive --no-mono --windows-exports both
```

The runtimes are stored inside `bin/godot.windows.editor.x86_64.exe`. Use and
distribute that one file. The console wrapper beside it is optional. Each
Windows export copies the launcher and `godot_runtime.dll`. The PCK may be embedded or external. Use an external
PCK for Steam. Enable `binary_format/runtime_manifest` for packaging tools
that consume `godot_runtime.json`. Sign the editor after packing.

* Choose `none`, `debug`, `release` or `both` for Windows. The default player
  links HCSR inside the DLL. Use `--player-hcsr dynamic` for separate HCSR DLLs.
* Add `--android-exports arm64`, `arm32` or `both` on Windows. The helper
  finds the Android SDK, the pinned NDK and a JDK (17 to 24), and names what
  is missing. Set ANDROID_HOME or JAVA_HOME to choose others. Presets can only
  enable the ABIs that were built. With Gradle enabled, a new project gets its
  `android/build` directory from the editor on the first command line export.
* Each computer builds its own platform. On Linux or macOS use
  `--unix-exports both` once: the choice is saved, and later builds of that
  editor include the runtime again. On a Mac the runtime is stored in
  `Contents/Resources` of the editor app, which is signed after packing.
* An editor can also hold runtimes from other computers. Build them there with
  `--runtime-output out` from the same engine and HCSR commits, then repeat
  `--embed-runtime path/to/runtime.json` for each one. Only import trusted
  builds. Checksums check file integrity.
* Exports only use the runtimes inside the editor. There are no custom or
  installed templates, and old preset values for them are ignored. A platform
  whose runtime was not built in cannot be exported. Plugins can inspect
  `EditorExportPlatform.get_embedded_runtime("windows_release_x86_64.exe")`.
  See the [project plan and test status](EMBEDDED_EXPORTS.md).

### Export profiles

The export window groups platforms into profiles. A profile has one name and
holds the settings that its platforms share, such as the product name, version,
identifier, icon, files and scripts. Check platforms in any profile, choose
Debug or Release and press *Export*. The window always asks where to export: a
file for one platform, or a folder for several. Each platform then gets its own
subfolder, such as `Windows` and `Android`.

* Select a profile to edit its shared settings. Below each one, the window names
  the platforms that use another value.
* Select a platform to see only what differs there. *Show All Settings* lists
  the rest: check the box beside a shared setting to change it for that platform.
* The name used by `--export-release` is the profile name followed by the
  platform, for example `Viewer Windows`. Names from before profiles existed are
  kept until the preset is recreated. Hover over a platform to see its name.
* A project from before profiles existed starts with one profile. Values that most
  platforms use become shared and the others stay as differences, so its exports
  do not change.
* `export_presets.cfg` still stores every value for each platform. If a tool edits
  a platform's value there, the editor keeps it as a difference.

### Export steps

A project does not need an export plugin to prepare or package its builds. The
*Export Steps* tab of the export window holds the commands to run before and
after the export, one on each line. The tab also names the export plugins of add-ons
that take part.
Profiles share these commands and a platform can override them.

* `.ps1`, `.py`, `.sh` and `.bat` files start with their own program. `PYTHON` and
  `POWERSHELL` choose another one.
* `{path}`, `{platform}`, `{mode}`, `{preset}` and `{editor}` are replaced. The same
  values are in `GODOT_EXPORT_PATH`, `GODOT_EXPORT_PLATFORM`, `GODOT_EXPORT_MODE` and
  `GODOT_EXPORT_PRESET`.
* The export stops at the first command that fails. The output appears while it runs.
* Godot builds the export in a temporary folder beside the destination. The previous
  export is replaced only when every step succeeded. Files that the previous export
  made and the new one did not are removed. Other files in the folder stay.
* One-click deploy runs the same commands on its temporary build.
* `GODOT_SKIP_EXPORT_SCRIPTS=1` skips the commands, for build tools that run them.

*Files to export unchanged* in the *Resources* tab keeps the source of imported
files, such as SVG images and fonts, that the project reads as bytes.

### Configuration

Run `python3 build_script/build.py` for interactive configuration. The helper
creates its own Python/SCons environment and saves selections in the ignored
`build_script/settings.json`. New configurations use `hcsr_newest`; existing
saved renderer selections are preserved.

### What has to be installed

* Windows: Python 3.10 or newer, Git, and Visual Studio or its Build Tools with
  *Desktop development with C++*.
* macOS: Xcode or its command line tools. They include Python and Git.
  Apple's Python is too old for Godot, so the helper downloads a newer one for itself.
* Linux: Python 3.10 or newer, Git and a few system packages. The helper prints the command
  that installs those that are missing. It never runs it.

The helper downloads everything else: SCons, CMake, the .NET SDK, LLVM tools,
AccessKit, the Direct3D 12 libraries, ANGLE, MoltenVK, the upscaler SDKs and the
HTML renderer submodule. `dependencies.py`, `requirements.txt` and
`misc/upscalers/sdk.sha256` pin each version and digest. A file with another
digest is refused.

* All of it goes to `build_script/.deps`, `.venv` and `.cache`. Nothing is
  installed on the system and PATH doesn't change. Delete these folders to undo
  it. The exception is NuGet on Windows, which keeps its packages in
  `%USERPROFILE%\.nuget`.
* Set `GODOT_BUILD_DEPS` to another folder to share the downloads between checkouts.
* Later builds work offline.
* Options after `--` win, for example `-- accesskit=no` or `-- mesa_libs=C:/mesa`.
* Android exports still need the Android SDK, NDK and a JDK.

### Upscalers

FSR 4, DLSS 4.5 and XeSS on Windows x86_64, and DLSS 4.5 on Linux x86_64, are
built by default. `--upscalers none` leaves them out. They are separate libraries, so the
engine works without them. Editors with embedded exports hold them too.

An exported project only gets the one that its *Scaling 3D > Mode* setting
selects, and most projects get none. Set `binary_format/export_upscalers` in the
preset to *Yes* if a script chooses the mode, or to *No* to never include them.
See [their files and licenses](../misc/upscalers/README.md).

To select the newest HCSR architecture and build without a custom suffix:

```sh
python3 build_script/build.py --non-interactive --renderer hcsr_newest --suffix ''
```

This persists both selections. Other settings, including architecture, Mono,
target, and job count, retain their saved values. Arguments after `--` are passed
to SCons; use the helper's `--renderer` and `--suffix` options for those selections
so packaging and managed glue generation use the same configuration.

On macOS ARM64, Metal is enabled. Intel macOS uses Godot's supported drivers and
HCSR's CPU fallback. Mono editor builds first compile the native executable,
generate and build its managed API assemblies, and then package and sign the
`.app`. With Mono enabled and no custom suffix, the outputs are:

- `bin/godot.macos.editor.arm64.mono`
- `bin/godot_macos_editor_mono.app`

Quit and reopen an already-running editor to use the rebuilt executable.
A suffixed build creates a separate app and does not update the unsuffixed app.

Validate the helper with:

```sh
python3 -m unittest discover -s build_script -p 'test_*.py'
```

See [Metal setup and validation](../modules/html_css/README.md) for native build
dependencies, GPU checks, and macOS deployment constraints, or
[Linux HCSR linkage](HCSR_LINUX.md) for static and shared Linux builds.
