//! The remaining rules of `CarouselComponent` and `CarouselItemTemplate`.

use crate::text::{append_to_vec, sink, Append, Text, Texts};
use es_utils::carousel_component::{
    self, InputAction, InputKeys, LogoHost, ThemeSource, ThemeState, ThemeText,
};
use es_utils::carousel_widget::Options;
use std::ffi::c_void;

/// `EsCarouselLogoCall` of `es_rust_carousel_component.h`.
#[derive(Clone, Copy)]
#[repr(u8)]
pub enum LogoCall {
    Has,
    Select,
    Deselect,
    Start,
}

/// `EsCarouselLogoCalls` of `es_rust_carousel_component.h`.
#[repr(C)]
pub struct LogoCalls {
    context: *mut c_void,
    call: unsafe extern "C" fn(*mut c_void, LogoCall, i32, Text) -> bool,
}

impl LogoCalls {
    fn invoke(&self, call: LogoCall, index: i32, name: &[u8]) -> bool {
        // SAFETY: the caller of the FFI function gives a callback that accepts its context.
        unsafe { (self.call)(self.context, call, index, Text::from(name)) }
    }
}

/// `EsCarouselThemeHost` of `es_rust_carousel_component.h`.
#[repr(C)]
pub struct ThemeHost {
    element: *mut c_void,
    owner: *mut c_void,
    has: unsafe extern "C" fn(*mut c_void, Text) -> bool,
    get_float: unsafe extern "C" fn(*mut c_void, Text) -> f32,
    get_uint: unsafe extern "C" fn(*mut c_void, Text) -> u32,
    get_pair: unsafe extern "C" fn(*mut c_void, Text, *mut f32),
    get_text: unsafe extern "C" fn(*mut c_void, Text, *mut c_void, Append),
    set_text: unsafe extern "C" fn(*mut c_void, ThemeText, Text),
}

struct LogoResponses<'a> {
    calls: &'a LogoCalls,
}

impl LogoHost for LogoResponses<'_> {
    fn has(&mut self, index: i32) -> bool {
        self.calls.invoke(LogoCall::Has, index, b"")
    }

    fn select(&mut self, index: i32, name: &[u8]) -> bool {
        self.calls.invoke(LogoCall::Select, index, name)
    }

    fn deselect(&mut self, index: i32) {
        let _ = self.calls.invoke(LogoCall::Deselect, index, b"");
    }

    fn start(&mut self, index: i32) {
        let _ = self.calls.invoke(LogoCall::Start, index, b"");
    }
}

struct ThemeElement<'a> {
    host: &'a ThemeHost,
}

impl ThemeSource for ThemeElement<'_> {
    fn has(&mut self, name: &[u8]) -> bool {
        // SAFETY: the caller gives a theme host whose callbacks accept its element.
        unsafe { (self.host.has)(self.host.element, Text::from(name)) }
    }

    fn float(&mut self, name: &[u8]) -> f32 {
        // SAFETY: the caller gives a theme host whose callbacks accept its element.
        unsafe { (self.host.get_float)(self.host.element, Text::from(name)) }
    }

    fn uint(&mut self, name: &[u8]) -> u32 {
        // SAFETY: the caller gives a theme host whose callbacks accept its element.
        unsafe { (self.host.get_uint)(self.host.element, Text::from(name)) }
    }

    fn pair(&mut self, name: &[u8]) -> [f32; 2] {
        let mut out = [0.0; 2];
        // SAFETY: the caller gives a theme host whose callbacks accept its element and two floats.
        unsafe {
            (self.host.get_pair)(self.host.element, Text::from(name), out.as_mut_ptr());
        }
        out
    }

    fn text(&mut self, name: &[u8]) -> Vec<u8> {
        let mut out = Vec::new();
        // SAFETY: the caller gives a theme host whose callbacks append to `out`.
        unsafe {
            (self.host.get_text)(
                self.host.element,
                Text::from(name),
                (&mut out as *mut Vec<u8>).cast(),
                append_to_vec,
            );
        }
        out
    }

    fn set_text(&mut self, field: ThemeText, value: &[u8]) {
        // SAFETY: the caller gives a theme host whose callback accepts `owner`.
        unsafe { (self.host.set_text)(self.host.owner, field, Text::from(value)) };
    }
}

#[no_mangle]
pub extern "C" fn es_carousel_component_is_wheel(kind: u8) -> bool {
    carousel_component::is_wheel(kind)
}

#[no_mangle]
pub extern "C" fn es_carousel_component_is_vertical(kind: u8) -> bool {
    carousel_component::is_vertical(kind)
}

#[no_mangle]
pub extern "C" fn es_carousel_component_is_horizontal(kind: u8) -> bool {
    carousel_component::is_horizontal(kind)
}

#[no_mangle]
pub extern "C" fn es_carousel_component_valid_index(index: i32, count: i32) -> bool {
    carousel_component::valid_index(index, count)
}

#[no_mangle]
pub extern "C" fn es_carousel_component_default_logo_size(
    width: f32,
    height: f32,
    out: &mut [f32; 2],
) {
    *out = carousel_component::default_logo_size([width, height]);
}

#[no_mangle]
pub extern "C" fn es_carousel_component_default_rotation_origin(out: &mut [f32; 2]) {
    *out = carousel_component::default_rotation_origin();
}

#[no_mangle]
pub extern "C" fn es_carousel_component_default_transition_speed() -> f32 {
    carousel_component::default_transition_speed()
}

#[no_mangle]
pub extern "C" fn es_carousel_component_text_alignment(
    vertical: bool,
    alignment: u8,
    out: &mut [u8; 2],
) {
    *out = carousel_component::text_alignment(vertical, alignment);
}

#[no_mangle]
pub extern "C" fn es_carousel_component_template_font_size(
    font_size: i32,
    screen_width: i32,
    screen_height: i32,
) -> f32 {
    carousel_component::template_font_size(font_size, [screen_width, screen_height])
}

#[no_mangle]
pub extern "C" fn es_carousel_component_input(
    kind: u8,
    pressed: bool,
    keys: &InputKeys,
) -> InputAction {
    carousel_component::input_action(kind, pressed, keys)
}

#[no_mangle]
pub extern "C" fn es_carousel_component_logo_is_linear(source: u8) -> bool {
    carousel_component::logo_is_linear(source)
}

/// # Safety
/// `property` and `exists` are valid during the call, and `exists` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_carousel_component_logo_has_storyboard_property(
    context: *mut c_void,
    property: Text,
    exists: unsafe extern "C" fn(*mut c_void, Text, Text) -> bool,
) -> bool {
    // SAFETY: guaranteed by the caller
    let property = unsafe { property.get() };
    carousel_component::logo_has_storyboard_property(property, |name, property| {
        // SAFETY: guaranteed by the caller
        unsafe { exists(context, Text::from(name), Text::from(property)) }
    })
}

#[no_mangle]
pub extern "C" fn es_carousel_component_seen_cursor(
    start: i32,
    visible: i32,
    count: i32,
    cursor: i32,
) -> bool {
    carousel_component::seen_cursor(start, visible, count, cursor)
}

/// # Safety
/// `name` and the expressions are valid during the call, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_carousel_component_template_name(
    name: Text,
    expressions: Texts,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (name, expressions) = unsafe { (name.get(), expressions.get()) };
    let result = carousel_component::template_name(name, &expressions);
    // SAFETY: guaranteed by the caller
    let mut append = unsafe { sink(out, append) };
    append(&result);
}

/// # Safety
/// The texts and the host are valid during the call, and its callbacks accept its context.
#[no_mangle]
pub unsafe extern "C" fn es_carousel_component_apply_theme(
    options: &mut Options,
    view: Text,
    own_size: &[f32; 2],
    screen: &[i32; 2],
    host: &ThemeHost,
    state: &mut ThemeState,
) {
    // SAFETY: guaranteed by the caller
    let view = unsafe { view.get() };
    let screen_size = [screen[0] as f32, screen[1] as f32];
    carousel_component::apply_theme(
        options,
        state,
        view,
        *own_size,
        screen_size,
        &mut ThemeElement { host },
    );
}

/// # Safety
/// `calls` gives a callback that accepts its context, and keeps it valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_carousel_component_show_storyboards(
    count: i32,
    cursor: i32,
    calls: &LogoCalls,
) {
    carousel_component::show_storyboards(count, cursor, &mut LogoResponses { calls });
}

/// # Safety
/// `calls` gives a callback that accepts its context, and keeps it valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_carousel_component_cursor_storyboards(
    count: i32,
    old_cursor: i32,
    cursor: i32,
    calls: &LogoCalls,
) {
    carousel_component::cursor_storyboards(count, old_cursor, cursor, &mut LogoResponses { calls });
}
