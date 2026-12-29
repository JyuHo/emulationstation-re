# Installing and updating

Each `vX.Y.Z` tag publishes a [release](https://github.com/JyuHo/emulationstation-re/releases) built for five targets, plus their `SHA256SUMS`:

| Platform | Architecture | Renderer | Package |
| --- | --- | --- | --- |
| Arch Linux / CachyOS | x86_64 | OpenGL 3.3 | `emulationstation-re-<version>-1-x86_64.pkg.tar.zst` |
| Fedora 44+ | x86_64 | OpenGL 3.3 | `emulationstation-re-<version>-1.x86_64.rpm` |
| Debian trixie / Armbian | amd64 | OpenGL 3.3 | `emulationstation-re_<version>_amd64.deb` |
| Debian trixie / Armbian | arm64 | OpenGL ES 3.x | `emulationstation-re_<version>_arm64.deb` |
| Windows 10/11 | x86_64 | OpenGL 3.3 | `EmulationStation-RE-<version>-setup.exe` |

**Updates & downloads > Update channel** chooses the versions that ES offers: **Stable** for the latest *full* release, **Beta** for the newest version, pre-releases included. If you choose **Stable** while you have a pre-release that is newer than the latest full release, ES offers to go back to that release.

```bash
sudo pacman -U emulationstation-re-<version>-1-x86_64.pkg.tar.zst   # Arch Linux / CachyOS
sudo dnf install ./emulationstation-re-<version>-1.x86_64.rpm       # Fedora
sudo apt install ./emulationstation-re_<version>_arm64.deb          # Debian / Armbian trixie
```

The Fedora package is built on Fedora 44 and needs Fedora 44 or newer (a derivative such as Nobara follows the release number of the Fedora it is based on). It also needs libvlc, which Fedora does not ship: enable [RPM Fusion Free](https://rpmfusion.org/Configuration) before installing it. A pre-release version has a `~` in its RPM version (`1.3.0~beta1`).

The packages also install a desktop entry and icon, so ES-RE appears in the applications menu.

On Windows, run `EmulationStation-RE-<version>-setup.exe`. It installs everything in `C:\ES-RE` without
administrator rights; the installer lets you choose another folder and the folders of the games, BIOS and
saves. Emulators, games and settings stay in that folder. A checked task also offers the dependencies that many
emulators need: Microsoft DirectX End-User Runtime (June 2010) and the Microsoft Visual C++ 2010, 2012, 2013
and 2015-2022 redistributables for x86 and x64. Only missing packages are downloaded, their Microsoft signature
is checked, and they are installed silently after a single permission request. Unticking that task, or a failed
download or installation, does not stop EmulationStation from being installed; EmulationStation can still offer
Visual C++ again for emulators that need it.

When ES was installed from one of these packages, **Updates & downloads > Check for updates**
compares it with the latest release of the chosen channel (its `latest.json`) and installs the new package:
`es-re-update` (in `<libexecdir>/emulationstation-re`) downloads it, checks it against the
release's `SHA256SUMS` and installs it with pacman, dnf or apt, run as root by `pkexec`. Its polkit
policy lets the active local session do this without a password; it needs `curl` and `pkexec`
(package `polkit` on Arch and Fedora, `pkexec` on Debian).

On Windows installed by its installer, the same menu downloads the new setup from `latest.json`, checks its
SHA-256, closes EmulationStation and runs the installer silently in the same folder. The installer keeps the
settings, games, BIOS, saves, emulators and themes, and EmulationStation starts again by itself.

ES also looks at `latest.json` by itself, 10 seconds after it starts and then once a day: when a
newer version is out, a small notification shows in the top right corner, and nothing shows
otherwise, network errors included. **Check for updates at startup**, in the same menu, turns
this off.

The release packages get their [API keys](developing.md#api-keys) from the repository's GitHub Actions
secrets (see [Keys in the release packages](developing.md#api-keys)). A service whose key
is not set there (ScreenScraper, TheGamesDB, HfsDB, RetroAchievements) is not available in them.
