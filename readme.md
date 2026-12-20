# BioShock Infinite - Better Movement

by eqagunn - v1.0.3 (2026-12-20)

A native 32-bit ASI plugin for BioShock Infinite that adds configurable hold controls, movement refinements and camera options without modifying the game executable on disk.

## Installation

1. Download the compiled archive from the [Releases page](https://github.com/eqagunn/bioshock-infinite-better-movement/releases).
2. If you already use an ASI loader for Better Startup or another mod, reuse it. Otherwise, download the **32-bit (x86)** version of [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases/latest) and place `dinput8.dll` beside `ShippingPC-XGame.exe` (Epic) or `BioShockInfinite.exe` (Steam) in `Binaries\Win32`.
3. Place `BioShockInfiniteBetterMovement.asi` in the loader's plugin directory, typically `Binaries\Win32\plugins` within the game folder.
4. Optionally place `BioShockInfiniteBetterMovement.ini` beside the ASI. If absent, it is created automatically when the plugin loads.
5. Start the game. Restart the game after changing the INI.

**Alternative DLL names.** If another mod uses `dinput8.dll`, choose `winmm.dll`, `xinput1_3.dll` or `d3d9.dll` for Ultimate ASI Loader. The 2022 and 2026 executables import all four DLLs directly. Install only one copy of the loader and leave existing DLLs in place.

## Configuration

Options in `[Patches]` accept `true`/`false` or `1`/`0`. Missing or invalid values use the defaults shown below.

| Patch | Default | Description |
| --- | --- | --- |
| `HoldToSprint` | `true` | Hold Left Shift to sprint. Resume on eligible forward movement after interruptions. |
| `HoldToWalk` | `true` | Hold Left Alt to walk. |
| `HoldToCrouch` | `true` | Hold Left Ctrl or C to crouch, including after landing. Release to stand when there is room. |
| `HoldToZoom` | `true` | Hold the zoom key to aim (Middle Mouse, Z, Mouse 4 or Right Mouse, depending on native binding). |
| `NoCustomSprintMouseSensitivity` | `true` | Use normal mouse sensitivity during sprinting. |
| `ForwardDiagonalSprintAlwaysAllowed` | `true` | Start sprinting with W+A or W+D, subject to native movement restrictions. |
| `LimitHorizontalJumpDistance` | `true` | Cap horizontal airborne velocity to takeoff speed during ordinary moving jumps. Near-stationary jumps and special movement modes are exempt. |
| `NoCameraBobbing` | `true` | Suppress skeletal camera animation offsets during grounded movement. |
| `NoCustomSprintFOV` | `true` | Preserve normal FOV during sprint and sprint exit, while retaining aiming zoom. |
| `NoCustomSprintAnimations` | `false` | Use normal locomotion animation state instead of sprint-specific animations. Other animations sharing the sprint parameter may also be affected. |
| `UseKeyRebindFix` | `true` | Make Take All and Take Gear follow the Use key binding in Burial at Sea. Episode Two uses its own key bindings. |

Under `[Misc]`, `LogFile=false` is the default. Set it to `true` to generate `BioShockInfiniteBetterMovement.log` beside the ASI with signature results, patch installation status, context changes and warnings. Disabling logging leaves any existing log untouched.

## Compatibility

Tested on the 32-bit Steam builds 219198 (2014), 8720311 (2022) and 26635214 (Legacy Edition, 2026), and on the Epic Games Store Legacy Edition (2026). Use the default keyboard and mouse bindings. Custom bindings and controllers are unsupported. The sprint FOV option may also suppress other field-of-view effects during a sprint.

## Troubleshooting and removal

If a feature does not work, enable logging, restart the game and inspect the patch status. Ensure the x86 ASI loader is installed and the plugin directory is writable. Avoid other mods that patch the same native routines. To uninstall, close the game and remove `BioShockInfiniteBetterMovement.asi`, and optionally its INI and log. The game executable is not modified on disk.

## Build from source

Requirements

- Visual Studio or Build Tools with **Desktop development with C++**, the Windows SDK, and the Clang C++ tools for Windows (`clang-cl`).
- An x86 Native Tools Command Prompt for Visual Studio.

Run `build.cmd` from the repository root. The script compiles the C++ source and Windows resources, links the ASI and creates the following distribution files in `dist/`.

- `BioShockInfiniteBetterMovement.asi`
- `BioShockInfiniteBetterMovement.ini`
- `readme.htm` (installation, configuration and usage instructions)

The MIT license is also copied to `dist/LICENSE`. Intermediate files are written to `build/`. The ASI targets the Windows x86 MSVC ABI and uses native x86 hooks and Windows API imports. It does not require a separate Visual C++ runtime DLL. An ASI loader is required to run the plugin in the game, but is unnecessary for compilation.

## Source layout

| File | Purpose |
| --- | --- |
| `BioShockInfiniteBetterMovement.cpp` | Signature scanner, executable profiles, trampolines, native hooks, configuration and logging |
| `BioShockInfiniteBetterMovement.rc` | VERSIONINFO and embedded default INI resource |
| `BioShockInfiniteBetterMovement.ini` | Default configuration template |
| `build.cmd` | x86 compilation, resource compilation and release packaging |
| `readme-release.htm` | Standalone HTML documentation copied into the release as `readme.htm` |
| `LICENSE` | MIT license |

## Implementation

At initialization the plugin scans executable PE32 sections for native instruction signatures. The original 2014/2022 profile is checked first, followed by the Legacy Edition profile. Required signatures must resolve unambiguously before installing the shared hooks. Optional view patches require their own unique signatures. Trampolines preserve whole instructions, and the game's own movement and collision routines continue to control gameplay transitions.

Hold controls track the player controller, pawn and physical key state. Sprint resumption requires eligible forward movement and excludes crouch requests. Crouch intent and release are maintained across movement updates. Context changes invalidate cached player state. The horizontal jump limiter measures takeoff speed without altering vertical velocity. Mouse and camera patches compensate for sprint-specific behavior.

The ASI creates an absent INI beside itself from resource 101 without replacing existing files. When logging is enabled, it records executable profile selection, signature results, individual patch status and gameplay context changes.

## Changelog

### v1.0.3 (2026-12-20)

- Added `UseKeyRebindFix` to make Take All and Take Gear respect the rebound Use key in Burial at Sea.

### v1.0.2 (2026-12-15)

- Added support for the Epic Games Store version of BioShock Infinite Legacy Edition.
- Steam and Epic now share one Legacy Edition signature profile. Existing INI files and defaults remain unchanged.

### v1.0.1 (2026-12-11)

- Added support for Steam Legacy Edition build 26635214 while retaining support for the 2014 and 2022 builds.
- Added a separate profile with updated signatures, hook lengths and field offsets for the new executable. Existing INI files and defaults remain unchanged.

### v1.0.0 (2026-11-30)

- Initial release with hold controls, forward-diagonal sprinting, jump distance limits, sprint sensitivity, camera and animation options.

## License

Released under the [MIT License](LICENSE). No game executables or ASI loader binaries are included.
