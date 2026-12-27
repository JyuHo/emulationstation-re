//! The panel shown over a game, and the memory it tells.

use crate::text::{sink, Append};
use es_utils::memory::{self, Usage};
use es_utils::side_panel::{self, Content, Layout};
use std::ffi::c_void;
use std::path::Path;

#[no_mangle]
pub extern "C" fn es_side_panel_layout(content: &Content) -> Layout {
    side_panel::layout(content)
}

#[no_mangle]
pub extern "C" fn es_memory_of_machine() -> Usage {
    memory::read_machine()
}

#[no_mangle]
pub extern "C" fn es_memory_of_cards() -> Usage {
    memory::read_cards(Path::new("/sys/class/drm"))
}

#[no_mangle]
pub extern "C" fn es_memory_of_nvidia() -> Usage {
    memory::read_nvidia()
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_memory_text(usage: &Usage, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(usage.text().as_bytes()) };
}
