//! The two rows of a menu entry.

use crate::text::Text;
use es_utils::multi_line_entry::{self, AutoScroll, Entry};

/// `EsMultiLineScroll` of `es_rust_multi_line_entry.h`.
#[repr(u8)]
pub enum Scroll {
    None,
    Horizontal,
}

/// `EsMultiLineLayout` of `es_rust_multi_line_entry.h`.
#[repr(C)]
pub struct Layout {
    heights: [f32; 2],
    size: [f32; 2],
    is_percent: bool,
}

impl From<multi_line_entry::Layout> for Layout {
    fn from(layout: multi_line_entry::Layout) -> Self {
        Self {
            heights: layout.heights,
            size: layout.size,
            is_percent: layout.is_percent,
        }
    }
}

#[no_mangle]
pub extern "C" fn es_multi_line_new(multi_line: bool, has_description: bool) -> *mut Entry {
    Box::into_raw(Box::new(Entry::new(multi_line, has_description)))
}

/// # Safety
/// `entry` comes from `es_multi_line_new`, and is not used after this.
#[no_mangle]
pub unsafe extern "C" fn es_multi_line_free(entry: *mut Entry) {
    if !entry.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(entry) });
    }
}

/// Changes whether the description is empty, as `setDescription` did.
///
/// # Safety
/// The text is valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_multi_line_set_description(entry: &mut Entry, description: Text) {
    // SAFETY: guaranteed by the caller
    entry.set_description(unsafe { description.get() });
}

/// Computes the row heights and the size of the entry from the heights of its texts.
///
/// # Safety
/// `out` can be written.
#[no_mangle]
pub unsafe extern "C" fn es_multi_line_layout(
    entry: &Entry,
    width: f32,
    text_height: f32,
    substring_height: f32,
    out: &mut Layout,
) {
    *out = entry.layout(width, text_height, substring_height).into();
}

/// Whether the rows have to be measured again. When true, the guard is set until `es_multi_line_end_size_change`.
#[no_mangle]
pub extern "C" fn es_multi_line_begin_size_change(
    entry: &mut Entry,
    has_substring: bool,
    width: f32,
) -> bool {
    entry.begin_size_change(has_substring, width)
}

#[no_mangle]
pub extern "C" fn es_multi_line_end_size_change(entry: &mut Entry) {
    entry.end_size_change();
}

/// The scrolling of the description when the entry gets or loses the focus. False if it keeps what it has.
///
/// # Safety
/// `scroll` can be written.
#[no_mangle]
pub unsafe extern "C" fn es_multi_line_focus(
    entry: &Entry,
    has_substring: bool,
    gained: bool,
    scroll: &mut Scroll,
) -> bool {
    match entry.focus_changed(has_substring, gained) {
        Some(AutoScroll::Horizontal) => {
            *scroll = Scroll::Horizontal;
            true
        }
        Some(AutoScroll::None) => {
            *scroll = Scroll::None;
            true
        }
        None => false,
    }
}
