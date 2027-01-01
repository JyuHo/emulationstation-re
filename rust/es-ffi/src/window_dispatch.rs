//! The decisions of the window: input routing, render and update plans, the splash screen and screenshots.

use crate::text::{sink, Append, Text};
use es_utils::main_window::{Page, Rest};
use es_utils::time::Date;
use es_utils::window::Frames;
use es_utils::window_dispatch::{
    self, CancelScreenSaver, ClockHelpFallback, ClockPlacement, CustomSplash, EarlyHelpPlan,
    InputRoute, RenderOverlayPlan, RenderPlan, ScreenSaverInput,
};
use std::ffi::c_void;

type FirstPlayerDevice = unsafe extern "C" fn(*mut c_void) -> i32;
type HasCurrentGame = unsafe extern "C" fn(*mut c_void) -> bool;
type AllowSleep = unsafe extern "C" fn(*mut c_void) -> bool;
type PathExists = unsafe extern "C" fn(*mut c_void, Text) -> bool;
type ZIndex = unsafe extern "C" fn(*const c_void) -> f32;

/// Whether a pad is ignored because only the first player can use the menus.
///
/// # Safety
/// `first_player` is a valid callback when it is not null.
#[no_mangle]
pub unsafe extern "C" fn es_window_input_filtered(
    device_index: i32,
    first_joystick_only: bool,
    context: *mut c_void,
    first_player: Option<FirstPlayerDevice>,
) -> bool {
    window_dispatch::input_filtered(device_index, first_joystick_only, || {
        first_player.and_then(|callback| {
            // SAFETY: guaranteed by the caller
            let index = unsafe { callback(context) };
            (index >= 0).then_some(index)
        })
    })
}

/// The screensaver controls: next video, consumed release, launch, or none.
///
/// # Safety
/// `behavior` is valid, and `has_current_game` is a valid callback when it is not null.
#[no_mangle]
pub unsafe extern "C" fn es_window_screen_saver_input(
    rest: &mut Rest,
    has_screen_saver: bool,
    is_active: bool,
    controls_enabled: bool,
    behavior: Text,
    mapped_right_like: bool,
    mapped_select: bool,
    mapped_start: bool,
    value_nonzero: bool,
    context: *mut c_void,
    has_current_game: Option<HasCurrentGame>,
) -> ScreenSaverInput {
    // SAFETY: guaranteed by the caller
    let behavior = unsafe { behavior.get() };
    window_dispatch::screen_saver_input(
        rest,
        has_screen_saver,
        is_active,
        controls_enabled,
        behavior,
        mapped_right_like,
        mapped_select,
        mapped_start,
        value_nonzero,
        || {
            has_current_game.is_some_and(|callback| {
                // SAFETY: guaranteed by the caller
                unsafe { callback(context) }
            })
        },
    )
}

/// Forces the wake up process of a screensaver launch.
#[no_mangle]
pub extern "C" fn es_window_input_force_sleep(rest: &mut Rest) {
    window_dispatch::force_sleep(rest);
}

/// Cancels the screensaver: wakes the rest state and decides whether to stop the rendered one.
#[no_mangle]
pub extern "C" fn es_window_cancel_screensaver(
    rest: &mut Rest,
    has_screen_saver: bool,
    is_rendered: bool,
) -> CancelScreenSaver {
    window_dispatch::cancel_screensaver(rest, has_screen_saver, is_rendered)
}

/// Where an input goes after the keyboard shortcuts did not consume it.
#[no_mangle]
pub extern "C" fn es_window_input_route(
    is_shortcut: bool,
    has_controller_activity: bool,
    has_gui: bool,
) -> InputRoute {
    window_dispatch::input_route(is_shortcut, has_controller_activity, has_gui)
}

/// The flags of a page of the window.
#[no_mangle]
pub extern "C" fn es_window_page(
    is_msg_box: bool,
    is_popup_tag: bool,
    is_loading_tag: bool,
) -> Page {
    window_dispatch::page(is_msg_box, is_popup_tag, is_loading_tag)
}

/// Which elements the main render pass draws around the pages.
#[allow(clippy::too_many_arguments)]
#[no_mangle]
pub extern "C" fn es_window_render_plan(
    stack_size: usize,
    full_screen_menus: bool,
    is_small_screen: bool,
    draw_framerate: bool,
    has_frame_data_text: bool,
    draw_clock: bool,
    has_clock: bool,
    show_controller_activity: bool,
    has_controller_activity: bool,
    rendered_help_prompts: bool,
    has_battery_indicator: bool,
) -> RenderPlan {
    window_dispatch::render_plan(
        stack_size,
        full_screen_menus,
        is_small_screen,
        draw_framerate,
        has_frame_data_text,
        draw_clock,
        has_clock,
        show_controller_activity,
        has_controller_activity,
        rendered_help_prompts,
        has_battery_indicator,
    )
}

/// Which elements the overlay render pass draws after the screensaver check.
#[no_mangle]
pub extern "C" fn es_window_render_overlay_plan(
    render_screen_saver: bool,
    has_volume_info: bool,
    volume_popup: bool,
    has_calibration_text: bool,
    has_guns: bool,
    draw_gun_crosshair: bool,
) -> RenderOverlayPlan {
    window_dispatch::render_overlay_plan(
        render_screen_saver,
        has_volume_info,
        volume_popup,
        has_calibration_text,
        has_guns,
        draw_gun_crosshair,
    )
}

/// Whether ES falls asleep this frame, with the screensaver allowed to permit it.
///
/// # Safety
/// `allow_sleep` is a valid callback when it is not null.
#[no_mangle]
pub unsafe extern "C" fn es_window_render_sleep(
    rest: &mut Rest,
    screensaver_time: u32,
    has_screen_saver: bool,
    context: *mut c_void,
    allow_sleep: Option<AllowSleep>,
) -> bool {
    window_dispatch::render_sleep(rest, screensaver_time, has_screen_saver, || {
        allow_sleep.is_some_and(|callback| {
            // SAFETY: guaranteed by the caller
            unsafe { callback(context) }
        })
    })
}

/// Whether the backdrop of a popup page is blurred.
#[no_mangle]
pub extern "C" fn es_window_blur_enabled(menu_backdrop_blur: bool) -> bool {
    window_dispatch::blur_enabled(menu_backdrop_blur)
}

/// Takes a pending screenshot request: true once, and clears it.
///
/// # Safety
/// `requested` is valid.
#[no_mangle]
pub unsafe extern "C" fn es_window_take_screenshot_request(requested: *mut bool) -> bool {
    // SAFETY: guaranteed by the caller
    window_dispatch::take_screenshot_request(unsafe { &mut *requested })
}

/// The name of a screenshot at a local broken-down time.
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_window_screenshot_name(date: Date, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&window_dispatch::screenshot_name(date)) }
}

/// The path of a screenshot in a folder, at a local broken-down time.
///
/// # Safety
/// The folder is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_window_screenshot_path(
    folder: Text,
    date: Date,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let name = window_dispatch::screenshot_path(unsafe { folder.get() }, date);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&name) }
}

/// The notification of a screenshot, saved or failed.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_window_screenshot_message(
    is_saved: bool,
    name: Text,
    saved_label: Text,
    failed_label: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (name, saved, failed) = unsafe { (name.get(), saved_label.get(), failed_label.get()) };
    let message = window_dispatch::screenshot_message(is_saved, name, saved, failed);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&message) }
}

/// How the early help bar is drawn, and that the help prompts were rendered.
#[no_mangle]
pub extern "C" fn es_window_early_help(opacity: u8) -> EarlyHelpPlan {
    window_dispatch::early_help_plan(opacity)
}

/// Whether the alternate splash screen setting is used.
///
/// # Safety
/// The text is valid, and `exists` is a valid callback when it is not null.
#[no_mangle]
pub unsafe extern "C" fn es_window_use_alternate_splash(
    alternate: Text,
    context: *mut c_void,
    exists: Option<PathExists>,
) -> bool {
    // SAFETY: guaranteed by the caller
    let alternate = unsafe { alternate.get() };
    window_dispatch::use_alternate_splash(alternate, |path| {
        exists.is_some_and(|callback| {
            // SAFETY: guaranteed by the caller
            unsafe { callback(context, path.into()) }
        })
    })
}

/// What the custom splash screen does: hidden, given image, or the custom image.
///
/// # Safety
/// The path is valid, and `exists` is a valid callback when it is not null.
#[no_mangle]
pub unsafe extern "C" fn es_window_custom_splash(
    hide_window: bool,
    image_path: Text,
    context: *mut c_void,
    exists: Option<PathExists>,
) -> CustomSplash {
    // SAFETY: guaranteed by the caller
    let image_path = unsafe { image_path.get() };
    window_dispatch::custom_splash(hide_window, image_path, |path| {
        exists.is_some_and(|callback| {
            // SAFETY: guaranteed by the caller
            unsafe { callback(context, path.into()) }
        })
    })
}

/// Whether the splash screen has to be created before it is updated and rendered.
#[no_mangle]
pub extern "C" fn es_window_splash_create(has_splash: bool) -> bool {
    window_dispatch::splash_create(has_splash)
}

/// Whether an existing splash is rendered.
#[no_mangle]
pub extern "C" fn es_window_splash_render(has_splash: bool) -> bool {
    window_dispatch::splash_render(has_splash)
}

/// Whether closing clears an existing splash.
#[no_mangle]
pub extern "C" fn es_window_splash_close(has_splash: bool) -> bool {
    window_dispatch::splash_close(has_splash)
}

/// Advances the frame counter and says whether the FPS text has to be rebuilt.
#[no_mangle]
pub extern "C" fn es_window_update_statistics(
    frames: &mut Frames,
    time: i32,
    draw_framerate: bool,
    counted: &mut Frames,
) -> bool {
    match window_dispatch::statistics_update(frames, time, draw_framerate) {
        Some(value) => {
            *counted = value;
            true
        }
        None => false,
    }
}

/// Whether the clock has to be written again; the rest clock is only advanced when drawn.
#[no_mangle]
pub extern "C" fn es_window_update_clock(
    rest: &mut Rest,
    time: i32,
    draw_clock: bool,
    has_clock: bool,
) -> bool {
    window_dispatch::update_clock(rest, time, draw_clock, has_clock)
}

/// Whether a `tm_year` is after 2000.
#[no_mangle]
pub extern "C" fn es_window_clock_year_is_set(year: i32) -> bool {
    window_dispatch::clock_year_is_set(year)
}

/// The format of the clock with or without the 12 hour mode.
#[no_mangle]
pub extern "C" fn es_window_clock_format(clock_mode_12: bool) -> Text {
    window_dispatch::clock_format(clock_mode_12).into()
}

/// The color of the clock until the theme chooses another one.
#[no_mangle]
pub extern "C" fn es_window_clock_color() -> u32 {
    window_dispatch::CLOCK_COLOR
}

/// Where the clock is on the screen, with the height of its font.
#[no_mangle]
pub extern "C" fn es_window_clock_placement(
    screen_width: i32,
    screen_height: i32,
    font_height: f32,
) -> ClockPlacement {
    window_dispatch::clock_placement(screen_width, screen_height, font_height)
}

/// Which parts of the system help the clock takes when the screen view has no clock.
#[no_mangle]
pub extern "C" fn es_window_clock_fallback(
    has_clock_element: bool,
    has_help_element: bool,
    has_text_color: bool,
    has_font_path: bool,
    has_font_size: bool,
) -> ClockHelpFallback {
    window_dispatch::clock_help_fallback(
        has_clock_element,
        has_help_element,
        has_text_color,
        has_font_path,
        has_font_size,
    )
}

/// Sorts the extras of the screen by z-index, the smallest first, keeping the order of equal ones.
///
/// # Safety
/// `extras` has `count` valid pointers, and `z_index` is a valid callback when it is not null.
#[no_mangle]
pub unsafe extern "C" fn es_window_sort_extras(
    extras: *mut *mut c_void,
    count: usize,
    z_index: Option<ZIndex>,
) {
    if count == 0 {
        return;
    }
    let Some(z_index) = z_index else {
        return;
    };
    // SAFETY: guaranteed by the caller
    let items = unsafe { std::slice::from_raw_parts_mut(extras, count) };
    let z_indices: Vec<f32> = items
        .iter()
        .map(|item| {
            // SAFETY: guaranteed by the caller
            unsafe { z_index((*item).cast_const()) }
        })
        .collect();
    let order = window_dispatch::extras_order(&z_indices);
    let sorted: Vec<*mut c_void> = order.into_iter().map(|place| items[place]).collect();
    items.copy_from_slice(&sorted);
}
