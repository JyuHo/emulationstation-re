//! Decisions of the window split from its C++: routing input, ordering what is drawn and updated,
//! the splash screen, screenshots and the early help prompts. The objects, files and renderer stay in C++.

use crate::main_window::{Page, Rest};
use crate::path;
use crate::time::{self, Date};
use crate::window::{self, Frames};

/// What the input dispatch does with the screensaver controls.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum ScreenSaverInput {
    /// Not a control of the screensaver.
    None,
    /// The right or select button was released: only the idle time is reset.
    Consumed,
    /// The right or select button moved to the next video or picture.
    NextVideo,
    /// The start button launches the game shown by the screensaver.
    Launch,
}

/// Whether the pad `device_index` is ignored because only the first player can use the menus.
/// `first_player` is only called when the filter applies, like the lookup of the first pad.
pub fn input_filtered(
    device_index: i32,
    first_joystick_only: bool,
    first_player: impl FnOnce() -> Option<i32>,
) -> bool {
    device_index >= 0
        && first_joystick_only
        && window::is_other_player(device_index, first_player())
}

/// The screensaver controls: an active slideshow or random video can be moved on with right/select,
/// or the game shown can be launched with start. `rest` is updated when right/select resets the idle time.
#[allow(clippy::too_many_arguments)]
pub fn screen_saver_input(
    rest: &mut Rest,
    has_screen_saver: bool,
    is_active: bool,
    controls_enabled: bool,
    behavior: &[u8],
    mapped_right_like: bool,
    mapped_select: bool,
    mapped_start: bool,
    value_nonzero: bool,
    has_current_game: impl FnOnce() -> bool,
) -> ScreenSaverInput {
    if !has_screen_saver {
        return ScreenSaverInput::None;
    }
    let controls_behavior = behavior == b"slideshow" || behavior == b"random video";
    if !(is_active && controls_enabled && controls_behavior) {
        return ScreenSaverInput::None;
    }
    if mapped_right_like || mapped_select {
        rest.idle = 0;
        return if value_nonzero {
            ScreenSaverInput::NextVideo
        } else {
            ScreenSaverInput::Consumed
        };
    }
    if mapped_start && value_nonzero && has_current_game() {
        return ScreenSaverInput::Launch;
    }
    ScreenSaverInput::None
}

/// Forces the wake up process of a launch that already cancelled the screensaver.
pub fn force_sleep(rest: &mut Rest) {
    rest.is_sleeping = true;
}

/// What cancelling the screensaver does besides waking the rest state.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct CancelScreenSaver {
    /// The screensaver was drawn and must be stopped.
    pub stop: bool,
    /// The rest state was sleeping and the wake event must be fired.
    pub wakes: bool,
    /// The input is consumed: cancelling either stopped the screensaver or woke ES.
    pub consumed: bool,
}

/// Cancels the screensaver: wakes the rest state, then decides whether the rendered screensaver has
/// to be stopped. `rest` is updated before anything else, as the old code did.
pub fn cancel_screensaver(
    rest: &mut Rest,
    has_screen_saver: bool,
    is_rendered: bool,
) -> CancelScreenSaver {
    let wakes = rest.wakes();
    let stop = has_screen_saver && is_rendered;
    CancelScreenSaver {
        stop,
        wakes,
        consumed: stop || wakes,
    }
}

/// Where an input goes after the keyboard shortcuts did not consume it.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct InputRoute {
    pub controller_activity: bool,
    pub gui: bool,
}

/// Routes an input to the controller activity indicator and the top GUI, unless a shortcut took it.
pub fn input_route(is_shortcut: bool, has_controller_activity: bool, has_gui: bool) -> InputRoute {
    if is_shortcut {
        InputRoute {
            controller_activity: false,
            gui: false,
        }
    } else {
        InputRoute {
            controller_activity: has_controller_activity,
            gui: has_gui,
        }
    }
}

/// The flags of a page of the window from the checks `GuiComponent` gives.
pub fn page(is_msg_box: bool, is_popup_tag: bool, is_loading_tag: bool) -> Page {
    Page {
        is_popup: is_msg_box || is_popup_tag,
        is_loading: is_loading_tag,
    }
}

/// What the main pass of `Window::render` draws around the pages.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct RenderPlan {
    /// A page of a small screen covers what is around it.
    pub has_surroundings: bool,
    pub help: bool,
    pub statistics: bool,
    pub clock: bool,
    pub controller_activity: bool,
    pub battery: bool,
}

/// Decides which elements of the window are drawn after the pages and gun borders.
#[allow(clippy::too_many_arguments)]
pub fn render_plan(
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
    let has_surroundings = stack_size < 2 || !full_screen_menus;
    RenderPlan {
        has_surroundings,
        help: has_surroundings && !rendered_help_prompts,
        statistics: draw_framerate && has_frame_data_text,
        clock: draw_clock && has_clock && has_surroundings,
        controller_activity: show_controller_activity
            && has_controller_activity
            && (stack_size < 2 || !is_small_screen),
        battery: has_battery_indicator && has_surroundings,
    }
}

/// What the overlay part of `Window::render` draws after the screensaver start check.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct RenderOverlayPlan {
    /// The notification popups and the async notifications.
    pub notifications: bool,
    /// The screensaver is always rendered, even when it is not there, because it can fade out.
    pub render_screen_saver: bool,
    pub screen_extras: bool,
    pub volume: bool,
    pub calibration: bool,
    pub gun_aims: bool,
}

/// Decides the visibility of the elements drawn after the screensaver start check.
pub fn render_overlay_plan(
    render_screen_saver: bool,
    has_volume_info: bool,
    volume_popup: bool,
    has_calibration_text: bool,
    has_guns: bool,
    draw_gun_crosshair: bool,
) -> RenderOverlayPlan {
    let show_around_saver = !render_screen_saver;
    RenderOverlayPlan {
        notifications: show_around_saver,
        render_screen_saver: true,
        screen_extras: show_around_saver,
        volume: has_volume_info && volume_popup,
        calibration: has_calibration_text,
        gun_aims: show_around_saver && has_guns && draw_gun_crosshair,
    }
}

/// The sleep event of `Window::render`: the screensaver may forbid sleeping, and a missing
/// screensaver allows it. `allow_sleep` is only called when there is a screensaver.
pub fn render_sleep(
    rest: &mut Rest,
    screensaver_time: u32,
    has_screen_saver: bool,
    allow_sleep: impl FnOnce() -> bool,
) -> bool {
    let is_allowed = !has_screen_saver || allow_sleep();
    rest.falls_asleep(screensaver_time, is_allowed)
}

/// Whether the backdrop of a popup page is blurred.
pub fn blur_enabled(menu_backdrop_blur: bool) -> bool {
    menu_backdrop_blur
}

/// Takes a pending screenshot request: true once, then the request is cleared.
pub fn take_screenshot_request(requested: &mut bool) -> bool {
    std::mem::take(requested)
}

/// The name of a screenshot at the local broken-down time of C: `ES-<YYYYMMDD-HHMMSS>.png`.
pub fn screenshot_name(date: Date) -> Vec<u8> {
    let mut name = b"ES-".to_vec();
    time::format(&date, b"%Y%m%d-%H%M%S", &mut name);
    name.extend_from_slice(b".png");
    name
}

/// The path of a screenshot in `folder`, combined like `Utils::FileSystem::combine`.
pub fn screenshot_path(folder: &[u8], date: Date) -> Vec<u8> {
    path::combine(folder, &screenshot_name(date))
}

/// The notification shown after a screenshot: the saved label and the name, or the failed label.
pub fn screenshot_message(
    is_saved: bool,
    name: &[u8],
    saved_label: &[u8],
    failed_label: &[u8],
) -> Vec<u8> {
    if is_saved {
        let mut message = Vec::with_capacity(saved_label.len() + 2 + name.len());
        message.extend_from_slice(saved_label);
        message.extend_from_slice(b": ");
        message.extend_from_slice(name);
        message
    } else {
        failed_label.to_vec()
    }
}

/// What `renderHelpPromptsEarly` does with the help bar.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum EarlyHelpAction {
    /// The opacity is 0: nothing is drawn.
    Nothing,
    /// The help bar is drawn with the given opacity, then its own opacity is restored.
    WithOpacity,
    /// The opacity is 255: the help bar is drawn as it is.
    Normal,
}

/// The decision for an early help render, with the flag that it was rendered.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct EarlyHelpPlan {
    pub action: EarlyHelpAction,
    pub rendered_prompts: bool,
}

/// Decides how the early help bar is drawn. Any call marks the help prompts as rendered.
pub fn early_help_plan(opacity: u8) -> EarlyHelpPlan {
    let action = match opacity {
        255 => EarlyHelpAction::Normal,
        0 => EarlyHelpAction::Nothing,
        _ => EarlyHelpAction::WithOpacity,
    };
    EarlyHelpPlan {
        action,
        rendered_prompts: true,
    }
}

/// The custom splash image kept in the settings is used when it is not empty and exists.
/// `exists` is only called for a non-empty path, like the `&&` of the old code.
pub fn use_alternate_splash(alternate: &[u8], exists: impl FnOnce(&[u8]) -> bool) -> bool {
    !alternate.is_empty() && exists(alternate)
}

/// What `setCustomSplashScreen` does before creating the splash.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum CustomSplash {
    Hidden,
    UseGivenImage,
    UseCustomImage,
}

/// Decides whether the custom splash is hidden, uses the given image or the custom splash image.
/// `image_exists` is only called when the window is not hidden, as the old code did.
pub fn custom_splash(
    hide_window: bool,
    image_path: &[u8],
    image_exists: impl FnOnce(&[u8]) -> bool,
) -> CustomSplash {
    if hide_window {
        CustomSplash::Hidden
    } else if image_exists(image_path) {
        CustomSplash::UseGivenImage
    } else {
        CustomSplash::UseCustomImage
    }
}

/// The splash is created when it does not exist yet, then updated and rendered.
pub fn splash_create(has_splash: bool) -> bool {
    !has_splash
}

/// `renderSplashScreen(opacity, swapBuffers)` only renders an existing splash.
pub fn splash_render(has_splash: bool) -> bool {
    has_splash
}

/// `closeSplashScreen` only has to clear an existing splash.
pub fn splash_close(has_splash: bool) -> bool {
    has_splash
}

/// Whether the frames count a new FPS text during this update. `frames` is advanced even when the
/// framerate is not drawn, as the old code did.
pub fn statistics_update(frames: &mut Frames, time: i32, draw_framerate: bool) -> Option<Frames> {
    let counted = frames.add(time)?;
    draw_framerate.then_some(counted)
}

/// Whether the clock has to be written again. When the clock is not drawn, or there is no clock,
/// the rest clock is not advanced, as the old short-circuit did.
pub fn update_clock(rest: &mut Rest, time: i32, draw_clock: bool, has_clock: bool) -> bool {
    draw_clock && has_clock && rest.clock_is_late(time)
}

/// Before 2001 the computer has no clock, and no network yet: the time has no value.
pub fn clock_year_is_set(year: i32) -> bool {
    year > 100
}

/// The format of the clock, with the clock mode of the settings.
pub fn clock_format(clock_mode_12: bool) -> &'static [u8] {
    if clock_mode_12 {
        b"%I:%M %p"
    } else {
        b"%H:%M"
    }
}

/// The color of the clock until the theme chooses another one.
pub const CLOCK_COLOR: u32 = 0x777777FF;

/// The place and the size of the clock of the window.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct ClockPlacement {
    pub x: f32,
    pub y: f32,
    pub width: f32,
    pub height: f32,
}

/// Where the clock is on the screen, from its size and the height of its font.
pub fn clock_placement(screen_width: i32, screen_height: i32, font_height: f32) -> ClockPlacement {
    ClockPlacement {
        x: (f64::from(screen_width) * 0.94) as f32,
        y: (f64::from(screen_height) * 0.9965 - f64::from(font_height)) as f32,
        width: (f64::from(screen_width) * 0.05) as f32,
        height: 0.0,
    }
}

/// The parts of the system help that the clock takes when the screen view has no clock.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(C)]
pub struct ClockHelpFallback {
    pub use_color: bool,
    pub use_font: bool,
}

/// `Window::onThemeChanged`: without a clock in the screen view, the clock takes the color and the font of
/// `<view name="system"><helpsystem name="help">` when they are set.
pub fn clock_help_fallback(
    has_clock_element: bool,
    has_help_element: bool,
    has_text_color: bool,
    has_font_path: bool,
    has_font_size: bool,
) -> ClockHelpFallback {
    let use_help = !has_clock_element && has_help_element;
    ClockHelpFallback {
        use_color: use_help && has_text_color,
        use_font: use_help && (has_font_path || has_font_size),
    }
}

/// The order of the extras of the screen: the smallest z-index first, equal ones in their order.
/// A NaN z-index compares equal, where C++ leaves the comparison undefined.
pub fn extras_order(z_indices: &[f32]) -> Vec<usize> {
    let mut order: Vec<usize> = (0..z_indices.len()).collect();
    order.sort_by(|&a, &b| {
        z_indices[a]
            .partial_cmp(&z_indices[b])
            .unwrap_or(std::cmp::Ordering::Equal)
    });
    order
}

#[cfg(test)]
mod tests {
    use super::*;

    const REST: Rest = Rest {
        idle: 0,
        clock: 0,
        is_sleeping: false,
        is_next_short: false,
    };

    fn date(year: i32, month: i32, day: i32, hour: i32, minute: i32, second: i32) -> Date {
        Date {
            year: year - 1900,
            month: month - 1,
            day,
            hour,
            minute,
            second,
        }
    }

    fn string(bytes: Vec<u8>) -> String {
        String::from_utf8(bytes).expect("only ASCII")
    }

    #[test]
    fn first_joystick_filter() {
        let mut called = 0;
        let mut filter = |device, only, first| {
            called = 0;
            let filtered = input_filtered(device, only, || {
                called += 1;
                first
            });
            (filtered, called)
        };
        assert_eq!(filter(-1, true, Some(2)), (false, 0));
        assert_eq!(filter(0, false, Some(2)), (false, 0));
        assert_eq!(filter(2, true, Some(2)), (false, 1));
        assert_eq!(filter(1, true, Some(2)), (true, 1));
        assert_eq!(filter(0, true, Some(0)), (false, 1));
        assert_eq!(filter(0, true, None), (false, 1));
        assert_eq!(filter(1, true, None), (true, 1));
    }

    #[test]
    fn screensaver_controls() {
        let control = |rest: &mut Rest,
                       has,
                       active,
                       controls,
                       behavior: &[u8],
                       right,
                       select,
                       start,
                       value,
                       game: &mut bool,
                       game_value| {
            let mut called = false;
            let action = screen_saver_input(
                rest,
                has,
                active,
                controls,
                behavior,
                right,
                select,
                start,
                value,
                || {
                    called = true;
                    game_value
                },
            );
            *game = called;
            action
        };

        let mut rest = REST;
        let mut called = false;
        assert_eq!(
            control(
                &mut rest,
                false,
                true,
                true,
                b"slideshow",
                true,
                true,
                true,
                true,
                &mut called,
                true
            ),
            ScreenSaverInput::None
        );
        assert!(!called && rest == REST);
        for (active, controls, behavior) in [
            (false, true, b"slideshow".as_slice()),
            (true, false, b"slideshow"),
            (true, true, b"dim"),
            (true, true, b"black"),
            (true, true, b""),
        ] {
            assert_eq!(
                control(
                    &mut rest,
                    true,
                    active,
                    controls,
                    behavior,
                    true,
                    true,
                    true,
                    true,
                    &mut called,
                    true
                ),
                ScreenSaverInput::None
            );
            assert!(!called && rest == REST);
        }

        rest.idle = 42;
        assert_eq!(
            control(
                &mut rest,
                true,
                true,
                true,
                b"slideshow",
                true,
                false,
                true,
                true,
                &mut called,
                true
            ),
            ScreenSaverInput::NextVideo
        );
        assert_eq!(rest.idle, 0);
        assert!(!called);

        rest.idle = 42;
        assert_eq!(
            control(
                &mut rest,
                true,
                true,
                true,
                b"random video",
                false,
                true,
                true,
                false,
                &mut called,
                true
            ),
            ScreenSaverInput::Consumed
        );
        assert_eq!(rest.idle, 0);
        assert!(!called);

        rest.idle = 42;
        assert_eq!(
            control(
                &mut rest,
                true,
                true,
                true,
                b"random video",
                false,
                false,
                true,
                false,
                &mut called,
                true
            ),
            ScreenSaverInput::None
        );
        assert_eq!(rest.idle, 42);
        assert!(!called);

        assert_eq!(
            control(
                &mut rest,
                true,
                true,
                true,
                b"slideshow",
                false,
                false,
                true,
                true,
                &mut called,
                true
            ),
            ScreenSaverInput::Launch
        );
        assert!(called && rest.idle == 42);

        assert_eq!(
            control(
                &mut rest,
                true,
                true,
                true,
                b"slideshow",
                false,
                false,
                true,
                true,
                &mut called,
                false
            ),
            ScreenSaverInput::None
        );
        assert!(called);

        assert_eq!(
            control(
                &mut rest,
                true,
                true,
                true,
                b"slideshow",
                false,
                false,
                true,
                false,
                &mut called,
                true
            ),
            ScreenSaverInput::None
        );
        assert!(!called);

        // right/select wins over start
        assert_eq!(
            control(
                &mut rest,
                true,
                true,
                true,
                b"slideshow",
                true,
                true,
                true,
                true,
                &mut called,
                true
            ),
            ScreenSaverInput::NextVideo
        );
        assert!(!called);
    }

    #[test]
    fn cancel_and_routes() {
        let mut rest = Rest {
            idle: 100,
            clock: 5,
            is_sleeping: true,
            is_next_short: false,
        };
        assert_eq!(
            cancel_screensaver(&mut rest, false, false),
            CancelScreenSaver {
                stop: false,
                wakes: true,
                consumed: true
            }
        );
        assert_eq!((rest.idle, rest.is_sleeping, rest.clock), (0, false, 5));

        rest.idle = 100;
        assert_eq!(
            cancel_screensaver(&mut rest, true, true),
            CancelScreenSaver {
                stop: true,
                wakes: false,
                consumed: true
            }
        );
        // es_rest_wakes always resets the idle time, even when ES was not sleeping
        assert_eq!((rest.idle, rest.is_sleeping), (0, false));

        assert_eq!(
            cancel_screensaver(&mut rest, true, false),
            CancelScreenSaver {
                stop: false,
                wakes: false,
                consumed: false
            }
        );
        force_sleep(&mut rest);
        assert!(rest.is_sleeping);

        assert_eq!(
            input_route(true, true, true),
            InputRoute {
                controller_activity: false,
                gui: false
            }
        );
        assert_eq!(
            input_route(false, true, false),
            InputRoute {
                controller_activity: true,
                gui: false
            }
        );
        assert_eq!(
            input_route(false, false, true),
            InputRoute {
                controller_activity: false,
                gui: true
            }
        );
    }

    #[test]
    fn pages_and_blur() {
        for is_msg_box in [false, true] {
            for is_popup_tag in [false, true] {
                for is_loading_tag in [false, true] {
                    let flags = page(is_msg_box, is_popup_tag, is_loading_tag);
                    assert_eq!(flags.is_popup, is_msg_box || is_popup_tag);
                    assert_eq!(flags.is_loading, is_loading_tag);
                }
            }
        }
        assert!(blur_enabled(true) && !blur_enabled(false));
    }

    #[test]
    fn render_plans() {
        let plan = render_plan(
            2, true, false, true, true, true, true, true, true, false, true,
        );
        assert_eq!(
            plan,
            RenderPlan {
                has_surroundings: false,
                help: false,
                statistics: true,
                clock: false,
                controller_activity: true,
                battery: false
            }
        );
        let plan = render_plan(
            1, true, true, false, true, true, true, true, true, false, true,
        );
        assert_eq!(
            plan,
            RenderPlan {
                has_surroundings: true,
                help: true,
                statistics: false,
                clock: true,
                controller_activity: true,
                battery: true
            }
        );
        let plan = render_plan(
            3, false, true, true, false, false, true, false, true, true, false,
        );
        assert_eq!(
            plan,
            RenderPlan {
                has_surroundings: true,
                help: false,
                statistics: false,
                clock: false,
                controller_activity: false,
                battery: false
            }
        );
        let plan = render_plan(
            2, true, true, true, true, true, false, true, false, false, true,
        );
        assert_eq!(
            plan,
            RenderPlan {
                has_surroundings: false,
                help: false,
                statistics: true,
                clock: false,
                controller_activity: false,
                battery: false
            }
        );
    }

    #[test]
    fn overlay_and_sleep() {
        let overlay = render_overlay_plan(true, true, true, true, true, true);
        assert_eq!(
            overlay,
            RenderOverlayPlan {
                notifications: false,
                render_screen_saver: true,
                screen_extras: false,
                volume: true,
                calibration: true,
                gun_aims: false
            }
        );
        let overlay = render_overlay_plan(false, true, false, false, true, true);
        assert_eq!(
            overlay,
            RenderOverlayPlan {
                notifications: true,
                render_screen_saver: true,
                screen_extras: true,
                volume: false,
                calibration: false,
                gun_aims: true
            }
        );
        let overlay = render_overlay_plan(false, false, true, true, false, true);
        assert!(overlay.notifications && overlay.screen_extras && !overlay.volume);
        assert!(!overlay.gun_aims && overlay.calibration);

        let mut rest = REST;
        let mut called = false;
        assert!(!render_sleep(&mut rest, 100, false, || {
            called = true;
            false
        }));
        assert!(!called);
        rest.idle = 100;
        let mut calls = 0;
        assert!(!render_sleep(&mut rest, 0, true, || {
            calls += 1;
            true
        }));
        assert_eq!((calls, rest.is_sleeping), (1, false));
        assert!(render_sleep(&mut rest, 100, true, || {
            calls += 1;
            true
        }));
        assert!(rest.is_sleeping && calls == 2);
        assert!(!render_sleep(&mut rest, 100, true, || {
            calls += 1;
            true
        }));
        assert!(rest.is_sleeping && calls == 3);
        let mut rest = Rest { idle: 100, ..REST };
        assert!(!render_sleep(&mut rest, 100, true, || false));
        assert!(!rest.is_sleeping);
    }

    #[test]
    fn screenshots() {
        let epoch = date(1970, 1, 1, 0, 0, 0);
        assert_eq!(string(screenshot_name(epoch)), "ES-19700101-000000.png");
        assert_eq!(
            string(screenshot_path(
                b"/home/user/.emulationstation/screenshots",
                epoch
            )),
            "/home/user/.emulationstation/screenshots/ES-19700101-000000.png"
        );
        assert_eq!(
            string(screenshot_path(b"/a/", date(2024, 2, 29, 23, 59, 59))),
            "/a/ES-20240229-235959.png"
        );
        assert_eq!(
            string(screenshot_path(b"", date(2000, 1, 1, 0, 0, 0))),
            "ES-20000101-000000.png"
        );
        assert_eq!(
            string(screenshot_name(date(2038, 1, 19, 3, 14, 8))),
            "ES-20380119-031408.png"
        );

        let mut requested = true;
        assert!(take_screenshot_request(&mut requested) && !requested);
        assert!(!take_screenshot_request(&mut requested) && !requested);

        assert_eq!(
            string(screenshot_message(true, b"ES-1.png", b"SAVED", b"FAILED")),
            "SAVED: ES-1.png"
        );
        assert_eq!(
            string(screenshot_message(false, b"ES-1.png", b"SAVED", b"FAILED")),
            "FAILED"
        );
        assert_eq!(string(screenshot_message(false, b"", b"", b"x")), "x");
    }

    #[test]
    fn early_help_and_splash() {
        assert_eq!(
            early_help_plan(0),
            EarlyHelpPlan {
                action: EarlyHelpAction::Nothing,
                rendered_prompts: true
            }
        );
        assert_eq!(
            early_help_plan(255),
            EarlyHelpPlan {
                action: EarlyHelpAction::Normal,
                rendered_prompts: true
            }
        );
        for opacity in 1..=254u8 {
            assert_eq!(
                early_help_plan(opacity),
                EarlyHelpPlan {
                    action: EarlyHelpAction::WithOpacity,
                    rendered_prompts: true
                }
            );
        }

        let mut called = 0;
        assert!(!use_alternate_splash(b"", |_| {
            called += 1;
            true
        }));
        assert_eq!(called, 0);
        assert!(use_alternate_splash(b"/a.png", |path| {
            called += 1;
            path == b"/a.png"
        }));
        assert!(!use_alternate_splash(b"/a.png", |_| {
            called += 1;
            false
        }));
        assert_eq!(called, 2);

        let mut called = 0;
        assert_eq!(
            custom_splash(true, b"/game.png", |_| {
                called += 1;
                true
            }),
            CustomSplash::Hidden
        );
        assert_eq!(called, 0);
        assert_eq!(
            custom_splash(false, b"/game.png", |path| {
                called += 1;
                path == b"/game.png"
            }),
            CustomSplash::UseGivenImage
        );
        assert_eq!(
            custom_splash(false, b"/game.png", |_| {
                called += 1;
                false
            }),
            CustomSplash::UseCustomImage
        );
        assert_eq!(called, 2);

        assert!(splash_create(false) && !splash_create(true));
        assert!(splash_render(true) && !splash_render(false));
        assert!(splash_close(true) && !splash_close(false));
    }

    #[test]
    fn update_guards() {
        let mut frames = Frames {
            time: 0,
            count: 0,
            average: 10,
        };
        assert!(statistics_update(&mut frames, 200, false).is_none());
        assert_eq!((frames.time, frames.count), (200, 1));
        assert!(statistics_update(&mut frames, 100, false).is_none());
        assert_eq!((frames.time, frames.count, frames.average), (0, 0, 150));

        frames = Frames {
            time: 0,
            count: 0,
            average: 10,
        };
        assert!(statistics_update(&mut frames, 250, true).is_none());
        assert_eq!((frames.time, frames.count), (250, 1));
        let counted = statistics_update(&mut frames, 1, true);
        let counted = counted.expect("the frame is counted");
        assert_eq!(
            (counted.time, counted.count, counted.average),
            (251, 2, 125)
        );
        assert_eq!((frames.time, frames.count), (0, 0));
        assert!(statistics_update(&mut frames, i32::MAX, true).is_some());
        assert_eq!(
            (frames.time, frames.count, frames.average),
            (0, 0, i32::MAX)
        );
        assert!(statistics_update(&mut frames, -2_000_000_000, false).is_none());
        assert_eq!(frames.time, -2_000_000_000);
        assert!(statistics_update(&mut frames, 2_000_000_000, false).is_none());
        assert_eq!(frames.time, 0);

        let mut rest = Rest {
            idle: 0,
            clock: 1000,
            is_sleeping: false,
            is_next_short: false,
        };
        assert!(!update_clock(&mut rest, 10, false, true));
        assert_eq!(rest.clock, 1000);
        assert!(!update_clock(&mut rest, 10, true, false));
        assert_eq!(rest.clock, 1000);
        assert!(!update_clock(&mut rest, 10, true, true));
        assert_eq!(rest.clock, 990);
        assert!(!update_clock(&mut rest, 989, true, true));
        assert_eq!(rest.clock, 1);
        assert!(update_clock(&mut rest, 1, true, true));
        assert_eq!(rest.clock, 1000);
        // A huge delta wraps with the i32 arithmetic of the old code
        assert!(update_clock(&mut rest, i32::MIN, true, true));
        assert_eq!(rest.clock, 1000);
        rest.clock = i32::MIN + 10;
        assert!(!update_clock(&mut rest, i32::MIN, true, true));
        assert_eq!(rest.clock, 10);

        assert!(!clock_year_is_set(100));
        assert!(clock_year_is_set(101));
        assert!(!clock_year_is_set(-1));
        assert_eq!(clock_format(false), b"%H:%M");
        assert_eq!(clock_format(true), b"%I:%M %p");
    }

    #[test]
    fn clock_and_extras() {
        assert_eq!(CLOCK_COLOR, 0x777777FF);
        assert_eq!(
            clock_placement(1000, 500, 20.0),
            ClockPlacement {
                x: 940.0,
                y: 478.25,
                width: 50.0,
                height: 0.0,
            }
        );
        for mask in 0..32u8 {
            let has_clock = mask & 1 != 0;
            let has_help = mask & 2 != 0;
            let has_text_color = mask & 4 != 0;
            let has_font_path = mask & 8 != 0;
            let has_font_size = mask & 16 != 0;
            let fallback = clock_help_fallback(
                has_clock,
                has_help,
                has_text_color,
                has_font_path,
                has_font_size,
            );
            let wanted_help = !has_clock && has_help;
            assert_eq!(fallback.use_color, wanted_help && has_text_color);
            assert_eq!(
                fallback.use_font,
                wanted_help && (has_font_path || has_font_size)
            );
        }
        assert_eq!(extras_order(&[]), Vec::<usize>::new());
        assert_eq!(extras_order(&[2.0, 1.0, 2.0, 3.0]), vec![1, 0, 2, 3]);
        assert_eq!(extras_order(&[-1.0, -1.0, -2.0, 0.0]), vec![2, 0, 1, 3]);
        assert_eq!(extras_order(&[f32::NAN, 1.0]), vec![0, 1]);
    }
}
