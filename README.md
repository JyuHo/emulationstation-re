<div align="center">

![EmulationStation-RE](docs/es-re-banner.png)

**Your game library on the big screen, with a controller in your hands.**<br>
A fast and modern front-end for emulators, for Linux PCs, Windows PCs and the Raspberry Pi.

[![Latest release](https://img.shields.io/github/v/release/JyuHo/emulationstation-re?color=f2b84b)](https://github.com/JyuHo/emulationstation-re/releases/latest)
[![Code quality](https://github.com/JyuHo/emulationstation-re/actions/workflows/quality.yml/badge.svg?branch=master)](docs/code-quality.md)
[![Maintainability grade](https://img.shields.io/endpoint?url=https%3A%2F%2Fraw.githubusercontent.com%2FJyuHo%2Femulationstation-re%2Fbadges%2Fmaintainability.json)](docs/code-quality.md)
[![License: MIT](https://img.shields.io/badge/license-MIT-f2b84b)](LICENSE.md)

[**Install**](#install) · [**ES-ONLINE**](#es-online) · [**First start**](#first-start) · [**Documentation**](#documentation) · [**Online rankings**](https://online.emulationstation-re.org)

![ES-RE in motion: the systems, the games, and the ES-ONLINE pages](docs/images/demo.webp)

</div>

## Why ES-RE

| | What you get |
| --- | --- |
| 🎮 **Made for the controller** | Browse, install, configure and play without a keyboard. |
| 🚀 **Ready to play** | ES-RE configures the emulators itself: controllers, video, options of each game. |
| ⚔️ **Play online** | Fighting games one against one, co-op, score challenges and a ranking. |
| 📦 **All in one place** | Install emulators, cores, themes and bezels from the menus, and ES-RE updates itself. |
| 💾 **Save states you can see** | One screenshot for each state, for RetroArch and the main standalone emulators. |
| 🎛️ **Control center** | **Hotkey + Select** during a game: volume, save states, shortcuts, quit. |
| 🖼️ **Beautiful games** | Bezels, shaders and artwork, and pictures and texts from several online databases. |
| ☁️ **Your own server** | Browse and sync a [RomM](docs/romm-integration.md) library: games, saves, collections. |

Under the hood: C++23, SDL3 and Rust, with one OpenGL renderer. [All the features in detail](docs/features.md).

## A look inside

| Systems | Games |
| :---: | :---: |
| ![The list of systems](docs/images/systems.webp) | ![The games of a system](docs/images/games.webp) |
| **ES-ONLINE** | **Versus** |
| ![The ES-ONLINE page](docs/images/online.webp) | ![The Versus page](docs/images/versus.webp) |

<sub>The theme is es-re-mono, the default one. The games of these pictures are invented: ES-RE comes without any game.</sub>

## ES-ONLINE

> [!NOTE]
> ES-ONLINE comes with version 4.0, now in [testing](https://github.com/JyuHo/emulationstation-re/releases).

Open **MAIN MENU > ES-ONLINE**, choose a name and an avatar, and play. No e-mail, no password.

* **Versus**: a quick match against somebody with a good connection to you, or a friend with a code. *Street Fighter III: 3rd Strike*, *Super Street Fighter II Turbo*, *Street Fighter Alpha 3*, *The King of Fighters '98* and *2002*, *Marvel vs. Capcom* and *Ultimate Mortal Kombat 3*, and on NAOMI, *Capcom vs. SNK 2* and *Marvel vs. Capcom 2*.
* **Co-op**: two players on the same side, in *Metal Slug X* and *3*, *Final Fight*, *Teenage Mutant Ninja Turtles*, *Turtles in Time*, *Streets of Rage* and *Streets of Rage 2*.
* **Challenges**: one credit, the best score, and the same rules for everybody.
* **Ranking**: ten quick matches give you a place.

<div align="center">

[![The rankings on the web](docs/images/web.webp)](https://online.emulationstation-re.org)

**[See the rankings on the web →](https://online.emulationstation-re.org)** <sub>(in English, French, German and Spanish; the players of the picture are invented)</sub>

</div>

You need RetroArch, its FinalBurn Neo core (Genesis Plus GX for *Streets of Rage*, Flycast for the NAOMI games), and your own copy of the games. [How it works](docs/online.md) · [Versus and co-op](docs/versus.md) · [Challenges](docs/challenges.md)

## Install

Download the package of your system from the [latest release](https://github.com/JyuHo/emulationstation-re/releases/latest), then:

| System | Command |
| --- | --- |
| **Arch Linux, CachyOS** | `sudo pacman -U emulationstation-re-<version>-1-x86_64.pkg.tar.zst` |
| **Fedora 44+** | `sudo dnf install ./emulationstation-re-<version>-1.x86_64.rpm` |
| **Debian trixie** (PC) | `sudo apt install ./emulationstation-re_<version>_amd64.deb` |
| **Debian trixie, Armbian** (Raspberry Pi 4 and later) | `sudo apt install ./emulationstation-re_<version>_arm64.deb` |
| **Windows 10/11** (x86_64) | Run `EmulationStation-RE-<version>-setup.exe` |

On Fedora, enable [RPM Fusion Free](https://rpmfusion.org/Configuration) first: ES-RE needs libvlc.

On Windows, the installer needs no administrator rights: it installs everything in `C:\ES-RE` (or the
folder you choose), creates desktop and Start menu shortcuts, and offers Microsoft Visual C++ when it is
missing, as some emulators need it.

Next versions install from **Updates & downloads > Check for updates**; on Windows it runs the new setup
silently and starts ES-RE again. [More about installing and updating](docs/installing.md)

## First start

1. **Start EmulationStation** from the applications menu (or the desktop / Start menu shortcut on Windows), and hold a button of your controller to set it up.
2. **Install your emulators** from the **Emulator catalog** menu, or with your distribution on Linux.
3. **Put your games** in `~/ROMs/<system>` on Linux, for example `~/ROMs/snes`; on Windows, `C:\ES-RE\library\roms\<system>` (or the folder chosen at installation or in **FOLDERS**). The standard system folders (Batocera/RetroBat names listed in `config/rom_folders.txt`) are created automatically. A system shows up when its folder has a game.
4. **Restart ES-RE**, then open **SCRAPER** in the main menu to get the pictures and the texts.

ES-RE comes without any game or BIOS: use your own copies.

## Documentation

| To use ES-RE | To go further |
| --- | --- |
| [Installing and updating](docs/installing.md) | [Building, options, API keys, tests](docs/developing.md) |
| [Configuring: files, systems, game lists, themes](docs/configuring.md) | [Code quality and checks](docs/code-quality.md) |
| [Control center and keyboard shortcuts](docs/control-center.md) | [Making a theme](THEMES.md) |
| [ES-ONLINE](docs/online.md) | [The format of gamelist.xml](GAMELISTS.md) |
| [Save states](docs/savestates.md) | [Examples of systems](SYSTEMS.md) |
| [Decorations and shaders](docs/decorations-shaders.md) | [The game launcher](es-launcher/README.md) |
| [RomM](docs/romm-integration.md) | [The Rust code](rust/README.md) |
| [Rendering](docs/render-improvements.md) | [The rankings](https://online.emulationstation-re.org) |

## Take part

A bug, an idea? [Open an issue](https://github.com/JyuHo/emulationstation-re/issues). For code, start with [Developing](docs/developing.md):

```bash
git clone --recursive https://github.com/JyuHo/emulationstation-re.git
cd emulationstation-re
cmake -S . -B build -G Ninja -DGL=ON && cmake --build build
./build/emulationstation --windowed --resolution 1280 720
```

## Credits and licences

ES-RE started from the [Batocera](https://github.com/batocera-linux/batocera-emulationstation) fork of EmulationStation, created by Alec Lofquist. Thanks to everybody in [CREDITS.md](CREDITS.md).

The code is under the [MIT licence](LICENSE.md), and es-launcher under the LGPL 3.0 or later. The names of games and consoles belong to their owners, who are not linked to this project.
