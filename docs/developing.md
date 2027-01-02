# Developing

## Dependencies

The code is built as C++23, so you need GCC 13+ or Clang 18+ and CMake 3.25+. A small but growing part is written in Rust ([rust/README.md](../rust/README.md)), which needs Rust 1.85+ with Cargo. You also need SDL 3.2+, SDL_image 3.2+, FreeType, cURL, RapidJSON (only for the unit tests), LibVLC, ALSA and gettext. FriBidi, HarfBuzz, libudev and libcec are optional; HarfBuzz enables Arabic/Persian shaping. The `fonts-droid-fallback` package (or equivalent) provides fallback fonts for Chinese/Japanese/Korean characters at run time.

**On Arch Linux / CachyOS:**
```bash
sudo pacman -S --needed base-devel rust cmake ninja sdl3 sdl3_image freetype2 curl \
  rapidjson vlc alsa-lib gettext fribidi harfbuzz libcec zlib
```

**On Fedora** (libvlc comes from [RPM Fusion Free](https://rpmfusion.org/Configuration)):
```bash
sudo dnf install gcc-c++ cargo cmake ninja-build rpm-build gettext SDL3-devel SDL3_image-devel \
  freetype-devel libcurl-devel rapidjson-devel vlc-devel alsa-lib-devel libglvnd-devel \
  mesa-libEGL-devel systemd-devel fribidi-devel harfbuzz-devel libcec-devel zlib-devel
```

**On Armbian trixie / Debian:**
```bash
sudo apt-get install build-essential cargo cmake ninja-build libsdl3-dev \
  libsdl3-image-dev libfreetype-dev libcurl4-openssl-dev rapidjson-dev libvlc-dev \
  libasound2-dev libgles-dev libgl-dev libudev-dev libfribidi-dev libharfbuzz-dev libcec-dev zlib1g-dev gettext \
  fonts-droid-fallback
```

## Building

This repository uses a git submodule:

```bash
git clone --recursive https://github.com/JyuHo/emulationstation-re.git
```

or, in an existing clone, `git submodule update --init`.

Then configure and build:

```bash
# x86_64, desktop OpenGL 3.3 core
cmake -S . -B build -G Ninja -DGL=ON -DCMAKE_BUILD_TYPE=Release
# Raspberry Pi 4 and later, OpenGL ES 3.x
cmake -S . -B build -G Ninja -DGLES3=ON -DCMAKE_BUILD_TYPE=Release

cmake --build build
```

Use `-DCMAKE_BUILD_TYPE=Debug` for a debug build (the default is `Release`).

Install `ccache` (`ccache` package on Arch and Debian) to make rebuilds much faster: CMake
uses it on its own when it finds it. A rebuild after switching branches or pulling then only
compiles the files that changed (13 s instead of about 4 minutes on 4 cores).

Everything the build produces stays in the build folder, nothing is written to the
source tree: `build/emulationstation`, `build/locale/<lang>/LC_MESSAGES/*.mo` and a
`build/resources` link to the source resources. Translations are only compiled when
gettext (`msgfmt`) is installed. To refresh the `.pot` template and the `.po` files
after changing strings in the code, run `cmake --build build --target i18n-update`.

## Running from the build folder

There is no need to install: run the binary straight from the build folder, it finds its
resources through the `build/resources` link.

```bash
./build/emulationstation --windowed --resolution 1280 720 --debug
```

`--home <folder>` keeps a test setup apart from your own (for example `--home /tmp/es-test`
uses `/tmp/es-test/.config/emulationstation` and so on). `emulationstation.sh` runs the binary
in a loop, so that **Restart** in the Quit menu starts it again.

`cmake --install build` puts the binary in `<prefix>/bin` and the resources in
`<prefix>/share/emulationstation`.

## Building on Windows

Windows builds use MSYS2 UCRT64 (GCC, as on Linux). In a UCRT64 shell, install the packages of the
[Windows workflow](../.github/workflows/build-windows.yml):

```bash
pacman -S --needed git
pacboy -S --needed toolchain:p cmake:p ninja:p ccache:p rust:p sdl3:p sdl3-image:p curl:p \
  freetype:p harfbuzz:p fribidi:p vlc:p gettext-runtime:p gettext-tools:p libarchive:p mesa:p
```

Then configure and build in the repository (with its submodule) from the same shell:

```bash
cmake -B build -G Ninja -DCEC=OFF -DES_PCH=OFF -DES_LIBS_FOLDER=ON
cmake --build build
```

`-DCEC=OFF` leaves out HDMI-CEC, which Windows does not use. `-DES_PCH=OFF` is needed for ccache:
GCC does not reuse a precompiled header from one run to the next on Windows. `-DES_LIBS_FOLDER=ON`
makes ES load its libraries from the `runtime\` folder next to the program, as the release does.

`packaging/windows/gather.sh build dist` builds the folder that needs no MSYS2: it copies
`emulationstation.exe` to `dist/` and fills `dist/runtime/`: the resources, locale, default theme and
default configurations in `runtime/data/`; the DLLs of ES, `es-launcher` and VLC in `runtime/` with
`runtime/runtime.manifest` listing them so that Windows loads them from there; the VLC plugins in
`runtime/libs/vlc/`; and `bsdtar.exe` with its DLLs in `runtime/libs/`. It skips `opengl32.dll` (in
MSYS2 it is Mesa's software renderer; Windows has the graphics card's own).

To check a gathered build the way the CI does, run `.github/scripts/try-windows.ps1` from PowerShell
in the repository root. It starts `screen-test\emulationstation.exe` (a copy of `dist\`; on a machine
without a graphics card, add Mesa's `opengl32.dll` and its DLLs there, as the workflow does), checks
`--help`, the rendering pages, a video and the first screens, and needs `film.mp4`, `splash.webp` and
`splash.avif` in the repository root. The workflow creates those files with ffmpeg and puts the
software renderer in place.

The installer (`packaging/windows/installer.iss`) needs [Inno Setup 6.3 or
newer](https://jrsoftware.org/isdl.php). To build it and try it silently (installation, update,
uninstallation), from PowerShell in the repository root:

```powershell
& "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe" /DAppVersion=0.0.0-dev "/DProgram=$PWD\dist" "/O$PWD\installer" packaging\windows\installer.iss
.github\scripts\try-installer.ps1 (Get-ChildItem installer\*.exe).FullName
```

The workflow uploads the result as the `windows-installer` artifact and tries it the same way. The test passes
`/TASKS=desktopicon`, so the dependencies task is not selected: it checks in `setup.log` that the installer
detects DirectX and each Visual C++ runtime, and that uninstalling leaves the system runtimes untouched.
`packaging/windows/install-dependencies.ps1` is the single elevated helper that installs the packages that
were downloaded and verified by `installer.iss`.

## CMake options

| Option | Default | What it does |
| --- | --- | --- |
| `GL` | `OFF` | Build the desktop OpenGL 3.3 core renderer |
| `GLES3` | `OFF` | Build the OpenGL ES 3.x renderer |
| `ES_TESTS` | `OFF` | Build the unit tests of es-app (catalog, updates, system services) and of the Rust code |
| `ES_LAUNCHER_TESTS` | `OFF` (`ON` when es-launcher is built on its own) | Build the es-launcher tests |
| `ES_VERSION` | from `git describe` | Version shown in ES and given to the packages |
| `CEC` | `ON` | HDMI-CEC support, when libcec is found |
| `ENABLE_PULSE` | `OFF` | PulseAudio volume control instead of ALSA |
| `ENABLE_TTS` | `OFF` | Text to speech with espeak |
| `ENABLE_FILEMANAGER` | `OFF` | F1 opens a file manager |
| `DISABLE_KODI` | `OFF` | Remove Kodi from the menu |
| `USE_SYSTEM_PUGIXML` | `OFF` | Use the system pugixml instead of the bundled one |
| `ES_CCACHE` | `ON` | Compile through ccache when it is installed |
| `ES_PCH` | `ON` | Precompile the headers that most files of es-core and es-app include |

`GL` and `GLES3` are mutually exclusive. When neither is given, ARM builds pick `GLES3` and
the others pick `GL`.

## API keys

Some web services need a developer key, which is compiled into the binary. Each key is read
from the CMake variable of that name, or else from the environment variable of that name when
CMake configures the build. When it is empty or not set, the matching scraper or menu is left
out of the build.

| Variable | Service | Value |
| --- | --- | --- |
| `SCREENSCRAPER_DEV_LOGIN` | ScreenScraper scraper | URL parameters added to every API call: `devid=<id>&devpassword=<password>` |
| `SCREENSCRAPER_SOFTNAME` | ScreenScraper | Software name sent with each call, followed by the version (default `Emulationstation`) |
| `GAMESDB_APIKEY` | TheGamesDB scraper | The API key |
| `HFS_DEV_LOGIN` | HfsDB scraper (db.hfsplay.fr) | `<user>:<password>` |
| `CHEEVOS_DEV_LOGIN` | RetroAchievements menu | URL parameters added to every API call: `z=<user>&y=<web API key>`; `z` is also sent as the user agent |

```bash
cmake -S . -B build -G Ninja -DGL=ON \
  -DSCREENSCRAPER_DEV_LOGIN="devid=<id>&devpassword=<password>" \
  -DSCREENSCRAPER_SOFTNAME="EmulationStation-RE" \
  -DGAMESDB_APIKEY="<key>" \
  -DHFS_DEV_LOGIN="<user>:<password>" \
  -DCHEEVOS_DEV_LOGIN="z=<user>&y=<web API key>"
```

or, with environment variables:

```bash
export GAMESDB_APIKEY="<key>" CHEEVOS_DEV_LOGIN="z=<user>&y=<web API key>"
cmake -S . -B build -G Ninja -DGL=ON
```

Quote the values: they hold `&`. They are written to a generated `ApiKeys.h`, so `#`, quotes
and backslashes are supported. Keys given with `-D` are stored in `build/CMakeCache.txt` (remove
one with `cmake -U <VARIABLE> build`), and every key can be read back from the binary, so do not
publish a build or a cache made with your own keys.

IGDB, ArcadeDB, Steam and SteamGridDB need no build-time key. The IGDB client ID and secret are entered in the
scraper settings (**Client ID** and **Client secret**, saved as `IGDBClientID` and `IGDBSecret`). ArcadeDB and Steam
need no account at all.

The Steam scraper is for the systems whose platform is `pc`, `windows` or `moonlight`. A launcher that
names its app (`1245620.steam`, or a `.url`, `.desktop` or `.sh` file with `steam://rungameid/1245620`)
is identified by it; any other game is searched by name, and an automatic scrape only accepts the same
title. The texts are in the language of ES. The video is Steam's short clip without sound, because the
full trailers are only offered as streams.

SteamGridDB has boxes, logos and fan art for the same systems, without texts, screenshots or videos. It needs
your own API key, created in the [preferences](https://www.steamgriddb.com/profile/preferences) of its site
and entered in the scraper settings (saved as `SteamGridDBAPIKey`). It is used in two ways:

- the **Steam** scraper takes from it the pictures Steam does not have, or all three when
  **Prefer SteamGridDB artwork** is on (`SteamGridDBPreferred`);
- the **SteamGridDB** scraper only gives pictures, for the games Steam does not sell, and leaves the texts
  of the game as they are.

The scraper account settings also accept user keys:

- **ScreenScraper**: your account username/password, plus the developer ID and password
  (they replace the compiled `SCREENSCRAPER_DEV_LOGIN`);
- **HFSDB**: username and password (they replace the compiled `HFS_DEV_LOGIN`);
- **TheGamesDB**: API key (it replaces the compiled `GAMESDB_APIKEY`);
- **RetroAchievements**: a web API key (with the username, it replaces the compiled
  `CHEEVOS_DEV_LOGIN`).

A key entered by the user takes precedence over the compiled one. The keys are saved in
`es_settings.cfg`, chmod `0600` (the optional `config` file used by `SystemConf` is chmod
`0600` too). The compiled keys remain in the binary as a fallback.

## Tests

```bash
cmake -S . -B build -G Ninja -DGL=ON -DES_TESTS=ON -DES_LAUNCHER_TESTS=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

es-launcher can also be built and tested on its own, without the rest of ES:

```bash
cmake -S es-launcher -B build-launcher -G Ninja
cmake --build build-launcher
ctest --test-dir build-launcher --output-on-failure
```

The `*-scenario-parity-tests` play made-up stories and compare ES with v4.0.0, from before most of the port to Rust. For the
library of games, what v4.0.0 wrote is in `rust/tests/reference/library-v4.0.0`. When `library_scenario.cpp` changes, or a
resource that it reads (genres, names of arcade games), `rust/tests/record_library.sh` builds v4.0.0 and writes it again.

## Game launcher

`es-launcher/` holds the game launcher: it configures each emulator (controllers, video,
per-game options) and builds the command that starts it, as Batocera's `batocera-launch` does.
Its generators are in Rust, in `rust/es-launch`; an emulator without a generator is started with
the command of its `es_systems.cfg` entry. es-launcher is licensed under the LGPL 3.0 or later, unlike the rest
of the code (MIT), and is built as a shared library, `libes-launcher.so`. See
[es-launcher/README.md](../es-launcher/README.md).

## Emulator options (`es_features.cfg`)

The options of the per system and per game settings come from `features/es_features.cfg`,
installed in `<prefix>/share/emulationstation` and linked next to `build/emulationstation`.
The file is written by hand. It started as a copy of Batocera's options and no longer follows them:
nothing rebuilds it, so what is added here stays.

To add an option:

1. read it in the generator of the emulator, with its name in full (`settings.text("xemu_language", …)`);
2. describe it in `features/es_features.cfg`, under its emulator, or under one of its cores or systems;
3. add the translations of its new texts to `locale/features/<lang>.po`, except those that
   `locale/lang/<lang>/LC_MESSAGES/emulationstation2.po` already has: `msgfmt` refuses a text defined twice;
4. run `python3 features/check_es_features.py`, that the CI also runs. It fails when the launcher does not read
   an option of the menus, or when an option that it reads by its name is missing from them.

An `es_features.cfg` in `~/.config/emulationstation` replaces the installed one, and
`es_features_*.cfg` files add to it.

## Packages

The version comes from the tag (`git describe` for other builds, or `-DES_VERSION=<version>`).
To make the packages yourself: `ES_VERSION=<version> makepkg -s` in `packaging/arch`, or configure
with `-DCMAKE_INSTALL_PREFIX=/usr`, build, and run `cpack` in the build folder for the `.deb` (`cpack -G RPM` makes the Fedora package; its workflow also replaces `-` by `~` in the version).
The Linux package workflows run on every pull request and every push to `master` or `rust`, the Windows one
on every pull request and every push to `windows`; each one has a badge at the top of
[Code quality](code-quality.md). The release workflow runs when a `vX.Y.Z` tag is pushed and publishes the
result as a GitHub release.

| Workflow | Trigger | Artifact | Checks |
| --- | --- | --- | --- |
| [Arch Linux x86_64](../.github/workflows/build-arch.yml) | pull request, `master`, `v*` tag | `.pkg.tar.zst` | package build and check |
| [Fedora x86_64](../.github/workflows/build-fedora.yml) | pull request, `master`, `v*` tag | `.rpm` | package build and check |
| [Debian trixie amd64](../.github/workflows/build-debian-amd64.yml) | pull request, `master`, `v*` tag | `_amd64.deb` | package build, check and unit tests |
| [Debian trixie arm64](../.github/workflows/build-debian-arm64.yml) | pull request, `master`, `v*` tag | `_arm64.deb` | package build and check |
| [Windows x86_64](../.github/workflows/build-windows.yml) | pull request, `windows`, `v*` tag | `EmulationStation-RE-<version>-setup.exe` | build, start and installer try |
| [release](../.github/workflows/release.yml) | `v*` tag | GitHub release with `SHA256SUMS` and `latest.json` | reruns the five builds with the API keys |

To try the update menu against a local server, configure with `-DES_RELEASES_URL=http://host:port/...`: the
stable channel reads `latest/download/latest.json` and its files, the beta channel reads
`download/<tag>/latest.json` and its files.
