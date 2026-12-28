//! The themes. ES gives what they need, and receives the views when they are read.

use crate::list::List;
use crate::storyboards::EsStoryboards;
use crate::text::{append_to_vec, sink, Append, Text, Texts};
use es_utils::story_player::Property;
use es_utils::theme::value::Value;
use es_utils::theme::{self, files, Device, Level, Reader, Theme};
use std::borrow::Cow;
use std::ffi::c_void;

/// `EsThemeHost` of `es_rust.h`.
#[repr(C)]
pub struct Host {
    is_small: bool,
    is_vertical: bool,
    shows_help: bool,
    architecture: Text,
    themes: Text,
    setting: unsafe extern "C" fn(Text, *mut c_void, Append),
    exists: unsafe extern "C" fn(Text) -> bool,
    has_file: unsafe extern "C" fn(Text) -> bool,
    resolve: unsafe extern "C" fn(Text, Text, *mut c_void, Append),
    call: unsafe extern "C" fn(*mut c_void, Text, *const Text, usize, *mut c_void, Append) -> bool,
    log: unsafe extern "C" fn(u8, Text),
}

/// What C++ writes with an `Append`.
fn written(write: impl FnOnce(*mut c_void)) -> Vec<u8> {
    let mut out: Vec<u8> = Vec::new();
    write((&raw mut out).cast());
    out
}

// SAFETY of the calls: the functions accept any text, and only use it before they return
impl theme::Host for Host {
    fn device(&self) -> Device<'_> {
        // SAFETY: the texts live as long as the host
        let (architecture, themes) = unsafe { (self.architecture.get(), self.themes.get()) };
        Device {
            is_small: self.is_small,
            is_vertical: self.is_vertical,
            shows_help: self.shows_help,
            architecture,
            themes,
        }
    }

    fn setting(&self, name: &[u8]) -> Vec<u8> {
        // SAFETY: see above
        written(|out| unsafe { (self.setting)(name.into(), out, append_to_vec) })
    }

    fn exists(&self, path: &[u8]) -> bool {
        // SAFETY: see above
        unsafe { (self.exists)(path.into()) }
    }

    fn has_file(&self, path: &[u8]) -> bool {
        // SAFETY: see above
        unsafe { (self.has_file)(path.into()) }
    }

    fn resolve(&self, path: &[u8], folder: &[u8]) -> Vec<u8> {
        // SAFETY: see above
        written(|out| unsafe { (self.resolve)(path.into(), folder.into(), out, append_to_vec) })
    }

    fn call(&self, name: &[u8], arguments: &[Cow<[u8]>]) -> Option<Vec<u8>> {
        let arguments: Vec<Text> = arguments.iter().map(|text| (&**text).into()).collect();
        let (items, count) = (arguments.as_ptr(), arguments.len());
        let mut found = false;
        let null = std::ptr::null_mut();
        // SAFETY: see above
        let result = written(|out| unsafe {
            found = (self.call)(null, name.into(), items, count, out, append_to_vec);
        });
        found.then_some(result)
    }

    fn log(&self, level: Level, text: &[u8]) {
        // SAFETY: see above
        unsafe { (self.log)(level as u8, text.into()) }
    }
}

#[repr(u8)]
enum ValueKind {
    None,
    Text,
    Color,
    Float,
    Bool,
    Pair,
    Rect,
}

#[repr(C)]
pub struct EsThemeValue {
    kind: ValueKind,
    is_true: bool,
    color: u32,
    number: f64,
    /// Of a pair or an area.
    numbers: [f32; 4],
    text: Text,
}

impl From<Option<&Value>> for EsThemeValue {
    fn from(value: Option<&Value>) -> Self {
        let mut result = EsThemeValue {
            kind: ValueKind::None,
            is_true: false,
            color: 0,
            number: 0.0,
            numbers: [0.0; 4],
            text: b""[..].into(),
        };
        result.kind = match value {
            None => ValueKind::None,
            Some(Value::Text(text)) => {
                result.text = text[..].into();
                ValueKind::Text
            }
            Some(Value::Color(color)) => {
                result.color = *color;
                ValueKind::Color
            }
            Some(Value::Float(number)) => {
                result.number = f64::from(*number);
                ValueKind::Float
            }
            Some(Value::Bool(is_true)) => {
                result.is_true = *is_true;
                ValueKind::Bool
            }
            Some(Value::Pair(pair)) => {
                result.numbers[..2].copy_from_slice(pair);
                ValueKind::Pair
            }
            Some(Value::Rect(rect)) => {
                result.numbers = *rect;
                ValueKind::Rect
            }
        };
        result
    }
}

impl From<&Property> for EsThemeValue {
    fn from(value: &Property) -> Self {
        let mut result = EsThemeValue::from(None);
        result.kind = match value {
            Property::Text(text) => {
                result.text = text[..].into();
                ValueKind::Text
            }
            Property::Color(color) => {
                result.color = *color;
                ValueKind::Color
            }
            Property::Number(number) => {
                result.number = *number;
                ValueKind::Float
            }
            Property::Bool(is_true) => {
                result.is_true = *is_true;
                ValueKind::Bool
            }
            Property::Pair(pair) => {
                result.numbers[..2].copy_from_slice(pair);
                ValueKind::Pair
            }
            Property::Area(area) => {
                result.numbers = *area;
                ValueKind::Rect
            }
        };
        result
    }
}

impl EsThemeValue {
    /// # Safety
    /// The text is valid.
    pub unsafe fn property(&self) -> Option<Property> {
        let [x, y, ..] = self.numbers;
        Some(match self.kind {
            ValueKind::None => return None,
            // SAFETY: guaranteed by the caller
            ValueKind::Text => Property::Text(unsafe { self.text.get() }.into()),
            ValueKind::Color => Property::Color(self.color),
            ValueKind::Float => Property::Number(self.number),
            ValueKind::Bool => Property::Bool(self.is_true),
            ValueKind::Pair => Property::Pair([x, y]),
            ValueKind::Rect => Property::Area(self.numbers),
        })
    }
}

#[repr(C)]
pub struct View {
    name: Text,
    display_name: Text,
    base: Text,
    transition: Text,
    transition_direction: Text,
    transition_speed: f32,
    is_custom: bool,
    order: Texts,
}

/// Receives a view, then its elements, and what each element has.
#[repr(C)]
pub struct Visitor {
    context: *mut c_void,
    view: unsafe extern "C" fn(*mut c_void, *const View),
    open: unsafe extern "C" fn(*mut c_void, name: Text, kind: Text, extra: i32),
    property: unsafe extern "C" fn(*mut c_void, name: Text, value: *const EsThemeValue),
    /// It has to free them.
    storyboards: unsafe extern "C" fn(*mut c_void, *mut EsStoryboards),
    close: unsafe extern "C" fn(*mut c_void),
}

impl Visitor {
    fn element(&self, name: &[u8], element: &theme::Element) {
        // SAFETY: C++ copies the texts before it returns
        unsafe {
            (self.open)(
                self.context,
                name.into(),
                element.kind[..].into(),
                element.extra,
            );
            for (name, value) in element.properties.iter() {
                (self.property)(self.context, name.into(), &Some(value).into());
            }
        }
        if !element.storyboards.is_empty() {
            // SAFETY: the element is open
            unsafe { (self.storyboards)(self.context, EsStoryboards::give(&element.storyboards)) }
        }
        for (name, child) in &element.children {
            self.element(name, child);
        }
        // SAFETY: the element is open
        unsafe { (self.close)(self.context) }
    }

    fn view(&self, name: &[u8], view: &theme::View) {
        let order: Vec<Text> = view.order.iter().map(|name| name[..].into()).collect();
        let info = View {
            name: name.into(),
            display_name: view.display_name[..].into(),
            base: view.base[..].into(),
            transition: view.transition[..].into(),
            transition_direction: view.transition_direction[..].into(),
            transition_speed: view.transition_speed,
            is_custom: view.is_custom,
            order: order[..].into(),
        };
        // SAFETY: C++ copies the texts before it returns
        unsafe { (self.view)(self.context, &info) }
        for (name, element) in &view.elements {
            self.element(name, element);
        }
    }
}

/// Without a host, the theme has no settings. The locale is the one of ES, `fr_FR`.
///
/// # Safety
/// The host is valid or null, and so is the text.
#[no_mangle]
pub unsafe extern "C" fn es_theme_new(host: *const Host, locale: Text) -> *mut Theme {
    // SAFETY: guaranteed by the caller
    let theme = unsafe { host.as_ref().map(|host| Theme::new(host, locale.get())) };
    Box::into_raw(Box::new(theme.unwrap_or_default()))
}

/// # Safety
/// `theme` comes from this file and is not used afterwards, or is null.
#[no_mangle]
pub unsafe extern "C" fn es_theme_close(theme: *mut Theme) {
    if !theme.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(theme) });
    }
}

/// With one view, or all of them if the name is empty.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_theme_copy(theme: &Theme, view: Text) -> *mut Theme {
    // SAFETY: guaranteed by the caller
    Box::into_raw(Box::new(theme.copy(unsafe { view.get() })))
}

#[repr(C)]
pub struct Variable {
    name: Text,
    text: Text,
}

/// `path` is a file, or the XML itself. If the theme cannot be used, `append` receives why.
///
/// # Safety
/// The texts, the list and the host are valid, and `append` accepts `error`.
#[no_mangle]
pub unsafe extern "C" fn es_theme_load(
    theme: &mut Theme,
    host: &Host,
    system: Text,
    variables: List<Variable>,
    path: Text,
    is_file: bool,
    error: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (system, path, variables) = unsafe { (system.get(), path.get(), variables.get()) };
    let variables = variables.iter().map(|variable| {
        // SAFETY: guaranteed by the caller
        unsafe { (variable.name.get(), variable.text.get()) }
    });
    let result = Reader { theme, host }.load(system, variables, path, is_file);
    if let Err(why) = &result {
        // SAFETY: guaranteed by the caller
        unsafe { sink(error, append)(why) };
    }
    result.is_ok()
}

/// Reads another file over the theme.
///
/// # Safety
/// The path and the host are valid.
#[no_mangle]
pub unsafe extern "C" fn es_theme_append(
    theme: &mut Theme,
    host: &Host,
    path: Text,
    is_for_one_game: bool,
) -> bool {
    // SAFETY: guaranteed by the caller
    let path = unsafe { path.get() };
    Reader { theme, host }.append(path, is_for_one_game)
}

/// False if there is no such view.
///
/// # Safety
/// The text is valid, and the functions of the visitor accept its context.
#[no_mangle]
pub unsafe extern "C" fn es_theme_visit(theme: &Theme, view: Text, visitor: &Visitor) -> bool {
    // SAFETY: guaranteed by the caller
    let name = unsafe { view.get() };
    let view = theme.views.iter().find(|(known, _)| known == name);
    if let Some((name, view)) = view {
        visitor.view(name, view);
    }
    view.is_some()
}

/// Gives the names of the views, and the ones to show.
///
/// # Safety
/// `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_theme_views(
    theme: &Theme,
    out: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, name: Text, display_name: Text),
) {
    for (name, view) in &theme.views {
        // SAFETY: C++ copies the texts before it returns
        unsafe { add(out, name[..].into(), view.display_name[..].into()) }
    }
}

#[repr(C)]
pub struct Choice {
    subset: Text,
    name: Text,
    display_name: Text,
    subset_display_name: Text,
    applies_to: Texts,
}

/// # Safety
/// `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_theme_choices(
    theme: &Theme,
    out: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, *const Choice),
) {
    for choice in &theme.choices {
        let views: Vec<Text> = choice.applies_to.iter().map(|v| v[..].into()).collect();
        let choice = Choice {
            subset: choice.subset[..].into(),
            name: choice.name[..].into(),
            display_name: choice.display_name[..].into(),
            subset_display_name: choice.subset_display_name[..].into(),
            applies_to: views[..].into(),
        };
        // SAFETY: C++ copies the texts before it returns
        unsafe { add(out, &choice) }
    }
}

/// Valid until the theme changes.
#[repr(C)]
pub struct Info {
    system: Text,
    default_view: Text,
    default_transition: Text,
}

#[no_mangle]
pub extern "C" fn es_theme_info(theme: &Theme) -> Info {
    Info {
        system: theme.system[..].into(),
        default_view: theme.default_view[..].into(),
        default_transition: theme.default_transition[..].into(),
    }
}

/// Valid until the theme changes. Empty if there is none.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_theme_variable(theme: &Theme, name: Text) -> Text {
    // SAFETY: guaranteed by the caller
    theme.variable(unsafe { name.get() }).into()
}

/// The files are read again by the next themes.
#[no_mangle]
pub extern "C" fn es_theme_forget_files() {
    files::forget_all();
}
