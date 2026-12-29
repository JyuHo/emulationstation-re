# Configuring

**~/.config/emulationstation/es_systems.cfg:**
The package installs a default system list in `/usr/share/emulationstation/es_systems.cfg`, so EmulationStation has a working configuration out of the box. Copy it to `~/.config/emulationstation/es_systems.cfg` to customize it; the user copy takes precedence. See the "Writing an es_systems.cfg" section for more information.

On first start, EmulationStation creates its user folders (`~/.config/emulationstation`, `~/.local/share/emulationstation/...`, `~/.cache/emulationstation`, `~/.local/state/emulationstation`) and the default ROM folder `~/ROMs`. At every start it also creates the standard system folders named like Batocera and RetroBat (`nes`, `snes`, `megacd`, `steam`, `windows`, ...) that are missing in the games folder; the list is in `config/rom_folders.txt` (installed in `/usr/share/emulationstation/rom_folders.txt`). Existing files and folders are never overwritten or removed, and a folder that cannot be created is reported without stopping EmulationStation. Put each system's games in `~/ROMs/<system>`: a system is shown only when its folder contains at least one game with a matching extension.

**Keep in mind you'll have to set up your emulators separately from EmulationStation!**

**~/.config/emulationstation/es_input.cfg:**
When you first start EmulationStation, you will be prompted to configure an input device. The process is thus:

1. Hold a button on the device you want to configure.  This includes the keyboard.

2. Press the buttons as they appear in the list.  Some inputs can be skipped by holding any button down for a few seconds.

3. You can review your mappings by pressing up and down, making any changes by pressing South (B on SNES).

4. Choose "SAVE" to save this device and close the input configuration screen.

The new configuration will be added to the `~/.config/emulationstation/es_input.cfg` file.

**Both new and old devices can be (re)configured at any time by pressing the Start button and choosing "MAP CONTROLLER".** From here, you may unplug the device you used to open the menu and plug in a new one, if necessary. New devices will be appended to the existing input configuration file, so your old devices will remain configured.

**If your controller stops working, you can delete the `~/.config/emulationstation/es_input.cfg` file to make the input configuration screen re-appear on next run.**

You can use `--help` or `-h` to view a list of command-line options. Briefly outlined here:
```
--resolution [width] [height]   try and force a particular resolution
--monitor [index]               open the window on this monitor
--gamelist-only                 skip automatic game search, only read from gamelist.xml
--ignore-gamelist               ignore the gamelist (useful for troubleshooting)
--draw-framerate                display the framerate
--no-exit                       don't show the exit option in the menu
--no-splash                     don't show the splash screen
--debug                         more logging
--windowed                      not fullscreen, should be used with --resolution
--fullscreen-borderless         fullscreen, non exclusive
--vsync [1/on or 0/off]         turn vsync on or off (default is on)
--max-vram [size]               Max VRAM to use in Mb before swapping. 0 for unlimited
--anti-aliasing [0, 2 or 4]     set MSAA anti-aliasing to disabled, 2x or 4x
--force-kid                     Force the UI mode to be Kid
--force-kiosk                   Force the UI mode to be Kiosk
--force-disable-filters         Force the UI to ignore applied filters in gamelist
--home [path]                   build the user folders from this folder
--help, -h                      summon a sentient, angry tuba
```

As long as ES hasn't frozen, you can always press F4 to close the application.

## Where files live

EmulationStation follows the [XDG Base Directory specification](https://specifications.freedesktop.org/basedir-spec/latest/).
Each `XDG_*` variable falls back to the default shown in brackets.

| What | Folder |
| --- | --- |
| Settings, input, `es_systems.cfg`, `es_features.cfg`, scripts, theme settings, `padtokey` | `$XDG_CONFIG_HOME/emulationstation` (`~/.config`) |
| Themes, music, gamelists, collections, resources overrides | `$XDG_DATA_HOME/emulationstation` (`~/.local/share`) |
| ROMs of the shipped system list | `~/ROMs/<system>` (the `~/ROMs` folder and the standard system folders of `config/rom_folders.txt` are created automatically) |
| RetroArch shader presets (`shaders/`), video filters (`videofilters/`), decoration sets (`decorations/<set>/`, such as The Bezel Project's overlays) | `$XDG_DATA_HOME/emulationstation` |
| Downloads, video thumbnails, temporary files | `$XDG_CACHE_HOME/emulationstation` (`~/.cache`) |
| Logs (`es_log.txt`), last used input | `$XDG_STATE_HOME/emulationstation` (`~/.local/state`) |
| Flag files (`restart.please`...), `game.xml`, `es_input_players.cfg`, runtime scripts | `$XDG_RUNTIME_DIR/emulationstation` (`/tmp/emulationstation-<uid>`) |
| System-wide `es_systems.cfg` and `es_features.cfg` | `$XDG_CONFIG_DIRS/emulationstation` (`/etc/xdg`) and `$XDG_DATA_DIRS/emulationstation` (`/usr/local/share:/usr/share`), then the install prefix |
| System-wide resources, themes and music | `$XDG_DATA_DIRS/emulationstation` (`/usr/local/share:/usr/share`), then the install prefix |

`--home <folder>` builds the user folders from that folder instead (for example
`<folder>/.config/emulationstation`) and ignores the `XDG_*_HOME` variables.

The old `~/.emulationstation` folder is no longer read. To keep an existing setup,
move the settings and `es_*.cfg` files to `~/.config/emulationstation`, and the
`themes`, `music`, `gamelists` and `collections` folders to `~/.local/share/emulationstation`.

### On Windows

When the folder of `emulationstation.exe` is writable (the installer's layout in `C:\ES-RE`),
EmulationStation is portable and keeps everything there, in five folders:

| Folder | Contents |
| --- | --- |
| `config\` | Settings and input (`es_settings.cfg`, `es_input.cfg`), cache in `config\cache`, log in `config\es_log.txt`, runtime files in `config\run`, `emulators` and `padtokey` |
| `library\` | Games in `roms\<system>`, BIOS files in `bios\`, saves in `saves\`, screenshots in `screenshots\`, gamelists in `gamelists\`, collections in `collections\` |
| `emulators\` | Standalone emulators in `standalone\` (with `installed.json`), libretro cores in `cores\` |
| `media\` | Themes in `themes\`, decoration sets in `decorations\`, shaders in `shaders\`, video filters in `videofilters\`, music in `music\`, sounds in `sounds\` |
| `runtime\` | The program's own files: `data\` (`es_systems.cfg`, resources, locale, default theme), the DLLs and `runtime.manifest`, `libs\` (VLC plugins in `libs\vlc`, `bsdtar.exe`) |

Only `emulationstation.exe` and the uninstaller files are at the root of the folder.

At startup (and when a new games folder is chosen), EmulationStation creates the missing standard system
folders named like Batocera and RetroBat in `library\roms`, or in the chosen folder. The list is
`runtime\data\rom_folders.txt` (built from `config/rom_folders.txt`). Existing files and folders are left
untouched; a folder that cannot be created is reported without stopping EmulationStation.

On the first start after an update to this layout, EmulationStation moves the folders of the former flat
layout (`ROMs\`, `bios\`, `saves\`, `screenshots\`, `gamelists\`, `collections\`, `emulators\`,
`cores\`, `themes\`, `decorations\`, `shaders\`, `videofilters\`, `music\`, `sounds\`) into these
folders. A file that already exists at the destination is never overwritten: it stays as it is, the
other file stays in its former folder, and `es_log.txt` says what was moved and what was kept. Empty
former folders are removed. A folder chosen in the settings that pointed to a former default (`ROMs\`,
`bios\`, `saves\`, `screenshots\`) follows the usual folder again.

When that folder is not writable (for example `C:\Program Files`), ES falls back to the folders of the
user: settings in `%APPDATA%\emulationstation`, data in `%LOCALAPPDATA%\emulationstation\data`, cache in
`%LOCALAPPDATA%\emulationstation\cache`, and logs and runtime files in
`%LOCALAPPDATA%\emulationstation\state` (runtime files in `state\run`); the default games folder is then
`%USERPROFILE%\ROMs`. `--home <folder>` keeps the same layout under that folder instead:
`<folder>\emulationstation\{config,data,cache,state}` and `<folder>\ROMs`.

### Choosing the folders

**System settings > Folders** changes the folder of the games, the BIOS files, the saves and the
screenshots, for example to another disk. The **Reset** button of the folder list goes back to the usual one.

* EmulationStation does not move your files, and uses the new folder once it is started again. The
  standard system folders of `config/rom_folders.txt` are created in a new games folder.
* Only `es_settings.cfg` changes (`RomsFolder`, `BiosFolder`, `SavesFolder`, `ScreenshotsFolder`). In
  `es_systems*.cfg`, `~/ROMs` is the chosen folder of the games (on Windows portable, `library\roms` when no
  folder is chosen); the whole paths that you wrote stay as they are.
  The `gamelist.xml` files stay with the games, and the collections follow the folder.
* If a chosen folder is absent, or if the one of the games is empty, EmulationStation says so when it starts: its
  disk may be disconnected. It never makes an empty folder in its place, and keeps the games of the collections.

## Emulator catalog

The **Emulator catalog** menu installs standalone emulators (AppImages, archives or Flathub apps)
and libretro cores from the catalog published by [es-re-catalog](https://github.com/JyuHo/es-re-catalog):
it downloads its `catalog.json` and checks every file against the sha256 listed there. Set
`global.catalog.url` to use another catalog. The format is documented in the es-re-catalog README.

An update keeps the settings and the saves that an emulator has in its own folder. When you remove such
an emulator, EmulationStation asks whether to keep them.

On Windows, every emulator is portable: no installer, no administrator rights, nothing in the registry.
Each one has its folder in `emulators`, with its settings. Some need Microsoft Visual C++ or DirectX: the
installer of EmulationStation offers them at installation, and EmulationStation offers Visual C++ again when
an emulator needs it and it is missing; Windows asks for your permission. On Windows, several system settings
belong to Windows itself (Wi-Fi, Bluetooth, time zone, keyboard layout and audio output): EmulationStation
only shows what Windows exposes, so these pages are reduced or absent.

When a standalone emulator is installed, ES adds it to the system entries it supports and writes
an `es_systems_<system>.cfg` file when a system needs one (the existing path, extensions and
RetroArch cores stay available). It also writes a shortcut in the `emulators` folder of the games
(a `.sh` script on Linux, a `.cmd` script on Windows): choosing it in the **Emulators** system opens
the emulator without a game, with the settings and saves of ES, to configure it. Removing the
emulator removes it from the system files and deletes its shortcut; a file created only for
the emulator is deleted. The files are read at the next start: restart EmulationStation
to see the systems.

## Ports

The package installs an `es_systems_ports.cfg` extra: shell scripts ending in `.sh` in
`~/ROMs/ports`, started with `bash`. Being an extra, it is merged even when the user has an
`es_systems_custom.cfg` base. The package also ships a default OpenRA port; on first start ES
copies the scripts of `/usr/share/emulationstation/ports` to `~/ROMs/ports` when that folder does
not exist yet.

The Arch package depends on `openra`. On Debian, install the Flathub app
(`flatpak install flathub net.openra.OpenRA`) or build OpenRA; the port script uses either the
native `openra-ra`/`openra-cnc`/`openra-d2k` binaries or the Flatpak. It launches Red Alert by
default; copy `OpenRA.sh` and change the binary to launch Tiberian Dawn or Dune 2000.

## Writing an es_systems.cfg

Complete configuration instructions at [emulationstation.org](http://emulationstation.org/gettingstarted.html#config).

The `es_systems.cfg` file contains the system configuration data for EmulationStation, written in XML.  This tells EmulationStation what systems you have, what platform they correspond to (for scraping), and where the games are located.

A default file is installed in `/usr/share/emulationstation/es_systems.cfg`; copy it to `~/.config/emulationstation/es_systems.cfg` before editing it. It uses RetroArch through the integrated launcher and expects the games in `~/ROMs/<system>`.

ES uses the first `es_systems.cfg` it finds in these folders:
* `~/.config/emulationstation/` (`es_systems_custom.cfg` is read first if it exists)
* the folder of the executable
* `$XDG_CONFIG_DIRS/emulationstation/` (`/etc/xdg/emulationstation/`)
* `$XDG_DATA_DIRS/emulationstation/` (`/usr/local/share/emulationstation/`, `/usr/share/emulationstation/`)

Extra `es_systems_*.cfg` files found in the same folders are merged in.

Because `es_systems_custom.cfg` is read first, creating it hides the installed default. Copy the default into it, or keep the default as an `es_systems_*.cfg` extra file, if you want both.

The order EmulationStation displays systems reflects the order you define them in.

**NOTE:** A system *must* have at least one game present in its "path" directory, or ES will ignore it! If no valid systems are found, ES will report an error and quit!

See [SYSTEMS.md](../SYSTEMS.md) for some live examples in EmulationStation.

The following "tags" are replaced by ES in launch commands:

`%ROM%`		- Replaced with absolute path to the selected ROM, with most Bash special characters escaped with a backslash.

`%BASENAME%`	- Replaced with the "base" name of the path to the selected ROM. For example, a path of "/foo/bar.rom", this tag would be "bar". This tag is useful for setting up AdvanceMAME.

`%ROM_RAW%`	- Replaced with the unescaped, absolute path to the selected ROM.  If your emulator is picky about paths, you might want to use this instead of %ROM%, but enclosed in quotes.

`%HOME%`	- Replaced with `${ES_HOME}`, which the shell expands to the home folder.

`%SYSTEM%`	- Replaced with the current selected system name.

`%EMULATOR%`	- Replaced with the current selected emulator.

`%CORE%`	- Replaced with the current selected core.

## gamelist.xml

The `gamelist.xml` file for a system defines metadata for games, such as a name, image (like a screenshot or box art), description, release date, and rating.

If at least one game in a system has an image specified, ES will use the detailed view for that system (which displays metadata alongside the game list).

*You can use ES's [scraping](http://en.wikipedia.org/wiki/Web_scraping) tools (ScreenScraper, TheGamesDB, HfsDB, IGDB, ArcadeDB, Steam, SteamGridDB; see [API keys](developing.md#api-keys) for the ones that need a key at build time) to avoid creating a `gamelist.xml` by hand.*  There are two ways to run the scraper:

* **If you want to scrape multiple games:** press start to open the menu and choose the "SCRAPER" option.  Adjust your settings and press "SCRAPE NOW".
* **If you just want to scrape one game:** find the game on the game list in ES and press select.  Choose "EDIT THIS GAME'S METADATA" and then press the "SCRAPE" button at the bottom of the metadata editor.

You can also edit metadata within ES by using the metadata editor - just find the game you wish to edit on the gamelist, press Select, and choose "EDIT THIS GAME'S METADATA."

The switch `--ignore-gamelist` can be used to ignore the gamelist and force ES to use the non-detailed view.

If you're writing a tool to generate or parse gamelist.xml files, you should check out [GAMELISTS.md](../GAMELISTS.md) for more detailed documentation.

## Themes

Themes can be installed from **Updates & downloads > Themes**, which lists the themes of the
[es-re-catalog](https://github.com/JyuHo/es-re-catalog) repository (its `themes.json`; set
`global.themes.url` to use another list). They can also be copied by hand into
`~/.local/share/emulationstation/themes`, or system-wide into `/usr/share/emulationstation/themes`.

If you want to know more about making your own themes (or editing existing ones), read [THEMES.md](../THEMES.md) or check out the [wiki page](https://wiki.batocera.org/write_themes_for_emulationstation).
