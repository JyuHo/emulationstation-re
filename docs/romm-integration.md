# RomM integration

RomM is a self-hosted ROM manager. This document describes how EmulationStation-RE
connects to it as a client. The integration is opt-in and read-only for the first
phase: ES-RE never modifies the RomM library.

## Scope

The first milestone is the MVP:

- pair this device with a RomM 5.4+ server;
- synchronize the RomM library into a local snapshot;
- show RomM games that are not on the device yet, with their cover art;
- download a game, then launch it through the normal ES-RE launcher.

Not in the MVP:

- save files and save states (separate design, see below);
- BIOS/firmware checks;
- RomM collections and favorites;
- play sessions;
- the server install queue.

## Current state

- Phase 1 (connection, credentials and pairing) is implemented.
- Phase 2 (library synchronization, platform mapping, remote game entries,
  on-demand covers and the "Downloaded" filter) is implemented.
- Phase 3 (downloads) is implemented: single-file and multi-file games,
  progress and cancellation, cover placed next to the downloaded rom, and
  local deletion turning the entry back into a cloud game.
- Phase 4 (full media cache, collections and play time) is next.

The library synchronization is a full sync with pagination. It writes one
snapshot per system and leaves the running game lists untouched until the next
load or **APPLY LIBRARY CHANGES**. Covers are fetched on demand for the selected
remote game and cached per server.

## Compatibility

The MVP targets **RomM 5.4.x**:

- device pairing: `POST /api/auth/device/init` and `/api/auth/device/token`;
- library: `/api/platforms`, `/api/roms`, `/api/collections`, `/api/firmware`;
- downloads: `/api/roms/{id}/content/{file_name}`;
- media: the resource paths returned by the API.

RomM 5.4 also exposes the stable device-sync protocol (`/api/sync/negotiate`,
`/api/saves`) for a later save-sync phase. It does **not** expose
`/api/channels` or `/api/snapshots`; those belong to the 5.5 development
branch. Save support must therefore be designed against the 5.4 protocol, not
ported from the 5.5 snapshot code.

## Architecture

```text
RomM server
    |
    | HTTP API (read-only)
    v
RommClient / RommAuth          network, pairing, token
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
| Downloaded game marker | `$XDG_STATE_HOME/emulationstation/romm/` |

The cache is disposable. Removing it only forces a full synchronization.

### Modules

- `RommConfig`: settings, credentials and paths.
- `RommClient`: synchronous JSON/download client over `HttpReq`.
- `RommAuth`: heartbeat, device pairing and pairing codes.
- `RommSync`: incremental library synchronization (phase 2).
- `RommCatalog`: snapshot parsing and injection into `SystemData` (phase 2).
- `RommDownloader`: ROM download and multi-file layout (phase 3).
- `RommMedia`: media table and cache (phase 3).
- `GuiRommSettings`, `GuiRommPairing`, `GuiRommDownload`: UI (phases 1-3).

## Integration points

- `FileData::isRemote()` marks a game that exists in RomM but not on disk.
- `SystemData::loadConfig` prepares the catalog before systems are built.
- `SystemData` injects remote games after the disk scan.
- `ViewController::launch` downloads a remote game before launching it.
- `FileFilterIndex` adds a "Downloaded" filter.
- `GuiMenu` adds the RomM entry and the integration switch.
- `GuiGameOptions` offers "Download from RomM" and turns a deleted game back
  into a remote game.

## Security

- The token is stored in a 0600 file, never in `es_settings.cfg`.
- HTTPS certificates are verified by default; a self-signed certificate is an
  explicit opt-in.
- The token is only sent to the configured RomM server. External media URLs are
  not fetched.
- The MVP requests read-only scopes; write scopes are added when a feature
  needs them.

## Phases

1. **Foundation (this branch)**: settings, credentials, client, pairing,
   QR code, menu entry.
2. **Library**: platform mapping, pagination, snapshots, remote games,
   covers, "Downloaded" filter.
3. **Downloads**: single-file and multi-file games, progress, cancel,
   download-then-launch, delete -> remote.
4. **Media and collections**: full media cache, favorites, collections,
   play time.
5. **Saves and states**: design against the RomM 5.4 device-sync protocol.
6. **BIOS and polish**: firmware checks, translations, documentation,
   packaging tests.

## Testing

- Unit tests for URL normalization, platform mapping, snapshot round-trips and
  filename sanitization.
- Integration against a local RomM 5.4.1 container with a small library.
- Manual matrix: HTTP and HTTPS/self-signed, large library, multi-disc games,
  offline server, revoked token.
