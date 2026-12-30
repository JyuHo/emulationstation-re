//! The rendering demo screen: what its four pages hold, how long they stay, and the texts of the
//! statistics page.

/// The number of pages of the demo.
pub const PAGE_COUNT: usize = 4;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum FontKind {
    Title,
    Big,
    Body,
    Small,
    BigThreeQuarter,
    BigSixtyFive,
}

/// A text of one page. The positions and sizes are parts of the screen.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct TextDef {
    pub page: u8,
    pub text: &'static str,
    pub x: f32,
    pub y: f32,
    pub width: f32,
    pub height: f32,
    pub font: FontKind,
    pub color: u32,
    pub glow_color: u32,
    pub glow_size: u32,
    pub has_glow_offset: bool,
    pub glow_offset: [f32; 2],
    pub letter_spacing: f32,
    pub auto_scroll_vertical: bool,
    pub is_stats: bool,
}

#[allow(clippy::too_many_arguments)]
const fn text(
    page: u8,
    text: &'static str,
    x: f32,
    y: f32,
    width: f32,
    height: f32,
    font: FontKind,
    color: u32,
) -> TextDef {
    TextDef {
        page,
        text,
        x,
        y,
        width,
        height,
        font,
        color,
        glow_color: 0,
        glow_size: 0,
        has_glow_offset: false,
        glow_offset: [0.0, 0.0],
        letter_spacing: 0.0,
        auto_scroll_vertical: false,
        is_stats: false,
    }
}

const fn glow(mut def: TextDef, color: u32, size: u32) -> TextDef {
    def.glow_color = color;
    def.glow_size = size;
    def
}

const fn offset(mut def: TextDef, x: f32, y: f32) -> TextDef {
    def.has_glow_offset = true;
    def.glow_offset = [x, y];
    def
}

const fn spaced(mut def: TextDef, spacing: f32) -> TextDef {
    def.letter_spacing = spacing;
    def
}

const fn scrolling(mut def: TextDef) -> TextDef {
    def.auto_scroll_vertical = true;
    def
}

const fn stats(mut def: TextDef) -> TextDef {
    def.is_stats = true;
    def
}

const WHITE: u32 = 0xFFFF_FFFF;
const BODY_GREY: u32 = 0xA0A6_B8FF;
const VIOLET: u32 = 0x8B5C_F6FF;

/// All the texts of the demo, in the order in which they are added.
pub const TEXTS: &[TextDef] = &[
    // Page 0: text rendering
    text(0, "TEXT RENDERING", 0.06, 0.08, 0.86, 0.0, FontKind::Title, WHITE),
    text(
        0,
        "Single-pass outline, shadow, letter spacing and shaped Arabic.",
        0.06,
        0.15,
        0.86,
        0.0,
        FontKind::Body,
        BODY_GREY,
    ),
    glow(
        text(
            0,
            "OUTLINE / GLOW",
            0.08,
            0.27,
            0.86,
            0.0,
            FontKind::Big,
            WHITE,
        ),
        0x8B5C_F6FF,
        5,
    ),
    offset(
        glow(
            text(
                0,
                "OFFSET SHADOW",
                0.08,
                0.39,
                0.86,
                0.0,
                FontKind::Big,
                WHITE,
            ),
            0x7C3A_EDFF,
            3,
        ),
        20.0,
        20.0,
    ),
    spaced(
        text(
            0,
            "LETTER SPACING",
            0.08,
            0.51,
            0.86,
            0.0,
            FontKind::BigThreeQuarter,
            WHITE,
        ),
        5.0,
    ),
    text(
        0,
        "ARABIC / HARFBUZZ SHAPING",
        0.08,
        0.64,
        0.86,
        0.0,
        FontKind::Small,
        VIOLET,
    ),
    glow(
        text(
            0,
            "مرحبا بكم في عالم الألعاب",
            0.08,
            0.69,
            0.86,
            0.0,
            FontKind::Big,
            WHITE,
        ),
        0x22D3_EEFF,
        2,
    ),
    text(
        0,
        "The Arabic line is shaped by HarfBuzz, not just reordered by FriBidi.",
        0.08,
        0.80,
        0.86,
        0.0,
        FontKind::Small,
        BODY_GREY,
    ),
    scrolling(text(
        0,
        "Vertical auto-scroll uses the R8 glyph atlas and must stay white, not red.",
        0.08,
        0.87,
        0.55,
        0.08,
        FontKind::Small,
        WHITE,
    )),
    // Page 1: shapes and effects
    text(
        1,
        "SHAPES & EFFECTS",
        0.06,
        0.08,
        0.86,
        0.0,
        FontKind::Title,
        WHITE,
    ),
    text(
        1,
        "Rounded rectangles with gradients and inner/outer shadows.",
        0.06,
        0.15,
        0.86,
        0.0,
        FontKind::Body,
        BODY_GREY,
    ),
    text(
        1,
        "GRADIENT + OUTER SHADOW",
        0.10,
        0.31,
        0.35,
        0.0,
        FontKind::Body,
        WHITE,
    ),
    text(
        1,
        "INNER SHADOW + BORDER",
        0.57,
        0.31,
        0.33,
        0.0,
        FontKind::Body,
        WHITE,
    ),
    text(
        1,
        "These effects reuse border.glsl and need no extra image assets.",
        0.07,
        0.68,
        0.86,
        0.0,
        FontKind::Small,
        BODY_GREY,
    ),
    // Page 2: frosted glass
    text(
        2,
        "FROSTED GLASS",
        0.06,
        0.08,
        0.86,
        0.0,
        FontKind::Title,
        WHITE,
    ),
    text(
        2,
        "The live screen behind this panel is blurred with a 5-pass Kawase filter.",
        0.06,
        0.15,
        0.60,
        0.0,
        FontKind::Body,
        0xE0E4_F0FF,
    ),
    text(
        2,
        "CONTROL CENTER STYLE",
        0.16,
        0.40,
        0.48,
        0.0,
        FontKind::BigSixtyFive,
        WHITE,
    ),
    text(
        2,
        "Blur is computed from the current framebuffer and cached by the\non-demand renderer when the overlay is static.",
        0.16,
        0.47,
        0.48,
        0.16,
        FontKind::Body,
        0xC8CE_DCFF,
    ),
    // Page 3: render statistics
    text(
        3,
        "RENDER STATS",
        0.06,
        0.08,
        0.86,
        0.0,
        FontKind::Title,
        WHITE,
    ),
    text(
        3,
        "Live counters from the GL3/GLES3 renderer.",
        0.06,
        0.15,
        0.86,
        0.0,
        FontKind::Body,
        BODY_GREY,
    ),
    stats(text(
        3,
        "",
        0.07,
        0.24,
        0.86,
        0.50,
        FontKind::Body,
        0xE0E4_F0FF,
    )),
    text(
        3,
        "F12 saves a PNG in the screenshots directory.",
        0.07,
        0.86,
        0.86,
        0.0,
        FontKind::Small,
        VIOLET,
    ),
    // Header of every page
    text(
        0,
        "RENDER LAB  •  1/4",
        0.04,
        0.035,
        0.86,
        0.0,
        FontKind::Small,
        VIOLET,
    ),
    text(
        1,
        "RENDER LAB  •  2/4",
        0.04,
        0.035,
        0.86,
        0.0,
        FontKind::Small,
        VIOLET,
    ),
    text(
        2,
        "RENDER LAB  •  3/4",
        0.04,
        0.035,
        0.86,
        0.0,
        FontKind::Small,
        VIOLET,
    ),
    text(
        3,
        "RENDER LAB  •  4/4",
        0.04,
        0.035,
        0.86,
        0.0,
        FontKind::Small,
        VIOLET,
    ),
];

#[derive(Clone, Copy, Debug, PartialEq)]
pub enum PropertyValue {
    Int(u32),
    Float(f32),
    Text(&'static str),
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct RectProp {
    pub name: &'static str,
    pub value: PropertyValue,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct RectDef {
    pub page: u8,
    pub x: f32,
    pub y: f32,
    pub width: f32,
    pub height: f32,
    pub properties: &'static [RectProp],
}

const GRADIENT: &[RectProp] = &[
    RectProp {
        name: "color",
        value: PropertyValue::Int(0x5B2E_FFE6),
    },
    RectProp {
        name: "colorEnd",
        value: PropertyValue::Int(0x00C2_FFE6),
    },
    RectProp {
        name: "gradientType",
        value: PropertyValue::Text("horizontal"),
    },
    RectProp {
        name: "roundCorners",
        value: PropertyValue::Float(22.0),
    },
    RectProp {
        name: "borderSize",
        value: PropertyValue::Float(1.0),
    },
    RectProp {
        name: "borderColor",
        value: PropertyValue::Int(0xFFFF_FF40),
    },
    RectProp {
        name: "outerShadowSize",
        value: PropertyValue::Float(14.0),
    },
    RectProp {
        name: "outerShadowColor",
        value: PropertyValue::Int(0x0000_0090),
    },
];

const INNER: &[RectProp] = &[
    RectProp {
        name: "color",
        value: PropertyValue::Int(0xFFFF_FF12),
    },
    RectProp {
        name: "roundCorners",
        value: PropertyValue::Float(22.0),
    },
    RectProp {
        name: "borderSize",
        value: PropertyValue::Float(1.0),
    },
    RectProp {
        name: "borderColor",
        value: PropertyValue::Int(0xFFFF_FF50),
    },
    RectProp {
        name: "innerShadowSize",
        value: PropertyValue::Float(16.0),
    },
    RectProp {
        name: "innerShadowColor",
        value: PropertyValue::Int(0x0000_00C0),
    },
    RectProp {
        name: "outerShadowSize",
        value: PropertyValue::Float(8.0),
    },
    RectProp {
        name: "outerShadowColor",
        value: PropertyValue::Int(0x0000_0060),
    },
];

const GLASS: &[RectProp] = &[
    RectProp {
        name: "color",
        value: PropertyValue::Int(0xFFFF_FF10),
    },
    RectProp {
        name: "roundCorners",
        value: PropertyValue::Float(24.0),
    },
    RectProp {
        name: "borderSize",
        value: PropertyValue::Float(1.0),
    },
    RectProp {
        name: "borderColor",
        value: PropertyValue::Int(0xFFFF_FF60),
    },
    RectProp {
        name: "innerShadowSize",
        value: PropertyValue::Float(10.0),
    },
    RectProp {
        name: "innerShadowColor",
        value: PropertyValue::Int(0x0000_0040),
    },
];

/// The rectangles of the demo, in the order in which they are added.
pub const RECTS: &[RectDef] = &[
    RectDef {
        page: 1,
        x: 0.07,
        y: 0.26,
        width: 0.41,
        height: 0.34,
        properties: GRADIENT,
    },
    RectDef {
        page: 1,
        x: 0.54,
        y: 0.26,
        width: 0.39,
        height: 0.34,
        properties: INNER,
    },
    RectDef {
        page: 2,
        x: 0.12,
        y: 0.34,
        width: 0.55,
        height: 0.38,
        properties: GLASS,
    },
];

/// The size of a font of the demo, in pixels.
pub fn font_size(kind: FontKind, height: f32) -> i32 {
    let title = 28.0_f32.max(height * 0.058) as i32;
    let big = 24.0_f32.max(height * 0.070) as i32;
    let body = 16.0_f32.max(height * 0.034) as i32;
    let small = 13.0_f32.max(height * 0.024) as i32;
    match kind {
        FontKind::Title => title,
        FontKind::Big => big,
        FontKind::Body => body,
        FontKind::Small => small,
        FontKind::BigThreeQuarter => (big as f32 * 0.75) as i32,
        FontKind::BigSixtyFive => (big as f32 * 0.65) as i32,
    }
}

/// The texts of the statistics page.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Stats {
    pub quads: u64,
    pub draws: u64,
    pub single_quad_draws: u64,
    pub indexed_draws: u64,
    pub pbo_uploads: u64,
    pub render_on_demand: bool,
    pub video_previews: bool,
    pub menu_backdrop_blur: bool,
    pub eco_mode: bool,
}

fn yes_no(value: bool) -> &'static str {
    if value {
        "on"
    } else {
        "off"
    }
}

pub fn stats_text(stats: &Stats, driver: &[u8], screenshots: &[u8]) -> Vec<u8> {
    let head = format!(
        "Draw calls: {}     Quads: {}     Single-quad: {}     Indexed: {}\nPBO uploads: {}\n\nRender on demand: {}     Video previews: {}\nBackdrop blur: {}     Eco mode: {}\n\nRenderer: ",
        stats.draws,
        stats.quads,
        stats.single_quad_draws,
        stats.indexed_draws,
        stats.pbo_uploads,
        yes_no(stats.render_on_demand),
        yes_no(stats.video_previews),
        yes_no(stats.menu_backdrop_blur),
        yes_no(stats.eco_mode),
    );
    [head.as_bytes(), driver, b"\nScreenshots: ", screenshots].concat()
}

/// The name of the picture of a page.
pub fn capture_name(page: i32) -> Vec<u8> {
    let name = match page {
        0 => "text",
        1 => "shapes",
        2 => "glass",
        3 => "stats",
        _ => "unknown",
    };
    format!("page-{}-{name}.png", page + 1).into_bytes()
}

/// What one frame of the demo asks the screen to do.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(C)]
pub struct Update {
    pub stats_changed: bool,
    pub page_changed: bool,
    pub quit: bool,
}

/// The state of the demo: the page that is shown and how long it has been still.
#[derive(Clone, Debug, PartialEq)]
pub struct Demo {
    page: usize,
    has_capture_dir: bool,
    settled: f32,
    stats_elapsed: f32,
    capture_pending: bool,
    captured: bool,
}

impl Demo {
    pub fn new(has_capture_dir: bool) -> Self {
        Self {
            page: 0,
            has_capture_dir,
            settled: 0.0,
            stats_elapsed: 0.0,
            capture_pending: false,
            captured: false,
        }
    }

    pub fn page(&self) -> usize {
        self.page
    }

    /// Clamps the page to the existing ones and starts its wait again.
    pub fn set_page(&mut self, page: i32) -> u8 {
        self.page = page.clamp(0, PAGE_COUNT as i32 - 1) as usize;
        self.settled = 0.0;
        self.capture_pending = false;
        self.captured = false;
        self.page as u8
    }

    pub fn update(&mut self, delta: i32) -> Update {
        let mut result = Update::default();
        self.stats_elapsed += delta as f32;
        if self.page == 3 && self.stats_elapsed > 250.0 {
            self.stats_elapsed = 0.0;
            result.stats_changed = true;
        }

        self.settled += delta as f32;
        if !self.has_capture_dir {
            if self.settled > 9000.0 {
                self.set_page(((self.page + 1) % PAGE_COUNT) as i32);
                result.page_changed = true;
                result.stats_changed = true;
            }
        } else if !self.captured && !self.capture_pending && self.settled > 700.0 {
            self.capture_pending = true;
        } else if self.captured && self.settled > 450.0 {
            if self.page + 1 < PAGE_COUNT {
                self.set_page((self.page + 1) as i32);
                result.page_changed = true;
                result.stats_changed = true;
            } else {
                result.quit = true;
            }
        }
        result
    }

    pub fn capture_pending(&self) -> bool {
        self.capture_pending
    }

    /// The picture of the page was written: the next one waits a little less.
    pub fn captured(&mut self) {
        self.capture_pending = false;
        self.captured = true;
        self.settled = 0.0;
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn the_fonts_follow_the_screen() {
        assert_eq!(font_size(FontKind::Title, 720.0), 41);
        assert_eq!(font_size(FontKind::Big, 720.0), 50);
        assert_eq!(font_size(FontKind::Body, 720.0), 24);
        assert_eq!(font_size(FontKind::Small, 720.0), 17);
        assert_eq!(font_size(FontKind::BigThreeQuarter, 720.0), 37);
        assert_eq!(font_size(FontKind::BigSixtyFive, 720.0), 32);
        assert_eq!(font_size(FontKind::Title, 100.0), 28);
        assert_eq!(font_size(FontKind::Big, 100.0), 24);
        assert_eq!(font_size(FontKind::Body, 100.0), 16);
        assert_eq!(font_size(FontKind::Small, 100.0), 13);
        assert_eq!(font_size(FontKind::BigThreeQuarter, 100.0), 18);
        assert_eq!(font_size(FontKind::BigSixtyFive, 100.0), 15);
    }

    #[test]
    fn the_pages_have_their_texts_and_rectangles() {
        let pages = TEXTS.iter().map(|text| text.page).collect::<Vec<_>>();
        assert_eq!(pages.iter().filter(|page| **page == 0).count(), 10);
        assert_eq!(pages.iter().filter(|page| **page == 1).count(), 6);
        assert_eq!(pages.iter().filter(|page| **page == 2).count(), 5);
        assert_eq!(pages.iter().filter(|page| **page == 3).count(), 5);
        assert_eq!(TEXTS.iter().filter(|text| text.is_stats).count(), 1);
        assert_eq!(RECTS.len(), 3);
        assert_eq!(
            RECTS
                .iter()
                .map(|rect| (rect.page, rect.properties.len()))
                .collect::<Vec<_>>(),
            [(1, 8), (1, 8), (2, 6)]
        );
        assert_eq!(
            RECTS[1].properties[3],
            RectProp {
                name: "borderColor",
                value: PropertyValue::Int(0xFFFF_FF50)
            }
        );
        assert_eq!(TEXTS.iter().find(|text| text.is_stats).unwrap().text, "");
        assert_eq!(
            TEXTS
                .iter()
                .find(|text| text.letter_spacing > 0.0)
                .unwrap()
                .letter_spacing,
            5.0
        );
        assert!(TEXTS.iter().any(|text| text.auto_scroll_vertical));
    }

    #[test]
    fn the_demo_advances_every_nine_seconds() {
        let mut demo = Demo::new(false);
        assert_eq!(demo.page(), 0);
        assert_eq!(demo.update(9000), Update::default());
        let changed = demo.update(1);
        assert_eq!(
            changed,
            Update {
                stats_changed: true,
                page_changed: true,
                quit: false
            }
        );
        assert_eq!(demo.page(), 1);
        assert!(!demo.capture_pending());
        for page in 2..=3 {
            demo.update(9001);
            assert_eq!(demo.page(), page);
        }
        demo.update(9001);
        assert_eq!(demo.page(), 0);
        assert_eq!(demo.set_page(99), 3);
        assert_eq!(demo.set_page(-4), 0);
    }

    #[test]
    fn the_capture_walks_the_pages() {
        let mut demo = Demo::new(true);
        assert_eq!(demo.update(700), Update::default());
        assert!(!demo.capture_pending());
        demo.update(1);
        assert!(demo.capture_pending());
        assert_eq!(demo.update(1000), Update::default());
        demo.captured();
        assert!(!demo.capture_pending());
        assert_eq!(demo.update(450), Update::default());
        let next = demo.update(1);
        assert!(next.page_changed && next.stats_changed && !next.quit);
        assert_eq!(demo.page(), 1);
        for page in 2..=3 {
            demo.update(701);
            demo.captured();
            demo.update(451);
            assert_eq!(demo.page(), page);
        }
        demo.update(701);
        demo.captured();
        let end = demo.update(451);
        assert!(end.quit && !end.page_changed);
        assert_eq!(demo.page(), 3);
    }

    #[test]
    fn the_statistics_are_written_as_before() {
        assert_eq!(capture_name(0), b"page-1-text.png");
        assert_eq!(capture_name(1), b"page-2-shapes.png");
        assert_eq!(capture_name(2), b"page-3-glass.png");
        assert_eq!(capture_name(3), b"page-4-stats.png");
        assert_eq!(capture_name(9), b"page-10-unknown.png");

        let stats = Stats {
            quads: 12,
            draws: 3,
            single_quad_draws: 4,
            indexed_draws: 5,
            pbo_uploads: 6,
            render_on_demand: true,
            video_previews: false,
            menu_backdrop_blur: true,
            eco_mode: false,
        };
        let text = stats_text(&stats, b"GL3", b"/shots");
        assert_eq!(
            text,
            b"Draw calls: 3     Quads: 12     Single-quad: 4     Indexed: 5\nPBO uploads: 6\n\nRender on demand: on     Video previews: off\nBackdrop blur: on     Eco mode: off\n\nRenderer: GL3\nScreenshots: /shots"
        );
        let text = stats_text(&Stats::default(), b"", b"");
        assert_eq!(
            text,
            b"Draw calls: 0     Quads: 0     Single-quad: 0     Indexed: 0\nPBO uploads: 0\n\nRender on demand: off     Video previews: off\nBackdrop blur: off     Eco mode: off\n\nRenderer: \nScreenshots: "
        );
    }
}
