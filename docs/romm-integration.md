# RomM integration

RomM is a self-hosted ROM manager. This document describes how EmulationStation-RE
connects to it as a client. The integration is opt-in: ES-RE reads the RomM
library and reports play sessions and saves to the server.

## Scope

The integration covers:

- pairing this device with a RomM 5.4+ server;
- synchronizing the RomM library into a local snapshot;
- showing RomM games that are not on the device yet, with their cover art;
- downloading a game, then launching it through the normal ES-RE launcher;
- caching media, and mirroring RomM favorites and collections;
- reporting play sessions to RomM;
- synchronizing battery saves and save states with conflict handling;
- downloading RomM firmware into the ES-RE BIOS folder.

The server install queue is not used: ES-RE downloads games itself and keeps
them in its own ROM folders.

## Current state

- Phase 1 (connection, credentials and pairing) is implemented.
- Phase 2 (library synchronization, platform mapping, remote game entries,
  on-demand covers and the "Downloaded" filter) is implemented.
- Phase 3 (downloads) is implemented: single-file and multi-file games,
  progress and cancellation, cover placed next to the downloaded rom, and
  local deletion turning the entry back into a cloud game.
- Phase 4 (media, collections and play time) is implemented: the media cache
  follows per-type settings and a size limit, RomM favorites and collections
  become ES favorites and custom collections, systems can be hidden from the
  RomM lists, and play sessions are sent to RomM.
- Phase 5 (saves and save states) is implemented against the RomM 5.4
  device-sync protocol: a game's saves are negotiated before and after a
  session, conflicts are resolved by the player, and the local files are
  uploaded or downloaded with a local backup.
- Phase 6 (BIOS and polish) is implemented: the firmware list is synchronized,
  the ROM menu can download all RomM firmware or the BIOS files reported
  missing, the RomM screens have French translations, and unit tests cover the
  platform mapping and BIOS report.

The library synchronization is a full sync with pagination. It writes one
snapshot per system and leaves the running game lists untouched until the next
load or **APPLY LIBRARY CHANGES**. Media are fetched in the background for
remote games, within the cache size, and on demand for the selected game.

## Compatibility

The integration targets **RomM 5.4.x**:

- device pairing: `POST /api/auth/device/init` and `/api/auth/device/token`;
- library: `/api/platforms`, `/api/roms`, `/api/collections`, `/api/firmware`;
- downloads: `/api/roms/{id}/content/{file_name}`;
- media: the resource paths returned by the API;
- saves: `POST /api/sync/negotiate`, `/api/saves`, and
  `POST /api/sync/sessions/{id}/complete`;
- firmware: `/api/firmware` and `/api/firmware/{id}/content/{file_name}`.

RomM 5.4 exposes the stable device-sync protocol (`/api/sync/negotiate`,
`/api/saves`) used by the save sync. It does **not** expose `/api/channels` or
`/api/snapshots`; those belong to the 5.5 development branch. The save support
is designed against the 5.4 protocol, not ported from the 5.5 snapshot code.

## Architecture

```text
RomM server
    |
    | HTTP API
    v
romm_server.rs / RommAuth      network, pairing, token
    |
    v
RommSync                       library -> snapshot XML (cache)
    |
    v
RommCatalog                    snapshot -> FileData (remote flag)
    |
    v
ES-RE game lists / download / launch
```

### State on disk

| What | Location |
| --- | --- |
| Settings (`romm.*`) | `es_settings.cfg` |
| Credentials (token, server) | `$XDG_CONFIG_HOME/emulationstation/romm/credentials.json` (0600) |
| Library snapshots | `$XDG_CACHE_HOME/emulationstation/romm/<server-hash>/library/` |
| Media cache | `$XDG_CACHE_HOME/emulationstation/romm/<server-hash>/` |
| Collections snapshot | `$XDG_CACHE_HOME/emulationstation/romm/<server-hash>/collections.xml` |
| Downloaded game marker | `$XDG_CONFIG_HOME/emulationstation/romm/downloaded.txt` |
| Play session queue | `$XDG_CONFIG_HOME/emulationstation/romm/play-sessions.txt` |
| Save backups (before a download or delete) | `$XDG_CONFIG_HOME/emulationstation/romm/save-backups/` |
| Firmware snapshot | `$XDG_CACHE_HOME/emulationstation/romm/<server-hash>/firmware.xml` |

The cache is disposable. Removing it only forces a full synchronization.

### Modules

The work is done in Rust, in `rust/es-utils/src/romm_*.rs`: [`rust/README.md`](../rust/README.md) says
what each file does. In `es-app/src/romm`, a few C++ classes give it to the rest of ES-RE:

- `RommHost`: what Rust needs from ES-RE (settings, log, folders, messages).
- `RommConfig`: settings, credentials and paths.
- `RommAuth`: heartbeat, device pairing and pairing codes.
- `RommSync`: library, collections and media synchronization.
- `RommCatalog`: injection of the library into `SystemData`.
- `RommDownloader`: ROM download and multi-file layout.
- `RommMedia` / `RommMediaCache`: media table and on-demand fetch.
- `RommCollections`: the collections of the server, for their page.
- `RommPlaySessions`: play session queue and upload to RomM.
- `RommSaves` / `RommSaveGames`: save synchronization, and the games and
  layouts that it works with.
- `RommBios`: BIOS report and download into the ES-RE BIOS folder.
- `GuiRommSettings`, `GuiRommPairing`, `GuiRommDownload`, `GuiRommSaves`,
  `GuiRommBios`: UI.

## Integration points

- `FileData::isRemote()` marks a game that exists in RomM but not on disk.
- `SystemData::loadConfig` prepares the catalog before systems are built.
- `SystemData` injects remote games after the disk scan.
- `ViewController::launch` downloads a remote game before launching it.
- `FileFilterIndex` adds a "Downloaded" filter.
- `GuiOnlineServices` (**ACCOUNTS & SERVICES** in the main menu) opens the RomM settings, with the integration switch.
- `GuiGameOptions` offers "Download from RomM" and turns a deleted game back
  into a remote game.
- `SystemData::loadConfig` applies the RomM collections before ES loads its
  collections.
- `FileData::launchGame` queues a play session for RomM games, and syncs the
  game's saves after the session.
- `ViewController::launch` synchronizes saves before a RomM game starts and
  asks the player when both sides changed.
- `RommSync` flushes the play session queue after each synchronization, starts
  a background save sync when the setting is enabled, and stores the firmware
  list.
- `ViewController::launch` downloads missing BIOS files from RomM before ES
  runs its own BIOS check, using `batocera-systems` when it is available and
  the RomM firmware list of the game's system otherwise.

## Security

- The token is stored in a 0600 file, never in `es_settings.cfg`.
- HTTPS certificates are verified by default; a self-signed certificate is an
  explicit opt-in.
- The token is only sent to the configured RomM server. External media URLs are
  not fetched.
- Pairing requests the read scopes and the write scopes used by play sessions
  and save sync (`assets.write`, `devices.read`, `devices.write`). A device
  paired before these features were added must be paired again.

## Phases

1. **Foundation**: settings, credentials, client, pairing, QR code, menu entry.
2. **Library**: platform mapping, pagination, snapshots, remote games,
   covers, "Downloaded" filter.
3. **Downloads**: single-file and multi-file games, progress, cancel,
   download-then-launch, delete -> remote.
4. **Media and collections**: full media cache, favorites, collections,
   play time.
5. **Saves and states**: RomM 5.4 device-sync negotiation, battery saves,
   save states from `es_savestates.cfg`, conflicts, backups.
6. **BIOS and polish**: firmware list and downloads, translations, unit tests,
   documentation, packaging checks. Implemented.

## Testing

- Unit tests for URL normalization, platform mapping, snapshot round-trips,
  filename sanitization, and BIOS report/firmware matching.
- Integration against a local RomM 5.4.1 container with a small library.
- Manual matrix: HTTP and HTTPS/self-signed, large library, multi-disc games,
  offline server, revoked token, firmware download and the launch BIOS check.

## Save layout

Save sync is opt-in (**SYNC SAVES** in the RomM settings). The files it follows
are:

- `libretro` / `retroarch`: `<saves>/<system>/<rom stem>` with the usual battery
  extensions (`.srm`, `.sav`, `.rtc`, `.eep`, `.sra`, `.fla`, `.mpk`, `.mcr`,
  `.brm`, `.bkr`, `.bcr`). Several files are packed into a deterministic zip.
- `melonds`: `<saves>/nds/<rom stem>.sav`.
- `mame`: the `<saves>/mame/nvram/<rom stem>/` folder.

Save states are read through `es_savestates.cfg` (the same configuration ES-RE
uses for its save-state menu), with one RomM slot per state slot
(`state-auto`, `state-0`, ...). Emulators without a battery-save rule or a
save-state configuration are left alone.

A save is paired on `(rom_id, slot)` and the emulator: the battery slot is
`battery`; a state slot is `state-<slot>`. A device that has never listed a
save still receives the server's saves for the ROMs installed on it. When both
the local file and the server save changed since the last synchronization,
ES-RE asks whether to use the cloud save or keep the local one. The local file
is copied to `save-backups/` before being replaced or deleted.

## Firmware

The RomM settings screen has a **BIOS** menu:

- **FIRMWARE AVAILABLE** counts the files in the last synchronization.
- **DOWNLOAD ALL ROMM FIRMWARE** copies every firmware file RomM offers into
  `$XDG_DATA_HOME/emulationstation/bios`.
- **DOWNLOAD MISSING BIOS** uses `batocera-systems` to find the files ES-RE
  expects and downloads the matching RomM firmware by checksum or file name.
  Where `batocera-systems` is not installed, it instead downloads every RomM
  firmware file that is absent from the BIOS folder. It reports how many were
  downloaded, how many RomM does not have, and how many failed.

The launch check (**CHECK BIOS FILES BEFORE RUNNING A GAME**) uses the same
list: with `batocera-systems` it checks the files ES-RE expects, otherwise the
RomM firmware for the game's system. Missing files are downloaded from RomM
before the game starts.
