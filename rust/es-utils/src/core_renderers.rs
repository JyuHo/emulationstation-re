//! The decisions of the renderer and of its window: the screen geometry, the settings of small
//! screens, the size of a resized window, the OpenGL context that the driver accepts, the swap
//! interval, the shaders and the flag that asks for a new frame.
//!
//! SDL, OpenGL and the window stay in C++ (`Renderer*.cpp`).

use std::sync::atomic::{AtomicBool, Ordering};

/// What `Renderer::getScreenProportion` answers.
pub fn screen_proportion(width: i32, height: i32) -> f32 {
    if height == 0 {
        1.0
    } else {
        width as f32 / height as f32
    }
}

pub fn is_vertical(width: i32, height: i32) -> bool {
    height > width
}

/// `ScreenSettings::isSmallScreen`: the setting overrides the size when it is not empty.
pub fn is_small_screen(force_setting: &[u8], width: i32, height: i32) -> bool {
    if !force_setting.is_empty() {
        return force_setting == b"true";
    }
    width <= 480 || height <= 480
}

/// `ScreenSettings::fullScreenMenus`.
pub fn full_screen_menus(
    full_setting: &[u8],
    force_setting: &[u8],
    width: i32,
    height: i32,
) -> bool {
    if !full_setting.is_empty() {
        return full_setting == b"true";
    }
    is_small_screen(force_setting, width, height)
}

/// The new size of the screen after `Renderer::onScreenSizeChanged`.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct ScreenResize {
    pub window_width: i32,
    pub window_height: i32,
    pub width: i32,
    pub height: i32,
    pub offset_x: i32,
    pub offset_y: i32,
}

/// Returns None when the window already has that size.
#[allow(clippy::too_many_arguments)]
pub fn resize_screen(
    current_window_width: i32,
    current_window_height: i32,
    width: i32,
    height: i32,
    user_width: i32,
    user_height: i32,
    offset_x: i32,
    offset_y: i32,
    turns: i32,
) -> Option<ScreenResize> {
    if current_window_width == width && current_window_height == height {
        return None;
    }

    let mut screen_width = if user_width != 0 { user_width } else { width };
    let mut screen_height = if user_height != 0 {
        user_height
    } else {
        height
    };
    if turns == 1 || turns == 3 {
        std::mem::swap(&mut screen_width, &mut screen_height);
    }

    Some(ScreenResize {
        window_width: width,
        window_height: height,
        width: screen_width,
        height: screen_height,
        offset_x,
        offset_y,
    })
}

/// `Renderer::setScreenMargin` only changes the screen when a margin differs.
pub fn margin_changed(old_x: i32, old_y: i32, new_x: i32, new_y: i32) -> bool {
    old_x != new_x || old_y != new_y
}

/// The kind of SDL window that the settings ask for.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum WindowMode {
    Windowed,
    FullscreenBorderless,
    Fullscreen,
}

pub fn window_mode(is_windowed: bool, borderless: bool) -> WindowMode {
    if is_windowed {
        WindowMode::Windowed
    } else if borderless {
        WindowMode::FullscreenBorderless
    } else {
        WindowMode::Fullscreen
    }
}

pub const MAXIMIZED_WIDTH: i32 = 1280;
pub const MAXIMIZED_HEIGHT: i32 = 720;

/// The size of a windowed ES that starts maximized, before SDL gives it the real size.
pub fn maximized_size(is_maximized: bool) -> Option<(i32, i32)> {
    is_maximized.then_some((MAXIMIZED_WIDTH, MAXIMIZED_HEIGHT))
}

/// A fullscreen window without a saved position lands on the primary display.
pub fn should_center_window(is_windowed: bool, position_undefined: bool) -> bool {
    !is_windowed && position_undefined
}

/// Whether the drawable size of a fullscreen window replaces the requested one.
pub fn apply_real_size(
    is_windowed: bool,
    pixels_ok: bool,
    pixel_width: i32,
    pixel_height: i32,
    window_width: i32,
    window_height: i32,
) -> bool {
    !is_windowed
        && pixels_ok
        && pixel_width > 0
        && pixel_height > 0
        && (pixel_width != window_width || pixel_height != window_height)
}

/// Whether closing the window saves its position.
pub fn restore_position(
    is_windowed: bool,
    window_width_setting: i32,
    window_height_setting: i32,
) -> bool {
    is_windowed && window_width_setting != 0 && window_height_setting != 0
}

/// A windowed window whose size is the screen's goes back to the top left corner when activated.
pub fn reset_window_position(
    is_windowed: bool,
    has_display_mode: bool,
    window_width: i32,
    window_height: i32,
    mode_width: i32,
    mode_height: i32,
) -> bool {
    is_windowed && has_display_mode && window_width == mode_width && window_height == mode_height
}

/// A version of OpenGL, as `SDL_GL_CONTEXT_MAJOR_VERSION` and `..._MINOR_VERSION`.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(C)]
pub struct GlVersion {
    pub major: i32,
    pub minor: i32,
}

/// The OpenGL ES versions that are tried, highest first, as in `RendererContext.cpp`.
pub const ES_CONTEXT_LADDER: [GlVersion; 3] = [
    GlVersion { major: 3, minor: 2 },
    GlVersion { major: 3, minor: 1 },
    GlVersion { major: 3, minor: 0 },
];
pub const DESKTOP_GL_VERSION: GlVersion = GlVersion { major: 3, minor: 3 };

pub fn gl_first_version(is_es: bool) -> GlVersion {
    if is_es {
        ES_CONTEXT_LADDER[0]
    } else {
        DESKTOP_GL_VERSION
    }
}

/// The next version to try when the driver refused `previous`; None when there is none left.
pub fn gl_next_version(is_es: bool, previous: GlVersion) -> Option<GlVersion> {
    if !is_es {
        return None;
    }
    ES_CONTEXT_LADDER
        .windows(2)
        .find_map(|pair| (pair[0] == previous).then_some(pair[1]))
}

/// Whether the context that SDL created is the one ES asked for. `profile_ok` is its profile mask.
pub fn gl_version_supported(is_es: bool, major: i32, minor: i32, profile_ok: bool) -> bool {
    if !profile_ok || major < 3 {
        return false;
    }
    if is_es {
        true
    } else {
        !(major == 3 && minor < 3)
    }
}

pub fn gl_driver_name(is_es: bool) -> &'static str {
    if is_es {
        "OPENGL ES 3.0"
    } else {
        "OPENGL 3.3"
    }
}

pub fn gl_downgrade_message(previous: GlVersion, next: GlVersion, error: &[u8]) -> Vec<u8> {
    let mut out = format!(
        "OpenGL ES {}.{} context unavailable (",
        previous.major, previous.minor
    )
    .into_bytes();
    out.extend_from_slice(error);
    out.extend_from_slice(format!("), trying {}.{}", next.major, next.minor).as_bytes());
    out
}

pub fn gl_mismatch_message(is_es: bool, major: i32, minor: i32) -> Vec<u8> {
    format!(
        "Requested {} but SDL created context {}.{}",
        gl_driver_name(is_es),
        major,
        minor
    )
    .into_bytes()
}

/// The swap intervals that are tried: normal vsync, late swap tearing (-1), or 0 without vsync.
pub fn vsync_interval(vsync: bool, attempt: u32) -> Option<i32> {
    match (vsync, attempt) {
        (false, 0) => Some(0),
        (true, 0) => Some(1),
        (true, 1) => Some(-1),
        _ => None,
    }
}

/// Whether `Renderer::drawTriangleStrips` sends the strip through the shader of the first vertex.
pub fn uses_custom_shader(vertex_count: usize, has_shader: bool, path: &[u8]) -> bool {
    vertex_count > 0 && has_shader && !path.is_empty()
}

/// The flag that a frame has to be drawn even when its fingerprint is the same (a resize, a new
/// transparency, the control center...). It starts set, as the old atomic did.
pub struct FrameState {
    changed: AtomicBool,
}

impl Default for FrameState {
    fn default() -> Self {
        Self::new()
    }
}

impl FrameState {
    pub const fn new() -> Self {
        Self {
            changed: AtomicBool::new(true),
        }
    }

    pub fn invalidate(&self) {
        self.changed.store(true, Ordering::Release);
    }

    /// Reads the flag and clears it.
    pub fn take_changed(&self) -> bool {
        self.changed.swap(false, Ordering::AcqRel)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn screen_geometry_and_settings() {
        assert_eq!(screen_proportion(1920, 1080), 1920.0 / 1080.0);
        assert_eq!(screen_proportion(5, 0), 1.0);
        assert!(is_vertical(100, 200));
        assert!(!is_vertical(200, 100));

        // 480 is small; 481 is not.
        assert!(is_small_screen(b"", 480, 1080));
        assert!(is_small_screen(b"", 1920, 480));
        assert!(!is_small_screen(b"", 481, 481));
        // A non-empty setting replaces the size, even "false".
        assert!(is_small_screen(b"true", 1920, 1080));
        assert!(!is_small_screen(b"false", 320, 240));
        assert!(!is_small_screen(b"TRUE", 320, 240));
        assert!(!is_small_screen(b"1", 320, 240));

        assert!(full_screen_menus(b"", b"", 320, 240));
        assert!(!full_screen_menus(b"", b"", 1920, 1080));
        assert!(full_screen_menus(b"true", b"", 1920, 1080));
        assert!(!full_screen_menus(b"false", b"", 320, 240));
        // FullScreenMenu wins over ForceSmallScreen.
        assert!(!full_screen_menus(b"false", b"true", 1920, 1080));
        assert!(full_screen_menus(b"true", b"false", 1920, 1080));
        assert!(full_screen_menus(b"", b"true", 1920, 1080));
    }

    #[test]
    fn a_resized_window_keeps_the_requested_screen_and_turns() {
        // Same unit: nothing changes.
        assert_eq!(resize_screen(800, 600, 800, 600, 0, 0, 0, 0, 0), None);

        let resize = resize_screen(800, 600, 1024, 768, 0, 0, 12, 34, 0).expect("changed");
        assert_eq!(
            resize,
            ScreenResize {
                window_width: 1024,
                window_height: 768,
                width: 1024,
                height: 768,
                offset_x: 12,
                offset_y: 34
            }
        );

        // --screenwidth/--screenheight override the window size; offset always comes from settings.
        let resize = resize_screen(800, 600, 1024, 768, 640, 480, -5, 7, 0).expect("changed");
        assert_eq!((resize.width, resize.height), (640, 480));
        assert_eq!((resize.offset_x, resize.offset_y), (-5, 7));

        // One side only.
        let resize = resize_screen(800, 600, 1024, 768, 640, 0, 0, 0, 0).expect("changed");
        assert_eq!((resize.width, resize.height), (640, 768));
        let resize = resize_screen(800, 600, 1024, 768, 0, 480, 0, 0, 0).expect("changed");
        assert_eq!((resize.width, resize.height), (1024, 480));

        // Turns 1 and 3 swap the screen; 0, 2 and other values do not.
        for (turns, expected) in [
            (0, (640, 480)),
            (1, (480, 640)),
            (2, (640, 480)),
            (3, (480, 640)),
            (-1, (640, 480)),
            (4, (640, 480)),
        ] {
            let resize =
                resize_screen(800, 600, 1024, 768, 640, 480, 0, 0, turns).expect("changed");
            assert_eq!((resize.width, resize.height), expected, "turns {turns}");
            assert_eq!((resize.window_width, resize.window_height), (1024, 768));
        }
    }

    #[test]
    fn margins_only_change_when_a_side_differs() {
        assert!(!margin_changed(3, 4, 3, 4));
        assert!(margin_changed(3, 4, 5, 4));
        assert!(margin_changed(3, 4, 3, 6));
        assert!(margin_changed(0, 0, 0, -1));
    }

    #[test]
    fn the_window_mode_follows_the_settings() {
        assert_eq!(window_mode(true, false), WindowMode::Windowed);
        assert_eq!(window_mode(true, true), WindowMode::Windowed);
        assert_eq!(window_mode(false, true), WindowMode::FullscreenBorderless);
        assert_eq!(window_mode(false, false), WindowMode::Fullscreen);
    }

    #[test]
    fn the_window_size_and_positions_follow_the_old_tests() {
        assert_eq!(maximized_size(true), Some((1280, 720)));
        assert_eq!(maximized_size(false), None);

        assert!(should_center_window(false, true));
        assert!(!should_center_window(false, false));
        assert!(!should_center_window(true, true));
        assert!(!should_center_window(true, false));

        assert!(apply_real_size(false, true, 1920, 1080, 1280, 720));
        assert!(!apply_real_size(true, true, 1920, 1080, 1280, 720));
        assert!(!apply_real_size(false, false, 1920, 1080, 1280, 720));
        assert!(!apply_real_size(false, true, 0, 1080, 1280, 720));
        assert!(!apply_real_size(false, true, 1920, 0, 1280, 720));
        assert!(!apply_real_size(false, true, 1280, 720, 1280, 720));

        assert!(restore_position(true, 1280, 720));
        assert!(!restore_position(false, 1280, 720));
        assert!(!restore_position(true, 0, 720));
        assert!(!restore_position(true, 1280, 0));
        assert!(restore_position(true, -10, -20)); // truthy in C++

        assert!(reset_window_position(true, true, 1920, 1080, 1920, 1080));
        assert!(!reset_window_position(false, true, 1920, 1080, 1920, 1080));
        assert!(!reset_window_position(true, false, 1920, 1080, 0, 0));
        assert!(!reset_window_position(true, true, 1280, 1080, 1920, 1080));
        assert!(!reset_window_position(true, true, 1920, 720, 1920, 1080));
    }

    #[test]
    fn the_gl_ladder_goes_down_from_3_2_on_gles() {
        assert_eq!(gl_first_version(true), GlVersion { major: 3, minor: 2 });
        assert_eq!(gl_first_version(false), GlVersion { major: 3, minor: 3 });

        let first = gl_first_version(true);
        let second = gl_next_version(true, first).expect("3.1");
        assert_eq!(second, GlVersion { major: 3, minor: 1 });
        let third = gl_next_version(true, second).expect("3.0");
        assert_eq!(third, GlVersion { major: 3, minor: 0 });
        assert_eq!(gl_next_version(true, third), None);
        assert_eq!(
            gl_next_version(true, GlVersion { major: 2, minor: 0 }),
            None
        );
        assert_eq!(gl_next_version(false, first), None);

        // Validation of the context that SDL created.
        assert!(gl_version_supported(true, 3, 0, true));
        assert!(gl_version_supported(true, 4, 5, true));
        assert!(!gl_version_supported(true, 3, 0, false));
        assert!(!gl_version_supported(true, 2, 9, true));
        assert!(gl_version_supported(false, 3, 3, true));
        assert!(gl_version_supported(false, 4, 0, true));
        assert!(!gl_version_supported(false, 3, 2, true));
        assert!(!gl_version_supported(false, 2, 9, true));
        assert!(!gl_version_supported(false, 3, 3, false));
    }

    #[test]
    fn the_context_messages_match_the_old_logs() {
        assert_eq!(gl_driver_name(true), "OPENGL ES 3.0");
        assert_eq!(gl_driver_name(false), "OPENGL 3.3");
        assert_eq!(
            gl_downgrade_message(
                GlVersion { major: 3, minor: 2 },
                GlVersion { major: 3, minor: 1 },
                b"not available"
            ),
            b"OpenGL ES 3.2 context unavailable (not available), trying 3.1"
        );
        assert_eq!(
            gl_mismatch_message(false, 2, 1),
            b"Requested OPENGL 3.3 but SDL created context 2.1"
        );
        assert_eq!(
            gl_mismatch_message(true, 3, 0),
            b"Requested OPENGL ES 3.0 but SDL created context 3.0"
        );
    }

    #[test]
    fn vsync_tries_normal_then_late_tearing() {
        assert_eq!(vsync_interval(true, 0), Some(1));
        assert_eq!(vsync_interval(true, 1), Some(-1));
        assert_eq!(vsync_interval(true, 2), None);
        assert_eq!(vsync_interval(false, 0), Some(0));
        assert_eq!(vsync_interval(false, 1), None);
    }

    #[test]
    fn custom_shaders_need_vertices_and_a_path() {
        assert!(uses_custom_shader(4, true, b":/shader.glsl"));
        assert!(!uses_custom_shader(4, true, b""));
        assert!(!uses_custom_shader(4, false, b":/shader.glsl"));
        assert!(!uses_custom_shader(0, true, b":/shader.glsl"));
    }

    #[test]
    fn the_frame_starts_invalidated_and_take_clears_it() {
        let state = FrameState::new();
        assert!(state.take_changed());
        assert!(!state.take_changed());
        state.invalidate();
        assert!(state.take_changed());
        assert!(!state.take_changed());
        // Default is the same as new.
        assert!(FrameState::default().take_changed());
    }
}
