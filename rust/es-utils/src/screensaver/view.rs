//! The labels, the date and time, the decorations and the video fade of the screensaver views:
//! `GameScreenSaverBase`, `GameScreenSaverDecorations`, `ImageScreenSaver` and `VideoScreenSaver`.

use super::{replace_all, Host, DATE_TIME_UPDATE_INTERVAL};
use crate::json::{Json, Value};
use crate::pictures;
use crate::text;

/// How long the game name is shown at the start and at the end of a video, in milliseconds.
pub const SUBTITLE_DURATION: i32 = 4000;
/// The duration of the game name's fade, in milliseconds.
pub const SUBTITLE_FADE: i32 = 150;

/// The size of the screen, as `Renderer` gives it.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Screen {
    pub width: i32,
    pub height: i32,
    pub proportion: f32,
    pub is_vertical: bool,
}

/// A rectangle of the screen, as `Renderer::Rect`.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Rect {
    pub x: i32,
    pub y: i32,
    pub width: i32,
    pub height: i32,
}

/// Where a label is and how it is drawn.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct LabelPlan {
    pub present: bool,
    pub x: f32,
    pub y: f32,
    pub width: f32,
    pub height: f32,
    /// The size given to `Font::get` (object) or to `TextComponent::setFont` (path).
    pub font_size: i32,
    pub color: u32,
    pub glow_color: u32,
    pub glow_size: u32,
    /// The old code gives a `Font` object to these labels, and a path and size to the others.
    pub use_font_object: bool,
    /// 0 for `ALIGN_LEFT`, 1 for `ALIGN_CENTER`.
    pub horizontal: u8,
}

impl Default for LabelPlan {
    fn default() -> Self {
        Self {
            present: false,
            x: 0.0,
            y: 0.0,
            width: 0.0,
            height: 0.0,
            font_size: 0,
            color: 0,
            glow_color: 0,
            glow_size: 0,
            use_font_object: false,
            horizontal: 0,
        }
    }
}

/// The layout of a screensaver view: viewport, labels, decoration and marquee.
#[derive(Clone, Debug, PartialEq)]
pub struct GamePlan {
    pub viewport: Rect,
    pub date: LabelPlan,
    pub time: LabelPlan,
    pub game_label: LabelPlan,
    pub system_label: LabelPlan,
    pub has_decoration: bool,
    pub decoration_x: f32,
    pub decoration_y: f32,
    pub decoration_max_width: f32,
    pub decoration_max_height: f32,
    pub has_marquee: bool,
    pub marquee_x: f32,
    pub marquee_y: f32,
    pub marquee_max_width: f32,
    pub marquee_max_height: f32,
    pub decoration_path: Vec<u8>,
    pub marquee_path: Vec<u8>,
    pub game_text: Vec<u8>,
    pub system_text: Vec<u8>,
    pub font_path: Vec<u8>,
}

/// The place and resizing of an image or a video component.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct MediaPlan {
    pub x: f32,
    pub y: f32,
    pub width: f32,
    pub height: f32,
    /// True for `setMinSize` (stretch), false for `setMaxSize`.
    pub stretch: bool,
}

/// The labels and the time that a view draws.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct RenderPlan {
    pub viewport: Rect,
    pub show_marquee: bool,
    pub marquee_opacity: u8,
    pub show_game_label: bool,
    pub game_label_opacity: u8,
    pub show_system_label: bool,
    pub system_label_opacity: u8,
    pub show_decoration: bool,
    pub decoration_opacity: u8,
    pub show_date: bool,
    pub date_opacity: u8,
    pub show_time: bool,
    pub time_opacity: u8,
    pub debug_rect: bool,
    pub debug_color: u32,
}

/// The date and time labels that changed.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct DateUpdate {
    pub changed: bool,
    pub date: Vec<u8>,
    pub time: Vec<u8>,
}

/// `GameScreenSaverBase`, with the video fade of `VideoScreenSaver`.
pub struct GameSaver {
    opacity: u8,
    viewport: Rect,
    date: LabelPlan,
    time: LabelPlan,
    game_label: LabelPlan,
    system_label: LabelPlan,
    has_decoration: bool,
    decoration_x: f32,
    decoration_y: f32,
    decoration_max_width: f32,
    decoration_max_height: f32,
    decoration_path: Vec<u8>,
    has_marquee: bool,
    marquee_x: f32,
    marquee_y: f32,
    marquee_max_width: f32,
    marquee_max_height: f32,
    marquee_path: Vec<u8>,
    game_text: Vec<u8>,
    system_text: Vec<u8>,
    font_path: Vec<u8>,
    datetime_accumulator: i32,
    datetime_last_update: i64,
    video_time: i32,
    video_fade: f32,
}

/// The integer that `Utils::Json::smallInteger` gives: 0 unless the value is an int that fits.
fn small_integer(value: Option<&Value>) -> i32 {
    match value {
        Some(Value::Integer(number))
            if *number >= i64::from(i32::MIN) && *number <= i64::from(i32::MAX) =>
        {
            *number as i32
        }
        _ => 0,
    }
}

fn is_integer(value: Option<&Value>) -> bool {
    matches!(value, Some(Value::Integer(_)))
}

impl GameSaver {
    /// The constructor of `GameScreenSaverBase`: the viewport of the screen and the date and time
    /// labels when `ScreenSaverDateTime` is on.
    pub fn new(host: &impl Host, screen: Screen) -> Self {
        let viewport = Rect {
            x: 0,
            y: 0,
            width: screen.width,
            height: screen.height,
        };
        let mut font_path = Vec::new();
        let mut date = LabelPlan::default();
        let mut time = LabelPlan::default();

        if host.setting_bool(b"ScreenSaverDateTime") {
            font_path = host.menu_font_path();
            let sz = screen.height as f32 / 16.0;
            let margin = sz / 2.0;
            let font_size = sz as i32;
            let font_height = host.letter_height(font_size, &font_path) as i32;
            // `sz * 0.66` in C++ promotes the float to double before the literal.
            let date_height = (f64::from(sz) * 0.66) as f32;
            let date_font_size = (f64::from(sz) * 0.66) as i32;

            date = LabelPlan {
                present: true,
                x: viewport.x as f32 + margin,
                y: viewport.y as f32 + margin,
                width: viewport.width as f32,
                height: date_height,
                font_size: date_font_size,
                color: 0xD0D0_D0FF,
                glow_color: 0x0000_0060,
                glow_size: 2,
                use_font_object: false,
                horizontal: 0,
            };

            time = LabelPlan {
                present: true,
                x: viewport.x as f32 + margin,
                y: viewport.y as f32 + margin + date_height * 1.3,
                width: viewport.width as f32,
                height: font_height as f32,
                font_size,
                color: 0xFFFF_FFFF,
                glow_color: 0x0000_0040,
                glow_size: 3,
                use_font_object: true,
                horizontal: 0,
            };
        }

        Self {
            opacity: 255,
            viewport,
            date,
            time,
            game_label: LabelPlan::default(),
            system_label: LabelPlan::default(),
            has_decoration: false,
            decoration_x: 0.0,
            decoration_y: 0.0,
            decoration_max_width: 0.0,
            decoration_max_height: 0.0,
            decoration_path: Vec::new(),
            has_marquee: false,
            marquee_x: 0.0,
            marquee_y: 0.0,
            marquee_max_width: 0.0,
            marquee_max_height: 0.0,
            marquee_path: Vec::new(),
            game_text: Vec::new(),
            system_text: Vec::new(),
            font_path,
            datetime_accumulator: 0,
            datetime_last_update: 0,
            video_time: 0,
            video_fade: 1.0,
        }
    }

    pub fn opacity(&self) -> u8 {
        self.opacity
    }

    pub fn set_opacity(&mut self, opacity: u8) {
        self.opacity = opacity;
    }

    pub fn viewport(&self) -> Rect {
        self.viewport
    }

    pub fn plan(&self) -> GamePlan {
        GamePlan {
            viewport: self.viewport,
            date: self.date,
            time: self.time,
            game_label: self.game_label,
            system_label: self.system_label,
            has_decoration: self.has_decoration,
            decoration_x: self.decoration_x,
            decoration_y: self.decoration_y,
            decoration_max_width: self.decoration_max_width,
            decoration_max_height: self.decoration_max_height,
            has_marquee: self.has_marquee,
            marquee_x: self.marquee_x,
            marquee_y: self.marquee_y,
            marquee_max_width: self.marquee_max_width,
            marquee_max_height: self.marquee_max_height,
            decoration_path: self.decoration_path.clone(),
            marquee_path: self.marquee_path.clone(),
            game_text: self.game_text.clone(),
            system_text: self.system_text.clone(),
            font_path: self.font_path.clone(),
        }
    }

    pub fn decoration_path(&self) -> &[u8] {
        &self.decoration_path
    }

    pub fn marquee_path(&self) -> &[u8] {
        &self.marquee_path
    }

    pub fn game_text(&self) -> &[u8] {
        &self.game_text
    }

    pub fn system_text(&self) -> &[u8] {
        &self.system_text
    }

    pub fn font_path(&self) -> &[u8] {
        &self.font_path
    }

    pub fn video_time(&self) -> i32 {
        self.video_time
    }

    pub fn video_fade(&self) -> f32 {
        self.video_fade
    }

    /// `GameScreenSaverBase::setGame` and the decorations of `GameScreenSaverDecorations.cpp`.
    pub fn set_game(&mut self, host: &impl Host, game: Option<usize>, screen: Screen) {
        self.game_label = LabelPlan::default();
        self.system_label = LabelPlan::default();
        self.has_decoration = false;
        self.decoration_path.clear();
        self.decoration_x = 0.0;
        self.decoration_y = 0.0;
        self.decoration_max_width = 0.0;
        self.decoration_max_height = 0.0;
        self.has_marquee = false;
        self.marquee_path.clear();
        self.marquee_x = 0.0;
        self.marquee_y = 0.0;
        self.marquee_max_width = 0.0;
        self.marquee_max_height = 0.0;
        self.game_text.clear();
        self.system_text.clear();

        let Some(game) = game else {
            return;
        };

        self.viewport = Rect {
            x: 0,
            y: 0,
            width: screen.width,
            height: screen.height,
        };

        let decorations = host.setting_string(b"ScreenSaverDecorations");

        if decorations != b"none" {
            let sets = host.decoration_sets(game);
            let mut set_id = host.random(sets.len() as i32);

            if decorations == b"systems" {
                let bezel = host.system_conf(b"global.bezel");

                let mut found = false;

                if bezel != b"default" && text::starts_with(&bezel, b"default") {
                    for (index, set) in sets.iter().enumerate() {
                        let mut systems_path = set.path.clone();
                        systems_path.extend_from_slice(b"/systems");
                        if set.name == bezel
                            && host.exists(&systems_path)
                            && !set.image_url.is_empty()
                        {
                            found = true;
                            set_id = index as i32;
                            break;
                        }
                    }
                }

                if !found {
                    if let Some(index) = sets.iter().position(|set| set.name == b"default") {
                        found = true;
                        set_id = index as i32;
                    }
                }

                if !found {
                    if let Some(index) = sets.iter().position(|set| set.name == b"default_unglazed")
                    {
                        set_id = index as i32;
                    }
                }
            }

            if set_id >= 0 {
                if let Some(set) = sets.get(set_id as usize) {
                    if host.exists(&set.image_url) {
                        let info_file = replace_all(&set.image_url, b".png", b".info");
                        if host.exists(&info_file) {
                            let text = host.read_text(&info_file);
                            let json = Json::parse(&text).unwrap_or_else(|_| Json::new());
                            let root = 0;
                            let value = |name: &[u8]| -> Option<&Value> {
                                json.find(root, name).map(|node| json.value(node))
                            };

                            let is_complete = [
                                b"top".as_slice(),
                                b"left",
                                b"bottom",
                                b"right",
                                b"width",
                                b"height",
                            ]
                            .iter()
                            .all(|field| is_integer(value(field)));

                            let width = small_integer(value(b"width"));
                            let height = small_integer(value(b"height"));
                            if is_complete && width > 0 && height > 0 {
                                let fitted = pictures::fit_pixels(
                                    (width, height),
                                    (screen.width, screen.height),
                                    false,
                                );

                                let px = fitted.0 as f32 / width as f32;
                                let py = fitted.1 as f32 / height as f32;

                                let dx = (screen.width - fitted.0) as f32 / 2.0;
                                let dy = (screen.height - fitted.1) as f32 / 2.0;

                                let top = small_integer(value(b"top"));
                                let left = small_integer(value(b"left"));
                                let bottom = small_integer(value(b"bottom"));
                                let right = small_integer(value(b"right"));

                                self.viewport = Rect {
                                    x: (dx + left as f32 * px) as i32,
                                    y: (dy + top as f32 * py) as i32,
                                    width: ((width - right - left) as f32 * px) as i32,
                                    height: ((height - bottom - top) as f32 * py) as i32,
                                };
                            }
                        }

                        if !screen.is_vertical {
                            self.has_decoration = true;
                            self.decoration_path = set.image_url.clone();
                            self.decoration_x = screen.width as f32 / 2.0;
                            self.decoration_y = screen.height as f32 / 2.0;
                            self.decoration_max_width = screen.width as f32 * screen.proportion;
                            self.decoration_max_height = screen.height as f32;
                        }
                    }
                }
            }
        }

        if !host.setting_bool(b"SlideshowScreenSaverGameName") {
            return;
        }

        if host.setting_bool(b"ScreenSaverMarquee") {
            let marquee_path = host.game_marquee_path(game);
            if host.exists(&marquee_path) {
                self.has_marquee = true;
                self.marquee_path = marquee_path;
                self.marquee_x = self.viewport.x as f32 + self.viewport.width as f32 * 0.50;
                self.marquee_y = self.viewport.y as f32 + self.viewport.height as f32 * 0.16;
                self.marquee_max_width = self.viewport.width as f32 * 0.40;
                self.marquee_max_height = self.viewport.height as f32 * 0.22;
            }
        }

        let ph = host.menu_font_path();
        let sz = self.viewport.height as f32 / 16.0;
        let letter_height = host.letter_height(sz as i32, &ph);
        let h = (self.viewport.height as f32 / 4.0) as i32;
        let fh = letter_height as i32;

        self.game_label = LabelPlan {
            present: true,
            x: self.viewport.x as f32,
            y: (self.viewport.y + self.viewport.height - h - fh / 2) as f32,
            width: self.viewport.width as f32,
            height: (h - fh / 2) as f32,
            font_size: sz as i32,
            color: 0xFFFF_FFFF,
            glow_color: 0x0000_0040,
            glow_size: 3,
            use_font_object: true,
            horizontal: 1,
        };

        self.system_label = LabelPlan {
            present: true,
            x: self.viewport.x as f32,
            y: (self.viewport.y + self.viewport.height - h + fh / 2) as f32,
            width: self.viewport.width as f32,
            height: (h + fh / 2) as f32,
            font_size: (f64::from(sz) * 0.66) as i32,
            color: 0xD0D0_D0FF,
            glow_color: 0x0000_0060,
            glow_size: 2,
            use_font_object: false,
            horizontal: 1,
        };

        self.game_text = host.game_name(game);
        self.system_text = host.game_system_full_name(game);
        self.font_path = ph;
    }

    /// `GameScreenSaverBase::update`: the date and time labels.
    pub fn update(&mut self, delta: i32, host: &impl Host) -> DateUpdate {
        let mut update = DateUpdate::default();

        if host.setting_bool(b"ScreenSaverDateTime") {
            self.datetime_accumulator = self.datetime_accumulator.wrapping_add(delta);
            if self.datetime_accumulator >= DATE_TIME_UPDATE_INTERVAL {
                self.datetime_accumulator -= DATE_TIME_UPDATE_INTERVAL;

                let now = host.now();
                if now != self.datetime_last_update {
                    self.datetime_last_update = now;

                    let date_format = host.setting_string(b"ScreenSaverDateFormat");
                    let time_format = host.setting_string(b"ScreenSaverTimeFormat");

                    let mut modified_date_format = Vec::new();
                    if host.language() == b"ko_KR" {
                        if date_format == b"%A, %B %d" {
                            modified_date_format = "%A, %B %d일".as_bytes().to_vec();
                        } else if date_format == b"%b %d, %Y" {
                            modified_date_format = "%b %d일, %Y년".as_bytes().to_vec();
                        }
                    }

                    let used_format = if modified_date_format.is_empty() {
                        date_format.as_slice()
                    } else {
                        modified_date_format.as_slice()
                    };

                    update.date = host.format_time(now, used_format);
                    update.time = host.format_time(now, &time_format);
                    update.changed = true;
                }
            }
        }

        update
    }

    /// The video labels, and the reset of the fade and time when a video is put in the component.
    pub fn video_set(&mut self, host: &impl Host) -> MediaPlan {
        self.video_fade = 1.0;
        self.video_time = 0;
        self.video_media_plan(host)
    }

    pub fn image_set(&mut self, host: &impl Host) -> MediaPlan {
        self.image_media_plan(host)
    }

    fn video_media_plan(&self, host: &impl Host) -> MediaPlan {
        self.media_plan(host.setting_bool(b"StretchVideoOnScreenSaver"))
    }

    fn image_media_plan(&self, host: &impl Host) -> MediaPlan {
        self.media_plan(host.setting_bool(b"SlideshowScreenSaverStretch"))
    }

    fn media_plan(&self, stretch: bool) -> MediaPlan {
        MediaPlan {
            x: self.viewport.x as f32 + self.viewport.width as f32 / 2.0,
            y: self.viewport.y as f32 + self.viewport.height as f32 / 2.0,
            width: self.viewport.width as f32,
            height: self.viewport.height as f32,
            stretch,
        }
    }

    /// `VideoScreenSaver::update`: the base update, then the fade of the game labels.
    pub fn video_update(&mut self, delta: i32, has_video: bool, host: &impl Host) -> DateUpdate {
        let update = self.update(delta, host);

        if has_video {
            if host.setting_string(b"ScreenSaverGameInfo") == b"start & end" {
                let duration = SUBTITLE_DURATION;
                let end = host.setting_int(b"ScreenSaverSwapVideoTimeout") - duration;

                if self.video_time >= duration - SUBTITLE_FADE && self.video_time < duration {
                    self.video_fade -= delta as f32 / SUBTITLE_FADE as f32;
                    if self.video_fade < 0.0 {
                        self.video_fade = 0.0;
                    }
                } else if self.video_time >= end - SUBTITLE_FADE && self.video_time < end {
                    self.video_fade += delta as f32 / SUBTITLE_FADE as f32;
                    if self.video_fade > 1.0 {
                        self.video_fade = 1.0;
                    }
                } else if self.video_time > duration && self.video_time < end - SUBTITLE_FADE {
                    self.video_fade = 0.0;
                }
            }

            self.video_time = self.video_time.wrapping_add(delta);
        }

        update
    }

    /// `GameScreenSaverBase::render`: the labels at the base opacity, the date and time always opaque.
    pub fn render(&self, host: &impl Host) -> RenderPlan {
        let mut plan = RenderPlan {
            viewport: self.viewport,
            ..RenderPlan::default()
        };

        if self.has_marquee {
            plan.show_marquee = true;
            plan.marquee_opacity = self.opacity;
        } else if self.game_label.present {
            plan.show_game_label = true;
            plan.game_label_opacity = self.opacity;
        }

        let decorations = host.setting_string(b"ScreenSaverDecorations");
        if self.system_label.present && !(self.has_decoration && decorations == b"systems") {
            plan.show_system_label = true;
            plan.system_label_opacity = self.opacity;
        }

        if self.has_decoration {
            plan.show_decoration = true;
            plan.decoration_opacity = self.opacity;
        }

        if self.date.present {
            plan.show_date = true;
            plan.date_opacity = 255;
        }

        if self.time.present {
            plan.show_time = true;
            plan.time_opacity = 255;
        }

        plan
    }

    /// `VideoScreenSaver::render`: the game info only for `ScreenSaverGameInfo`, the fade multiplies
    /// the label opacities, and the debug rectangle is drawn for `DebugImage`.
    pub fn video_render(&self, host: &impl Host) -> RenderPlan {
        let mut plan = RenderPlan {
            viewport: self.viewport,
            ..RenderPlan::default()
        };

        if host.setting_string(b"ScreenSaverGameInfo") != b"never" {
            let faded_opacity =
                |opacity: u8, fade: f32| -> u8 { (f32::from(opacity) * fade) as u8 };

            if self.has_marquee {
                if self.video_fade != 0.0 {
                    plan.show_marquee = true;
                    plan.marquee_opacity = faded_opacity(self.opacity, self.video_fade);
                }
            } else if self.game_label.present && self.video_fade != 0.0 {
                plan.show_game_label = true;
                plan.game_label_opacity = faded_opacity(self.opacity, self.video_fade);
            }

            let decorations = host.setting_string(b"ScreenSaverDecorations");
            if self.system_label.present
                && !(self.has_decoration && decorations == b"systems")
                && self.video_fade != 0.0
            {
                plan.show_system_label = true;
                plan.system_label_opacity = faded_opacity(self.opacity, self.video_fade);
            }
        }

        if self.has_decoration {
            plan.show_decoration = true;
            plan.decoration_opacity = self.opacity;
        }

        if self.date.present {
            plan.show_date = true;
            plan.date_opacity = 255;
        }

        if self.time.present {
            plan.show_time = true;
            plan.time_opacity = 255;
        }

        if host.setting_bool(b"DebugImage") {
            plan.debug_rect = true;
            plan.debug_color = 0xFFFF_0090;
        }

        plan
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::screensaver::{DecorationSet, Level, SystemInfo};

    struct Fake {
        settings: std::collections::HashMap<Vec<u8>, Vec<u8>>,
        bools: std::collections::HashMap<Vec<u8>, bool>,
        ints: std::collections::HashMap<Vec<u8>, i32>,
        files: std::collections::HashMap<Vec<u8>, Vec<u8>>,
        directories: std::collections::HashSet<Vec<u8>>,
        regular: std::collections::HashSet<Vec<u8>>,
        dirs: std::collections::HashMap<Vec<u8>, Vec<Vec<u8>>>,
        now: i64,
        language: Vec<u8>,
        font_path: Vec<u8>,
        letter: f32,
        decoration_sets: Vec<DecorationSet>,
        games: std::collections::HashMap<usize, Vec<u8>>,
        full_names: std::collections::HashMap<usize, Vec<u8>>,
    }

    impl Default for Fake {
        fn default() -> Self {
            Self {
                settings: Default::default(),
                bools: Default::default(),
                ints: Default::default(),
                files: Default::default(),
                directories: Default::default(),
                regular: Default::default(),
                dirs: Default::default(),
                now: 0,
                language: b"en_US".to_vec(),
                font_path: b"/font.ttf".to_vec(),
                letter: 20.0,
                decoration_sets: Vec::new(),
                games: Default::default(),
                full_names: Default::default(),
            }
        }
    }

    impl Host for Fake {
        fn setting_string(&self, name: &[u8]) -> Vec<u8> {
            self.settings.get(name).cloned().unwrap_or_default()
        }
        fn setting_bool(&self, name: &[u8]) -> bool {
            *self.bools.get(name).unwrap_or(&false)
        }
        fn setting_int(&self, name: &[u8]) -> i32 {
            *self.ints.get(name).unwrap_or(&0)
        }
        fn system_conf(&self, _: &[u8]) -> Vec<u8> {
            Vec::new()
        }
        fn random(&self, _: i32) -> i32 {
            0
        }
        fn log(&self, _: Level, _: &[u8]) {}
        fn now(&self) -> i64 {
            self.now
        }
        fn format_time(&self, timestamp: i64, format: &[u8]) -> Vec<u8> {
            let mut out = Vec::new();
            out.extend_from_slice(format);
            out.extend_from_slice(format!("{timestamp}").as_bytes());
            out
        }
        fn language(&self) -> Vec<u8> {
            self.language.clone()
        }
        fn exists(&self, path: &[u8]) -> bool {
            self.files.contains_key(path)
                || self.directories.contains(path)
                || self.regular.contains(path)
        }
        fn is_directory(&self, path: &[u8]) -> bool {
            self.directories.contains(path)
        }
        fn is_regular_file(&self, path: &[u8]) -> bool {
            self.regular.contains(path)
        }
        fn dir_content(&self, dir: &[u8], _: bool) -> Vec<Vec<u8>> {
            self.dirs.get(dir).cloned().unwrap_or_default()
        }
        fn read_text(&self, path: &[u8]) -> Vec<u8> {
            self.files.get(path).cloned().unwrap_or_default()
        }
        fn screenshot_path(&self) -> Vec<u8> {
            b"/shots".to_vec()
        }
        fn menu_font_path(&self) -> Vec<u8> {
            self.font_path.clone()
        }
        fn letter_height(&self, _: i32, _: &[u8]) -> f32 {
            self.letter
        }
        fn systems(&self) -> Vec<SystemInfo> {
            Vec::new()
        }
        fn files_recursive(&self, _: usize) -> Vec<usize> {
            Vec::new()
        }
        fn game_video_path(&self, _: usize) -> Vec<u8> {
            Vec::new()
        }
        fn game_image_path(&self, _: usize) -> Vec<u8> {
            Vec::new()
        }
        fn game_marquee_path(&self, game: usize) -> Vec<u8> {
            self.games.get(&game).cloned().unwrap_or_default()
        }
        fn game_path(&self, _: usize) -> Vec<u8> {
            Vec::new()
        }
        fn game_name(&self, game: usize) -> Vec<u8> {
            self.games
                .get(&game)
                .map(|_| b"Game".to_vec())
                .unwrap_or_default()
        }
        fn game_system_name(&self, _: usize) -> Vec<u8> {
            Vec::new()
        }
        fn game_system_full_name(&self, game: usize) -> Vec<u8> {
            self.full_names.get(&game).cloned().unwrap_or_default()
        }
        fn game_source_system_name(&self, _: usize) -> Vec<u8> {
            Vec::new()
        }
        fn game_source_system_full_name(&self, _: usize) -> Vec<u8> {
            Vec::new()
        }
        fn game_is_remote(&self, _: usize) -> bool {
            false
        }
        fn decoration_sets(&self, _: usize) -> Vec<DecorationSet> {
            self.decoration_sets.clone()
        }
        fn fire_event(&self, _: &[u8], _: &[&[u8]]) {}
        fn viewing(&self) -> crate::screensaver::Viewing {
            crate::screensaver::Viewing::Other
        }
        fn game_list_cursor(&self) -> Option<usize> {
            None
        }
        fn selected_system_name(&self) -> Vec<u8> {
            Vec::new()
        }
        fn suspend_supported(&self) -> bool {
            false
        }
        fn suspend(&self) {}
        fn power_mode(&self) -> i32 {
            0
        }
        fn power_saver_running(&self, _: bool) {}
        fn audio_deinit(&self) {}
        fn audio_init(&self) {}
        fn audio_change_playlist(&self) {}
        fn audio_play_random_music(&self) {}
    }

    const SCREEN: Screen = Screen {
        width: 640,
        height: 480,
        proportion: 1.0,
        is_vertical: false,
    };

    #[test]
    fn date_and_time_labels_update_every_tick() {
        let mut host = Fake::default();
        host.bools.insert(b"ScreenSaverDateTime".to_vec(), true);
        host.settings
            .insert(b"ScreenSaverDateFormat".to_vec(), b"%Y".to_vec());
        host.settings
            .insert(b"ScreenSaverTimeFormat".to_vec(), b"%H".to_vec());
        host.now = 100;

        let mut saver = GameSaver::new(&host, SCREEN);
        assert!(saver.plan().date.present && saver.plan().time.present);
        assert!(!saver.update(99, &host).changed);
        let update = saver.update(1, &host);
        assert!(update.changed);
        assert_eq!(update.date, b"%Y100");
        assert_eq!(update.time, b"%H100");
        assert!(!saver.update(100, &host).changed);
    }

    #[test]
    fn korean_formats_are_fixed() {
        let mut host = Fake::default();
        host.bools.insert(b"ScreenSaverDateTime".to_vec(), true);
        host.language = b"ko_KR".to_vec();
        host.settings
            .insert(b"ScreenSaverDateFormat".to_vec(), b"%A, %B %d".to_vec());
        host.settings
            .insert(b"ScreenSaverTimeFormat".to_vec(), b"%H".to_vec());
        host.now = 5;
        let mut saver = GameSaver::new(&host, SCREEN);
        let update = saver.update(100, &host);
        assert_eq!(
            update.date,
            "%A, %B %d일5".as_bytes(),
            "the date format is fixed for Korean"
        );

        host.settings
            .insert(b"ScreenSaverDateFormat".to_vec(), b"%b %d, %Y".to_vec());
        host.now = 2;
        let update = saver.update(100, &host);
        assert_eq!(update.date, "%b %d일, %Y년2".as_bytes());
    }

    #[test]
    fn decorations_change_the_viewport_and_hide_the_system_label() {
        let mut host = Fake::default();
        host.bools
            .insert(b"SlideshowScreenSaverGameName".to_vec(), true);
        host.settings
            .insert(b"ScreenSaverDecorations".to_vec(), b"systems".to_vec());
        host.decoration_sets.push(DecorationSet {
            name: b"default".to_vec(),
            path: b"/decos/default".to_vec(),
            image_url: b"/decos/default/default.png".to_vec(),
        });
        host.files
            .insert(b"/decos/default/default.png".to_vec(), Vec::new());
        host.files.insert(
            b"/decos/default/default.info".to_vec(),
            br#"{"top":10,"left":20,"bottom":30,"right":40,"width":200,"height":100}"#.to_vec(),
        );
        host.games.insert(7, b"/marquee.png".to_vec());
        host.full_names.insert(7, b"System".to_vec());
        let mut saver = GameSaver::new(&host, SCREEN);
        saver.set_game(&host, Some(7), SCREEN);
        let plan = saver.plan();
        assert!(plan.has_decoration);
        assert_eq!(plan.decoration_path, b"/decos/default/default.png");
        assert!(!plan.has_marquee);
        assert_eq!(plan.game_text, b"Game");
        assert_eq!(plan.system_text, b"System");
        // adjustPictureSize fits 200x100 to 640x320: px=py=3.2, dx=0, dy=80
        assert_eq!(
            plan.viewport,
            Rect {
                x: 64,
                y: 112,
                width: 448,
                height: 192
            }
        );
        let render = saver.render(&host);
        assert!(render.show_decoration);
        assert!(!render.show_system_label, "systems decoration hides it");
        host.settings
            .insert(b"ScreenSaverDecorations".to_vec(), b"none".to_vec());
        assert!(saver.render(&host).show_system_label);
    }

    #[test]
    fn video_fade_follows_the_game_info() {
        let mut host = Fake::default();
        host.settings
            .insert(b"ScreenSaverGameInfo".to_vec(), b"start & end".to_vec());
        host.ints
            .insert(b"ScreenSaverSwapVideoTimeout".to_vec(), 10_000);
        let mut saver = GameSaver::new(&host, SCREEN);
        saver.set_game(&host, None, SCREEN);
        saver.set_opacity(200);
        let _ = saver.video_set(&host);
        assert_eq!(saver.video_fade(), 1.0);
        let _ = saver.video_update(3850, true, &host);
        assert_eq!(saver.video_time(), 3850);
        assert_eq!(saver.video_fade(), 1.0);
        let _ = saver.video_update(100, true, &host);
        assert_eq!(saver.video_time(), 3950);
        assert!(saver.video_fade() < 1.0);
        let _ = saver.video_update(5000, true, &host);
        assert_eq!(saver.video_fade(), 0.0);
    }
}
