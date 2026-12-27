//! The size of the window and of the screen of ES in it.

use es_utils::display::Chosen;
use es_utils::geometry::{Rect, Screen, Transform};

#[no_mangle]
pub extern "C" fn es_display_is_maximized(chosen: &Chosen) -> bool {
    chosen.is_maximized()
}

/// The size before the window is there. The margins of the screen are 0.
#[no_mangle]
pub extern "C" fn es_display_first_size(chosen: &Chosen, width: i32, height: i32) -> Screen {
    chosen.first_size((width, height))
}

/// Goes to a monitor, and gives the place of the window.
#[no_mangle]
pub extern "C" fn es_display_go_to(
    chosen: &Chosen,
    monitor: Rect,
    screen: &mut Screen,
    x: &mut i32,
    y: &mut i32,
) {
    (*x, *y) = chosen.go_to(monitor, screen);
}

/// The size that a window on the whole monitor really has.
#[no_mangle]
pub extern "C" fn es_display_real_size(
    chosen: &Chosen,
    width: i32,
    height: i32,
    screen: &mut Screen,
) {
    chosen.real_size(width, height, screen);
}

#[no_mangle]
pub extern "C" fn es_screen_viewport(screen: &Screen) -> Rect {
    screen.viewport()
}

#[no_mangle]
pub extern "C" fn es_screen_viewport_with_margins(screen: &Screen) -> Rect {
    screen.viewport_with_margins()
}

#[no_mangle]
pub extern "C" fn es_screen_projection(screen: &Screen, out: &mut Transform) {
    *out = screen.projection();
}
