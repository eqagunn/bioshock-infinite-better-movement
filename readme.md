# BioShock Infinite - Better Movement

by eqagunn - v1.0.0 (2026-11-30)

A native 32-bit ASI plugin for BioShock Infinite that adds configurable hold controls, movement refinements and camera options without modifying the game executable on disk.

## Installation

1. Download the compiled archive from the repository’s Releases page.
2. Install a compatible 32-bit ASI loader, if needed (for example, [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader)).
3. Place `BioShockInfiniteBetterMovement.asi` in the loader's plugin directory, typically `Binaries\Win32\plugins` within the game folder.
4. Optionally place `BioShockInfiniteBetterMovement.ini` beside the ASI. If absent, it is created automatically when the plugin loads.
5. Start the game. Restart the game after changing the INI.

## Configuration

Options in `[Patches]` accept `true`/`false` or `1`/`0`. Missing or invalid values use the defaults shown below.

| Patch | Default | Description |
| --- | --- | --- |
| `HoldToSprint` | `true` | Hold Left Shift to sprint; resume on eligible forward movement after interruptions. |
| `HoldToWalk` | `true` | Hold Left Alt to walk. |
| `HoldToCrouch` | `true` | Hold Left Ctrl or C to crouch, including after landing; release to stand when there is room. |
| `HoldToZoom` | `true` | Hold the zoom key to aim (Middle Mouse, Z, Mouse 4 or Right Mouse, depending on native binding). |
| `NoCustomSprintMouseSensitivity` | `true` | Use normal mouse sensitivity during sprinting. |
| `ForwardDiagonalSprintAlwaysAllowed` | `true` | Start sprinting with W+A or W+D, subject to native movement restrictions. |
| `LimitHorizontalJumpDistance` | `true` | Cap horizontal airborne velocity to takeoff speed during ordinary moving jumps; near-stationary jumps and special movement modes are exempt. |
| `NoCameraBobbing` | `true` | Suppress skeletal camera animation offsets during grounded movement. |
| `NoCustomSprintFOV` | `true` | Preserve normal FOV during sprint and sprint exit, while retaining aiming zoom. |
| `NoCustomSprintAnimations` | `false` | Use normal locomotion animation state instead of sprint-specific animations; other animations sharing the sprint parameter may also be affected. |

Under `[Misc]`, `LogFile=false` is the default. Set it to `true` to generate `BioShockInfiniteBetterMovement.log` beside the ASI with signature results, patch installation status, context changes and warnings. Disabling logging leaves any existing log untouched.

## Compatibility

Designed for the Steam 2014 (build 219198) and 2022 (build 8720311) x86 executables. Other builds may not be supported. Default keyboard and mouse bindings are assumed; custom bindings and controllers are not supported. The FOV option may also suppress other simultaneous FOV effects during sprinting.

## Troubleshooting and removal

If a feature does not work, enable logging, restart the game and inspect the patch status. Ensure the ASI loader is installed and the plugin directory is writable. Avoid using other mods that patch the same native routines. To uninstall, close the game and remove the ASI, and optionally its INI and log. The game executable is not modified on disk.

## Build from source

Requirements:
- Visual Studio 2022 or Build Tools with **Desktop development with C++**, the x86 compiler and Windows SDK.
- An x86 Native Tools Command Prompt for Visual Studio.

Run `build.cmd` from the repository root. The script compiles the C++ source and Windows resources, links the ASI and creates the following distribution files in `dist/`:

- `BioShockInfiniteBetterMovement.asi`
- `BioShockInfiniteBetterMovement.ini`
- `readme.htm` (installation, configuration and usage instructions)

The MIT license is also copied to `dist/LICENSE`. Intermediate files are written to `build/`. The ASI uses the Windows x86 MSVC ABI, inline x86 assembly and Windows API imports; it does not require a separate Visual C++ runtime DLL. An ASI loader is needed to run the plugin in the game, not to compile it.

## Source layout

| File | Purpose |
| --- | --- |
| `BioShockInfiniteBetterMovement.cpp` | Signature scanner, trampoline installation, native hooks, input handling, configuration and logging |
| `BioShockInfiniteBetterMovement.rc` | Windows VERSIONINFO and embedded default INI resource |
| `BioShockInfiniteBetterMovement.ini` | Default configuration template, embedded at build time and copied to the distribution |
| `build.cmd` | x86 compilation, resource compilation and release packaging |
| `readme-release.htm` | Standalone HTML template copied to `dist/readme.htm` by the build |
| `LICENSE` | MIT license |

## Implementation

The plugin scans executable PE32 sections for native instruction signatures at initialization. Required signatures must resolve unambiguously before the shared hooks are installed. Optional camera and sprint animation patches are skipped if their own signatures are unavailable. Trampolines preserve whole instructions; original native movement and collision functions remain responsible for gameplay transitions.

Hold controls track the native player controller and pawn together with physical key state. Sprint resumption requires grounded forward input and excludes crouch requests. Crouch intent is maintained through movement updates; release cancellation survives airborne transitions. Context changes invalidate cached player state, and camera/input hooks check the current player association before accessing cached objects.

The jump limiter caps horizontal airborne velocity to measured takeoff speed for ordinary moving jumps, without changing vertical velocity or forcing acceleration. The mouse patch compensates for stock sprint-specific axis multipliers. The optional view patches suppress grounded camera animation offsets, preserve the pre-sprint FOV through sprint exit, or mask the local sprint animation parameter.

The configuration is read from `[Patches]` and `[Misc]`. Boolean values accept `true`/`false` or `1`/`0`; missing or invalid entries use defaults. The ASI creates an absent INI beside itself from resource 101, without replacing existing files. When `LogFile=true`, the log records initialization, signature results, each patch's status, gameplay context changes and warnings. Per-frame traces are not emitted.

## License

Released under the [MIT License](LICENSE). No game executables or ASI loader binaries are included.
