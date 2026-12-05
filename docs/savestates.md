# Save states

ES-RE lists the save states of the selected game, not every file in the
emulator's folder. The state directory and the file name format are described
by `es_savestates.cfg`. When that file is absent, ES-RE ships built-in layouts
for RetroArch, PCSX2, DuckStation, PPSSPP, Dolphin, Mupen64Plus and Azahar.

## RetroArch / libretro

`<saves>/<system>/<rom>.state<slot>` and the autosave
`<rom>.state.auto`.

## PCSX2

Directory: `<saves>/ps2/pcsx2/sstates/`

Files: `<serial> (<crc>).<slot>.p2s`, for example
`SLUS-21423 (7EA439F5).00.p2s`.

The game serial is read from `SYSTEM.CNF` inside an ISO or a raw BIN image.
CHD, CSO and zipped PS2 images are not indexed yet; they still launch, but
their save states are not listed.

## DuckStation

Directory: `<saves>/psx/duckstation/`

Files: `<serial>_<slot>.sav` and `<serial>_resume.sav` for the state written
on exit, for example `SLUS-00594_1.sav`. The serial is read from `SYSTEM.CNF`
inside an ISO or a raw 2352-byte BIN image; CHD, CUE and PBP images still
launch, but their save states are not listed.

## PPSSPP

Directory: `<saves>/psp/PPSSPP_STATE/`

Files: `<DISC_ID>_<DISC_VERSION>_<slot>.ppst`, for example
`ULUS10041_1.00_0.ppst`, with a JPEG screenshot next to it. The disc ID and
version are read from `PSP_GAME/PARAM.SFO` inside an ISO. CSO and CHD images
still launch, but their save states are not listed.

## Mupen64Plus

Directory: `<saves>/n64/`

Mupen64Plus has two naming modes:

- `<goodname truncated to 32 bytes>-<first 8 MD5 characters>.st<slot>`, the
  default (`SaveFilenameFormat=1`), for example
  `Super Mario 64 (E) (M3) [!]-45676429.st1`;
- `<internal ROM name>.st<slot>` in the older `SaveFilenameFormat=0` mode.

The good name and MD5 come from `mupen64plus.ini` in the BIOS folder
(`Mupen64plus/mupen64plus.ini`). Unknown ROMs use the internal name followed
by ` (unknown rom)`, like Mupen64Plus itself. Both state formats are indexed.

## Azahar

Directory: `<saves>/3ds/azahar-emu/states/`

Files: `<program ID>.<slot, two digits>.cst`, for example
`00040000000EC400.01.cst`. The 16-hex program ID is read from the NCSD
partition or the NCCH header of `.3ds`, `.cci`, `.cxi` and `.app` images.
Slot 0 is Azahar's quick slot.

Azahar has no command-line option for a state file. When a state is selected,
ES-RE updates its CST header timestamp so it becomes the newest slot, then
sends **Ctrl+V** after the game starts (or **Ctrl+F2** for the quick slot) to
load it. `.cia` images still launch but their states are not listed.

## Dolphin

Directory: `<saves>/dolphin/StateSaves/`

Files: `<GameID>.s<slot>` and `<GameID>.sav` for the quick slot. The GameID is
read from the disc header of ISO/GCM images and from the uncompressed header
stored in RVZ/WIA images. GCZ, CISO and WBFS images are not indexed yet.

## Screenshots and copying

When an emulator does not write a PNG next to the state, the state card uses
the game artwork. Copying a state to another slot keeps the game key and, for
PCSX2, the CRC part of the file name.

## Overriding the layouts

Create `~/.config/emulationstation/es_savestates.cfg` to describe other
emulators. The `gameKey` element accepts `rom`, `dolphin`, `ps2`, `ps1`,
`psp`, `n64prefix`, `n64name` or `3ds`; the file pattern accepts
`{{romfilename}}`, `{{gamekey}}`, `{{ps2serial}}`, `{{ps1serial}}`,
`{{pspprefix}}`, `{{n64prefix}}`, `{{n64name}}`, `{{3dsprogramid}}`,
`{{dolphinid}}`, `{{crc}}`, `{{slot}}`, `{{slot0}}`, `{{slot00}}` and
`{{slot2d}}`. `romGroup`, `slotGroup` and
`extraGroup` select the regex groups used for the game key, slot and extra
file component (the PCSX2 CRC).
