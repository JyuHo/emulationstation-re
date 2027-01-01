//! The rules that map the optional elements and properties of the menu theme to the fields of
//! `ThemeData::ThemeMenu`.
//!
//! The theme elements, the resources, the fonts and the shaders stay in C++: the host gives the
//! values and the functions do, and these rules return what changed. Everything is optional: a
//! field that is not set keeps the default of `ThemeMenu`.

use crate::theme_shader::Shader;

/// The default font that `Font::getFromTheme` receives for a menu element.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum FontStyle {
    Large = 0,
    Small = 1,
    Medium = 2,
}

/// The alignment of a menu group, with the numbers of `Alignment`.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Alignment {
    Left = 0,
    Center = 1,
    Right = 2,
}

/// What the rules ask of the theme, the resources, the fonts and the shaders.
///
/// `Element` is a handle of the host: a `ThemeElement*`, or whatever the host uses for one.
/// The methods are called only when the original C++ code read the value, in the same order.
pub trait Host {
    type Element: Copy;

    /// `ThemeData::getElement(view, name, expectedType)`: null when there is no such element.
    fn element(&self, view: &[u8], name: &[u8], expected_type: &[u8]) -> Option<Self::Element>;
    fn has(&self, element: Self::Element, name: &[u8]) -> bool;
    fn string(&self, element: Self::Element, name: &[u8]) -> Vec<u8>;
    fn color(&self, element: Self::Element, name: &[u8]) -> u32;
    fn number(&self, element: Self::Element, name: &[u8]) -> f32;
    fn boolean(&self, element: Self::Element, name: &[u8]) -> bool;
    fn corner(&self, element: Self::Element, name: &[u8]) -> (f32, f32);
    /// The properties of the element in the order of its map, with their string (`Property::s`).
    fn properties(&self, element: Self::Element) -> Vec<(Vec<u8>, Vec<u8>)>;
    /// `ResourceManager::fileExists`.
    fn exists(&self, path: &[u8]) -> bool;
    /// `Font::getFromTheme(element, ThemeFlags::ALL, Font::get(size), true)`.
    fn font(&self, element: Self::Element, style: FontStyle) -> usize;
    /// `ThemeData::parseCustomShader(element, &shader, type)`.
    fn parse_shader(&self, element: Self::Element, shader_type: &[u8]) -> Shader;
}

#[derive(Clone, Debug, Default, PartialEq)]
pub struct BackgroundUpdate {
    pub path: Option<Vec<u8>>,
    pub fade_path: Option<Vec<u8>>,
    pub color: Option<u32>,
    pub center_color: Option<u32>,
    pub corner_size: Option<(f32, f32)>,
    pub scrollbar_color: Option<u32>,
    pub scrollbar_size: Option<f32>,
    pub scrollbar_corner: Option<f32>,
    pub scrollbar_alignment: Option<Vec<u8>>,
    pub fade_shader: Option<Shader>,
    pub menu_shader: Option<Shader>,
}

#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct ElementUpdate {
    pub font: Option<usize>,
    pub color: Option<u32>,
    pub selected_color: Option<u32>,
    pub selector_color: Option<u32>,
    pub separator_color: Option<u32>,
    pub selector_gradient_color: Option<u32>,
    pub selector_gradient_type: Option<bool>,
}

#[derive(Clone, Debug, Default, PartialEq)]
pub struct GroupUpdate {
    pub font: Option<usize>,
    pub color: Option<u32>,
    pub background_color: Option<u32>,
    pub separator_color: Option<u32>,
    pub line_spacing: Option<f32>,
    pub visible: Option<bool>,
    pub alignment: Option<Alignment>,
}

#[derive(Clone, Debug, Default, PartialEq)]
pub struct ButtonUpdate {
    pub path: Option<Vec<u8>>,
    pub filled_path: Option<Vec<u8>>,
    pub corner_size: Option<(f32, f32)>,
}

#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct IconsUpdate {
    pub on: Option<Vec<u8>>,
    pub off: Option<Vec<u8>>,
    pub onoffauto: Option<Vec<u8>>,
    pub knob: Option<Vec<u8>>,
    pub text_input: Option<Vec<u8>>,
    pub text_input_active: Option<Vec<u8>>,
}

#[derive(Clone, Debug, Default, PartialEq)]
pub struct Update {
    pub background: BackgroundUpdate,
    pub title: ElementUpdate,
    pub footer: ElementUpdate,
    pub text_small: ElementUpdate,
    pub text: ElementUpdate,
    pub grid_separator_color: Option<u32>,
    pub group: GroupUpdate,
    pub button: ButtonUpdate,
    pub icons: IconsUpdate,
    pub menu_icons: Vec<(Vec<u8>, Vec<u8>)>,
}

/// Reads the menu theme and returns every field that it sets.
pub fn load<H: Host>(host: &H, language: &[u8]) -> Update {
    let mut update = Update::default();

    if let Some(elem) = host.element(b"menu", b"menubg", b"menuBackground") {
        load_background(host, elem, &mut update.background);
    }
    if let Some(elem) = host.element(b"menu", b"menutitle", b"menuText") {
        load_element(host, elem, FontStyle::Large, &mut update.title);
    }
    if let Some(elem) = host.element(b"menu", b"menufooter", b"menuText") {
        load_element(host, elem, FontStyle::Small, &mut update.footer);
    }
    if let Some(elem) = host.element(b"menu", b"menugrid", b"menuGrid") {
        if host.has(elem, b"separatorColor") {
            update.grid_separator_color = Some(host.color(elem, b"separatorColor"));
        }
    }
    if let Some(elem) = host.element(b"menu", b"menutextsmall", b"menuTextSmall") {
        load_text_small(host, elem, &mut update);
    }
    if let Some(elem) = host.element(b"menu", b"menutext", b"menuText") {
        load_text(host, elem, &mut update);
    }
    if let Some(elem) = host.element(b"menu", b"menugroup", b"menuGroup") {
        load_group(host, elem, &mut update.group);
    }
    if let Some(elem) = host.element(b"menu", b"menubutton", b"menuButton") {
        load_button(host, elem, &mut update.button);
    }
    if let Some(elem) = host.element(b"menu", b"menutextedit", b"menuTextEdit") {
        load_icon_path(host, elem, b"active", &mut update.icons.text_input_active);
        load_icon_path(host, elem, b"inactive", &mut update.icons.text_input);
    }
    if let Some(elem) = host.element(b"menu", b"menuswitch", b"menuSwitch") {
        load_icon_path(host, elem, b"pathOn", &mut update.icons.on);
        load_icon_path(host, elem, b"pathOff", &mut update.icons.off);
    }
    if let Some(elem) = host.element(b"menu", b"menuslider", b"menuSlider") {
        load_icon_path(host, elem, b"path", &mut update.icons.knob);
    }
    if let Some(elem) = host.element(b"menu", b"menuicons", b"menuIcons") {
        for (name, path) in host.properties(elem) {
            if !path.is_empty() && host.exists(&path) {
                update.menu_icons.push((name, path));
            }
        }
    }

    let mut auto_lang = Vec::with_capacity(b":/auto_".len() + language.len() + b".svg".len());
    auto_lang.extend_from_slice(b":/auto_");
    auto_lang.extend_from_slice(language);
    auto_lang.extend_from_slice(b".svg");
    if host.exists(&auto_lang) {
        update.icons.onoffauto = Some(auto_lang);
    }

    update
}

fn load_background<H: Host>(host: &H, elem: H::Element, update: &mut BackgroundUpdate) {
    if host.has(elem, b"path") {
        let value = host.string(elem, b"path");
        if host.exists(&value) {
            update.path = Some(host.string(elem, b"path"));
        }
    }
    if host.has(elem, b"fadePath") {
        let value = host.string(elem, b"fadePath");
        if host.exists(&value) {
            update.fade_path = Some(host.string(elem, b"fadePath"));
        }
    }
    if host.has(elem, b"color") {
        let color = host.color(elem, b"color");
        update.color = Some(color);
        update.center_color = Some(color);
    }
    if host.has(elem, b"centerColor") {
        let color = host.color(elem, b"centerColor");
        update.center_color = Some(color);
        if !host.has(elem, b"color") {
            update.color = Some(color);
        }
    }
    if host.has(elem, b"cornerSize") {
        update.corner_size = Some(host.corner(elem, b"cornerSize"));
    }
    if host.has(elem, b"scrollbarColor") {
        update.scrollbar_color = Some(host.color(elem, b"scrollbarColor"));
    }
    if host.has(elem, b"scrollbarSize") {
        update.scrollbar_size = Some(host.number(elem, b"scrollbarSize"));
    }
    if host.has(elem, b"scrollbarCorner") {
        update.scrollbar_corner = Some(host.number(elem, b"scrollbarCorner"));
    }
    if host.has(elem, b"scrollbarAlignment") {
        update.scrollbar_alignment = Some(host.string(elem, b"scrollbarAlignment"));
    }
    update.fade_shader = Some(host.parse_shader(elem, b"fadeShader"));
    update.menu_shader = Some(host.parse_shader(elem, b"menuShader"));
}

fn load_element<H: Host>(host: &H, elem: H::Element, style: FontStyle, update: &mut ElementUpdate) {
    if host.has(elem, b"fontPath") || host.has(elem, b"fontSize") {
        update.font = Some(host.font(elem, style));
    }
    if host.has(elem, b"color") {
        update.color = Some(host.color(elem, b"color"));
    }
    if host.has(elem, b"selectorColor") {
        update.selector_color = Some(host.color(elem, b"selectorColor"));
    }
}

fn load_text_small<H: Host>(host: &H, elem: H::Element, update: &mut Update) {
    update.group.visible = Some(true);
    if host.has(elem, b"fontPath") || host.has(elem, b"fontSize") {
        let font = host.font(elem, FontStyle::Small);
        update.text_small.font = Some(font);
        update.group.font = Some(font);
    }
    if host.has(elem, b"color") {
        let color = host.color(elem, b"color");
        update.text_small.color = Some(color);
        update.group.color = Some(color);
    }
    if host.has(elem, b"selectedColor") {
        update.text.selected_color = Some(host.color(elem, b"selectedColor"));
    }
    if host.has(elem, b"selectorColor") {
        update.text.selected_color = Some(host.color(elem, b"selectorColor"));
    }
}

fn load_text<H: Host>(host: &H, elem: H::Element, update: &mut Update) {
    if host.has(elem, b"fontPath") || host.has(elem, b"fontSize") {
        update.text.font = Some(host.font(elem, FontStyle::Medium));
    }
    if host.has(elem, b"color") {
        update.text.color = Some(host.color(elem, b"color"));
    }
    if host.has(elem, b"separatorColor") {
        let color = host.color(elem, b"separatorColor");
        update.text.separator_color = Some(color);
        update.group.separator_color = Some(color);
    }
    if host.has(elem, b"selectedColor") {
        update.text.selected_color = Some(host.color(elem, b"selectedColor"));
    }
    if host.has(elem, b"selectorColor") {
        let color = host.color(elem, b"selectorColor");
        update.text.selector_color = Some(color);
        update.text.selector_gradient_color = Some(color);
    }
    if host.has(elem, b"selectorColorEnd") {
        update.text.selector_gradient_color = Some(host.color(elem, b"selectorColorEnd"));
    }
    if host.has(elem, b"selectorGradientType") {
        let value = host.string(elem, b"selectorGradientType");
        update.text.selector_gradient_type = Some(value.as_slice() != b"horizontal");
    }
}

fn load_group<H: Host>(host: &H, elem: H::Element, update: &mut GroupUpdate) {
    update.visible = Some(true);
    if host.has(elem, b"fontPath") || host.has(elem, b"fontSize") {
        update.font = Some(host.font(elem, FontStyle::Small));
    }
    if host.has(elem, b"color") {
        update.color = Some(host.color(elem, b"color"));
    }
    if host.has(elem, b"backgroundColor") {
        update.background_color = Some(host.color(elem, b"backgroundColor"));
    }
    if host.has(elem, b"separatorColor") {
        update.separator_color = Some(host.color(elem, b"separatorColor"));
    }
    if host.has(elem, b"lineSpacing") {
        update.line_spacing = Some(host.number(elem, b"lineSpacing"));
    }
    if host.has(elem, b"visible") {
        update.visible = Some(host.boolean(elem, b"visible"));
    }
    if host.has(elem, b"alignment") {
        let value = host.string(elem, b"alignment");
        update.alignment = match value.as_slice() {
            b"left" => Some(Alignment::Left),
            b"center" => Some(Alignment::Center),
            b"right" => Some(Alignment::Right),
            _ => None,
        };
    }
}

fn load_button<H: Host>(host: &H, elem: H::Element, update: &mut ButtonUpdate) {
    if host.has(elem, b"path") {
        update.path = Some(host.string(elem, b"path"));
    }
    if host.has(elem, b"filledPath") {
        update.filled_path = Some(host.string(elem, b"filledPath"));
    }
    if host.has(elem, b"cornerSize") {
        update.corner_size = Some(host.corner(elem, b"cornerSize"));
    }
}

fn load_icon_path<H: Host>(host: &H, elem: H::Element, name: &[u8], target: &mut Option<Vec<u8>>) {
    if host.has(elem, name) {
        let value = host.string(elem, name);
        if host.exists(&value) {
            *target = Some(host.string(elem, name));
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::cell::{Cell, RefCell};
    use std::collections::HashMap;

    #[derive(Clone, Debug)]
    enum Value {
        String(Vec<u8>),
        Color(u32),
        Number(f32),
        Boolean(bool),
        Corner(f32, f32),
    }

    #[derive(Clone, Debug, Default)]
    struct Element {
        kind: Vec<u8>,
        properties: Vec<(Vec<u8>, Value)>,
    }

    impl Element {
        fn property(&self, name: &[u8]) -> Option<&Value> {
            self.properties
                .iter()
                .find(|(key, _)| key == name)
                .map(|(_, value)| value)
        }

        fn has(&self, name: &[u8]) -> bool {
            self.property(name).is_some()
        }
    }

    #[derive(Default)]
    struct TestHost {
        views: HashMap<Vec<u8>, HashMap<Vec<u8>, Element>>,
        arena: RefCell<Vec<Element>>,
        resources: RefCell<Vec<Vec<u8>>>,
        logs: RefCell<Vec<String>>,
        next_font: Cell<usize>,
    }

    impl TestHost {
        fn log(&self, entry: impl Into<String>) {
            self.logs.borrow_mut().push(entry.into());
        }

        fn add_resource(&self, path: &[u8]) {
            self.resources.borrow_mut().push(path.to_vec());
        }

        fn find_element(&self, view: &[u8], name: &[u8]) -> Option<&Element> {
            self.views.get(view).and_then(|elements| elements.get(name))
        }
    }

    impl Host for TestHost {
        type Element = usize;

        fn element(&self, view: &[u8], name: &[u8], expected_type: &[u8]) -> Option<Self::Element> {
            self.log(format!(
                "element:{}:{}:{}",
                String::from_utf8_lossy(view),
                String::from_utf8_lossy(name),
                String::from_utf8_lossy(expected_type)
            ));
            let element = self.find_element(view, name)?;
            let default_kind = match name {
                b"menubg" => b"menuBackground".as_slice(),
                b"menutitle" | b"menufooter" | b"menutext" => b"menuText",
                b"menugrid" => b"menuGrid",
                b"menutextsmall" => b"menuTextSmall",
                b"menugroup" => b"menuGroup",
                b"menubutton" => b"menuButton",
                b"menutextedit" => b"menuTextEdit",
                b"menuswitch" => b"menuSwitch",
                b"menuslider" => b"menuSlider",
                b"menuicons" => b"menuIcons",
                _ => b"",
            };
            let kind = if element.kind.is_empty() {
                default_kind
            } else {
                element.kind.as_slice()
            };
            if !expected_type.is_empty() && kind != expected_type {
                return None;
            }
            let mut arena = self.arena.borrow_mut();
            arena.push(element.clone());
            Some(arena.len() - 1)
        }

        fn has(&self, element: Self::Element, name: &[u8]) -> bool {
            self.log(format!("has:{}", String::from_utf8_lossy(name)));
            self.arena.borrow()[element].has(name)
        }

        fn string(&self, element: Self::Element, name: &[u8]) -> Vec<u8> {
            self.log(format!("string:{}", String::from_utf8_lossy(name)));
            match self.arena.borrow()[element].property(name) {
                Some(Value::String(text)) => text.clone(),
                _ => Vec::new(),
            }
        }

        fn color(&self, element: Self::Element, name: &[u8]) -> u32 {
            self.log(format!("color:{}", String::from_utf8_lossy(name)));
            match self.arena.borrow()[element].property(name) {
                Some(Value::Color(color)) => *color,
                _ => 0,
            }
        }

        fn number(&self, element: Self::Element, name: &[u8]) -> f32 {
            self.log(format!("number:{}", String::from_utf8_lossy(name)));
            match self.arena.borrow()[element].property(name) {
                Some(Value::Number(number)) => *number,
                _ => 0.0,
            }
        }

        fn boolean(&self, element: Self::Element, name: &[u8]) -> bool {
            self.log(format!("boolean:{}", String::from_utf8_lossy(name)));
            match self.arena.borrow()[element].property(name) {
                Some(Value::Boolean(value)) => *value,
                _ => false,
            }
        }

        fn corner(&self, element: Self::Element, name: &[u8]) -> (f32, f32) {
            self.log(format!("corner:{}", String::from_utf8_lossy(name)));
            match self.arena.borrow()[element].property(name) {
                Some(Value::Corner(x, y)) => (*x, *y),
                _ => (0.0, 0.0),
            }
        }

        fn properties(&self, element: Self::Element) -> Vec<(Vec<u8>, Vec<u8>)> {
            self.log("properties");
            self.arena.borrow()[element]
                .properties
                .iter()
                .map(|(name, value)| {
                    let text = match value {
                        Value::String(text) => text.clone(),
                        _ => Vec::new(),
                    };
                    (name.clone(), text)
                })
                .collect()
        }

        fn exists(&self, path: &[u8]) -> bool {
            self.log(format!("exists:{}", String::from_utf8_lossy(path)));
            self.resources.borrow().iter().any(|item| item == path)
        }

        fn font(&self, _element: Self::Element, style: FontStyle) -> usize {
            self.log(format!("font:{style:?}"));
            let font = self.next_font.get();
            self.next_font.set(font + 1);
            font
        }

        fn parse_shader(&self, _element: Self::Element, shader_type: &[u8]) -> Shader {
            self.log(format!("shader:{}", String::from_utf8_lossy(shader_type)));
            Shader {
                path: shader_type.to_vec(),
                parameters: Vec::new(),
            }
        }
    }

    fn string(text: &str) -> Value {
        Value::String(text.as_bytes().to_vec())
    }

    #[test]
    fn an_empty_theme_keeps_every_default() {
        let host = TestHost::default();
        let update = load(&host, b"en");
        assert_eq!(update, Update::default());
        let logs = host.logs.borrow();
        assert_eq!(logs.len(), 13);
        assert!(logs[0].starts_with("element:menu:menubg:"));
        assert_eq!(logs[11], "element:menu:menuicons:menuIcons");
        assert_eq!(logs[12], "exists::/auto_en.svg");
    }

    #[test]
    fn background_colors_follow_the_fallbacks() {
        let mut children = HashMap::new();
        let mut element = Element::default();
        element
            .properties
            .push((b"color".to_vec(), Value::Color(0x11223344)));
        children.insert(b"menubg".to_vec(), element);
        let mut host = TestHost {
            views: HashMap::from([(b"menu".to_vec(), children)]),
            ..TestHost::default()
        };
        let update = load(&host, b"en");
        assert_eq!(update.background.color, Some(0x11223344));
        assert_eq!(update.background.center_color, Some(0x11223344));

        element = Element::default();
        element
            .properties
            .push((b"centerColor".to_vec(), Value::Color(0x55667788)));
        host.views
            .get_mut(b"menu".as_slice())
            .unwrap()
            .insert(b"menubg".to_vec(), element.clone());
        let update = load(&host, b"en");
        assert_eq!(update.background.color, Some(0x55667788));
        assert_eq!(update.background.center_color, Some(0x55667788));

        element
            .properties
            .push((b"color".to_vec(), Value::Color(0x99AABBCC)));
        host.views
            .get_mut(b"menu".as_slice())
            .unwrap()
            .insert(b"menubg".to_vec(), element);
        let update = load(&host, b"en");
        assert_eq!(update.background.color, Some(0x99AABBCC));
        assert_eq!(update.background.center_color, Some(0x55667788));
    }

    #[test]
    fn paths_are_validated_and_empty_icons_do_not_check_the_disk() {
        let host = TestHost::default();
        host.add_resource(b":/auto_en.svg");
        host.add_resource(b"icons/on.png");
        host.add_resource(b"icons/empty.png");
        host.add_resource(b"icons/off.png");
        let mut elements = HashMap::new();
        let mut background = Element::default();
        background
            .properties
            .push((b"path".to_vec(), string("missing.png")));
        background
            .properties
            .push((b"fadePath".to_vec(), string("")));
        elements.insert(b"menubg".to_vec(), background);

        let mut icons = Element::default();
        icons.properties.push((b"empty".to_vec(), string("")));
        icons
            .properties
            .push((b"on".to_vec(), string("icons/on.png")));
        icons
            .properties
            .push((b"missing".to_vec(), string("nope.png")));
        icons
            .properties
            .push((b"off".to_vec(), string("icons/off.png")));
        elements.insert(b"menuicons".to_vec(), icons);

        let host = TestHost {
            views: HashMap::from([(b"menu".to_vec(), elements)]),
            ..host
        };
        let update = load(&host, b"en");
        assert_eq!(update.background.path, None);
        assert_eq!(update.background.fade_path, None);
        assert_eq!(
            update.menu_icons,
            vec![
                (b"on".to_vec(), b"icons/on.png".to_vec()),
                (b"off".to_vec(), b"icons/off.png".to_vec()),
            ]
        );
        assert_eq!(update.icons.onoffauto, Some(b":/auto_en.svg".to_vec()));
        let logs = host.logs.borrow();
        assert_eq!(
            logs.iter().filter(|log| **log == "exists:").count(),
            1,
            "only the empty background path asks the disk; empty icons do not"
        );
        assert!(
            logs.iter()
                .filter(|log| **log == "exists:missing.png")
                .count()
                == 1
        );
    }

    #[test]
    fn fonts_and_shared_fields_follow_the_order_of_the_elements() {
        let mut elements = HashMap::new();
        let mut small = Element::default();
        small
            .properties
            .push((b"fontPath".to_vec(), string("small.ttf")));
        small.properties.push((b"color".to_vec(), Value::Color(1)));
        small
            .properties
            .push((b"selectedColor".to_vec(), Value::Color(2)));
        small
            .properties
            .push((b"selectorColor".to_vec(), Value::Color(3)));
        elements.insert(b"menutextsmall".to_vec(), small);

        let mut text = Element::default();
        text.properties
            .push((b"fontSize".to_vec(), Value::Number(12.0)));
        text.properties
            .push((b"selectorColor".to_vec(), Value::Color(4)));
        text.properties
            .push((b"selectorColorEnd".to_vec(), Value::Color(5)));
        text.properties
            .push((b"selectorGradientType".to_vec(), string("vertical")));
        elements.insert(b"menutext".to_vec(), text);

        let mut group = Element::default();
        group
            .properties
            .push((b"visible".to_vec(), Value::Boolean(false)));
        group
            .properties
            .push((b"alignment".to_vec(), string("center")));
        elements.insert(b"menugroup".to_vec(), group);

        let host = TestHost {
            views: HashMap::from([(b"menu".to_vec(), elements)]),
            ..TestHost::default()
        };
        let update = load(&host, b"en");
        assert_eq!(update.text_small.font, Some(0));
        assert_eq!(update.group.font, Some(0));
        assert_eq!(update.text.font, Some(1));
        assert_eq!(update.text_small.color, Some(1));
        assert_eq!(update.group.color, Some(1));
        assert_eq!(update.text.selected_color, Some(3));
        assert_eq!(update.text.selector_color, Some(4));
        assert_eq!(update.text.selector_gradient_color, Some(5));
        assert_eq!(update.text.selector_gradient_type, Some(true));
        assert_eq!(update.group.visible, Some(false));
        assert_eq!(update.group.alignment, Some(Alignment::Center));
    }

    #[test]
    fn button_paths_are_not_checked_and_icons_need_a_resource() {
        let host = TestHost::default();
        host.add_resource(b":/slider.png");
        host.add_resource(b":/active.png");
        let mut elements = HashMap::new();
        let mut button = Element::default();
        button.properties.push((b"path".to_vec(), string("")));
        button
            .properties
            .push((b"filledPath".to_vec(), string("nope.png")));
        button
            .properties
            .push((b"cornerSize".to_vec(), Value::Corner(1.5, 2.5)));
        elements.insert(b"menubutton".to_vec(), button);

        let mut edit = Element::default();
        edit.properties
            .push((b"active".to_vec(), string(":/active.png")));
        edit.properties
            .push((b"inactive".to_vec(), string(":/missing.png")));
        elements.insert(b"menutextedit".to_vec(), edit);

        let mut switch = Element::default();
        switch
            .properties
            .push((b"pathOn".to_vec(), string(":/on.png")));
        switch.properties.push((b"pathOff".to_vec(), string("")));
        elements.insert(b"menuswitch".to_vec(), switch);

        let mut slider = Element::default();
        slider
            .properties
            .push((b"path".to_vec(), string(":/slider.png")));
        elements.insert(b"menuslider".to_vec(), slider);

        let host = TestHost {
            views: HashMap::from([(b"menu".to_vec(), elements)]),
            ..host
        };
        let update = load(&host, b"en");
        assert_eq!(update.button.path, Some(Vec::new()));
        assert_eq!(update.button.filled_path, Some(b"nope.png".to_vec()));
        assert_eq!(update.button.corner_size, Some((1.5, 2.5)));
        assert_eq!(
            update.icons.text_input_active,
            Some(b":/active.png".to_vec())
        );
        assert_eq!(update.icons.text_input, None);
        assert_eq!(update.icons.on, None);
        assert_eq!(update.icons.off, None);
        assert_eq!(update.icons.knob, Some(b":/slider.png".to_vec()));
        assert_eq!(update.icons.onoffauto, None);
    }

    #[test]
    fn every_alignment_and_gradient_type() {
        for (value, expected) in [
            (b"left".as_slice(), Some(Alignment::Left)),
            (b"center", Some(Alignment::Center)),
            (b"right", Some(Alignment::Right)),
            (b"", None),
            (b"center\0", None),
            (b"Center", None),
        ] {
            let mut elements = HashMap::new();
            let mut group = Element::default();
            group
                .properties
                .push((b"alignment".to_vec(), Value::String(value.to_vec())));
            elements.insert(b"menugroup".to_vec(), group);
            let host = TestHost {
                views: HashMap::from([(b"menu".to_vec(), elements)]),
                ..TestHost::default()
            };
            assert_eq!(load(&host, b"en").group.alignment, expected);
        }

        for (value, expected) in [
            (b"horizontal".as_slice(), false),
            (b"vertical", true),
            (b"", true),
            (b"horizontal\0", true),
            (b"Horizontal", true),
        ] {
            let mut elements = HashMap::new();
            let mut text = Element::default();
            text.properties.push((
                b"selectorGradientType".to_vec(),
                Value::String(value.to_vec()),
            ));
            elements.insert(b"menutext".to_vec(), text);
            let host = TestHost {
                views: HashMap::from([(b"menu".to_vec(), elements)]),
                ..TestHost::default()
            };
            assert_eq!(
                load(&host, b"en").text.selector_gradient_type,
                Some(expected)
            );
        }
    }
}
