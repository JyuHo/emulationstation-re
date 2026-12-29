es-launcher
===========

es-launcher configures an emulator for one game and returns the command that starts it.
It replaces, inside EmulationStation-RE, what Batocera does with its Python
`batocera-launch` (formerly `configgen`): write the emulator's configuration (controllers,
video, per-game options), then run it.

This folder has the C++ interface that ES calls. The generators are in Rust, in
[`rust/es-launch`](../rust/es-launch), under the same license; `RustGenerator` calls them.

License
-------

es-launcher is licensed under the **GNU LGPL 3.0 or later** ([COPYING.LESSER](COPYING.LESSER),
which builds on [COPYING](COPYING)). The rest of EmulationStation-RE stays under the MIT license.

The generators are adapted from `batocera-launch`, which is LGPL 3.0 or later, so they stay
under that license. That is why es-launcher is its own component and is built as a shared
library (`libes-launcher.so`). Code may move from ES (MIT) into es-launcher, never the other
way round.

How ES uses it
--------------

es-launcher does not depend on es-core or es-app. Right before a launch, ES fills a
`LaunchContext` and hands it over:

```cpp
#include <es-launcher/Launcher.h>

es::launcher::LaunchContext ctx;
ctx.game.rom = "/home/me/roms/psx/game.chd";
ctx.game.system = "psx";
ctx.emulator = "duckstation";
ctx.settings = es::launcher::Settings(globalOptions, systemOptions, gameOptions);
ctx.controllers = ...;                 // from SDL3, in player order
ctx.paths.emulatorConfigs = ...;       // $XDG_CONFIG_HOME/emulationstation/emulators

es::launcher::Launch launch(std::move(ctx));
if (!launch.handled())
{
    // no generator for this emulator: run the es_systems.cfg command as before
}

try
{
    es::launcher::Command cmd = launch.prepare();
    // run cmd.argv with cmd.env in cmd.workingDirectory, wait for it to exit
    launch.finish();
}
catch (const es::launcher::LaunchError& e)
{
    // e.exitCode() is one of the codes FileData::getMessageFromExitCode() explains, e.what() the message
}
```

| Type | Role |
| --- | --- |
| `LaunchContext` | The game, the chosen emulator and core, the player's options, the controllers, the paths |
| `Settings` | Options looked up in the game, then system, then global layer; `auto` and empty mean "not set" |
| `Generator` | `configure()` writes the configuration of an emulator and returns a `Command`, `cleanup()` runs after it exits. `RustGenerator` does it for all of them |
| `Registry` | Generators by emulator name, as in `<emulator name="...">` of `es_systems.cfg` |
| `Command` | `argv`, extra environment variables and working directory of the emulator process |
| `LaunchError` | Thrown when the game cannot start; carries the exit code ES already translates (200 to 205, 250) |
| `Launch` | One launch from `prepare()` to `finish()` |

Generators
----------

| Emulator name (`es_systems.cfg`) | Generator | Notes |
| --- | --- | --- |
| `libretro`, `retroarch` | RetroArch | Core profiles for gambatte, vba-m (`vbam`), mgba, melondsds, melonds, desmume, mesen, fceumm, nestopia, snes9x, bsnes (and bsnes_hd), mupen64plus-next, parallel_n64, vb (`mednafen_vb`), pokemini, swanstation, mednafen_psx (`mednafen_psx_hw`), pcsx_rearmed, genesisplusgx (`genesis_plus_gx`, and the expanded build), picodrive, beetle-saturn (`mednafen_saturn`), yabasanshiro, kronos, ppsspp, pce and pce_fast (`mednafen_pce`, `mednafen_pce_fast`), mednafen_supergrafx, mednafen_wswan, fbneo, mame078plus (`mame2003_plus`), neocd, stella, handy, virtualjaguar, opera, atari800 (Atari 800 and 5200), dosbox_pure, scummvm, bluemsx, puae, vice_x64 (and vice_x64sc, vice_xscpu64), vice_x128, vice_xvic, vice_xplus4, vice_xpet, hatarib (Atari ST) and flycast (Dreamcast, Naomi, Atomiswave); any other core runs with the generic settings |
| `duckstation` | DuckStation | PlayStation |
| `pcsx2` | PCSX2 | PlayStation 2, x86_64 only |
| `ppsspp` | PPSSPP | PSP |
| `dolphin` | Dolphin | GameCube and Wii |
| `azahar` | Azahar | Nintendo 3DS |
| `cemu` | Cemu | Wii U, x86_64 only |
| `xemu` | xemu | Xbox, x86_64 only; language, filtering, exclusive fullscreen, xemu menu bar and BIOS selection |
| `xbased` | xbased | Xbox; needs no BIOS file and no hard disk image. The options of ES are arguments, that win over the settings of its own menus |
| `xenia-edge` | Xenia Edge | Xbox 360, x86_64 only |
| `rpcs3` | RPCS3 | PlayStation 3, x86_64 only |
| `eden` | Eden | Nintendo Switch, x86_64 only |
| `fritchii` | Fritchii | Nintendo Switch 2, x86_64 only |
| `melonds` | melonDS | Nintendo DS |
| `mupen64plus` | Mupen64Plus | Nintendo 64; the core is the video plugin (`gliden64`, `glide64mk2`, `rice`) |
| `ymir` | Ymir | Sega Saturn |
| `supermodel` | Supermodel | Sega Model 3 |
| `dosbox_staging` | DOSBox Staging | DOS: the game folder (`.pc`, `.dos`) with its `dosbox.conf`/`dosbox.cfg` and `dosbox.bat`, or a C:\> prompt |
| `scummvm` | ScummVM | a `<game>.scummvm` file holding the game id (or empty: the file name), else detection |
| `stella` | Stella | Atari 2600; started with the game, full screen, Stella keeps its own settings |
| `hatari` | Hatari | Atari ST, STE, TT and Falcon: a floppy, a `.hd` hard disk image or a `.gemdos` folder |
| `vita3k` | Vita3K | PlayStation Vita: a file named with the title id in brackets (`Game [PCSG00004].zip`), installed by Vita3K the first time |
| `shadps4` | shadPS4 | PlayStation 4, x86_64 only: the game folder (or a file in it) with its `eboot.bin`, or a `.zar` |
| `redream` | Redream | Dreamcast, x86_64 only |
| `flycast` | Flycast | Dreamcast, NAOMI and Atomiswave: started with the options of ES, that it does not keep. The archive of a NAOMI game on a disc needs its `.chd` in a folder of the same name |
| `vice` | VICE | Commodore 64, 128, VIC-20, Plus/4, PET: the core is VICE's program (`x64sc`, `x128`, `xvic`, `xplus4`, `xpet`...), else the system's |
| `openmsx` | openMSX | MSX, ColecoVision, Spectravideo: the machine follows the system, the media the extension (`.rom`, `.dsk`, `.cas`, `.ogv`, in a `.zip` too, or a `.openmsx` list of two) |

Any other emulator keeps the `es_systems.cfg` command. Setting `eslauncher=0` in the ES
configuration (`global.eslauncher`, `<system>.eslauncher` or for one game) also keeps it.

### RetroArch

* Configuration: `$XDG_CONFIG_HOME/emulationstation/emulators/retroarch/retroarch.cfg` and
  `retroarch-core-options.cfg`. They are separate from `~/.config/retroarch`. ES rewrites the
  keys it manages at each launch and leaves the others as the player set them in the RetroArch menu.
* `<system>.cfg` and `<system>/<rom file name>.cfg` in the same folder are appended when they exist.
* Options `retroarch.<key>` and `retroarchcore.<key>` of the ES configuration are copied as they are.
* Cores are looked up in `$ES_LIBRETRO_CORES_DIR`, `~/.config/retroarch/cores`, then
  `/usr/lib/libretro` (Arch) and `/usr/lib/<arch>-linux-gnu/libretro` (Debian, Armbian).
* Saves and save states go to `<saves>/<system>/`, the BIOS folder is RetroArch's system folder.
* Hotkeys: hold the hotkey button of player 1, then Start quits, B opens the menu, Y/X save and load
  a state, Up/Down change the slot, Left rewinds, Right fast-forwards, A resets.
* Game options of ES's menus: `ratio`, `smooth`, `integerscale`, `rewind`, `runahead`, `autosave`,
  `incrementalsavestates`, `videofilters` (a `<name>.filt` of `ctx.paths.videoFilters`, `none` for
  none), `shaderset` (a preset of `ctx.paths.shaders` such as `crt/crt-royale`, passed with
  `--set-shader`: the `.slangp` for glcore/vulkan, the `.glslp` for gl), `bezel` (see below), the AI translation (`ai_service_enabled`, `ai_target_lang`, `ai_service_url`,
  `ai_service_pause`; the hotkey + R1 translates the screen) and `disableautocontrollers=1`, which
  leaves the pads to RetroArch's own bindings and autoconfig profiles.
* Decorations (`bezel`): a set is a folder of `ctx.paths.decorations` holding RetroArch overlays,
  for instance the `retroarch/overlay` folder of [The Bezel Project](https://github.com/thebezelproject).
  The game's overlay is `<system>/<rom>.cfg` or `GameBezels/<system>/<rom>.cfg`, else the system's
  `<system>.cfg` or `systems/<system>.cfg`; a `.png` alone works too. Names match whatever their case
  (`SNES` for `snes`, `Genesis` for `megadrive`). Unless a ratio is set, the game is shown in 4:3,
  the frame the bezels are drawn for.

### Standalone emulators

Each one has its own folder in `$XDG_CONFIG_HOME/emulationstation/emulators/<name>/`, never the
player's own (`~/.config/dolphin-emu`...). ES rewrites the keys it manages at each launch and
leaves the others as the player set them in the emulator's menus.

| Emulator | Settings | Saves |
| --- | --- | --- |
| DuckStation | `duckstation/duckstation/settings.ini` (`XDG_CONFIG_HOME` is `duckstation/`) | memory cards in `<saves>/psx`, states in `<saves>/psx/duckstation` |
| PCSX2 | `pcsx2/PCSX2/inis/PCSX2.ini` (`XDG_CONFIG_HOME` is `pcsx2/`) | `<saves>/ps2/pcsx2` |
| PPSSPP | `ppsspp/ppsspp/PSP/SYSTEM/` (`XDG_CONFIG_HOME` is `ppsspp/`) | `PSP/SAVEDATA` and `PSP/PPSSPP_STATE` link to `<saves>/psp` |
| Dolphin | `dolphin/Config/` (started with `-u dolphin/`) | `GC/` and `Wii/` link to `<saves>/gamecube/GC` and `<saves>/wii/Wii`, `StateSaves/` to `<saves>/dolphin/StateSaves` |
| Azahar | `azahar/azahar-emu/qt-config.ini` (`XDG_CONFIG_HOME` is `azahar/`) | `XDG_DATA_HOME` is `<saves>/3ds` |
| Cemu | `cemu/Cemu/settings.xml`, `controllerProfiles/` | `XDG_DATA_HOME` is `<saves>/wiiu`, the Wii U storage `<saves>/wiiu/mlc01` |
| xemu | `xemu/xemu.toml` (started with `-config_path`) | hard disk and EEPROM in `<saves>/xbox`; the EEPROM language is patched from the LANGUAGE option |
| xbased | `xbased/xbased/xbased.ini` (`XDG_DATA_HOME` is `xbased/`): ES only writes the pads and the folder of the hard disk in it | the hard disk is the folder `<saves>/xbox/xbased`; save states in `xbased/xbased/states` |
| Xenia Edge | `xenia-edge/Xenia/xenia-edge.config.toml` (`XDG_DATA_HOME` is `xenia-edge/`) | `<saves>/xbox360` |
| RPCS3 | `rpcs3/rpcs3/config.yml`, `vfs.yml`, `input_configs/global/Default.yml` (`XDG_CONFIG_HOME` is `rpcs3/`) | the PS3 hard disk `dev_hdd0` is `<saves>/ps3/dev_hdd0` |
| Eden | `eden/eden/qt-config.ini` (`XDG_CONFIG_HOME` is `eden/`) | `XDG_DATA_HOME` is `<saves>/switch`: NAND and SD card in `<saves>/switch/eden` |
| Fritchii | `fritchii/fritchii/qt-config.ini` (`XDG_CONFIG_HOME` is `fritchii/`) | `XDG_DATA_HOME` is `<saves>/switch2`: NAND and SD card in `<saves>/switch2/fritchii` |
| melonDS | `melonds/melonDS/melonDS.toml` (`XDG_CONFIG_HOME` is `melonds/`) | `<saves>/nds`, cheats in `<saves>/nds/cheats` |
| Mupen64Plus | `mupen64plus/mupen64plus.cfg` (started with `--configdir`) | `<saves>/n64` |
| Ymir | `ymir/Ymir.toml` (started with `-p`) | backup memory and states in `<saves>/saturn/ymir` |
| ScummVM | `scummvm/scummvm.ini` (`--config`) | `<saves>/scummvm`; extra files in `<bios>/scummvm/extra` |
| DOSBox Staging | `dosbox/dosbox-staging.conf`, read by the games' batch files (`RESCONF`) | in the game folder |
| Supermodel | `supermodel/Config/Supermodel.ini` and `Games.xml` (run in `supermodel/`) | `<saves>/model3/NVRAM` and `Saves`, linked from `supermodel/` |
| Hatari | `hatari/hatari.cfg` (`--configfile`) | in the disk images |
| Vita3K | `vita3k/config.yml` (`-c`) | the Vita storage (`ux0`: installed games and saves) is `<saves>/psvita` |
| shadPS4 | `shadps4/shadPS4/config.json` (`XDG_DATA_HOME` is `shadps4/`) | `<saves>/ps4`; DLC in the `DLC` folder next to the games |
| VICE | `vice/vicerc` (`-config`) and `vice/joymap.vjm` | in the disk images |
| openMSX | `OPENMSX_HOME` is `openmsx/`; ES's startup script `openmsx/es-launch.tcl` (`-script`) | `openmsx/` |
| Flycast | `flycast/flycast/emu.cfg` (`XDG_CONFIG_HOME` is `flycast/`) | `XDG_DATA_HOME` is `<saves>/dreamcast`: memory cards and states in `<saves>/dreamcast/flycast` |
| Redream | `redream/redream.cfg`, next to the copy of the program it runs (`redream.key` goes there too) | `redream/` |

* BIOS: DuckStation looks at the root of the BIOS folder, then `psx/` (scph1001.bin, scph5501.bin...);
  PCSX2 in `ps2/`, then the root; xemu needs `mcpx_1.0.bin` and a flash ROM at the root
  (`Complex_4627.bin` by default, or `Complex_4627v1.03.bin`/`Cerbios.bin` when selected), and
  copies `xbox_hdd.qcow2` from there to `<saves>/xbox` the first time. Cemu's `keys.txt` is
  linked from `cemu/keys.txt` or the root. RPCS3 installs the PS3 firmware from `PS3UPDAT.PUP`
  (root or `ps3/`) before the first game. Eden's `keys/` folder links to `switch/`, which must
  hold `prod.keys`; its firmware is installed from Eden's menu. Fritchii's `keys/` folder also
  links to `switch/`; its firmware is installed from Fritchii's menu. melonDS uses `bios7.bin`,
  `bios9.bin` and `firmware.bin` from the root when all three are there, else its own free BIOS.
  PUAE reads the Kickstart ROMs from `amiga/`, VICE the JiffyDOS ROMs from `vice/` (JiffyDOS is on
  when they are all there). Mupen64Plus reads the 64DD IPL `64DD_IPL.bin` from the root, Ymir the Saturn IPL ROMs. Hatari
  reads the TOS from the root (`tos104us.img`, `tos162fr.img`, EmuTOS `etos256us.img`...), the best
  one for the machine and language chosen. openMSX looks for the system ROMs in `Machines/` and
  `openmsx/`. Supermodel needs the `Games.xml` of its install
  (copied from `/usr/share/supermodel` or the `Config` folder next to the program). A missing BIOS stops the launch
  with a message.
* Options keep the names of batocera-launch (`duckstation_gfxbackend`, `pcsx2_ratio`,
  `internal_resolution`...), so the same `es_features.cfg` entries work. For PPSSPP,
  `ppsspp.<section>.<key>` sets any key of `ppsspp.ini`, and `mupen64plus.<section>.<key>` any
  key of `mupen64plus.cfg`, and `vice.<section>.<resource>` any resource of VICE's `vicerc`.
  Eden has no batocera-launch generator: its options are `eden_backend`, `eden_resolution`,
  `eden_vsync`, `eden_ratio`, `eden_antialiasing`, `eden_scaling`, `eden_accuracy` (Eden's own
  values) and `eden_docked`. Fritchii uses the same options under `fritchii_*`. Those of xbased are
  `xbased_*`, with its own values.
* Pads: the emulators read them through SDL. ES passes its own mapping of each pad in
  `SDL_GAMECONTROLLERCONFIG`, so the generators bind SDL's gamepad names and any pad works the way
  it was mapped in ES. A Flatpak gets this environment through `--env=` options.
  ES and the emulators read the pads through Linux evdev (`SDL_JOYSTICK_HIDAPI=0`), like
  RetroArch's udev driver. Through evdev, SDL2 (Azahar, Xenia, melonDS, Mupen64Plus, Supermodel, Stella) and SDL3 (the other emulators)
  give a pad the same GUID and the same button numbers as ES. SDL's HIDAPI drivers would give
  PlayStation, Switch or Xbox pads other GUIDs and numbers, which also differ between SDL2 and
  SDL3. If `SDL_JOYSTICK_HIDAPI` is set in the environment of ES, that value is used instead.
  RetroArch's udev driver does not number buttons, axes and hats the same way as SDL for every
  pad (a button below `BTN_JOYSTICK`, an axis above `ABS_MISC`...): the RetroArch generator
  reads the pad's evdev device and converts ES's numbers (`EvdevLayout`).
* A pad the player has not mapped gets Batocera's mapping when there is one
  (`controllers/es_input_batocera.cfg`, matched by GUID without the name CRC and by evdev name,
  converted from udev to SDL numbers).
* Hotkeys: the same as RetroArch, bound in the emulator to player 1's hotkey held with the other
  button (Start quits, B opens the menu or pauses, Y/X save and load a state...), where the
  emulator has the action; Eden gets them as its controller shortcuts. Without a pad, the keyboard
  keys of batocera-launch. Azahar, Cemu, xemu, xbased, Xenia, RPCS3, melonDS, Mupen64Plus, Ymir, Supermodel, Stella, DOSBox Staging, ScummVM, Hatari, Vita3K, shadPS4, Redream, Flycast, VICE and openMSX cannot bind actions to a pad, so
  their command sets `closeOnHotkey`: while the game runs, ES watches the pads itself and closes
  the emulator when a player holds the hotkey and presses Start (SIGTERM to its process group,
  SIGKILL after 5 seconds). `exithotkey=0` turns this off. Their other hotkeys stay in the
  emulator's own menus.
* Azahar binds player 1's pad input by input (button numbers and SDL GUID), as batocera-launch does;
  Eden does the same for players 1 to 8, melonDS for player 1 (buttons and d-pad hat) and
  Mupen64Plus for players 1 to 4, with batocera-launch's layouts: the generic one, or the N64 one
  for Nintendo 64 pads and when `mupen64-controller<N>` is not `retropad`.
  Ymir binds players 1 and 2 as SDL gamepads, with its stock layout for each peripheral
  (`ymir_peripheral_p1`: `ControlPad`, `AnalogPad`, `ArcadeRacer`, `MissionStick`).
  Supermodel binds players 1 and 2 as SDL gamepads next to its keyboard keys, as batocera-launch
  does (sticks steer and aim, triggers are the pedals and the trigger). Light guns and wheels are left out.
* PCSX2: `fullboot=1` shows the BIOS intro (fast boot off).
* Wii: emulated Wii Remotes by default; `emulatedwiimotes=0` for real ones. `controller_mode` adds
  an extension: `cc` or `pro` (Classic Controller), `in` (Nunchuk), `side` (held sideways).

Writing a generator
-------------------

In `rust/es-launch/src/fuse.rs`:

```rust
use crate::files::{parent, write};
use crate::launch::{bytes, Command, Error, Launch};
use crate::program;

pub fn start(launch: &Launch) -> Result<Command, Error> {
    let folder = launch.paths.configs.join("fuse");
    let shared = [&*folder, parent(launch.rom)];
    let mut command = program::command(launch, "fuse", &["fuse"], &shared)
        .ok_or_else(|| Error::missing("Fuse", "with your package manager (fuse)"))?;
    // ... make the text from launch.settings and launch.pads ...
    write(&folder.join("fuserc"), text)
        .map_err(|error| Error::cannot_write("Fuse", &error))?;
    command.add(["--full-screen"]);
    command.add([bytes(launch.rom)]);
    Ok(command)
}
```

Then add `mod fuse;` and `emulator("fuse", fuse::start)` to `rust/es-launch/src/lib.rs`.

Rules for generators:

* Never hard-code a path: everything comes from `launch.paths`.
* Find the emulator with `program::command`: it returns what ES's emulator catalog installed (an
  AppImage, or `flatpak run` with access to the `shared` paths), else the binary found in `PATH`.
* Write only in `launch.paths.configs.join("<emulator>")`, never in the player's own emulator
  configuration, and with `files::write`: a full disk must not empty a file.
* Give an `Error` with a message the player can act on (which BIOS is missing, which package to install).
* Spell the names of the options in full: `features/check_es_features.py` looks for them in the sources.

Building and testing
--------------------

The shared library has its own version, printed by CMake as `es-launcher version`. Its patch number is
the number of commits that touched `es-launcher/` or `rust/es-launch/`, so it changes when the
launcher does; `-DES_LAUNCHER_VERSION=<version>` chooses another one. `SOVERSION` is the interface
version and only changes with the interface.

es-launcher is built with the rest of ES. To build it alone and run its tests:

```bash
cmake -S es-launcher -B build-launcher
cmake --build build-launcher
ctest --test-dir build-launcher
```
