# Decorations and shaders

ES-RE only exposes an option when the selected emulator can honour it.

## Decorations

The **DECORATION SET** option is a RetroArch feature. `RetroArchGenerator`
turns a set into a RetroArch input overlay. PCSX2 and Dolphin do not have a
native full-screen overlay API, so ES-RE uses an external overlay for them.
The option is shown in their settings when the overlay backend is available.

vkBasalt remains future work.

### Standalone bezel overlay (experimental)

PCSX2 and Dolphin can use an external overlay instead of a native
RetroArch-style overlay. ES draws the selected set's PNG over the full-screen
game; the game must use the same aspect ratio as the bezel cutout.

- On Wayland, the `es-bezel-overlay` helper uses the wlr-layer-shell protocol
  and an empty input region. It works with KWin, wlroots compositors and
  gamescope; the helper is built when `wayland-client` and `libpng` are
  available.
- On X11/Xwayland, ES uses an override-redirect, click-through window.

ES-RE bundles Batocera's `default_standalone` set (the same files as
[batocera-bezel](https://github.com/batocera-linux/batocera-bezel)). **AUTO**
uses it for standalone systems, then `thebezelproject` for per-game bezels.
The `.info` files are kept with the set for the 4:3 viewport.

It is enabled by default on Wayland and X11 sessions. Use **NONE** in
**DECORATION SET** to disable it for a system or game, or start ES-RE with
`ES_RE_STANDALONE_BEZEL=0` for a session without it:

```sh
ES_RE_STANDALONE_BEZEL=0 emulationstation
```

`ES_RE_STANDALONE_BEZEL=1` forces it on. The older `ES_RE_X11_BEZEL` name is
still accepted.

Install a set for the system (The Bezel Project does this from the content
menu) or choose one in **DECORATION SET**. A compositor is required. KMS/DRM
builds without Wayland or X11 ignore the overlay; Steam Deck Game Mode can use
it when gamescope exposes the layer-shell protocol.

### Selecting a set

- **AUTO** uses the first set that has an overlay for the game, then for its
  system: `default`, `default_unglazed`, then `thebezelproject`.
- **NONE** disables decorations.
- A named set uses that set only.

The Bezel Project installer selects `thebezelproject` for the system after a
successful install, unless another set was already chosen. A per-system or
per-game choice overrides the global setting. User decoration sets take
precedence over a system set with the same name.

### Aspect ratio

The Bezel Project draws its transparent cutout for the emulated system's own
ratio (4:3 consoles, 3:2 Game Boy Advance, 16:9 PSP...). With decorations on
and no explicit **GAME ASPECT RATIO**, RetroArch uses the core-provided ratio.
An explicit ratio still wins, so the player can force 4:3 or 16:9 even when a
bezel is active.

## Shaders

### RetroArch

**SHADER SET** selects a `.slangp`/`.glslp` preset from the user or system
shader folders.

### PCSX2

**SHADER SET** maps to PCSX2's built-in `TVShader`:

| Option | Value |
| --- | --- |
| None | 0 |
| Scanlines | 1 |
| Diagonal filter | 2 |
| Triangular filter | 3 |
| Wave filter | 4 |
| Lottes CRT | 5 |
| 4xRGSS | 6 |
| NxAGSS | 7 |

### Dolphin

**POST-PROCESSING SHADER** writes `[Enhancements] PostProcessingShader` in
`GFX.ini` and installs the shader in `<config>/dolphin/Shaders`:

| Option | Shader |
| --- | --- |
| None | no post-processing |
| Scanlines | `es-scanlines.glsl` |
| CRT | `es-crt.glsl` |

Custom Dolphin shaders can be placed in the same folder and selected by name
in the Dolphin configuration. If **POST-PROCESSING SHADER** is not set, ES-RE
leaves the shader already configured in `GFX.ini` untouched; choosing **None**
removes it.
