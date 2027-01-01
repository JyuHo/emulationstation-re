//! The pure rules of the splash screen: which theme it loads, where what it shows goes, its colors and the order of
//! its drawing. C++ keeps the components, the themes, the resources and the drawing calls.

const DEFAULT_BACKGROUND_COLOR: u32 = 0x0000_00FF;
const DEFAULT_ROUND_CORNERS: f32 = 0.01;
const DEFAULT_PERCENT: f32 = -1.0;
const BACKGROUND_ROUND_CORNERS: f32 = 0.02;

const LABEL_COLOR_OLD: u32 = 0xFFFF_FFD0;
const LABEL_COLOR_NEW: u32 = 0xFFFF_FFFF;
const LABEL_GLOW_COLOR: u32 = 0x0000_0020;
const LABEL_GLOW_SIZE: u32 = 2;
const LABEL_GLOW_OFFSET: f32 = 1.0;

const PROGRESS_BASE_HEIGHT: f32 = 0.036;
const PROGRESS_INACTIVE_SHIFT: u32 = 0x6060_607F;
const PROGRESS_INACTIVE_SHIFT_END: u32 = 0x9090_907F;
const PROGRESS_ACTIVE_OLD_SHIFT: u32 = 0x006C_9EFF;
const PROGRESS_ACTIVE_OLD_SHIFT_END: u32 = 0x003E_5CFF;
const PROGRESS_ACTIVE_NEW_SHIFT: u32 = 0xDF10_10FF;
const PROGRESS_ACTIVE_NEW_SHIFT_END: u32 = 0x4F00_00FF;

/// The resources the game splash keeps for the next launch of ES.
pub const KEEP_FONT: u8 = 1;
pub const KEEP_IMAGE: u8 = 2;
pub const KEEP_NINEPATCH: u8 = 4;

/// The values of a new splash, before the theme changes them.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct Defaults {
    pub background_color: u32,
    pub round_corners: f32,
    pub percent: f32,
}

pub fn defaults() -> Defaults {
    Defaults {
        background_color: DEFAULT_BACKGROUND_COLOR,
        round_corners: DEFAULT_ROUND_CORNERS,
        percent: DEFAULT_PERCENT,
    }
}

/// What the splash keeps of the theme file: which path won, whether it is loaded, and whether the old layout stays.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct ThemeChoice {
    pub use_theme_set_file: bool,
    pub load_theme: bool,
    pub old_layout: bool,
}

/// `theme_set_found`: a theme set has the name of the setting. `theme_set_file_exists`: its splash file exists.
/// `default_file_exists`: the resource of ES exists. `old_by_default`: `OLD_SPLASH_LAYOUT`.
pub fn theme_choice(
    theme_set_found: bool,
    theme_set_file_exists: bool,
    default_file_exists: bool,
    old_by_default: bool,
) -> ThemeChoice {
    let use_theme_set_file = theme_set_found && theme_set_file_exists;
    let exists = use_theme_set_file || default_file_exists;
    ThemeChoice {
        use_theme_set_file,
        load_theme: exists,
        old_layout: if exists { false } else { old_by_default },
    }
}

/// The name of the splash theme in the resources of ES.
pub fn theme_resource_name(fullscreen: bool) -> &'static [u8] {
    if fullscreen {
        b":/splash.xml"
    } else {
        b":/gamesplash.xml"
    }
}

/// The splash theme file in the folder of a theme set.
pub fn theme_set_file(fullscreen: bool, theme_set_path: &[u8]) -> Vec<u8> {
    let suffix: &[u8] = if fullscreen {
        b"/splash.xml"
    } else {
        b"/gamesplash.xml"
    };
    let mut file = Vec::with_capacity(theme_set_path.len() + suffix.len());
    file.extend_from_slice(theme_set_path);
    file.extend_from_slice(suffix);
    file
}

fn contains(haystack: &[u8], needle: &[u8]) -> bool {
    haystack
        .windows(needle.len())
        .any(|window| window == needle)
}

/// If the path of the background of the theme replaces the image given to the splash.
pub fn background_path_usable(has_path: bool, path: &[u8], file_exists: bool) -> bool {
    has_path
        && (file_exists
            || contains(path, b"{game:")
            || contains(path, b"{system:")
            || contains(path, b"{binding:"))
}

/// Where the background goes, and how it is sized and rounded.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct Layout {
    pub origin_x: f32,
    pub origin_y: f32,
    pub position_x: f32,
    pub position_y: f32,
    pub has_max_size: bool,
    pub max_width: f32,
    pub max_height: f32,
    pub has_min_size: bool,
    pub min_width: f32,
    pub min_height: f32,
    pub has_round_corners: bool,
    pub round_corners: f32,
    pub linear_smooth: bool,
    pub apply_theme: bool,
}

pub fn layout(
    fullscreen: bool,
    old_layout: bool,
    has_theme_background: bool,
    has_linear_smooth: bool,
    linear_smooth: bool,
    screen_width: i32,
    screen_height: i32,
) -> Layout {
    let mut smooth = has_theme_background && has_linear_smooth && linear_smooth;
    let width = screen_width as f32;
    let height = screen_height as f32;
    let mut plan = Layout {
        origin_x: 0.5,
        origin_y: 0.5,
        position_x: 0.0,
        position_y: 0.0,
        has_max_size: false,
        max_width: 0.0,
        max_height: 0.0,
        has_min_size: false,
        min_width: 0.0,
        min_height: 0.0,
        has_round_corners: false,
        round_corners: 0.0,
        linear_smooth: false,
        apply_theme: has_theme_background,
    };
    if fullscreen && !old_layout {
        plan.position_x = (screen_width / 2) as f32;
        plan.position_y = (screen_height / 2) as f32;
        if has_theme_background {
            plan.has_max_size = true;
            plan.max_width = width;
            plan.max_height = height;
        } else {
            plan.has_min_size = true;
            plan.min_width = width;
            plan.min_height = height;
            smooth = true;
        }
    } else {
        plan.position_x = width * 0.5;
        plan.position_y = height * 0.42;
        plan.has_max_size = true;
        plan.has_round_corners = true;
        plan.round_corners = BACKGROUND_ROUND_CORNERS;
        if old_layout {
            plan.max_width = width * 0.80;
            plan.max_height = height * 0.60;
        } else {
            plan.max_width = width * 0.71;
            plan.max_height = height * 0.55;
        }
    }
    plan.linear_smooth = smooth;
    plan
}

/// What the label of the splash shows, and where.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct Label {
    pub color: u32,
    pub position_x: f32,
    pub position_y: f32,
    pub width: f32,
    pub apply_theme: bool,
    pub apply_glow: bool,
    pub glow_color: u32,
    pub glow_size: u32,
    pub glow_offset_x: f32,
    pub glow_offset_y: f32,
}

pub fn label(
    old_layout: bool,
    fullscreen: bool,
    has_theme_label: bool,
    screen_width: i32,
    screen_height: i32,
) -> Label {
    let height = screen_height as f32;
    let glow = !has_theme_label && fullscreen;
    Label {
        color: if old_layout {
            LABEL_COLOR_OLD
        } else {
            LABEL_COLOR_NEW
        },
        position_x: 0.0,
        position_y: height * if fullscreen { 0.78 } else { 0.835 },
        width: screen_width as f32,
        apply_theme: has_theme_label,
        apply_glow: glow,
        glow_color: if glow { LABEL_GLOW_COLOR } else { 0 },
        glow_size: if glow { LABEL_GLOW_SIZE } else { 0 },
        glow_offset_x: if glow { LABEL_GLOW_OFFSET } else { 0.0 },
        glow_offset_y: if glow { LABEL_GLOW_OFFSET } else { 0.0 },
    }
}

/// The default progress bar, before the theme changes it.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct Progress {
    pub width: f32,
    pub height: f32,
    pub x: f32,
    pub y: f32,
    pub inactive_shift: u32,
    pub inactive_shift_end: u32,
    pub inactive_gradient_horizontal: bool,
    pub active_shift: u32,
    pub active_shift_end: u32,
    pub active_gradient_horizontal: bool,
    pub bar_round_corners: f32,
    pub apply_theme: bool,
    pub apply_active_theme: bool,
}

pub fn progress(
    screen_width: i32,
    screen_height: i32,
    old_layout: bool,
    has_theme_progressbar: bool,
    has_theme_active: bool,
) -> Progress {
    let width = screen_width as f32;
    let height = screen_height as f32;
    let bar_width = width / 2.0;
    let bar_height = height * PROGRESS_BASE_HEIGHT;
    let x = width / 2.0 - bar_width / 2.0;
    let y = height - (screen_height.wrapping_mul(3) as f32) * PROGRESS_BASE_HEIGHT;
    let (active_shift, active_shift_end) = if old_layout {
        (PROGRESS_ACTIVE_OLD_SHIFT, PROGRESS_ACTIVE_OLD_SHIFT_END)
    } else {
        (PROGRESS_ACTIVE_NEW_SHIFT, PROGRESS_ACTIVE_NEW_SHIFT_END)
    };
    Progress {
        width: bar_width,
        height: bar_height,
        x,
        y,
        inactive_shift: PROGRESS_INACTIVE_SHIFT,
        inactive_shift_end: PROGRESS_INACTIVE_SHIFT_END,
        inactive_gradient_horizontal: true,
        active_shift,
        active_shift_end,
        active_gradient_horizontal: true,
        bar_round_corners: 0.0,
        apply_theme: has_theme_progressbar,
        apply_active_theme: has_theme_active,
    }
}

/// The rounding of the progress bar: the one of the theme, or the default when it has no progress bar.
pub fn progress_round_corners(has_theme_progressbar: bool, theme_round_corners: f32) -> f32 {
    if has_theme_progressbar {
        theme_round_corners
    } else {
        DEFAULT_ROUND_CORNERS
    }
}

/// The background colour of the whole screen.
pub fn background_color(has_color: bool, color: u32) -> u32 {
    if has_color {
        color
    } else {
        DEFAULT_BACKGROUND_COLOR
    }
}

/// The render plan of one frame.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct RenderPlan {
    pub skip: bool,
    pub alpha: u8,
    pub background: u32,
    pub show_progress: bool,
    pub progress_width: f32,
    pub progress_height: f32,
    pub radius: f32,
    pub stencil: bool,
    pub draw_text: bool,
    pub swap: bool,
}

/// `Math::max` of C++: the second one when they cannot be compared.
fn larger(a: f32, b: f32) -> f32 {
    if a > b {
        a
    } else {
        b
    }
}

/// A cast of a float to a colour component: it saturates, where C++ was undefined out of [0, 1].
#[allow(clippy::too_many_arguments)]
pub fn render(
    opacity: f32,
    background_color: u32,
    percent: f32,
    round_corners: f32,
    progress_width: f32,
    progress_height: f32,
    has_text: bool,
    swap_buffers: bool,
) -> RenderPlan {
    if opacity == 0.0 {
        return RenderPlan {
            skip: true,
            alpha: 0,
            background: 0,
            show_progress: false,
            progress_width: 0.0,
            progress_height: 0.0,
            radius: 0.0,
            stencil: false,
            draw_text: false,
            swap: false,
        };
    }
    let alpha = (opacity * 255.0) as u8;
    let (show_progress, active_width, active_height, radius, stencil) = if percent >= 0.0 {
        let active_width = progress_width * percent;
        let active_height = progress_height;
        let radius = larger(progress_width, progress_height) * round_corners;
        (true, active_width, active_height, radius, radius > 1.0)
    } else {
        (false, 0.0, 0.0, 0.0, false)
    };
    RenderPlan {
        skip: false,
        alpha,
        background: (background_color & 0xFFFF_FF00) | u32::from(alpha),
        show_progress,
        progress_width: active_width,
        progress_height: active_height,
        radius,
        stencil,
        draw_text: has_text,
        swap: swap_buffers,
    }
}

/// The drawing turn of an extra of the splash.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Bucket {
    BelowFive = 0,
    FiveToTen = 1,
    TenAndMore = 2,
    Never = 3,
}

pub fn extra_bucket(z_index: f32) -> Bucket {
    if z_index < 5.0 {
        Bucket::BelowFive
    } else if (5.0..10.0).contains(&z_index) {
        Bucket::FiveToTen
    } else if z_index >= 10.0 {
        Bucket::TenAndMore
    } else {
        Bucket::Never
    }
}

/// The order of the extras: `std::stable_sort` with `b->getZIndex() > a->getZIndex()`, which puts the smallest
/// z-index first and keeps the order of ties. A NaN is placed after the numbers, where C++ was undefined; it is
/// drawn in no bucket.
pub fn sorted_extras(z_index: &[f32]) -> Vec<usize> {
    let mut order: Vec<usize> = (0..z_index.len()).collect();
    order.sort_by(|&a, &b| {
        let za = z_index[a];
        let zb = z_index[b];
        match (za.is_nan(), zb.is_nan()) {
            (true, true) => std::cmp::Ordering::Equal,
            (true, false) => std::cmp::Ordering::Greater,
            (false, true) => std::cmp::Ordering::Less,
            (false, false) => {
                if za < zb {
                    std::cmp::Ordering::Less
                } else if za > zb {
                    std::cmp::Ordering::Greater
                } else {
                    std::cmp::Ordering::Equal
                }
            }
        }
    });
    order
}

/// Whether the game splash applies the bindings to its components.
pub fn bindings_enabled(has_bindable: bool, fullscreen: bool) -> bool {
    has_bindable && !fullscreen
}

/// Whether the splash keeps the resources it loaded for the next launch of ES.
pub fn keeps_resources(fullscreen: bool) -> bool {
    !fullscreen
}

/// Which resources of a component the game splash keeps.
pub fn keep_kind(is_text: bool, is_image: bool, is_nine_patch: bool) -> u8 {
    let mut kind = 0;
    if is_text {
        kind |= KEEP_FONT;
    }
    if is_image {
        kind |= KEEP_IMAGE;
    }
    if is_nine_patch {
        kind |= KEEP_NINEPATCH;
    }
    kind
}

#[cfg(test)]
mod tests {
    use super::*;

    fn same(a: f32, b: f32) -> bool {
        (a == b && a.is_sign_negative() == b.is_sign_negative()) || (a.is_nan() && b.is_nan())
    }

    #[test]
    fn defaults_and_theme_paths() {
        let values = defaults();
        assert_eq!(values.background_color, 0x0000_00FF);
        assert!(same(values.round_corners, 0.01));
        assert_eq!(values.percent, -1.0);

        assert_eq!(theme_resource_name(true), b":/splash.xml");
        assert_eq!(theme_resource_name(false), b":/gamesplash.xml");
        assert_eq!(theme_set_file(true, b"/themes/a"), b"/themes/a/splash.xml");
        assert_eq!(
            theme_set_file(false, b"/themes/a"),
            b"/themes/a/gamesplash.xml"
        );
        assert_eq!(theme_set_file(true, b"/th\xFFme"), b"/th\xFFme/splash.xml");
    }

    #[test]
    fn theme_choice_follows_the_theme_set_then_the_resource() {
        for old_by_default in [false, true] {
            let choice = theme_choice(true, true, false, old_by_default);
            assert!(choice.use_theme_set_file && choice.load_theme && !choice.old_layout);

            let choice = theme_choice(true, true, true, old_by_default);
            assert!(choice.use_theme_set_file && choice.load_theme && !choice.old_layout);

            let choice = theme_choice(true, false, true, old_by_default);
            assert!(!choice.use_theme_set_file && choice.load_theme && !choice.old_layout);

            let choice = theme_choice(false, true, true, old_by_default);
            assert!(!choice.use_theme_set_file && choice.load_theme && !choice.old_layout);

            let choice = theme_choice(true, false, false, old_by_default);
            assert!(
                !choice.use_theme_set_file
                    && !choice.load_theme
                    && choice.old_layout == old_by_default
            );

            let choice = theme_choice(false, false, false, old_by_default);
            assert!(
                !choice.use_theme_set_file
                    && !choice.load_theme
                    && choice.old_layout == old_by_default
            );
        }
    }

    #[test]
    fn background_paths_are_bytes() {
        assert!(background_path_usable(true, b"", true));
        assert!(!background_path_usable(false, b"x{game:name}", true));
        assert!(background_path_usable(true, b"x{game:name}", false));
        assert!(background_path_usable(true, b"{system:name}x", false));
        assert!(background_path_usable(
            true,
            b"\xFF\xFE{binding:name}\x80",
            false
        ));
        assert!(!background_path_usable(true, b"{game}x", false));
        assert!(!background_path_usable(true, b"{Game:name}", false));
        assert!(!background_path_usable(true, b"", false));
        assert!(!background_path_usable(true, b"{game", false));
    }

    #[test]
    fn layouts_of_both_screens() {
        let plan = layout(true, false, true, true, true, 1919, 1079);
        assert_eq!((plan.origin_x, plan.origin_y), (0.5, 0.5));
        assert_eq!((plan.position_x, plan.position_y), (959.0, 539.0));
        assert!(plan.has_max_size && !plan.has_min_size && plan.apply_theme);
        assert_eq!((plan.max_width, plan.max_height), (1919.0, 1079.0));
        assert!(plan.linear_smooth && !plan.has_round_corners);

        let plan = layout(true, false, false, true, false, 1919, 1079);
        assert_eq!((plan.position_x, plan.position_y), (959.0, 539.0));
        assert!(!plan.has_max_size && plan.has_min_size && !plan.apply_theme);
        assert_eq!((plan.min_width, plan.min_height), (1919.0, 1079.0));
        assert!(plan.linear_smooth && !plan.has_round_corners);

        let plan = layout(true, false, true, false, false, 100, 200);
        assert_eq!((plan.position_x, plan.position_y), (50.0, 100.0));
        assert!(!plan.linear_smooth && plan.has_max_size);

        let plan = layout(false, false, false, false, false, 1919, 1079);
        assert!(same(plan.position_x, 1919.0 * 0.5));
        assert!(same(plan.position_y, 1079.0 * 0.42));
        assert!(plan.has_max_size && !plan.has_min_size && plan.has_round_corners);
        assert!(same(plan.max_width, 1919.0 * 0.71));
        assert!(same(plan.max_height, 1079.0 * 0.55));
        assert!(same(plan.round_corners, 0.02));
        assert!(!plan.linear_smooth);

        let plan = layout(false, true, false, false, false, 1919, 1079);
        assert!(same(plan.max_width, 1919.0 * 0.80));
        assert!(same(plan.max_height, 1079.0 * 0.60));
        assert!(same(plan.round_corners, 0.02));

        let plan = layout(true, true, true, true, true, 1919, 1079);
        assert!(same(plan.position_x, 1919.0 * 0.5));
        assert!(same(plan.position_y, 1079.0 * 0.42));
        assert!(same(plan.max_width, 1919.0 * 0.80));
        assert!(plan.linear_smooth);
    }

    #[test]
    fn labels() {
        let full = label(false, true, false, 1919, 1079);
        assert_eq!(full.color, 0xFFFF_FFFF);
        assert_eq!((full.position_x, full.width), (0.0, 1919.0));
        assert!(same(full.position_y, 1079.0 * 0.78));
        assert!(!full.apply_theme && full.apply_glow);
        assert_eq!((full.glow_color, full.glow_size), (0x20, 2));
        assert_eq!((full.glow_offset_x, full.glow_offset_y), (1.0, 1.0));

        let game = label(true, false, false, 1919, 1079);
        assert_eq!(game.color, 0xFFFF_FFD0);
        assert!(same(game.position_y, 1079.0 * 0.835));
        assert!(!game.apply_theme && !game.apply_glow);

        let themed = label(false, true, true, 100, 200);
        assert!(themed.apply_theme && !themed.apply_glow);
        assert!(same(themed.position_y, 200.0 * 0.78));
    }

    #[test]
    fn progress_bars() {
        let plan = progress(1919, 1079, false, false, false);
        assert!(same(plan.width, 1919.0 / 2.0));
        assert!(same(plan.height, 1079.0 * 0.036));
        assert!(same(plan.x, 1919.0 / 2.0 - (1919.0 / 2.0) / 2.0));
        assert!(same(plan.y, 1079.0 - (1079.0 * 3.0) * 0.036));
        assert_eq!(plan.inactive_shift, 0x6060_607F);
        assert_eq!(plan.inactive_shift_end, 0x9090_907F);
        assert!(plan.inactive_gradient_horizontal && plan.active_gradient_horizontal);
        assert_eq!(plan.active_shift, 0xDF10_10FF);
        assert_eq!(plan.active_shift_end, 0x4F00_00FF);
        assert_eq!(plan.bar_round_corners, 0.0);
        assert!(!plan.apply_theme && !plan.apply_active_theme);

        let old = progress(1920, 1080, true, true, true);
        assert_eq!(old.active_shift, 0x006C_9EFF);
        assert_eq!(old.active_shift_end, 0x003E_5CFF);
        assert!(old.apply_theme && old.apply_active_theme);

        assert_eq!(progress_round_corners(false, 0.5), 0.01);
        assert_eq!(progress_round_corners(true, 0.5), 0.5);
        let nan = progress_round_corners(true, f32::NAN);
        assert!(nan.is_nan());
        let zero = progress_round_corners(true, -0.0);
        assert!(zero == 0.0 && zero.is_sign_negative());
    }

    #[test]
    fn background_colors() {
        assert_eq!(background_color(false, 0x11223344), 0x0000_00FF);
        assert_eq!(background_color(true, 0x11223344), 0x11223344);
    }

    #[test]
    fn render_plans() {
        let skip = render(0.0, 0x11223344, 0.5, 0.01, 100.0, 10.0, true, true);
        assert!(skip.skip && !skip.swap && !skip.draw_text);
        let negative_zero = render(-0.0, 0x11223344, 0.5, 0.01, 100.0, 10.0, true, true);
        assert!(negative_zero.skip);

        let plan = render(0.5, 0x11223344, 0.5, 0.02, 100.0, 10.0, true, true);
        assert!(!plan.skip);
        assert_eq!(plan.alpha, 127);
        assert_eq!(plan.background, 0x11223300 | 127);
        assert!(plan.show_progress);
        assert_eq!(plan.progress_width, 50.0);
        assert_eq!(plan.progress_height, 10.0);
        assert_eq!(plan.radius, 2.0);
        assert!(plan.stencil && plan.draw_text && plan.swap);

        let negative = render(1.0, 0xFFFFFFFF, -0.0, 0.0, 100.0, 10.0, false, false);
        assert!(!negative.skip && negative.show_progress);
        assert_eq!(negative.progress_width, -0.0);
        assert!(!negative.stencil && !negative.draw_text && !negative.swap);
        let nan_percent = render(1.0, 0, f32::NAN, 0.02, 100.0, 10.0, true, true);
        assert!(!nan_percent.show_progress && !nan_percent.stencil);
        let infinite = render(1.0, 0, f32::INFINITY, 0.02, 100.0, 10.0, true, true);
        assert!(infinite.show_progress && infinite.progress_width.is_infinite());
        assert!(infinite.stencil);

        let radius = render(1.0, 0, 0.5, f32::NAN, 100.0, 10.0, false, false);
        assert!(radius.radius.is_nan() && !radius.stencil);
        let zero_radius = render(1.0, 0, 0.5, 0.0, 100.0, 10.0, false, false);
        assert_eq!(zero_radius.radius, 0.0);
        assert!(!zero_radius.stencil);

        let first_nan = render(1.0, 0, 0.5, 0.02, f32::NAN, 10.0, false, false);
        assert_eq!(first_nan.radius, 10.0f32 * 0.02f32);
        let second_nan = render(1.0, 0, 0.5, 0.02, 100.0, f32::NAN, false, false);
        assert!(second_nan.radius.is_nan());

        let saturated = render(2.0, 0, 0.5, 0.0, 1.0, 1.0, false, false);
        assert_eq!(saturated.alpha, 255);
        let nan_opacity = render(f32::NAN, 0xFFFFFFFF, 0.5, 0.0, 1.0, 1.0, false, false);
        assert!(!nan_opacity.skip && nan_opacity.alpha == 0);
    }

    #[test]
    fn buckets_and_sorting() {
        assert_eq!(extra_bucket(-f32::INFINITY), Bucket::BelowFive);
        assert_eq!(extra_bucket(-0.0), Bucket::BelowFive);
        assert_eq!(extra_bucket(4.999), Bucket::BelowFive);
        assert_eq!(extra_bucket(5.0), Bucket::FiveToTen);
        assert_eq!(extra_bucket(9.999), Bucket::FiveToTen);
        assert_eq!(extra_bucket(10.0), Bucket::TenAndMore);
        assert_eq!(extra_bucket(f32::INFINITY), Bucket::TenAndMore);
        assert_eq!(extra_bucket(f32::NAN), Bucket::Never);

        let z = [5.0, 10.0, 5.0, -0.0, 0.0, f32::INFINITY, f32::NEG_INFINITY];
        let order = sorted_extras(&z);
        assert_eq!(order, vec![6, 3, 4, 0, 2, 1, 5]);

        let with_nan = [3.0, f32::NAN, 1.0, f32::NAN, 2.0];
        assert_eq!(sorted_extras(&with_nan), vec![2, 4, 0, 1, 3]);
        assert!(sorted_extras(&[]).is_empty());
    }

    #[test]
    fn bindings_and_keep() {
        assert!(!bindings_enabled(false, false));
        assert!(!bindings_enabled(true, true));
        assert!(bindings_enabled(true, false));

        assert!(!keeps_resources(true));
        assert!(keeps_resources(false));

        assert_eq!(keep_kind(false, false, false), 0);
        assert_eq!(keep_kind(true, false, false), KEEP_FONT);
        assert_eq!(keep_kind(false, true, false), KEEP_IMAGE);
        assert_eq!(keep_kind(false, false, true), KEEP_NINEPATCH);
        assert_eq!(
            keep_kind(true, true, true),
            KEEP_FONT | KEEP_IMAGE | KEEP_NINEPATCH
        );
    }
}
