//! The rendering demo screen.

use crate::text::{sink, Append, ByValue, Text};
use es_utils::render_demo::{
    self as demo, Demo, FontKind, PropertyValue, RectProp, Stats, TextDef, Update,
};
use std::ffi::c_void;

#[repr(C)]
pub struct TextView {
    page: u8,
    text: Text,
    x: f32,
    y: f32,
    width: f32,
    height: f32,
    font: FontKind,
    color: u32,
    glow_color: u32,
    glow_size: u32,
    has_glow_offset: bool,
    glow_offset_x: f32,
    glow_offset_y: f32,
    letter_spacing: f32,
    auto_scroll_vertical: bool,
    is_stats: bool,
}

impl From<&TextDef> for TextView {
    fn from(def: &TextDef) -> Self {
        Self {
            page: def.page,
            text: Text::from(def.text.as_bytes()),
            x: def.x,
            y: def.y,
            width: def.width,
            height: def.height,
            font: def.font,
            color: def.color,
            glow_color: def.glow_color,
            glow_size: def.glow_size,
            has_glow_offset: def.has_glow_offset,
            glow_offset_x: def.glow_offset[0],
            glow_offset_y: def.glow_offset[1],
            letter_spacing: def.letter_spacing,
            auto_scroll_vertical: def.auto_scroll_vertical,
            is_stats: def.is_stats,
        }
    }
}

type AddText = unsafe extern "C" fn(context: *mut c_void, def: *const TextView);

/// Gives the texts of the demo, in the order in which they are added.
///
/// # Safety
/// `add` accepts `context`, and only uses what it gets before it returns.
#[no_mangle]
pub unsafe extern "C" fn es_render_demo_texts(context: *mut c_void, add: AddText) {
    for def in demo::TEXTS {
        let view = TextView::from(def);
        // SAFETY: guaranteed by the caller
        unsafe { add(context, &view) }
    }
}

#[repr(u8)]
pub enum PropertyKind {
    Int,
    Float,
    Text,
}

#[repr(C)]
pub struct PropertyView {
    kind: PropertyKind,
    name: Text,
    integer: u32,
    number: f32,
    text: Text,
}

impl From<&RectProp> for PropertyView {
    fn from(prop: &RectProp) -> Self {
        let (kind, integer, number, text) = match prop.value {
            PropertyValue::Int(integer) => (PropertyKind::Int, integer, 0.0, b"".as_slice()),
            PropertyValue::Float(number) => (PropertyKind::Float, 0, number, b"".as_slice()),
            PropertyValue::Text(text) => (PropertyKind::Text, 0, 0.0, text.as_bytes()),
        };
        Self {
            kind,
            name: Text::from(prop.name.as_bytes()),
            integer,
            number,
            text: Text::from(text),
        }
    }
}

#[repr(C)]
pub struct RectView {
    page: u8,
    x: f32,
    y: f32,
    width: f32,
    height: f32,
    properties: *const PropertyView,
    property_count: usize,
}

type AddRect = unsafe extern "C" fn(context: *mut c_void, def: *const RectView);

/// Gives the rectangles of the demo, in the order in which they are added.
///
/// # Safety
/// `add` accepts `context`, and only uses what it gets before it returns.
#[no_mangle]
pub unsafe extern "C" fn es_render_demo_rects(context: *mut c_void, add: AddRect) {
    for def in demo::RECTS {
        let properties: Vec<PropertyView> = def.properties.iter().map(PropertyView::from).collect();
        let view = RectView {
            page: def.page,
            x: def.x,
            y: def.y,
            width: def.width,
            height: def.height,
            properties: properties.as_ptr(),
            property_count: properties.len(),
        };
        // SAFETY: guaranteed by the caller
        unsafe { add(context, &view) }
    }
}

#[no_mangle]
pub extern "C" fn es_render_demo_font_size(ByValue(font): ByValue<FontKind>, height: f32) -> i32 {
    demo::font_size(font, height)
}

/// # Safety
/// The returned pointer is not used after `es_render_demo_free`.
#[no_mangle]
pub extern "C" fn es_render_demo_new(has_capture_dir: bool) -> *mut Demo {
    Box::into_raw(Box::new(Demo::new(has_capture_dir)))
}

/// # Safety
/// `demo` comes from `es_render_demo_new`.
#[no_mangle]
pub unsafe extern "C" fn es_render_demo_free(demo: *mut Demo) {
    if !demo.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(demo) });
    }
}

#[repr(C)]
pub struct UpdateView {
    stats_changed: bool,
    page_changed: bool,
    quit: bool,
}

impl From<Update> for UpdateView {
    fn from(update: Update) -> Self {
        Self {
            stats_changed: update.stats_changed,
            page_changed: update.page_changed,
            quit: update.quit,
        }
    }
}

/// # Safety
/// `demo` comes from `es_render_demo_new` and is still alive.
#[no_mangle]
pub unsafe extern "C" fn es_render_demo_update(demo: &mut Demo, delta: i32) -> UpdateView {
    demo.update(delta).into()
}

#[no_mangle]
pub extern "C" fn es_render_demo_page(demo: &Demo) -> u8 {
    demo.page() as u8
}

/// # Safety
/// `demo` comes from `es_render_demo_new` and is still alive.
#[no_mangle]
pub unsafe extern "C" fn es_render_demo_set_page(demo: &mut Demo, page: i32) -> u8 {
    demo.set_page(page)
}

#[no_mangle]
pub extern "C" fn es_render_demo_capture_pending(demo: &Demo) -> bool {
    demo.capture_pending()
}

/// # Safety
/// `demo` comes from `es_render_demo_new` and is still alive.
#[no_mangle]
pub unsafe extern "C" fn es_render_demo_captured(demo: &mut Demo) {
    demo.captured();
}

#[repr(C)]
pub struct StatsView {
    quads: u64,
    draws: u64,
    single_quad_draws: u64,
    indexed_draws: u64,
    pbo_uploads: u64,
    render_on_demand: bool,
    video_previews: bool,
    menu_backdrop_blur: bool,
    eco_mode: bool,
}

impl From<&StatsView> for Stats {
    fn from(view: &StatsView) -> Self {
        Self {
            quads: view.quads,
            draws: view.draws,
            single_quad_draws: view.single_quad_draws,
            indexed_draws: view.indexed_draws,
            pbo_uploads: view.pbo_uploads,
            render_on_demand: view.render_on_demand,
            video_previews: view.video_previews,
            menu_backdrop_blur: view.menu_backdrop_blur,
            eco_mode: view.eco_mode,
        }
    }
}

/// The texts of the statistics page.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_render_demo_stats_text(
    stats: &StatsView,
    driver: Text,
    screenshots: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (driver, screenshots) = unsafe { (driver.get(), screenshots.get()) };
    let text = demo::stats_text(&Stats::from(stats), driver, screenshots);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&text) }
}

/// The name of the picture of a page.
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_render_demo_capture_name(page: i32, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&demo::capture_name(page)) }
}
