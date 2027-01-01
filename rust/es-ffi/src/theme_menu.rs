//! The rules that map the optional menu elements of a theme to the fields of `ThemeMenu`.
//! C++ keeps the elements, the resources, the fonts and the shaders.

use crate::text::{append_to_vec, Append, Text};
use es_utils::theme_menu::{
    self, Alignment, BackgroundUpdate as MenuBackgroundUpdate, ButtonUpdate as MenuButtonUpdate,
    ElementUpdate as MenuElementUpdate, GroupUpdate as MenuGroupUpdate, Host as MenuHost,
    IconsUpdate as MenuIconsUpdate, Update as MenuUpdate,
};
use es_utils::theme_shader::Shader;
use std::ffi::c_void;

/// `EsThemeVector2` of `es_rust_theme_menu.h`.
#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct Vector2 {
    pub x: f32,
    pub y: f32,
}

/// `EsThemeMenuHost` of `es_rust_theme_menu.h`.
#[repr(C)]
pub struct Host {
    context: *mut c_void,
    element: unsafe extern "C" fn(*mut c_void, Text, Text, Text) -> *const c_void,
    has: unsafe extern "C" fn(*mut c_void, *const c_void, Text) -> bool,
    string: unsafe extern "C" fn(*mut c_void, *const c_void, Text) -> Text,
    color: unsafe extern "C" fn(*mut c_void, *const c_void, Text) -> u32,
    number: unsafe extern "C" fn(*mut c_void, *const c_void, Text) -> f32,
    boolean: unsafe extern "C" fn(*mut c_void, *const c_void, Text) -> bool,
    corner: unsafe extern "C" fn(*mut c_void, *const c_void, Text) -> Vector2,
    properties: unsafe extern "C" fn(
        *mut c_void,
        *const c_void,
        *mut c_void,
        unsafe extern "C" fn(*mut c_void, Text, Text),
    ),
    exists: unsafe extern "C" fn(*mut c_void, Text) -> bool,
    font: unsafe extern "C" fn(*mut c_void, *const c_void, u8) -> usize,
    parse_shader: unsafe extern "C" fn(
        *mut c_void,
        *const c_void,
        Text,
        *mut c_void,
        Append,
        *mut c_void,
        unsafe extern "C" fn(*mut c_void, Text, Text),
    ),
}

/// `EsThemeMenuOutput` of `es_rust_theme_menu.h`.
#[repr(C)]
pub struct Output {
    context: *mut c_void,
    set_text: unsafe extern "C" fn(*mut c_void, u8, Text),
    add_icon: unsafe extern "C" fn(*mut c_void, Text, Text),
    add_shader_parameter: unsafe extern "C" fn(*mut c_void, u8, Text, Text),
}

/// `EsThemeMenuElementUpdate` of `es_rust_theme_menu.h`.
#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct ElementUpdate {
    pub set_font: bool,
    pub set_color: bool,
    pub set_selected_color: bool,
    pub set_selector_color: bool,
    pub set_separator_color: bool,
    pub set_selector_gradient_color: bool,
    pub set_selector_gradient_type: bool,
    pub selector_gradient_type: bool,
    pub font: usize,
    pub color: u32,
    pub selected_color: u32,
    pub selector_color: u32,
    pub separator_color: u32,
    pub selector_gradient_color: u32,
}

/// `EsThemeMenuBackgroundUpdate` of `es_rust_theme_menu.h`.
#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct BackgroundUpdate {
    pub set_path: bool,
    pub set_fade_path: bool,
    pub set_color: bool,
    pub set_center_color: bool,
    pub set_corner_size: bool,
    pub set_scrollbar_color: bool,
    pub set_scrollbar_size: bool,
    pub set_scrollbar_corner: bool,
    pub set_scrollbar_alignment: bool,
    pub set_fade_shader: bool,
    pub set_menu_shader: bool,
    pub color: u32,
    pub center_color: u32,
    pub scrollbar_color: u32,
    pub scrollbar_size: f32,
    pub scrollbar_corner: f32,
    pub corner_width: f32,
    pub corner_height: f32,
}

/// `EsThemeMenuGroupUpdate` of `es_rust_theme_menu.h`.
#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct GroupUpdate {
    pub set_font: bool,
    pub set_color: bool,
    pub set_background_color: bool,
    pub set_separator_color: bool,
    pub set_line_spacing: bool,
    pub set_visible: bool,
    pub set_alignment: bool,
    pub visible: bool,
    pub font: usize,
    pub color: u32,
    pub background_color: u32,
    pub separator_color: u32,
    pub line_spacing: f32,
    pub alignment: i32,
}

/// `EsThemeMenuButtonUpdate` of `es_rust_theme_menu.h`.
#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct ButtonUpdate {
    pub set_path: bool,
    pub set_filled_path: bool,
    pub set_corner_size: bool,
    pub corner_width: f32,
    pub corner_height: f32,
}

/// `EsThemeMenuIconsUpdate` of `es_rust_theme_menu.h`.
#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct IconsUpdate {
    pub set_on: bool,
    pub set_off: bool,
    pub set_knob: bool,
    pub set_text_input: bool,
    pub set_text_input_active: bool,
    pub set_on_off_auto: bool,
}

/// `EsThemeMenuUpdate` of `es_rust_theme_menu.h`.
#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct Update {
    pub background: BackgroundUpdate,
    pub title: ElementUpdate,
    pub footer: ElementUpdate,
    pub text: ElementUpdate,
    pub text_small: ElementUpdate,
    pub set_grid_separator_color: bool,
    pub grid_separator_color: u32,
    pub group: GroupUpdate,
    pub button: ButtonUpdate,
    pub icons: IconsUpdate,
}

#[repr(u8)]
#[derive(Clone, Copy)]
enum TextField {
    BackgroundPath = 0,
    BackgroundFadePath,
    BackgroundScrollbarAlignment,
    BackgroundFadeShaderPath,
    BackgroundMenuShaderPath,
    ButtonPath,
    ButtonFilledPath,
    IconOn,
    IconOff,
    IconKnob,
    IconTextInput,
    IconTextInputActive,
    IconOnOffAuto,
}

unsafe extern "C" fn add_property(out: *mut c_void, name: Text, text: Text) {
    // SAFETY: `out` is the vector kept by `properties` during the callback
    let (name, text) = unsafe { (name.get(), text.get()) };
    // SAFETY: `out` is the vector kept by `properties` during the callback
    unsafe {
        (*out.cast::<Vec<(Vec<u8>, Vec<u8>)>>()).push((name.to_vec(), text.to_vec()));
    }
}

unsafe extern "C" fn add_shader_parameter(out: *mut c_void, name: Text, value: Text) {
    // SAFETY: `out` is the vector kept by `parse_shader` during the callback
    let (name, value) = unsafe { (name.get(), value.get()) };
    // SAFETY: `out` is the vector kept by `parse_shader` during the callback
    unsafe {
        (*out.cast::<Vec<(Vec<u8>, Vec<u8>)>>()).push((name.to_vec(), value.to_vec()));
    }
}

struct Callbacks<'a> {
    host: &'a Host,
}

// SAFETY of the calls: each callback uses its context during the call only, copies the texts it is
// given before returning, and the texts of a result stay until the callback returns.
impl MenuHost for Callbacks<'_> {
    type Element = *const c_void;

    fn element(&self, view: &[u8], name: &[u8], expected_type: &[u8]) -> Option<Self::Element> {
        // SAFETY: the host callbacks accept their texts during the call
        let element = unsafe {
            (self.host.element)(
                self.host.context,
                view.into(),
                name.into(),
                expected_type.into(),
            )
        };
        (!element.is_null()).then_some(element)
    }

    fn has(&self, element: Self::Element, name: &[u8]) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.has)(self.host.context, element, name.into()) }
    }

    fn string(&self, element: Self::Element, name: &[u8]) -> Vec<u8> {
        // SAFETY: the host returns a text valid until the end of the call
        let value = unsafe { (self.host.string)(self.host.context, element, name.into()) };
        // SAFETY: the text is valid during the call
        unsafe { value.get() }.to_vec()
    }

    fn color(&self, element: Self::Element, name: &[u8]) -> u32 {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.color)(self.host.context, element, name.into()) }
    }

    fn number(&self, element: Self::Element, name: &[u8]) -> f32 {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.number)(self.host.context, element, name.into()) }
    }

    fn boolean(&self, element: Self::Element, name: &[u8]) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.boolean)(self.host.context, element, name.into()) }
    }

    fn corner(&self, element: Self::Element, name: &[u8]) -> (f32, f32) {
        // SAFETY: guaranteed by the host
        let corner = unsafe { (self.host.corner)(self.host.context, element, name.into()) };
        (corner.x, corner.y)
    }

    fn properties(&self, element: Self::Element) -> Vec<(Vec<u8>, Vec<u8>)> {
        let mut entries = Vec::<(Vec<u8>, Vec<u8>)>::new();
        // SAFETY: the vector is alive during the callback, which copies each text
        unsafe {
            (self.host.properties)(
                self.host.context,
                element,
                (&raw mut entries).cast(),
                add_property,
            );
        }
        entries
    }

    fn exists(&self, path: &[u8]) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.exists)(self.host.context, path.into()) }
    }

    fn font(&self, element: Self::Element, style: theme_menu::FontStyle) -> usize {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.font)(self.host.context, element, style as u8) }
    }

    fn parse_shader(&self, element: Self::Element, shader_type: &[u8]) -> Shader {
        let mut path = Vec::new();
        let mut parameters = Vec::<(Vec<u8>, Vec<u8>)>::new();
        // SAFETY: the vectors are alive during the callback, which copies the texts it gives
        unsafe {
            (self.host.parse_shader)(
                self.host.context,
                element,
                shader_type.into(),
                (&raw mut path).cast(),
                append_to_vec,
                (&raw mut parameters).cast(),
                add_shader_parameter,
            );
        }
        Shader { path, parameters }
    }
}

fn emit_text(output: &Output, field: TextField, value: &[u8]) {
    // SAFETY: guaranteed by the caller of `es_theme_menu_load`
    unsafe { (output.set_text)(output.context, field as u8, value.into()) };
}

fn emit_shader(output: &Output, shader: u8, field: TextField, value: &Shader) {
    emit_text(output, field, &value.path);
    for (name, parameter) in &value.parameters {
        // SAFETY: guaranteed by the caller of `es_theme_menu_load`
        unsafe {
            (output.add_shader_parameter)(
                output.context,
                shader,
                name.as_slice().into(),
                parameter.as_slice().into(),
            );
        }
    }
}

fn element_update(source: &MenuElementUpdate) -> ElementUpdate {
    ElementUpdate {
        set_font: source.font.is_some(),
        set_color: source.color.is_some(),
        set_selected_color: source.selected_color.is_some(),
        set_selector_color: source.selector_color.is_some(),
        set_separator_color: source.separator_color.is_some(),
        set_selector_gradient_color: source.selector_gradient_color.is_some(),
        set_selector_gradient_type: source.selector_gradient_type.is_some(),
        selector_gradient_type: source.selector_gradient_type.unwrap_or(false),
        font: source.font.unwrap_or(0),
        color: source.color.unwrap_or(0),
        selected_color: source.selected_color.unwrap_or(0),
        selector_color: source.selector_color.unwrap_or(0),
        separator_color: source.separator_color.unwrap_or(0),
        selector_gradient_color: source.selector_gradient_color.unwrap_or(0),
    }
}

fn background_update(source: &MenuBackgroundUpdate) -> BackgroundUpdate {
    BackgroundUpdate {
        set_path: source.path.is_some(),
        set_fade_path: source.fade_path.is_some(),
        set_color: source.color.is_some(),
        set_center_color: source.center_color.is_some(),
        set_corner_size: source.corner_size.is_some(),
        set_scrollbar_color: source.scrollbar_color.is_some(),
        set_scrollbar_size: source.scrollbar_size.is_some(),
        set_scrollbar_corner: source.scrollbar_corner.is_some(),
        set_scrollbar_alignment: source.scrollbar_alignment.is_some(),
        set_fade_shader: source.fade_shader.is_some(),
        set_menu_shader: source.menu_shader.is_some(),
        color: source.color.unwrap_or(0),
        center_color: source.center_color.unwrap_or(0),
        scrollbar_color: source.scrollbar_color.unwrap_or(0),
        scrollbar_size: source.scrollbar_size.unwrap_or(0.0),
        scrollbar_corner: source.scrollbar_corner.unwrap_or(0.0),
        corner_width: source.corner_size.map_or(0.0, |corner| corner.0),
        corner_height: source.corner_size.map_or(0.0, |corner| corner.1),
    }
}

fn group_update(source: &MenuGroupUpdate) -> GroupUpdate {
    GroupUpdate {
        set_font: source.font.is_some(),
        set_color: source.color.is_some(),
        set_background_color: source.background_color.is_some(),
        set_separator_color: source.separator_color.is_some(),
        set_line_spacing: source.line_spacing.is_some(),
        set_visible: source.visible.is_some(),
        set_alignment: source.alignment.is_some(),
        visible: source.visible.unwrap_or(false),
        font: source.font.unwrap_or(0),
        color: source.color.unwrap_or(0),
        background_color: source.background_color.unwrap_or(0),
        separator_color: source.separator_color.unwrap_or(0),
        line_spacing: source.line_spacing.unwrap_or(0.0),
        alignment: source.alignment.map_or(0, |value| match value {
            Alignment::Left => 0,
            Alignment::Center => 1,
            Alignment::Right => 2,
        }),
    }
}

fn button_update(source: &MenuButtonUpdate) -> ButtonUpdate {
    ButtonUpdate {
        set_path: source.path.is_some(),
        set_filled_path: source.filled_path.is_some(),
        set_corner_size: source.corner_size.is_some(),
        corner_width: source.corner_size.map_or(0.0, |corner| corner.0),
        corner_height: source.corner_size.map_or(0.0, |corner| corner.1),
    }
}

fn icons_update(source: &MenuIconsUpdate) -> IconsUpdate {
    IconsUpdate {
        set_on: source.on.is_some(),
        set_off: source.off.is_some(),
        set_knob: source.knob.is_some(),
        set_text_input: source.text_input.is_some(),
        set_text_input_active: source.text_input_active.is_some(),
        set_on_off_auto: source.onoffauto.is_some(),
    }
}

fn emit_updates(output: &Output, update: &MenuUpdate) {
    if let Some(value) = &update.background.path {
        emit_text(output, TextField::BackgroundPath, value);
    }
    if let Some(value) = &update.background.fade_path {
        emit_text(output, TextField::BackgroundFadePath, value);
    }
    if let Some(value) = &update.background.scrollbar_alignment {
        emit_text(output, TextField::BackgroundScrollbarAlignment, value);
    }
    if let Some(shader) = &update.background.fade_shader {
        emit_shader(output, 0, TextField::BackgroundFadeShaderPath, shader);
    }
    if let Some(shader) = &update.background.menu_shader {
        emit_shader(output, 1, TextField::BackgroundMenuShaderPath, shader);
    }
    if let Some(value) = &update.button.path {
        emit_text(output, TextField::ButtonPath, value);
    }
    if let Some(value) = &update.button.filled_path {
        emit_text(output, TextField::ButtonFilledPath, value);
    }
    if let Some(value) = &update.icons.on {
        emit_text(output, TextField::IconOn, value);
    }
    if let Some(value) = &update.icons.off {
        emit_text(output, TextField::IconOff, value);
    }
    if let Some(value) = &update.icons.knob {
        emit_text(output, TextField::IconKnob, value);
    }
    if let Some(value) = &update.icons.text_input {
        emit_text(output, TextField::IconTextInput, value);
    }
    if let Some(value) = &update.icons.text_input_active {
        emit_text(output, TextField::IconTextInputActive, value);
    }
    if let Some(value) = &update.icons.onoffauto {
        emit_text(output, TextField::IconOnOffAuto, value);
    }
    for (name, path) in &update.menu_icons {
        // SAFETY: guaranteed by the caller of `es_theme_menu_load`
        unsafe {
            (output.add_icon)(
                output.context,
                name.as_slice().into(),
                path.as_slice().into(),
            );
        }
    }
}

/// Reads the menu theme and gives the fields that changed and the texts and icons that they use.
///
/// # Safety
/// `host` and `output` and their callbacks are valid, `language` is valid, and the callbacks copy
/// the texts and accept their pointers during the call.
#[no_mangle]
pub unsafe extern "C" fn es_theme_menu_load(
    host: &Host,
    language: Text,
    output: &Output,
) -> Update {
    // SAFETY: guaranteed by the caller
    let language = unsafe { language.get() };
    let callbacks = Callbacks { host };
    let update = theme_menu::load(&callbacks, language);
    emit_updates(output, &update);
    Update {
        background: background_update(&update.background),
        title: element_update(&update.title),
        footer: element_update(&update.footer),
        text: element_update(&update.text),
        text_small: element_update(&update.text_small),
        set_grid_separator_color: update.grid_separator_color.is_some(),
        grid_separator_color: update.grid_separator_color.unwrap_or(0),
        group: group_update(&update.group),
        button: button_update(&update.button),
        icons: icons_update(&update.icons),
    }
}
