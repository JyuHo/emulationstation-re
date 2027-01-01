//! The rules of `CarouselComponent` and `CarouselItemTemplate` that are not part of the carousel widget itself:
//! the context of the logos, the theme values, the buttons and the storyboards. C++ keeps the components, the
//! texture and font loading, the drawing and the calls to them.

use crate::carousel_logos::Kind;
use crate::carousel_widget::Options;
use crate::compare::contains_ignore_case;
use crate::core_components_b::{
    carousel_alignment, carousel_gradient_horizontal, carousel_image_source, carousel_kind,
    carousel_shown, carousel_theme_size_for_view, ALIGN_CENTER, CAROUSEL_HORIZONTAL,
    CAROUSEL_HORIZONTAL_WHEEL, CAROUSEL_SOURCE_IMAGE, CAROUSEL_VERTICAL, CAROUSEL_VERTICAL_WHEEL,
};
use crate::text::{find, replace};

/// `CarouselType` of `CarouselComponent.h`, as a number.
pub fn is_wheel(kind: u8) -> bool {
    kind == CAROUSEL_VERTICAL_WHEEL || kind == CAROUSEL_HORIZONTAL_WHEEL
}

pub fn is_vertical(kind: u8) -> bool {
    kind == CAROUSEL_VERTICAL || kind == CAROUSEL_VERTICAL_WHEEL
}

pub fn is_horizontal(kind: u8) -> bool {
    kind == CAROUSEL_HORIZONTAL || kind == CAROUSEL_HORIZONTAL_WHEEL
}

/// Whether `index` is one of the `count` entries of the carousel.
pub fn valid_index(index: i32, count: i32) -> bool {
    index >= 0 && index < count
}

/// The size of a logo when the theme does not choose it, in a frame of `size`.
pub fn default_logo_size(size: [f32; 2]) -> [f32; 2] {
    [0.25 * size[0], 0.155 * size[1]]
}

pub fn default_rotation_origin() -> [f32; 2] {
    [-5.0, 0.5]
}

pub fn default_transition_speed() -> f32 {
    500.0
}

/// The alignments of a text logo, across then along the carousel.
pub fn text_alignment(vertical: bool, alignment: u8) -> [u8; 2] {
    if vertical {
        [alignment, ALIGN_CENTER]
    } else {
        [ALIGN_CENTER, alignment]
    }
}

/// The size of a font of the template of an item, relative to the smallest side of the screen.
pub fn template_font_size(font_size: i32, screen: [i32; 2]) -> f32 {
    font_size as f32 / screen[1].min(screen[0]) as f32
}

/// Whether an image logo is resized with linear filtering: the `image` source is the one of the system view.
pub fn logo_is_linear(source: u8) -> bool {
    source == CAROUSEL_SOURCE_IMAGE
}

/// The XML that wraps the children of a template of an item into a theme of format version 7.
const TEMPLATE_XML_START: &[u8] = b"\n\t\t\t<theme>\n\t\t\t\t<formatVersion>7</formatVersion>\n\t\t\t\t<view name=\"basic\">\n\t\t\t\t\t<container name=\"default\" extra=\"true\">\n\t\t\t";
const TEMPLATE_XML_END: &[u8] = b"</container>\n\t\t\t\t</view>\n\t\t\t</theme>\n\t\t\t";

/// Wraps the XML of the children of an item template into a theme of one view.
pub fn template_xml(xml: &[u8]) -> Vec<u8> {
    let mut out = Vec::with_capacity(TEMPLATE_XML_START.len() + xml.len() + TEMPLATE_XML_END.len());
    out.extend_from_slice(TEMPLATE_XML_START);
    out.extend_from_slice(xml);
    out.extend_from_slice(TEMPLATE_XML_END);
    out
}

/// The values of the menu theme that a template of an item can use.
pub struct TemplateMenu<'a> {
    pub text_color: u32,
    pub text_selected_color: u32,
    pub text_font_path: &'a [u8],
    pub text_font_size: i32,
    pub text_small_color: u32,
    pub text_small_selected_color: u32,
    pub text_small_font_path: &'a [u8],
    pub text_small_font_size: i32,
    pub screen: [i32; 2],
}

/// The `menu.text.*` and `menu.textsmall.*` variables that a template receives, in the order the old
/// code set them.
pub fn template_menu_variables(menu: &TemplateMenu<'_>) -> Vec<(Vec<u8>, Vec<u8>)> {
    let hex = |color: u32| format!("{color:08X}").into_bytes();
    let size =
        |font_size: i32| crate::expression::fixed_float(template_font_size(font_size, menu.screen));
    vec![
        (b"menu.text.color".to_vec(), hex(menu.text_color)),
        (
            b"menu.text.selectedcolor".to_vec(),
            hex(menu.text_selected_color),
        ),
        (
            b"menu.text.font.path".to_vec(),
            menu.text_font_path.to_vec(),
        ),
        (b"menu.text.font.size".to_vec(), size(menu.text_font_size)),
        (b"menu.textsmall.color".to_vec(), hex(menu.text_small_color)),
        (
            b"menu.textsmall.font.path".to_vec(),
            menu.text_small_font_path.to_vec(),
        ),
        (
            b"menu.textsmall.font.size".to_vec(),
            size(menu.text_small_font_size),
        ),
        (
            b"menu.textsmall.selectedcolor".to_vec(),
            hex(menu.text_small_selected_color),
        ),
    ]
}

/// The names of the storyboards that can carry a property of a logo, in the order they are asked for.
const LOGO_STORYBOARDS: [&[u8]; 4] = [b"deactivate", b"activate", b"scroll", b""];

/// Whether a logo has `property` in one of its storyboards.
pub fn logo_has_storyboard_property(
    property: &[u8],
    mut exists: impl FnMut(&[u8], &[u8]) -> bool,
) -> bool {
    LOGO_STORYBOARDS.iter().any(|name| exists(name, property))
}

/// The marker that a favorite adds in front of the name of an item.
const FAVORITE_MARKER: &[u8] = b"\xef\x80\x86 ";
const FAVORITE_BINDING: &[u8] = b"{game:favorite}";

/// The name of an item of a template: the marker of a favorite goes away when one of its children binds the
/// favorite property.
pub fn template_name(name: &[u8], expressions: &[&[u8]]) -> Vec<u8> {
    if !contains_ignore_case(name, FAVORITE_MARKER)
        || !expressions
            .iter()
            .any(|expression| find(expression, FAVORITE_BINDING, 0).is_some())
    {
        return name.to_vec();
    }
    let mut stripped = Vec::with_capacity(name.len());
    replace(name, FAVORITE_MARKER, b"", |piece| {
        stripped.extend_from_slice(piece)
    });
    stripped
}

/// The buttons of a carousel.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum InputAction {
    None,
    Stop,
    Previous,
    Next,
    PreviousPage,
    NextPage,
}

/// What the input config says about an input, before the carousel decides what it does.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(C)]
pub struct InputKeys {
    pub up: bool,
    pub down: bool,
    pub left: bool,
    pub right: bool,
    pub l2: bool,
    pub r2: bool,
    pub page_up: bool,
    pub page_down: bool,
    /// Whether `isMappedTo` says so, which is what a pressed page button uses.
    pub page_up_to: bool,
    pub page_down_to: bool,
}

/// What a pressed or released input does in a carousel of `kind`.
pub fn input_action(kind: u8, pressed: bool, keys: &InputKeys) -> InputAction {
    if !pressed {
        let any = keys.left
            || keys.right
            || keys.up
            || keys.down
            || keys.page_down
            || keys.page_up
            || keys.l2
            || keys.r2;
        return if any {
            InputAction::Stop
        } else {
            InputAction::None
        };
    }
    let (previous, next) = if is_vertical(kind) {
        (keys.up, keys.down)
    } else {
        (keys.left, keys.right)
    };
    if previous || keys.l2 {
        InputAction::Previous
    } else if next || keys.r2 {
        InputAction::Next
    } else if keys.page_down_to {
        InputAction::NextPage
    } else if keys.page_up_to {
        InputAction::PreviousPage
    } else {
        InputAction::None
    }
}

/// Whether `cursor` is one of the `visible` items that the camera shows from `start` on.
pub fn seen_cursor(start: i32, visible: i32, count: i32, cursor: i32) -> bool {
    if count <= 0 || visible <= 0 {
        return false;
    }
    let mut index = start;
    for _ in 0..visible {
        if index == cursor {
            return true;
        }
        // The old code used signed overflow if `index` was `INT_MAX`; the wrap is what a release build did.
        index = index.wrapping_add(1) % count;
    }
    false
}

/// The text fields of the theme that the carousel keeps itself.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum ThemeText {
    ScrollSound,
    DefaultTransition,
}

/// The theme values of the carousel that are not in `Options`.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct ThemeState {
    pub rotation_origin: [f32; 2],
    pub alignment: u8,
    pub transition_speed: f32,
    pub image_source: u8,
}

/// Where the theme values come from. C++ reads them from its `ThemeElement`; the tests from a map.
pub trait ThemeSource {
    fn has(&mut self, name: &[u8]) -> bool;
    fn float(&mut self, name: &[u8]) -> f32;
    fn uint(&mut self, name: &[u8]) -> u32;
    fn pair(&mut self, name: &[u8]) -> [f32; 2];
    fn text(&mut self, name: &[u8]) -> Vec<u8>;
    fn set_text(&mut self, field: ThemeText, value: &[u8]);
}

fn kind_from_code(code: u8) -> Kind {
    match code {
        CAROUSEL_VERTICAL => Kind::Vertical,
        CAROUSEL_VERTICAL_WHEEL => Kind::VerticalWheel,
        CAROUSEL_HORIZONTAL_WHEEL => Kind::HorizontalWheel,
        _ => Kind::Horizontal,
    }
}

/// Applies the values of a theme element to the options of a carousel.
pub fn apply_theme(
    options: &mut Options,
    state: &mut ThemeState,
    view: &[u8],
    own_size: [f32; 2],
    screen_size: [f32; 2],
    source: &mut impl ThemeSource,
) {
    let size = carousel_theme_size_for_view(view, own_size, screen_size);
    if source.has(b"type") {
        options.kind = kind_from_code(carousel_kind(&source.text(b"type")));
    }
    if source.has(b"logoScale") {
        options.scale = source.float(b"logoScale");
    }
    if source.has(b"logoSize") {
        let logo = source.pair(b"logoSize");
        options.logo = [logo[0] * size[0], logo[1] * size[1]];
    }
    if source.has(b"logoPos") {
        let place = source.pair(b"logoPos");
        options.place = [place[0] * size[0], place[1] * size[1]];
    }
    if source.has(b"maxLogoCount") {
        options.shown = carousel_shown(source.float(b"maxLogoCount"));
    }
    if source.has(b"logoRotation") {
        options.rotation = source.float(b"logoRotation");
    }
    if source.has(b"logoRotationOrigin") {
        state.rotation_origin = source.pair(b"logoRotationOrigin");
    }
    if source.has(b"logoAlignment") {
        state.alignment = carousel_alignment(&source.text(b"logoAlignment"));
    }
    if source.has(b"color") {
        let color = source.uint(b"color");
        options.color = color;
        options.color_end = color;
    }
    if source.has(b"colorEnd") {
        options.color_end = source.uint(b"colorEnd");
    }
    if source.has(b"gradientType") {
        options.is_horizontal = carousel_gradient_horizontal(&source.text(b"gradientType"));
    }
    if source.has(b"scrollSound") {
        let sound = source.text(b"scrollSound");
        source.set_text(ThemeText::ScrollSound, &sound);
    }
    if source.has(b"defaultTransition") {
        let transition = source.text(b"defaultTransition");
        source.set_text(ThemeText::DefaultTransition, &transition);
    }
    if source.has(b"transitionSpeed") {
        state.transition_speed = source.float(b"transitionSpeed");
    }
    if source.has(b"minLogoOpacity") {
        options.min_opacity = source.float(b"minLogoOpacity");
    }
    if source.has(b"scaledLogoSpacing") {
        options.scaled_spacing = source.float(b"scaledLogoSpacing");
    }
    if source.has(b"imageSource") {
        state.image_source = carousel_image_source(&source.text(b"imageSource"));
    }
}

/// What the carousel asks of the logos of its entries, in C++ terms.
pub trait LogoHost {
    fn has(&mut self, index: i32) -> bool;
    /// `name` is empty for the default storyboard.
    fn select(&mut self, index: i32, name: &[u8]) -> bool;
    fn deselect(&mut self, index: i32);
    fn start(&mut self, index: i32);
}

/// Chooses and starts the storyboards of the logos when the carousel is shown again.
pub fn show_storyboards(count: i32, cursor: i32, host: &mut impl LogoHost) {
    let mut cursor_storyboard = false;
    if valid_index(cursor, count) && host.has(cursor) {
        if host.select(cursor, b"activate") || host.select(cursor, b"") {
            host.start(cursor);
            cursor_storyboard = true;
        } else {
            host.deselect(cursor);
        }
    }
    for index in 0..count {
        if cursor_storyboard && cursor == index {
            continue;
        }
        if host.has(index) && (host.select(index, b"scroll") || host.select(index, b"")) {
            host.start(index);
        }
    }
}

/// Chooses and starts the storyboards of the logos when the selected item changes.
pub fn cursor_storyboards(count: i32, old_cursor: i32, cursor: i32, host: &mut impl LogoHost) {
    let mut old_storyboard = false;
    if valid_index(old_cursor, count) && host.has(old_cursor) {
        if host.select(old_cursor, b"deactivate") {
            host.start(old_cursor);
            old_storyboard = true;
        } else {
            host.deselect(old_cursor);
        }
    }
    let mut cursor_storyboard = false;
    if valid_index(cursor, count) && host.has(cursor) {
        if host.select(cursor, b"activate") {
            host.start(cursor);
            cursor_storyboard = true;
        } else {
            host.deselect(cursor);
        }
    }
    for index in 0..count {
        if (cursor_storyboard && index == cursor) || (old_storyboard && index == old_cursor) {
            continue;
        }
        if host.has(index) && host.select(index, b"scroll") {
            host.start(index);
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::collections::BTreeMap;

    fn test_options() -> Options {
        Options {
            logo: [200.0, 100.0],
            place: [-1.0, -1.0],
            scale: 1.2,
            scaled_spacing: 0.0,
            rotation: 7.5,
            min_opacity: 0.5,
            shown: 3,
            color: 0,
            color_end: 0,
            is_horizontal: false,
            kind: Kind::Vertical,
            side: crate::carousel_logos::Side::Center,
        }
    }

    fn test_state() -> ThemeState {
        ThemeState {
            rotation_origin: [-5.0, 0.5],
            alignment: 1,
            transition_speed: 500.0,
            image_source: 1,
        }
    }

    #[derive(Clone, Debug)]
    enum Value {
        Float(f32),
        Uint(u32),
        Pair([f32; 2]),
        Text(Vec<u8>),
    }

    #[derive(Default)]
    struct Source {
        values: BTreeMap<Vec<u8>, Value>,
        texts: Vec<(ThemeText, Vec<u8>)>,
    }

    impl Source {
        fn set(&mut self, name: &str, value: Value) -> &mut Self {
            self.values.insert(name.as_bytes().to_vec(), value);
            self
        }
    }

    impl ThemeSource for Source {
        fn has(&mut self, name: &[u8]) -> bool {
            self.values.contains_key(name)
        }

        fn float(&mut self, name: &[u8]) -> f32 {
            match self.values.get(name) {
                Some(Value::Float(value)) => *value,
                _ => panic!("not a float"),
            }
        }

        fn uint(&mut self, name: &[u8]) -> u32 {
            match self.values.get(name) {
                Some(Value::Uint(value)) => *value,
                _ => panic!("not a uint"),
            }
        }

        fn pair(&mut self, name: &[u8]) -> [f32; 2] {
            match self.values.get(name) {
                Some(Value::Pair(value)) => *value,
                _ => panic!("not a pair"),
            }
        }

        fn text(&mut self, name: &[u8]) -> Vec<u8> {
            match self.values.get(name) {
                Some(Value::Text(value)) => value.clone(),
                _ => panic!("not a text"),
            }
        }

        fn set_text(&mut self, field: ThemeText, value: &[u8]) {
            self.texts.push((field, value.to_vec()));
        }
    }

    #[test]
    fn kinds_and_indices() {
        assert!(is_wheel(2) && is_wheel(3) && !is_wheel(0) && !is_wheel(1));
        assert!(is_vertical(1) && is_vertical(2) && !is_vertical(0));
        assert!(is_horizontal(0) && is_horizontal(3) && !is_horizontal(1));
        assert!(!is_wheel(4) && !is_vertical(4) && !is_horizontal(4));
        assert!(!is_vertical(255) && !is_horizontal(255));
        assert!(valid_index(0, 1));
        assert!(valid_index(3, 4));
        assert!(!valid_index(-1, 4));
        assert!(!valid_index(4, 4));
        assert!(!valid_index(0, 0));
        assert!(!valid_index(i32::MAX, i32::MIN));
    }

    #[test]
    fn defaults_and_layout() {
        assert_eq!(default_logo_size([1000.0, 100.0]), [250.0, 15.5]);
        assert_eq!(default_logo_size([-4.0, 0.0]), [-1.0, 0.0]);
        assert_eq!(default_rotation_origin(), [-5.0, 0.5]);
        assert_eq!(default_transition_speed(), 500.0);
        assert_eq!(text_alignment(true, 0), [0, 1]);
        assert_eq!(text_alignment(true, 2), [2, 1]);
        assert_eq!(text_alignment(false, 3), [1, 3]);
        assert_eq!(text_alignment(false, 4), [1, 4]);
        assert_eq!(text_alignment(true, 200), [200, 1]);
        assert_eq!(template_font_size(24, [800, 600]), 24.0 / 600.0);
        assert_eq!(template_font_size(24, [600, 800]), 24.0 / 600.0);
        assert!(template_font_size(24, [0, 0]).is_infinite());
        assert!(template_font_size(0, [0, 0]).is_nan());
        assert_eq!(template_font_size(-8, [-4, 10]), 2.0);
        assert!(logo_is_linear(2));
        assert!(!logo_is_linear(0));
        assert!(!logo_is_linear(1));
        assert!(!logo_is_linear(255));
    }

    #[test]
    fn storyboard_properties() {
        let names = std::cell::RefCell::new(Vec::new());
        let found = logo_has_storyboard_property(b"scale", |name, property| {
            assert_eq!(property, b"scale");
            names.borrow_mut().push(name.to_vec());
            name == b"scroll"
        });
        assert!(found);
        assert_eq!(
            *names.borrow(),
            [
                b"deactivate".to_vec(),
                b"activate".to_vec(),
                b"scroll".to_vec()
            ]
        );

        let names = std::cell::RefCell::new(Vec::new());
        let found = logo_has_storyboard_property(b"opacity", |name, _| {
            names.borrow_mut().push(name.to_vec());
            false
        });
        assert!(!found);
        assert_eq!(
            *names.borrow(),
            [
                b"deactivate".to_vec(),
                b"activate".to_vec(),
                b"scroll".to_vec(),
                b"".to_vec()
            ]
        );
        assert!(logo_has_storyboard_property(b"x", |name, _| name.is_empty()));
    }

    #[test]
    fn template_names() {
        let favorite = b"\xef\x80\x86 Favorite";
        let binding = b"{game:favorite}";
        assert_eq!(template_name(favorite, &[binding]), b"Favorite");
        assert_eq!(template_name(favorite, &[]), favorite);
        assert_eq!(template_name(favorite, &[b"{game:name}"]), favorite);
        assert_eq!(template_name(favorite, &[b"{game:FAVORITE}"]), favorite);
        assert_eq!(
            template_name(b"A \xef\x80\x86 B \xef\x80\x86 C", &[binding]),
            b"A B C"
        );
        assert_eq!(
            template_name(b"x\xef\x80\x86 y", &[b"a{game:favorite}b"]),
            b"xy"
        );
        assert_eq!(template_name(b"plain", &[binding]), b"plain");
        assert_eq!(template_name(b"", &[binding]), b"");
        assert_eq!(
            template_name(b"\xef\x80\x86 \xff\0", &[b"\0{game:favorite}"]),
            b"\xff\0"
        );
        assert_eq!(template_name(b"\xef\x80", &[binding]), b"\xef\x80");
    }

    #[test]
    fn inputs() {
        let mut keys = InputKeys::default();
        assert_eq!(input_action(0, true, &keys), InputAction::None);
        assert_eq!(input_action(0, false, &keys), InputAction::None);
        keys.up = true;
        assert_eq!(input_action(1, true, &keys), InputAction::Previous);
        assert_eq!(input_action(0, true, &keys), InputAction::None);
        assert_eq!(input_action(0, false, &keys), InputAction::Stop);
        keys.up = false;
        keys.left = true;
        assert_eq!(input_action(0, true, &keys), InputAction::Previous);
        assert_eq!(input_action(3, true, &keys), InputAction::Previous);
        keys.l2 = true;
        keys.left = false;
        assert_eq!(input_action(1, true, &keys), InputAction::Previous);
        assert_eq!(input_action(0, true, &keys), InputAction::Previous);
        keys.l2 = false;
        keys.down = true;
        assert_eq!(input_action(2, true, &keys), InputAction::Next);
        assert_eq!(input_action(0, true, &keys), InputAction::None);
        keys.down = false;
        keys.r2 = true;
        assert_eq!(input_action(0, true, &keys), InputAction::Next);
        keys.r2 = false;
        keys.page_down_to = true;
        assert_eq!(input_action(4, true, &keys), InputAction::NextPage);
        keys.page_up_to = true;
        assert_eq!(input_action(4, true, &keys), InputAction::NextPage);
        keys.page_down_to = false;
        assert_eq!(input_action(4, true, &keys), InputAction::PreviousPage);
        keys.page_up = true;
        assert_eq!(input_action(4, false, &keys), InputAction::Stop);
    }

    #[test]
    fn theme_application() {
        let mut options = test_options();
        let mut state = test_state();
        let mut source = Source::default();
        apply_theme(
            &mut options,
            &mut state,
            b"gamecarousel",
            [640.0, 480.0],
            [1280.0, 720.0],
            &mut source,
        );
        assert_eq!(options, test_options());
        assert_eq!(state, test_state());
        assert!(source.texts.is_empty());

        source
            .set("type", Value::Text(b"vertical_wheel".to_vec()))
            .set("logoScale", Value::Float(1.75))
            .set("logoSize", Value::Pair([0.5, 0.25]))
            .set("logoPos", Value::Pair([0.25, 0.5]))
            .set("maxLogoCount", Value::Float(4.5))
            .set("logoRotation", Value::Float(12.5))
            .set("logoRotationOrigin", Value::Pair([1.5, -2.0]))
            .set("logoAlignment", Value::Text(b"right".to_vec()))
            .set("color", Value::Uint(0x11223344))
            .set("colorEnd", Value::Uint(0x55667788))
            .set("gradientType", Value::Text(b"vertical".to_vec()))
            .set("scrollSound", Value::Text(b"scroll.wav".to_vec()))
            .set("defaultTransition", Value::Text(b"fade".to_vec()))
            .set("transitionSpeed", Value::Float(350.5))
            .set("minLogoOpacity", Value::Float(0.25))
            .set("scaledLogoSpacing", Value::Float(0.75))
            .set("imageSource", Value::Text(b"image".to_vec()));
        apply_theme(
            &mut options,
            &mut state,
            b"gamecarousel",
            [640.0, 480.0],
            [1280.0, 720.0],
            &mut source,
        );
        assert_eq!(options.kind, Kind::VerticalWheel);
        assert_eq!(options.scale, 1.75);
        assert_eq!(options.logo, [320.0, 120.0]);
        assert_eq!(options.place, [160.0, 240.0]);
        assert_eq!(options.shown, 5);
        assert_eq!(options.rotation, 12.5);
        assert_eq!(state.rotation_origin, [1.5, -2.0]);
        assert_eq!(state.alignment, 2);
        assert_eq!(options.color, 0x11223344);
        assert_eq!(options.color_end, 0x55667788);
        assert!(options.is_horizontal);
        assert_eq!(state.transition_speed, 350.5);
        assert_eq!(options.min_opacity, 0.25);
        assert_eq!(options.scaled_spacing, 0.75);
        assert_eq!(state.image_source, 2);
        assert_eq!(
            source.texts,
            [
                (ThemeText::ScrollSound, b"scroll.wav".to_vec()),
                (ThemeText::DefaultTransition, b"fade".to_vec())
            ]
        );

        // Another view scales the values with the screen, and color alone sets both of its ends.
        let mut source = Source::default();
        source
            .set("logoSize", Value::Pair([0.5, 0.25]))
            .set("logoPos", Value::Pair([0.25, 0.5]))
            .set("color", Value::Uint(0x00000001))
            .set("colorEnd", Value::Uint(0x00000002))
            .set("gradientType", Value::Text(b"horizontal".to_vec()))
            .set("type", Value::Text(b"horizontal_wheel".to_vec()))
            .set("logoAlignment", Value::Text(b"top".to_vec()))
            .set("imageSource", Value::Text(b"unknown".to_vec()));
        let mut options = test_options();
        let mut state = test_state();
        apply_theme(
            &mut options,
            &mut state,
            b"system",
            [640.0, 480.0],
            [1280.0, 720.0],
            &mut source,
        );
        assert_eq!(options.logo, [640.0, 180.0]);
        assert_eq!(options.place, [320.0, 360.0]);
        assert_eq!(options.color, 1);
        assert_eq!(options.color_end, 2);
        assert!(!options.is_horizontal);
        assert_eq!(options.kind, Kind::HorizontalWheel);
        assert_eq!(state.alignment, 3);
        assert_eq!(state.image_source, 1);

        let mut source = Source::default();
        source.set("color", Value::Uint(7));
        let mut options = test_options();
        options.color_end = 99;
        apply_theme(
            &mut options,
            &mut state,
            b"system",
            [640.0, 480.0],
            [1280.0, 720.0],
            &mut source,
        );
        assert_eq!((options.color, options.color_end), (7, 7));
    }

    #[test]
    fn seen_items_and_cursor() {
        assert!(!seen_cursor(0, 0, 5, 0));
        assert!(!seen_cursor(0, 5, 0, 0));
        assert!(!seen_cursor(0, 5, 5, -1));
        assert!(!seen_cursor(0, 5, 5, 5));
        assert!(seen_cursor(0, 5, 5, 0));
        assert!(seen_cursor(0, 5, 5, 4));
        assert!(!seen_cursor(0, 2, 5, 4));
        assert!(seen_cursor(4, 2, 5, 4));
        assert!(seen_cursor(4, 2, 5, 0));
        assert!(!seen_cursor(4, 2, 5, 1));
        assert!(seen_cursor(2, 7, 5, 3));
        assert!(seen_cursor(2, 7, 5, 2));
        assert!(seen_cursor(-2, 1, 5, -2));
        assert!(!seen_cursor(i32::MAX, 2, 5, 0));
    }

    #[derive(Default)]
    struct Logo {
        activate: bool,
        deactivate: bool,
        scroll: bool,
        default: bool,
        selected: Option<&'static str>,
        starts: Vec<&'static str>,
    }

    #[derive(Default)]
    struct Logos {
        logos: Vec<Option<Logo>>,
        log: Vec<String>,
    }

    impl LogoHost for Logos {
        fn has(&mut self, index: i32) -> bool {
            self.logos
                .get(index as usize)
                .is_some_and(|logo| logo.is_some())
        }

        fn select(&mut self, index: i32, name: &[u8]) -> bool {
            let Some(Some(logo)) = self.logos.get_mut(index as usize) else {
                self.log.push(format!("select {index} missing"));
                return false;
            };
            let name = match name {
                b"activate" => "activate",
                b"deactivate" => "deactivate",
                b"scroll" => "scroll",
                b"" => "default",
                _ => "?",
            };
            self.log.push(format!("select {index} {name}"));
            if logo.selected == Some(name) {
                return true;
            }
            let has = match name {
                "activate" => logo.activate,
                "deactivate" => logo.deactivate,
                "scroll" => logo.scroll,
                "default" => logo.default,
                _ => false,
            };
            if has {
                logo.selected = Some(name);
            }
            has
        }

        fn deselect(&mut self, index: i32) {
            self.log.push(format!("deselect {index}"));
            if let Some(Some(logo)) = self.logos.get_mut(index as usize) {
                logo.selected = None;
            }
        }

        fn start(&mut self, index: i32) {
            self.log.push(format!("start {index}"));
            if let Some(Some(logo)) = self.logos.get_mut(index as usize) {
                let name = logo.selected.unwrap_or("");
                logo.starts.push(name);
            }
        }
    }

    #[test]
    fn storyboards_when_shown() {
        let mut logos = Logos {
            logos: vec![
                Some(Logo::default()),
                Some(Logo {
                    activate: true,
                    scroll: true,
                    ..Logo::default()
                }),
                None,
                Some(Logo {
                    default: true,
                    scroll: true,
                    ..Logo::default()
                }),
            ],
            log: Vec::new(),
        };
        show_storyboards(4, 1, &mut logos);
        assert_eq!(logos.logos[1].as_ref().unwrap().selected, Some("activate"));
        assert_eq!(logos.logos[1].as_ref().unwrap().starts, ["activate"]);
        assert_eq!(logos.logos[3].as_ref().unwrap().selected, Some("scroll"));
        assert_eq!(logos.logos[0].as_ref().unwrap().selected, None);
        assert_eq!(
            logos.log,
            [
                "select 1 activate",
                "start 1",
                "select 0 scroll",
                "select 0 default",
                "select 3 scroll",
                "start 3"
            ]
        );

        let mut logos = Logos {
            logos: vec![Some(Logo {
                scroll: true,
                ..Logo::default()
            })],
            log: Vec::new(),
        };
        show_storyboards(1, 0, &mut logos);
        assert_eq!(logos.logos[0].as_ref().unwrap().selected, Some("scroll"));
        assert_eq!(
            logos.log,
            [
                "select 0 activate",
                "select 0 default",
                "deselect 0",
                "select 0 scroll",
                "start 0"
            ]
        );

        let mut logos = Logos {
            logos: vec![None, Some(Logo::default())],
            log: Vec::new(),
        };
        show_storyboards(2, 5, &mut logos);
        assert_eq!(logos.log, ["select 1 scroll", "select 1 default"]);
        let mut empty = Logos::default();
        show_storyboards(0, 0, &mut empty);
        show_storyboards(-3, 0, &mut empty);
        assert!(empty.log.is_empty());
    }

    #[test]
    fn storyboards_when_cursor_changes() {
        let mut logos = Logos {
            logos: vec![
                Some(Logo {
                    activate: true,
                    deactivate: true,
                    scroll: true,
                    ..Logo::default()
                }),
                Some(Logo {
                    deactivate: true,
                    activate: true,
                    scroll: true,
                    default: true,
                    ..Logo::default()
                }),
                Some(Logo {
                    scroll: true,
                    default: true,
                    ..Logo::default()
                }),
            ],
            log: Vec::new(),
        };
        cursor_storyboards(3, 1, 0, &mut logos);
        assert_eq!(logos.logos[0].as_ref().unwrap().selected, Some("activate"));
        assert_eq!(
            logos.logos[1].as_ref().unwrap().selected,
            Some("deactivate")
        );
        assert_eq!(logos.logos[2].as_ref().unwrap().selected, Some("scroll"));
        assert_eq!(
            logos.log,
            [
                "select 1 deactivate",
                "start 1",
                "select 0 activate",
                "start 0",
                "select 2 scroll",
                "start 2"
            ]
        );

        let mut logos = Logos {
            logos: vec![Some(Logo {
                default: true,
                ..Logo::default()
            })],
            log: Vec::new(),
        };
        cursor_storyboards(1, 0, 0, &mut logos);
        assert_eq!(
            logos.log,
            [
                "select 0 deactivate",
                "deselect 0",
                "select 0 activate",
                "deselect 0",
                "select 0 scroll"
            ]
        );
        assert_eq!(logos.logos[0].as_ref().unwrap().selected, None);

        let mut empty = Logos::default();
        cursor_storyboards(0, -1, 0, &mut empty);
        assert!(empty.log.is_empty());
        cursor_storyboards(2, -5, 9, &mut empty);
        assert!(empty.log.is_empty());
    }
}
