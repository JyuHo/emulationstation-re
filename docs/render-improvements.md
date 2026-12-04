# Rendering improvements

This branch adds a set of rendering features to EmulationStation-RE. They are
all optional for themes or settings; existing themes keep their current look.

## Text

### Single-pass outline and shadow

`glowColor` / `glowSize` now render through `resources/shaders/text-outline.glsl`
instead of drawing the whole text cache 4 to 8N+1 times. A constant-size glow
costs one extra draw per glyph atlas instead of up to 25 full-text draws.

`glowOffset` is still a real offset shadow: the glyph geometry is translated and
drawn once, so shadows are crisp and do not sample neighbouring glyphs in the
font atlas.

New theme property:

* `letterSpacing` - extra pixels between glyphs of a `text` element.

FreeType now uses light hinting and pair kerning for the normal glyph path.

### Complex scripts (HarfBuzz)

When `libharfbuzz` is available at build time (`HAVE_HARFBUZZ`), lines that are
entirely in Arabic script are shaped by HarfBuzz instead of only being reordered
by FriBidi. This fixes the disconnected letters that plain bidi reordering
produces. Persian/Urdu use the same path. Mixed Arabic + Latin lines deliberately
stay on the FriBidi path until a full bidi run splitter is added.

If HarfBuzz is not installed, CMake builds the previous glyph path and prints a
message; HarfBuzz is not a hard dependency.

### Subpixel positioning (experimental)

The developer settings include **SUBPIXEL TEXT**. It keeps fractional glyph
positions instead of snapping them to whole pixels. This makes scrolling and
marquee text smoother, at the cost of a slightly softer edge; it is off by
default.

## Rectangles

`rectangle` elements can now use:

* `colorEnd` + `gradientType` (`horizontal` or `vertical`) for a gradient fill.
* `innerShadowSize` / `innerShadowColor`.
* `outerShadowSize` / `outerShadowColor`.

These use the existing `border.glsl` shader, so they work with `roundCorners`
and need no image assets.

## Backdrop blur

`Window` applies a 5-pass Kawase blur to the current framebuffer before a
`GuiMsgBox` or popup is drawn. It is controlled by the **BLUR MENU BACKGROUND**
developer setting (on by default).

The glass page of the demo applies the same filter to the framebuffer. The
control center is a transparent ES window over the emulator, so blurring the
game itself would require a compositor/window capture, which is outside the GL
renderer; the control center keeps its translucent panel.

## View transitions

Pushing or popping a GUI starts a 160 ms fade from black. It is controlled by
**VIEW TRANSITIONS**, and is skipped while the renderer is probing a frame so
`RenderOnDemand` still works.

## Performance and diagnostics

* The FPS overlay now includes draw calls, quads, single-quad and indexed draw
  counts.
* **RENDER ON DEMAND**, **VIDEO PREVIEWS**, **ECO MODE**, **BLUR MENU
  BACKGROUND**, **VIEW TRANSITIONS** and **SUBPIXEL TEXT** are exposed in the
  frontend developer settings.
* **ECO MODE** stops video previews and caps the UI at 30 fps.
* `F12` saves a PNG to the screenshots directory.

## Render demo

```sh
./build/emulationstation --windowed --resolution 1280 720 \
  --render-demo-capture /tmp/es-render
```

The demo walks four pages, writes one PNG per page and exits. Without the
capture argument, `--render-demo` opens the same pages interactively and cycles
them every nine seconds.

![Text rendering](render-improvements/text.png)
![Shapes and effects](render-improvements/shapes.png)
![Frosted glass](render-improvements/glass.png)
![Render stats](render-improvements/stats.png)

## Known limits

* The 4K internal UI render scale (render at 1080p and upscale) needs a
  full-frame offscreen pass and is not part of this branch yet.
* Arabic shaping is limited to Arabic-script lines without Latin letters or
  ASCII digits. A full bidi + font-run itemizer is the next step for mixed text.
* Animated theme background shaders remain cached once; making them animate
  would defeat `RenderOnDemand` unless explicitly enabled.
