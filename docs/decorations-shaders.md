# Decorations and shaders

ES-RE only exposes an option when the selected emulator can honour it.

## Decorations

The **DECORATION SET** option is a RetroArch feature. `RetroArchGenerator`
turns a set into a RetroArch input overlay and adjusts the viewport. The
following emulators do not have a native full-screen overlay API and therefore
do not expose decorations:

- PCSX2
- Dolphin

PCSX2 and Dolphin state files can still be loaded; this restriction only
concerns bezels. A future windowed-bezel or vkBasalt backend can add support
without changing the feature names.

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
