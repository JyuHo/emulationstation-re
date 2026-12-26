//! The pictures and texts of the systems.

use crate::list::List;
use crate::text::Text;
use es_utils::system_extras::{self, Area, Extra, Kind, Seen, Show};

/// `EsExtra` of `es_rust_extras.h`.
#[repr(C)]
pub struct ExtraShown {
    value: Text,
    kind: Kind,
    is_out: bool,
    is_static: bool,
    is_background: bool,
    is_wall: bool,
}

/// # Safety
/// The list and its texts are valid during `'a`.
unsafe fn extras<'a>(list: &List<ExtraShown>) -> Vec<Extra<'a>> {
    // SAFETY: guaranteed by the caller
    let extras = unsafe { list.get() }.iter().map(|extra| unsafe {
        Extra {
            value: extra.value.get(),
            kind: extra.kind,
            is_out: extra.is_out,
            is_static: extra.is_static,
            is_background: extra.is_background,
            is_wall: extra.is_wall,
        }
    });
    extras.collect()
}

/// Writes how each extra is drawn, when a system takes the place of another.
///
/// # Safety
/// The lists are valid, `show_old` and `show_new` have the room for as many as their list.
#[no_mangle]
pub unsafe extern "C" fn es_extras_fade(
    old: List<ExtraShown>,
    new: List<ExtraShown>,
    show_old: *mut Show,
    show_new: *mut Show,
) {
    // SAFETY: guaranteed by the caller
    let (old, new) = unsafe { (extras(&old), extras(&new)) };
    for (show, out) in [
        (system_extras::old(&old, &new), show_old),
        (system_extras::new(&old, &new), show_new),
    ] {
        // SAFETY: guaranteed by the caller
        unsafe { out.copy_from_nonoverlapping(show.as_ptr(), show.len()) };
    }
}

/// Writes the part of the screen where a system is drawn.
#[no_mangle]
pub extern "C" fn es_extras_area(
    place: &[f32; 2],
    size: &[f32; 2],
    screen: &[i32; 2],
    is_horizontal: bool,
    out: &mut Area,
) {
    *out = system_extras::area(*place, *size, *screen, is_horizontal);
}

/// Writes in `area` the part that is seen of an extra that does not move, if it is not whole. Returns whether it is seen.
#[no_mangle]
pub extern "C" fn es_extras_seen(
    place: &[f32; 2],
    screen: &[i32; 2],
    area: &mut Area,
    is_part: &mut bool,
) -> bool {
    let seen = system_extras::seen(*place, [area[2], area[3]], *screen);
    *is_part = matches!(seen, Seen::Part(_));
    if let Seen::Part(part) = seen {
        *area = part;
    }
    seen != Seen::Nothing
}
