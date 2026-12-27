# EDF6 Mod Platform

**1.2.5 · Windows x64**

## New in 1.2.5

- A MissionBundle can bring its own music, sound effects and spoken lines with captions. Older versions leave them silent.
- The name and description of a mission pack can be written for each language of the game.
- A damaged file in `Mods/Patches` is skipped, and the other patches are still applied.

## Startup crash fixed in 1.2.4

EDF6 could close a few seconds after launch, even with no mods installed. The loader now keeps a large path buffer off the thread stack. You can update by replacing the three DLLs listed below. No INI file is required.

**A special thank you to LuBzEur0b3at$ from the EDF Discord.** You reported the crash, tested successive builds and sent the Windows error reports that helped us pinpoint the stack overflow. You then confirmed that the fixed build reached the title screen on the same PC. Thank you for sticking with us through every round of testing.

EDF6 Mod Platform (EDF6ML) loads and composes mods for **EARTH DEFENSE FORCE 6**. It supports loose files, compatible DLL/ASI plugins, Patcher text patches, legacy MML, folder packages and `.edf6mod` archives. MissionBundles support custom campaigns, stable local slots, scoped resources and SHA-256-pinned native plugins. Each mission can carry its own title and description per language and its own DDS thumbnail in the mission select list (DXT1, 440×220 like the game’s own images), and each pack its own game mode description and, per difficulty, its own weapon drop levels, online weapon and armor limits, and enemy HP and attack. Long game mode lists scroll with the keyboard, the mouse wheel and the scroll bar. The platform also supports semantic merges for shared game tables, weapon text with locale fallback, and legacy HAKKEN EWC/EMPC inputs.

[BlueAmulet/EDFModLoader](https://github.com/BlueAmulet/EDFModLoader) is the main compatibility reference for the legacy plugin ABI, loose-file support and Patcher grammar. EDF6ML is an independent community project.

> [!NOTE]
> **Session V3 (experimental, off by default)** checks that players have matching MissionBundle content and maps the host's selected pack to each player's local slot.
>
> To try it, set `SessionV3Experimental=1` under `[Runtime]` in `EDF6ML.ini` in the game folder, then restart EDF6. Use the same build and matching bundle content on each PC. Two-PC verification is still pending. [Configuration guide](https://github.com/BarteY-repos/EDF6-Mod-Platform/wiki/Configuration-and-Recovery)

## Build and install

Use Windows x64 and PowerShell 5.1 or later. The build was verified with Zig 0.14.1. Run `BUILD_MOD_PLATFORM.cmd` or `.\BUILD.ps1 -Target ModPlatform`. Set `EDF6_ZIG` to the full executable path if Zig is unavailable on PATH or in the local tooling directory. The build places the three Windows DLLs in `OUTPUT_MOD_PLATFORM/`.

1. Close EDF6.
2. Back up your saves, `Mods` and existing loader DLLs. Preserve EDF6ML’s mission and weapon registries when upgrading. Remove standalone MPPP and HAKKEN runtime DLLs from the active mod setup before migrating.
3. Copy the three files from `OUTPUT_MOD_PLATFORM/` into the game directory, preserving these paths.

| File | Location relative to the game directory |
| --- | --- |
| WinMM proxy | `winmm.dll` |
| Patcher plugin | `Mods/Plugins/Patcher.dll` |
| Platform core | `Mods/.edf6ml/EDF6MLCore.dll` |

Start EDF6 normally. `EDF6ModLoader.log` in the game folder starts with the platform version and the SHA-256 of the three DLLs that are loaded. Mod discovery and plugin initialization happen at startup. Restart EDF6 after changing the mod set.

## Changed bundle plugins

A MissionBundle names the SHA-256 of each of its plugin DLLs in `bundle.json`. If a DLL is a different version, the loader asks at startup whether to use it. **Yes** updates the checksum in `bundle.json` and starts the game. **No** closes the game and changes nothing. Choose Yes only if you updated the plugin yourself or trust where it came from. For online play, every player needs the same plugin version.

## Faster preparation

Since 1.2.2 the loader reuses work from the previous start instead of preparing every mod from scratch.

- The first start after the update reads every mod file in full, so it takes longer than the next ones. Later starts reuse the stored checksum of a file of 64 KiB or more while its NTFS change record stays the same. Smaller files, and files on drives without a usable NTFS change journal, are always read in full.
- Generated mission lists and thumbnail archives are reused while their sources stay the same.
- The mod files are still checked again before a prepared set is published.

`Mods/.edf6ml/state/SOURCE_HASH_LAST_CHECK.txt` shows how many checksums of large files were reused and how many were calculated. To make the loader read every file in full, create an empty file named `FORCE_FULL_HASH`, without an extension, in `Mods/.edf6ml/state`. Delete that file to use the stored checksums again. Do not delete the `state` folder: it also holds your slot and weapon registries.

To go back, close EDF6 and restore the three DLLs of the previous version.

## License and credits

Project-owned code and documentation are under the [MIT License](LICENSE). Upstream copyright and permission notices are in [NOTICE](NOTICE).

Thanks to **BlueAmulet** for EDFModLoader and Patcher, **AUK233** for EDF6ModPlugin/MPPP and EDF Tools, and **FevGrave (HAKKEN)** for EWC/EMPC and permission to adapt FevGrave’s EWC/EMPC code. MPPP-derived compatibility code retains its upstream MIT notice. Thanks also to **Kittopia Creator (KCreator)**, **Ktaro**, **zeddidragon / Tony Sæle (SGOTT)**, **Souzooka**, **mp-s**, **toliner** and the **EDF modding Discord community** for research, tooling, patches and compatibility reports.

EARTH DEFENSE FORCE belongs to its respective owners. EDF6ML has no affiliation with SANDLOT or D3PUBLISHER.
