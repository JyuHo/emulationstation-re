# Features

Everything that ES-RE adds or changes, in detail. The short version is in the [README](../README.md).

* **C++23 and SDL3** (SDL 3.2+ and SDL_image 3.2+), with built-in audio decoding (MP3, Ogg Vorbis, FLAC, WAV) instead of SDL_mixer.
* **One OpenGL renderer**, built for desktop OpenGL 3.3 core (x86_64) or for OpenGL ES 3.x (Raspberry Pi 4 and later).
* **Rendering**: single-pass text outlines and shadows, HarfBuzz shaping for Arabic/Persian, gradient and shadowed rectangles, frosted-glass modal backgrounds, render statistics and F12 screenshots (see [Rendering improvements](render-improvements.md)).
* **Save states**: the manager lists RetroArch, PCSX2, DuckStation, PPSSPP, Dolphin, Mupen64Plus and Azahar states, reads GameCube/Wii GameIDs, PS2/PS1 serials, PSP disc IDs, N64 good names/MD5 and 3DS program IDs from the images, and loads Azahar states through its own hotkey. It falls back to game artwork when a state has no screenshot (see [Save states](savestates.md)).
* **Decorations and shaders**: RetroArch decorations and shader presets, PS1/PS2/GameCube/Wii bezels through a Wayland layer-shell or X11 overlay on Linux, and through a transparent window above standalone emulators on Windows, PCSX2 TV shaders and Dolphin post-processing shaders; your own decoration sets in the Batocera or The Bezel Project layout, including a set's `default.png` and the `.info` file that places the game in the frame; unsupported options are not shown (see [Decorations and shaders](decorations-shaders.md)).
* **XDG folders**: settings in `~/.config`, data in `~/.local/share`, cache, logs and runtime files in their own XDG folders on Linux; on Windows ES keeps everything in its own folder when it is writable (the installer's portable layout), and falls back to `%APPDATA%` and `%LOCALAPPDATA%` otherwise (see [Where files live](configuring.md#where-files-live)).
* **es-launcher**: native generators, in Rust, that configure each emulator (controllers, video, per-game options) and build the command that starts it, in place of Batocera's Python `batocera-launch` (see [Game launcher](developing.md#game-launcher)).
* **Control center**: **Hotkey + Select** opens a transparent sidebar over the running game for volume, the memory of the computer (RAM, and VRAM when the graphics card reports it), save states with game screenshots, controller shortcuts, quit and resume, without depending on Batocera's scripts (see [Control center](control-center.md#control-center)).
* **Emulator and theme catalog**: the **Emulator catalog** menu and **Updates & downloads > Themes** install emulators, libretro cores and themes listed by [es-re-catalog](https://github.com/JyuHo/es-re-catalog).
* **The Bezel Project**: **Updates & downloads > The Bezel Project** downloads, system by system, the bezels of the games you have straight from [The Bezel Project](https://github.com/thebezelproject)'s GitHub repositories (nothing of it is shipped with ES), into the `thebezelproject` decoration set, as Batocera does. It uses Batocera's lists of bezels; copies of them in `~/.config/emulationstation/thebezelproject/` (`tbp_systems.txt`, `tbp_<system>.txt`) take precedence.
* **Challenges**: play a game for the best score, on one credit, with an emulator locked for everybody. The score is read in the memory of the game; the definitions are JSON files, or come from a server of your choice that keeps the ranking (see [Challenges](challenges.md)).
* **RomM integration**: pair with a RomM 5.4+ server, browse and download its library, cache media, mirror favorites and collections, send play time, sync saves and save states, and download firmware into the BIOS folder (see [RomM integration](romm-integration.md)).
* **Updates from GitHub releases**: Arch Linux, Fedora and Debian packages, and the Windows installer `EmulationStation-RE-<version>-setup.exe`, are published for each `vX.Y.Z` tag, and ES installs them from **Updates & downloads > Check for updates** (on Windows it runs the new setup silently and starts ES again; see [Installing and running](installing.md)).
* **Web server** on port 1234, for local tools and remote control. It only listens on `127.0.0.1` unless **Enable public web API access** is turned on, then it answers on `http://<host>:1234`. Its pages show a dashboard (systems, game counts, the running game), a game browser that starts games, and a manager for the ROMs, BIOS, saves and configuration files.

## Supported platforms

* x86_64 (Arch Linux / CachyOS, Fedora), OpenGL 3.3 core
* Windows 10/11 x86_64, OpenGL 3.3 core
* Raspberry Pi 4 and later (Armbian / Debian trixie, arm64), OpenGL ES 3.x

ES-ONLINE and the emulator catalog also work on Windows. On Windows, several system settings belong to
Windows itself (Wi-Fi, Bluetooth, time zone, keyboard layout and audio output), so ES's pages for them
are reduced or absent.

## The default theme

es-re-mono ships with 265 monochrome system, arcade and collection logos, a charcoal and amber palette, and matching logo and splash artwork.

| Systems | Games |
| --- | --- |
| ![System view](es-re-mono-system.png) | ![Game view](es-re-mono-games.png) |

![EmulationStation-RE logo and splash icon](es-re-mono-brand.png)

[Combined preview](es-re-mono-preview.png)
