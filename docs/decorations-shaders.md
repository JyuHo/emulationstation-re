# Decorations and shaders

ES-RE only exposes an option when the selected emulator can honour it.

## Decorations

The **DECORATION SET** option is a RetroArch feature. `RetroArchGenerator`
turns a set into a RetroArch input overlay. The following emulators do not have
a native full-screen overlay API and therefore do not expose decorations:

- PCSX2
- Dolphin

PCSX2 and Dolphin state files can still be loaded; this restriction only
concerns bezels. A future windowed-bezel or vkBasalt backend can add support
without changing the feature names.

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
