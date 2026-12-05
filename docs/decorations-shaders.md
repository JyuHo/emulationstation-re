# Decorations and shaders

ES-RE only exposes an option when the selected emulator can honour it.

## Decorations

The **DECORATION SET** option is a RetroArch feature. `RetroArchGenerator`
turns a set into a RetroArch input overlay. PCSX2 and Dolphin do not have a
native full-screen overlay API, so the menu does not offer them a decoration
set yet.

The experimental X11 overlay below is the first standalone backend. PCSX2 and
Dolphin state files can still be loaded; this restriction only concerns
bezels. Native Wayland layer-shell and vkBasalt remain future work.

### Standalone bezel overlay (experimental, X11 only)

PCSX2 and Dolphin can use an external X11 overlay instead of a native
RetroArch-style overlay. ES creates a borderless, click-through window over
the full-screen game and draws the selected set's PNG; the game must use the
same aspect ratio as the bezel cutout.

ES-RE bundles Batocera's `default_standalone` set (the same files as
[batocera-bezel](https://github.com/batocera-linux/batocera-bezel)). **AUTO**
uses it for standalone systems, then `thebezelproject` for per-game bezels.
The `.info` files are kept with the set for the 4:3 viewport.

It is disabled by default while it is being tested. Enable it for a test run:

```sh
ES_RE_X11_BEZEL=1 emulationstation
```

Then install a set for the system (The Bezel Project does this from the content
menu) or set `<system>.bezel` in the configuration. The overlay needs X11 or
Xwayland and a compositor. It does not work in Steam Deck Game Mode / a
pure gamescope session, nor on KMS/DRM builds without X11.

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
