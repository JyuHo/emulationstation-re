//! The pure rules of the grid tiles, the pictures and videos of `es-core` that the current code still
//! kept in C++: legacy placements of a tile, its theme aliases, the shader parameters of pictures and
//! videos, the paths and states of a video, the snapshots and the animation controller.

use crate::component::Pair;
use crate::core_components_a::{binding_name, scaled_pair};
use crate::core_components_b::{
    self, image_is_template_path, tile_padding_scales, IMAGE_SOURCE_IMAGE, TILE_COVER, TILE_INSIDE,
    TILE_STRETCH,
};
use crate::numbers::to_float;
use crate::text::find;
use crate::theme_shader;
use crate::video::Playback;

// ---------- Grid tiles ----------

pub const TILE_LEGACY_MIN: u8 = 0;
pub const TILE_LEGACY_RESIZE: u8 = 1;
pub const TILE_LEGACY_MAX: u8 = 2;

/// How the picture of a tile used to be placed when the theme did not give one.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct LegacyPicture {
    pub origin: Pair,
    pub position: Pair,
    pub mode: u8,
    pub size: Pair,
}

/// The retrocompatibility placement of `GridTileComponent::placePicture` when the tile has no picture
/// element. Note that the stretched size uses the width twice, as the old code did.
pub fn legacy_picture(place: Pair, size: Pair, fit: u8, is_default: bool) -> LegacyPicture {
    let mode = if fit == TILE_COVER && !is_default {
        TILE_LEGACY_MIN
    } else if fit == TILE_STRETCH {
        TILE_LEGACY_RESIZE
    } else {
        TILE_LEGACY_MAX
    };
    let legacy_size = if mode == TILE_LEGACY_RESIZE {
        [size[0], size[0]]
    } else {
        size
    };
    LegacyPicture {
        origin: [0.5, 0.5],
        position: [place[0] + size[0] / 2.0, place[1] + size[1] / 2.0],
        mode,
        size: legacy_size,
    }
}

/// The size of the font of a label: a part of the smallest side of the screen, in the order of
/// `Math::min(height, width)`.
pub fn label_font_size(font_size: f32, screen: Pair) -> f32 {
    let smaller = if screen[1] < screen[0] {
        screen[1]
    } else {
        screen[0]
    };
    font_size * smaller
}

pub const TILE_MARQUEE_SET: u8 = 0;
pub const TILE_MARQUEE_REMOVE: u8 = 1;

/// What `GridTileComponent::forceMarquee` does and the default look of the picture it creates.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct ForceMarquee {
    pub action: u8,
    pub create_picture: bool,
    pub is_linear: bool,
    pub position: Pair,
    pub size: Pair,
    pub default_size: f32,
    pub selected_size: f32,
}

pub fn force_marquee(
    has_standard_marquee: bool,
    path_empty: bool,
    has_picture: bool,
) -> ForceMarquee {
    let action = if !has_standard_marquee && path_empty {
        TILE_MARQUEE_REMOVE
    } else {
        TILE_MARQUEE_SET
    };
    ForceMarquee {
        action,
        create_picture: !has_standard_marquee && !path_empty && !has_picture,
        is_linear: true,
        position: [0.5, 0.5],
        size: [0.5, 0.5],
        default_size: 0.55,
        selected_size: 0.65,
    }
}

pub const TILE_FAVORITE_BINDING: &[u8] = b"{game:favorite}";

/// Whether a binding expression is the favorite property of a game.
pub fn favorite_binding(value: &[u8]) -> bool {
    value == TILE_FAVORITE_BINDING
}

/// The selected size from `GridTileComponent::forceSize`.
pub fn force_size(size: Pair, selected_zoom: f32) -> Pair {
    scaled_pair(size, [selected_zoom, selected_zoom])
}

/// What `GridTileComponent::findGameMedia` asks of the components of a tile.
pub trait GameMediaHost {
    type Node: Copy;

    fn child_count(&mut self, node: Self::Node) -> usize;
    fn child(&mut self, node: Self::Node, index: usize) -> Self::Node;
    fn is_visible(&mut self, node: Self::Node) -> bool;
    /// The value of the `path` binding, when the component has one.
    fn path_binding(&mut self, node: Self::Node) -> Option<Vec<u8>>;
    /// An image that has a picture.
    fn image_has_image(&mut self, node: Self::Node) -> bool;
    /// A video that has a path.
    fn video_has_path(&mut self, node: Self::Node) -> bool;
    fn shown_size(&mut self, node: Self::Node) -> Pair;
}

const GAME_PATH_BINDING: &[u8] = b"{game:";

fn visit_game_media<H: GameMediaHost>(
    host: &mut H,
    node: H::Node,
    media: &mut Option<H::Node>,
    area: &mut f32,
) {
    if !host.is_visible(node) {
        return;
    }

    if let Some(binding) = host.path_binding(node) {
        if find(&binding, GAME_PATH_BINDING, 0).is_some()
            && (host.image_has_image(node) || host.video_has_path(node))
        {
            let size = host.shown_size(node);
            let shown_area = size[0] * size[1];
            if shown_area > *area {
                *media = Some(node);
                *area = shown_area;
            }
        }
    }

    let count = host.child_count(node);
    for index in 0..count {
        let child = host.child(node, index);
        visit_game_media(host, child, media, area);
    }
}

/// The largest media of a tile that binds `{game:...}` in its path, among the children of `root`.
pub fn find_game_media<H: GameMediaHost>(root: H::Node, host: &mut H) -> Option<H::Node> {
    let mut media = None;
    let mut area = 0.0;
    let count = host.child_count(root);
    for index in 0..count {
        let child = host.child(root, index);
        visit_game_media(host, child, &mut media, &mut area);
    }
    media
}

/// The padding of a tile that is a part of the screen, as `GridTileComponent::applyThemeToLook`
/// scales it. `tile_padding_scales` checks the top side twice and ignores the right one.
pub fn theme_padding(padding: [f32; 4], screen: Pair) -> [f32; 4] {
    if tile_padding_scales(padding) {
        [
            padding[0] * screen[0],
            padding[1] * screen[1],
            padding[2] * screen[0],
            padding[3] * screen[1],
        ]
    } else {
        padding
    }
}

/// `selectionMode`: only `image` makes the background go around the picture.
pub fn selection_around_picture(mode: &[u8]) -> bool {
    mode == b"image"
}

/// The colors of a background after the legacy properties and their overrides.
#[allow(clippy::too_many_arguments)]
pub fn theme_background_colors(
    current_center: u32,
    current_edge: u32,
    has_color: bool,
    color: u32,
    has_center: bool,
    center_color: u32,
    has_edge: bool,
    edge_color: u32,
) -> (u32, u32) {
    let mut center = current_center;
    let mut edge = current_edge;
    if has_color {
        center = color;
        edge = color;
    }
    if has_center {
        center = center_color;
    }
    if has_edge {
        edge = edge_color;
    }
    (center, edge)
}

/// The colors of a picture when `color` sets both ends and `colorEnd` overrides the end one.
pub fn theme_picture_colors(
    current_color: u32,
    current_color_end: u32,
    has_color: bool,
    color: u32,
    has_color_end: bool,
    color_end: u32,
) -> (u32, u32) {
    let mut first = current_color;
    let mut second = current_color_end;
    if has_color {
        first = color;
        second = color;
    }
    if has_color_end {
        second = color_end;
    }
    (first, second)
}

/// The fit chosen by the first `size`, `minSize` or `maxSize` property, as `EsTileFit`, or -1.
pub fn picture_size_mode(has_size: bool, has_min_size: bool, has_max_size: bool) -> i8 {
    if has_size {
        TILE_STRETCH as i8
    } else if has_min_size {
        TILE_COVER as i8
    } else if has_max_size {
        TILE_INSIDE as i8
    } else {
        -1
    }
}

/// A nine patch is visible unless the theme says otherwise.
pub fn nine_patch_visible(has_visible: bool, visible: bool) -> bool {
    !has_visible || visible
}

// ---------- Pictures, shaders and properties ----------

/// Whether a property is a shader parameter, and its name without `shader.`.
pub fn shader_parameter_name(name: &[u8]) -> Option<&[u8]> {
    if name.len() >= 7 && &name[..7] == b"shader." {
        Some(&name[7..])
    } else {
        None
    }
}

/// The value of a shader parameter, or 0 when the shader has none.
pub fn shader_parameter_float(has_value: bool, value: &[u8]) -> f32 {
    if has_value {
        to_float(value)
    } else {
        0.0
    }
}

/// A shader parameter as `std::to_string(double)` writes it. A theme stores its numbers as doubles.
pub fn shader_parameter_text(value: f64) -> Vec<u8> {
    crate::expression::fixed(value).into_bytes()
}

/// `(int)value != 0`, for the enabled flag of an image shader. Out of range and NaN values saturate
/// safely where the C++ cast was undefined.
pub fn shader_enabled(value: f64) -> bool {
    value as i32 != 0
}

/// The value of a shader parameter when a theme sets it again. Returns the previous value when the
/// path did not change and the new value is empty.
pub fn merge_shader_parameter<'a>(
    previous_path: &[u8],
    current_path: &[u8],
    current_value: &[u8],
    previous_value: Option<&'a [u8]>,
) -> Option<&'a [u8]> {
    theme_shader::merge_parameter(previous_path == current_path, current_value, previous_value)
}

pub const PROPERTY_TYPE_STRING: u8 = 0;
pub const PROPERTY_TYPE_INT: u8 = 1;
pub const PROPERTY_TYPE_FLOAT: u8 = 2;
pub const PROPERTY_TYPE_BOOL: u8 = 3;
pub const PROPERTY_TYPE_PAIR: u8 = 4;
pub const PROPERTY_TYPE_RECT: u8 = 5;

pub const IMAGE_GET_BASE: u8 = 0;
pub const IMAGE_GET_SIZE: u8 = 1;
pub const IMAGE_GET_PATH: u8 = 2;
pub const IMAGE_GET_DEFAULT: u8 = 3;
pub const IMAGE_GET_SHADER: u8 = 4;

pub fn image_property_get(name: &[u8]) -> u8 {
    match name {
        b"size" | b"maxSize" | b"minSize" => IMAGE_GET_SIZE,
        b"path" => IMAGE_GET_PATH,
        b"default" => IMAGE_GET_DEFAULT,
        b"shader.enabled" => IMAGE_GET_BASE,
        _ if shader_parameter_name(name).is_some() => IMAGE_GET_SHADER,
        _ => IMAGE_GET_BASE,
    }
}

pub const IMAGE_SET_BASE: u8 = 0;
pub const IMAGE_SET_ROUND_CORNERS: u8 = 1;
pub const IMAGE_SET_SHADER_ENABLED: u8 = 2;
pub const IMAGE_SET_SHADER_PARAMETER: u8 = 3;

/// What `ImageComponent::setProperty` does with a property that is not a size or a path.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct ImageSetPlan {
    pub kind: u8,
    pub update_colors: bool,
}

pub fn image_property_set(name: &[u8], value_type: u8) -> ImageSetPlan {
    let is_shader = shader_parameter_name(name).is_some();
    if value_type != PROPERTY_TYPE_FLOAT || (name != b"roundCorners" && !is_shader) {
        return ImageSetPlan {
            kind: IMAGE_SET_BASE,
            update_colors: name == b"color" || name == b"colorEnd",
        };
    }
    let kind = if name == b"roundCorners" {
        IMAGE_SET_ROUND_CORNERS
    } else if name == b"shader.enabled" {
        IMAGE_SET_SHADER_ENABLED
    } else {
        IMAGE_SET_SHADER_PARAMETER
    };
    ImageSetPlan {
        kind,
        update_colors: false,
    }
}

/// Where `ImageComponent::setSizeProperty` writes the size: `sourceBounds` from `first` with
/// `count` values, and the target size.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct SizeProperty {
    pub applies: bool,
    pub first: u8,
    pub count: u8,
    pub source: Pair,
    pub target: Pair,
}

impl SizeProperty {
    const NONE: SizeProperty = SizeProperty {
        applies: false,
        first: 0,
        count: 0,
        source: [0.0; 2],
        target: [0.0; 2],
    };
}

pub fn image_size_property(
    name: &[u8],
    value_type: u8,
    float_value: f64,
    pair: Option<Pair>,
    scale: Pair,
    current_target: Pair,
) -> SizeProperty {
    if value_type == PROPERTY_TYPE_FLOAT && name == b"w" {
        SizeProperty {
            applies: true,
            first: 2,
            count: 1,
            source: [float_value as f32, 0.0],
            target: [
                (float_value * f64::from(scale[0])) as f32,
                current_target[1],
            ],
        }
    } else if value_type == PROPERTY_TYPE_FLOAT && name == b"h" {
        SizeProperty {
            applies: true,
            first: 3,
            count: 1,
            source: [float_value as f32, 0.0],
            target: [
                current_target[0],
                (float_value * f64::from(scale[1])) as f32,
            ],
        }
    } else if value_type == PROPERTY_TYPE_PAIR && (name == b"maxSize" || name == b"minSize") {
        let pair = pair.unwrap_or([0.0; 2]);
        SizeProperty {
            applies: true,
            first: 2,
            count: 2,
            source: pair,
            target: [pair[0] * scale[0], pair[1] * scale[1]],
        }
    } else {
        SizeProperty::NONE
    }
}

/// The scale that the properties of a component are relative to.
pub fn property_scale(has_parent: bool, parent: Pair, screen: Pair) -> Pair {
    if has_parent {
        parent
    } else {
        screen
    }
}

/// The size of a picture as a part of its scale.
pub fn relative_size(size: Pair, scale: Pair) -> Pair {
    [size[0] / scale[0], size[1] / scale[1]]
}

pub const IMAGE_PATH_PROPERTY_NONE: u8 = 0;
pub const IMAGE_PATH_PROPERTY_PATH: u8 = 1;
pub const IMAGE_PATH_PROPERTY_DEFAULT: u8 = 2;

/// Which path property `ImageComponent::setProperty` has to set, if any.
pub fn image_path_property(name: &[u8], is_string: bool) -> u8 {
    if !is_string || (name != b"default" && name != b"path") {
        IMAGE_PATH_PROPERTY_NONE
    } else if name == b"path" {
        IMAGE_PATH_PROPERTY_PATH
    } else {
        IMAGE_PATH_PROPERTY_DEFAULT
    }
}

pub const IMAGE_THEME_NONE: u8 = 0;
pub const IMAGE_THEME_SET: u8 = 1;
pub const IMAGE_THEME_DEFAULT: u8 = 2;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct ImageThemePath {
    pub action: u8,
    pub clear_path: bool,
}

/// What `ImageComponent::applyTheme` does with its `path` property.
pub fn image_theme_path(
    has_path: bool,
    path: &[u8],
    has_playlist: bool,
    default_nonempty: bool,
) -> ImageThemePath {
    if has_path {
        if path.is_empty() || image_is_template_path(path) {
            return ImageThemePath {
                action: IMAGE_THEME_NONE,
                clear_path: false,
            };
        }
        return ImageThemePath {
            action: if has_playlist {
                IMAGE_THEME_NONE
            } else {
                IMAGE_THEME_SET
            },
            clear_path: true,
        };
    }
    ImageThemePath {
        action: if default_nonempty && !has_playlist {
            IMAGE_THEME_DEFAULT
        } else {
            IMAGE_THEME_NONE
        },
        clear_path: false,
    }
}

/// The binding name that the shader children of an image add: `shader.` followed by the property name
/// without its `_binding` suffixes.
pub fn image_shader_binding(name: &[u8], is_string: bool) -> Option<Vec<u8>> {
    if !is_string {
        return None;
    }
    let base = binding_name(name)?;
    let mut out = Vec::with_capacity(b"shader.".len() + base.len());
    out.extend_from_slice(b"shader.");
    out.extend_from_slice(&base);
    Some(out)
}

/// Whether setting `new_path` as the default image shows it, asking `exists` only when it is a new
/// non-empty path.
pub fn image_default_path_shown(
    old_default: &[u8],
    new_path: &[u8],
    path_empty: bool,
    exists: impl FnOnce(&[u8]) -> bool,
) -> bool {
    let candidate = old_default != new_path && !new_path.is_empty();
    let new_path_exists = candidate && exists(new_path);
    core_components_b::image_default_path_shown(old_default, new_path, path_empty, new_path_exists)
}

// ---------- Videos ----------

/// The default configuration of `VideoComponent`.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct VideoConfig {
    pub start_delay: u32,
    pub show_snapshot_no_video: bool,
    pub show_snapshot_delay: bool,
    pub scale_snapshot: bool,
    pub snapshot_source: u8,
}

pub fn default_video_config() -> VideoConfig {
    VideoConfig {
        start_delay: 0,
        show_snapshot_no_video: false,
        show_snapshot_delay: false,
        scale_snapshot: true,
        snapshot_source: IMAGE_SOURCE_IMAGE,
    }
}

/// Whether the video starts as the top window: a window whose GUI stack has more than one element is
/// not on top at first.
pub fn starts_top_window(gui_stack_size: u32) -> bool {
    gui_stack_size <= 1
}

pub const VIDEO_THEME_KEEP: u8 = 0;
pub const VIDEO_THEME_USE_PATH: u8 = 1;
pub const VIDEO_THEME_USE_DEFAULT: u8 = 2;

/// Which path `VideoComponent::applyTheme` gives its video. The existence of the path is asked only
/// when it is not a template.
pub fn video_theme_path(
    has_path: bool,
    path: &[u8],
    default_nonempty: bool,
    exists: impl FnOnce(&[u8]) -> bool,
) -> u8 {
    if !has_path {
        return if default_nonempty {
            VIDEO_THEME_USE_DEFAULT
        } else {
            VIDEO_THEME_KEEP
        };
    }
    if image_is_template_path(path) || exists(path) {
        VIDEO_THEME_USE_PATH
    } else {
        VIDEO_THEME_USE_DEFAULT
    }
}

pub const VIDEO_PROPERTY_BASE: u8 = 0;
pub const VIDEO_PROPERTY_PATH: u8 = 1;
pub const VIDEO_PROPERTY_ENABLED: u8 = 2;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct VideoPropertyPlan {
    pub forward_snapshot: bool,
    pub action: u8,
}

/// What `VideoComponent::setProperty` forwards to its snapshot and what it does itself.
pub fn video_property_plan(
    has_storyboard: bool,
    snapshot_storyboard: bool,
    value_type: u8,
    name: &[u8],
) -> VideoPropertyPlan {
    let forward_snapshot = has_storyboard
        && !snapshot_storyboard
        && matches!(name, b"offset" | b"offsetX" | b"offsetY" | b"scale");
    let action = if value_type == PROPERTY_TYPE_STRING && name == b"path" {
        VIDEO_PROPERTY_PATH
    } else if value_type == PROPERTY_TYPE_BOOL && name == b"enabled" {
        VIDEO_PROPERTY_ENABLED
    } else {
        VIDEO_PROPERTY_BASE
    };
    VideoPropertyPlan {
        forward_snapshot,
        action,
    }
}

/// The path that `VideoComponent::setProperty` gives to `setVideo` for a `path` property.
pub fn video_property_path(path: &[u8], exists: bool, default_path: &[u8]) -> Vec<u8> {
    if exists {
        path.to_vec()
    } else {
        default_path.to_vec()
    }
}

pub const VIDEO_ENABLED_STOP: u8 = 0;
pub const VIDEO_ENABLED_THEMED: u8 = 1;

/// The reset of a video when its `enabled` property changes: the delayed state goes away, then the
/// video stops or takes the themed path again.
pub fn set_video_enabled(playback: &mut Playback, enabled: bool) -> u8 {
    playback.is_delayed = false;
    playback.is_waiting = false;
    if enabled {
        VIDEO_ENABLED_THEMED
    } else {
        VIDEO_ENABLED_STOP
    }
}

/// Whether a snapshot is drawn: `t == 0` returns before drawing.
pub fn snapshot_draws(t: f32) -> bool {
    t != 0.0
}

/// What the snapshot of a video sets when its own storyboard is not running.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct SnapshotPaint {
    pub opacity: u8,
    pub updates_scale: bool,
    pub scale: f32,
}

/// The opacity and the scale of the snapshot. The opacity keeps the floating part for the scale; the
/// cast to a byte saturates safely where the old C++ cast was undefined out of 0..255.
pub fn snapshot_paint(
    t: f32,
    own_opacity: u8,
    has_scale_property: bool,
    component_scale: f32,
    is_playing: bool,
    scale_snapshot: bool,
) -> SnapshotPaint {
    let composed = (((f64::from(own_opacity) / 255.0) * (f64::from(t) / 255.0)) * 255.0) as f32;
    let updates_scale = !has_scale_property && component_scale == 1.0;
    let scale = if updates_scale {
        if is_playing && scale_snapshot {
            (f64::from(composed) / 255.0) as f32
        } else {
            component_scale
        }
    } else {
        component_scale
    };
    SnapshotPaint {
        opacity: composed as u8,
        updates_scale,
        scale,
    }
}

pub const VLC_GET_BASE: u8 = 0;
pub const VLC_GET_SHADER: u8 = 1;
pub const VLC_GET_SIZE: u8 = 2;

pub fn video_vlc_property_get(name: &[u8]) -> u8 {
    if shader_parameter_name(name).is_some() {
        VLC_GET_SHADER
    } else if matches!(name, b"size" | b"maxSize" | b"minSize") {
        VLC_GET_SIZE
    } else {
        VLC_GET_BASE
    }
}

pub const VLC_SET_BASE: u8 = 0;
pub const VLC_SET_SIZE_PAIR: u8 = 1;
pub const VLC_SET_ROUND_CORNERS: u8 = 2;
pub const VLC_SET_SHADER_PARAMETER: u8 = 3;

pub fn video_vlc_property_set(name: &[u8], value_type: u8) -> u8 {
    if value_type == PROPERTY_TYPE_PAIR && (name == b"maxSize" || name == b"minSize") {
        VLC_SET_SIZE_PAIR
    } else if value_type == PROPERTY_TYPE_FLOAT && name == b"roundCorners" {
        VLC_SET_ROUND_CORNERS
    } else if value_type == PROPERTY_TYPE_FLOAT && shader_parameter_name(name).is_some() {
        VLC_SET_SHADER_PARAMETER
    } else {
        VLC_SET_BASE
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::animation::{controller_delay, controller_progress};
    use crate::carousel_component::{
        template_font_size, template_menu_variables, template_xml, TemplateMenu,
    };
    use crate::core_components_b::TILE_OTHER;

    #[test]
    fn legacy_picture_keeps_the_old_modes_and_sizes() {
        let place = [10.0, 20.0];
        let size = [300.0, 200.0];
        let picture = legacy_picture(place, size, TILE_COVER, false);
        assert_eq!(
            (picture.origin, picture.position, picture.mode, picture.size),
            ([0.5, 0.5], [160.0, 120.0], TILE_LEGACY_MIN, size)
        );
        let covered_default = legacy_picture(place, size, TILE_COVER, true);
        assert_eq!(
            (covered_default.mode, covered_default.size),
            (TILE_LEGACY_MAX, size)
        );
        let stretched = legacy_picture(place, size, TILE_STRETCH, false);
        assert_eq!(
            (stretched.mode, stretched.size),
            (TILE_LEGACY_RESIZE, [300.0, 300.0])
        );
        for fit in [TILE_INSIDE, TILE_OTHER] {
            let other = legacy_picture(place, size, fit, false);
            assert_eq!((other.mode, other.size), (TILE_LEGACY_MAX, size));
        }
    }

    #[test]
    fn label_font_size_uses_the_smallest_side() {
        assert_eq!(label_font_size(0.05, [1920.0, 1080.0]), 54.0);
        assert_eq!(label_font_size(0.05, [720.0, 1280.0]), 36.0);
        assert_eq!(label_font_size(0.05, [800.0, 800.0]), 40.0);
        assert_eq!(label_font_size(0.0, [1920.0, 1080.0]), 0.0);
        // Math::min compares the height first, as the old code did.
        assert!(label_font_size(1.0, [f32::NAN, 5.0]).is_nan());
        assert_eq!(label_font_size(2.0, [3.0, f32::NAN]), 6.0);
        assert!(label_font_size(2.0, [f32::NAN, 3.0]).is_nan());
    }

    #[test]
    fn force_marquee_plan_follows_the_standard_marquee() {
        let standard = force_marquee(true, true, false);
        assert_eq!(
            (standard.action, standard.create_picture, standard.is_linear),
            (TILE_MARQUEE_SET, false, true)
        );
        assert_eq!((standard.position, standard.size), ([0.5; 2], [0.5; 2]));
        assert_eq!(
            (standard.default_size, standard.selected_size),
            (0.55, 0.65)
        );

        let removed = force_marquee(false, true, false);
        assert_eq!(
            (removed.action, removed.create_picture),
            (TILE_MARQUEE_REMOVE, false)
        );
        let created = force_marquee(false, false, false);
        assert_eq!(
            (created.action, created.create_picture),
            (TILE_MARQUEE_SET, true)
        );
        let existing = force_marquee(false, false, true);
        assert_eq!(
            (existing.action, existing.create_picture),
            (TILE_MARQUEE_SET, false)
        );
    }

    struct Node {
        visible: bool,
        binding: Option<Vec<u8>>,
        is_image: bool,
        image: bool,
        is_video: bool,
        video_path: bool,
        size: Pair,
        children: Vec<usize>,
    }

    struct MockHost {
        nodes: Vec<Node>,
    }

    impl GameMediaHost for MockHost {
        type Node = usize;

        fn child_count(&mut self, node: usize) -> usize {
            self.nodes[node].children.len()
        }

        fn child(&mut self, node: usize, index: usize) -> usize {
            self.nodes[node].children[index]
        }

        fn is_visible(&mut self, node: usize) -> bool {
            self.nodes[node].visible
        }

        fn path_binding(&mut self, node: usize) -> Option<Vec<u8>> {
            self.nodes[node].binding.clone()
        }

        fn image_has_image(&mut self, node: usize) -> bool {
            self.nodes[node].is_image && self.nodes[node].image
        }

        fn video_has_path(&mut self, node: usize) -> bool {
            self.nodes[node].is_video && self.nodes[node].video_path
        }

        fn shown_size(&mut self, node: usize) -> Pair {
            self.nodes[node].size
        }
    }

    fn node(visible: bool, binding: Option<&[u8]>, size: Pair) -> Node {
        Node {
            visible,
            binding: binding.map(<[u8]>::to_vec),
            is_image: false,
            image: false,
            is_video: false,
            video_path: false,
            size,
            children: Vec::new(),
        }
    }

    #[test]
    fn game_media_is_the_largest_visible_bound_media() {
        let mut host = MockHost {
            nodes: vec![
                node(true, None, [0.0; 2]),                        // root 0
                node(true, Some(b"/games/path"), [100.0, 100.0]),  // 1: no {game:}
                node(false, Some(b"{game:path}"), [400.0, 400.0]), // 2: hidden
                Node {
                    is_image: true,
                    image: true,
                    binding: Some(b"{game:path}".to_vec()),
                    size: [20.0, 10.0],
                    ..node(true, None, [0.0; 2])
                }, // 3
                Node {
                    is_image: true,
                    image: false,
                    binding: Some(b"{game:path}".to_vec()),
                    size: [100.0, 100.0],
                    ..node(true, None, [0.0; 2])
                }, // 4: no image
                Node {
                    is_video: true,
                    video_path: true,
                    binding: Some(b"{game:path}".to_vec()),
                    size: [30.0, 20.0],
                    ..node(true, None, [0.0; 2])
                }, // 5
                Node {
                    is_video: true,
                    video_path: false,
                    binding: Some(b"x{game:path}y".to_vec()),
                    size: [100.0, 100.0],
                    ..node(true, None, [0.0; 2])
                }, // 6: no path
            ],
        };
        host.nodes.push(Node {
            is_video: true,
            video_path: true,
            binding: Some(b"{game:path}".to_vec()),
            size: [1000.0, 1000.0],
            ..node(true, None, [0.0; 2])
        }); // 7: in the hidden subtree of 2
        host.nodes[2].children = vec![7];
        host.nodes[0].children = vec![1, 2, 3, 4, 5, 6];
        // The largest visible is 5 (600 > 200); the hidden 7 is ignored.
        assert_eq!(find_game_media(0, &mut host), Some(5));

        host.nodes[5].size = [10.0, 10.0];
        assert_eq!(find_game_media(0, &mut host), Some(3));
        host.nodes[3].size = [10.0, 10.0];
        host.nodes[4].size = [10.0, 10.0];
        host.nodes[5].size = [10.0, 10.0];
        host.nodes[6].size = [10.0, 10.0];
        // A tie keeps the first one found.
        assert_eq!(find_game_media(0, &mut host), Some(3));

        // A hidden node hides its whole subtree, and the root itself is not a candidate.
        host.nodes[2].visible = true;
        host.nodes[0].visible = false;
        assert_eq!(find_game_media(0, &mut host), Some(7));
        host.nodes[7].is_video = false;
        assert_eq!(find_game_media(0, &mut host), Some(3));
        host.nodes[3].is_image = false;
        assert_eq!(find_game_media(0, &mut host), Some(5));
        host.nodes[5].is_video = false;
        assert_eq!(find_game_media(0, &mut host), None);
    }

    #[test]
    fn favorite_binding_is_exact() {
        assert!(favorite_binding(b"{game:favorite}"));
        assert!(!favorite_binding(b"{game:favorite} "));
        assert!(!favorite_binding(b"{game:FAVORITE}"));
        assert!(!favorite_binding(b""));
    }

    #[test]
    fn forced_size_and_theme_values() {
        assert_eq!(force_size([320.0, 180.0], 1.25), [400.0, 225.0]);
        assert_eq!(force_size([320.0, 180.0], 0.0), [0.0, 0.0]);

        let screen = [960.0, 540.0];
        assert_eq!(
            theme_padding([0.1, 0.2, 0.3, 0.4], screen),
            [96.0, 108.0, 288.0, 216.0]
        );
        // The old test ignores the right side and checks the top one twice.
        assert_eq!(
            theme_padding([0.1, 0.2, 1.5, 0.4], screen),
            [96.0, 108.0, 1440.0, 216.0]
        );
        assert_eq!(
            theme_padding([1.0, 0.2, 0.3, 0.4], screen),
            [1.0, 0.2, 0.3, 0.4]
        );
        assert_eq!(
            theme_padding([0.1, 0.2, 0.3, 2.0], screen),
            [0.1, 0.2, 0.3, 2.0]
        );

        assert!(selection_around_picture(b"image"));
        assert!(!selection_around_picture(b""));
        assert!(!selection_around_picture(b"Image"));

        assert_eq!(
            theme_background_colors(1, 2, true, 7, false, 0, false, 0),
            (7, 7)
        );
        assert_eq!(
            theme_background_colors(1, 2, true, 7, true, 8, true, 9),
            (8, 9)
        );
        assert_eq!(
            theme_background_colors(1, 2, false, 7, true, 8, false, 9),
            (8, 2)
        );
        assert_eq!(
            theme_background_colors(1, 2, false, 7, false, 8, true, 9),
            (1, 9)
        );

        assert_eq!(theme_picture_colors(1, 2, true, 3, false, 4), (3, 3));
        assert_eq!(theme_picture_colors(1, 2, true, 3, true, 4), (3, 4));
        assert_eq!(theme_picture_colors(1, 2, false, 3, true, 4), (1, 4));
        assert_eq!(theme_picture_colors(1, 2, false, 3, false, 4), (1, 2));

        assert_eq!(picture_size_mode(true, true, true), TILE_STRETCH as i8);
        assert_eq!(picture_size_mode(false, true, true), TILE_COVER as i8);
        assert_eq!(picture_size_mode(false, false, true), TILE_INSIDE as i8);
        assert_eq!(picture_size_mode(false, false, false), -1);
        assert!(nine_patch_visible(false, false));
        assert!(nine_patch_visible(true, true));
        assert!(!nine_patch_visible(true, false));
    }

    #[test]
    fn image_paths_and_shader_bindings() {
        assert_eq!(
            shader_parameter_name(b"shader.strength"),
            Some(&b"strength"[..])
        );
        assert_eq!(shader_parameter_name(b"shader."), Some(&b""[..]));
        assert_eq!(shader_parameter_name(b"shader"), None);
        assert_eq!(shader_parameter_name(b"shaders.x"), None);
        assert_eq!(shader_parameter_name(b""), None);

        assert_eq!(shader_parameter_float(true, b"0.5"), 0.5);
        assert_eq!(shader_parameter_float(true, b"bad"), 0.0);
        assert_eq!(shader_parameter_float(false, b"0.5"), 0.0);
        assert_eq!(shader_parameter_text(0.5_f64), b"0.500000".to_vec());
        assert_eq!(shader_parameter_text(-0.0), b"-0.000000".to_vec());
        assert_eq!(shader_parameter_text(f64::INFINITY), b"inf".to_vec());
        assert_eq!(shader_parameter_text(f64::NEG_INFINITY), b"-inf".to_vec());
        assert_eq!(shader_parameter_text(f64::NAN), b"nan".to_vec());
        assert_eq!(shader_parameter_text(-f64::NAN), b"-nan".to_vec());
        assert_eq!(
            shader_parameter_text(123_456_789.0),
            b"123456789.000000".to_vec()
        );

        assert!(!shader_enabled(0.0));
        assert!(!shader_enabled(-0.9));
        assert!(!shader_enabled(0.9));
        assert!(shader_enabled(1.0));
        assert!(shader_enabled(-1.9));
        assert!(shader_enabled(f64::INFINITY));
        assert!(!shader_enabled(f64::NAN));

        assert_eq!(
            merge_shader_parameter(b"a", b"a", b"", Some(b"old")),
            Some(&b"old"[..])
        );
        assert_eq!(
            merge_shader_parameter(b"a", b"a", b"", Some(b"")),
            Some(&b""[..])
        );
        assert_eq!(merge_shader_parameter(b"a", b"a", b"", None), None);
        assert_eq!(merge_shader_parameter(b"a", b"b", b"", Some(b"old")), None);
        assert_eq!(
            merge_shader_parameter(b"a", b"a", b"new", Some(b"old")),
            None
        );

        assert_eq!(
            image_shader_binding(b"color_binding", true),
            Some(b"shader.color".to_vec())
        );
        assert_eq!(
            image_shader_binding(b"a_binding_binding", true),
            Some(b"shader.a".to_vec())
        );
        assert_eq!(
            image_shader_binding(b"a_bindingb_binding", true),
            Some(b"shader.ab".to_vec())
        );
        assert_eq!(
            image_shader_binding(b"_binding", true),
            Some(b"shader.".to_vec())
        );
        assert_eq!(image_shader_binding(b"color", true), None);
        assert_eq!(image_shader_binding(b"color_binding", false), None);

        assert_eq!(image_path_property(b"path", true), IMAGE_PATH_PROPERTY_PATH);
        assert_eq!(
            image_path_property(b"default", true),
            IMAGE_PATH_PROPERTY_DEFAULT
        );
        assert_eq!(
            image_path_property(b"path", false),
            IMAGE_PATH_PROPERTY_NONE
        );
        assert_eq!(
            image_path_property(b"other", true),
            IMAGE_PATH_PROPERTY_NONE
        );
        assert_eq!(image_path_property(b"Path", true), IMAGE_PATH_PROPERTY_NONE);

        let none = image_theme_path(true, b"{game:path}", false, true);
        assert_eq!((none.action, none.clear_path), (IMAGE_THEME_NONE, false));
        let empty = image_theme_path(true, b"", false, true);
        assert_eq!((empty.action, empty.clear_path), (IMAGE_THEME_NONE, false));
        let set = image_theme_path(true, b"/games/a.png", false, false);
        assert_eq!((set.action, set.clear_path), (IMAGE_THEME_SET, true));
        let playlist = image_theme_path(true, b"/games/a.png", true, true);
        assert_eq!(
            (playlist.action, playlist.clear_path),
            (IMAGE_THEME_NONE, true)
        );
        let default = image_theme_path(false, b"", false, true);
        assert_eq!(
            (default.action, default.clear_path),
            (IMAGE_THEME_DEFAULT, false)
        );
        let default_playlist = image_theme_path(false, b"", true, true);
        assert_eq!(
            (default_playlist.action, default_playlist.clear_path),
            (IMAGE_THEME_NONE, false)
        );
        let no_default = image_theme_path(false, b"", false, false);
        assert_eq!(
            (no_default.action, no_default.clear_path),
            (IMAGE_THEME_NONE, false)
        );

        let calls = std::cell::Cell::new(0);
        let exists = |path: &[u8]| {
            calls.set(calls.get() + 1);
            path == b"/new.png"
        };
        assert!(image_default_path_shown(
            b"/old.png",
            b"/new.png",
            true,
            exists
        ));
        assert_eq!(calls.get(), 1);
        assert!(!image_default_path_shown(
            b"/old.png",
            b"/new.png",
            false,
            exists
        ));
        assert_eq!(calls.get(), 2);
        assert!(!image_default_path_shown(
            b"/old.png",
            b"/old.png",
            true,
            |_| unreachable!()
        ));
        assert!(!image_default_path_shown(
            b"/old.png",
            b"",
            true,
            |_| unreachable!()
        ));
        assert!(!image_default_path_shown(
            b"/old.png",
            b"/missing.png",
            true,
            |_| {
                calls.set(calls.get() + 1);
                false
            }
        ));
        assert_eq!(calls.get(), 3);
    }

    #[test]
    fn image_properties_and_sizes() {
        assert_eq!(image_property_get(b"size"), IMAGE_GET_SIZE);
        assert_eq!(image_property_get(b"maxSize"), IMAGE_GET_SIZE);
        assert_eq!(image_property_get(b"minSize"), IMAGE_GET_SIZE);
        assert_eq!(image_property_get(b"path"), IMAGE_GET_PATH);
        assert_eq!(image_property_get(b"default"), IMAGE_GET_DEFAULT);
        assert_eq!(image_property_get(b"shader.strength"), IMAGE_GET_SHADER);
        assert_eq!(image_property_get(b"shader."), IMAGE_GET_SHADER);
        assert_eq!(image_property_get(b"shader.enabled"), IMAGE_GET_BASE);
        assert_eq!(image_property_get(b"shaders.strength"), IMAGE_GET_BASE);
        assert_eq!(image_property_get(b"roundCorners"), IMAGE_GET_BASE);

        assert_eq!(
            image_property_set(b"color", PROPERTY_TYPE_FLOAT),
            ImageSetPlan {
                kind: IMAGE_SET_BASE,
                update_colors: true
            }
        );
        assert_eq!(
            image_property_set(b"colorEnd", PROPERTY_TYPE_STRING),
            ImageSetPlan {
                kind: IMAGE_SET_BASE,
                update_colors: true
            }
        );
        assert_eq!(
            image_property_set(b"roundCorners", PROPERTY_TYPE_FLOAT),
            ImageSetPlan {
                kind: IMAGE_SET_ROUND_CORNERS,
                update_colors: false
            }
        );
        assert_eq!(
            image_property_set(b"roundCorners", PROPERTY_TYPE_STRING),
            ImageSetPlan {
                kind: IMAGE_SET_BASE,
                update_colors: false
            }
        );
        assert_eq!(
            image_property_set(b"shader.enabled", PROPERTY_TYPE_FLOAT),
            ImageSetPlan {
                kind: IMAGE_SET_SHADER_ENABLED,
                update_colors: false
            }
        );
        assert_eq!(
            image_property_set(b"shader.strength", PROPERTY_TYPE_FLOAT),
            ImageSetPlan {
                kind: IMAGE_SET_SHADER_PARAMETER,
                update_colors: false
            }
        );
        assert_eq!(
            image_property_set(b"shader.strength", PROPERTY_TYPE_STRING),
            ImageSetPlan {
                kind: IMAGE_SET_BASE,
                update_colors: false
            }
        );

        let scale = [200.0, 100.0];
        let target = [50.0, 60.0];
        let width = image_size_property(b"w", PROPERTY_TYPE_FLOAT, 0.5, None, scale, target);
        assert_eq!(
            (
                width.applies,
                width.first,
                width.count,
                width.source,
                width.target
            ),
            (true, 2, 1, [0.5, 0.0], [100.0, 60.0])
        );
        // A theme number is a double: the multiplication happens before the cast to float.
        let precise = image_size_property(
            b"w",
            PROPERTY_TYPE_FLOAT,
            16_777_217.0,
            None,
            [3.0, 1.0],
            target,
        );
        assert_eq!(
            (precise.source, precise.target),
            ([16_777_216.0, 0.0], [50_331_652.0, 60.0])
        );
        let height = image_size_property(b"h", PROPERTY_TYPE_FLOAT, 0.5, None, scale, target);
        assert_eq!(
            (
                height.applies,
                height.first,
                height.count,
                height.source,
                height.target
            ),
            (true, 3, 1, [0.5, 0.0], [50.0, 50.0])
        );
        let pair = image_size_property(
            b"maxSize",
            PROPERTY_TYPE_PAIR,
            1.0,
            Some([0.25, 0.5]),
            scale,
            target,
        );
        assert_eq!(
            (
                pair.applies,
                pair.first,
                pair.count,
                pair.source,
                pair.target
            ),
            (true, 2, 2, [0.25, 0.5], [50.0, 50.0])
        );
        let pair_none =
            image_size_property(b"maxSize", PROPERTY_TYPE_PAIR, 1.0, None, scale, target);
        assert_eq!(pair_none.source, [0.0, 0.0]);
        let other = image_size_property(
            b"w",
            PROPERTY_TYPE_PAIR,
            1.0,
            Some([1.0, 2.0]),
            scale,
            target,
        );
        assert!(!other.applies);
        let wrong_name =
            image_size_property(b"minSize", PROPERTY_TYPE_FLOAT, 0.5, None, scale, target);
        assert!(!wrong_name.applies);

        assert_eq!(
            property_scale(false, [10.0, 20.0], [1280.0, 720.0]),
            [1280.0, 720.0]
        );
        assert_eq!(
            property_scale(true, [10.0, 20.0], [1280.0, 720.0]),
            [10.0, 20.0]
        );
        assert_eq!(relative_size([25.0, 15.0], [100.0, 60.0]), [0.25, 0.25]);
        assert_eq!(
            relative_size([25.0, 15.0], [0.0, 0.0]),
            [f32::INFINITY, f32::INFINITY]
        );
    }

    #[test]
    fn video_configuration_paths_and_properties() {
        assert_eq!(
            default_video_config(),
            VideoConfig {
                start_delay: 0,
                show_snapshot_no_video: false,
                show_snapshot_delay: false,
                scale_snapshot: true,
                snapshot_source: IMAGE_SOURCE_IMAGE
            }
        );
        assert_eq!(IMAGE_SOURCE_IMAGE, 1);
        assert!(starts_top_window(0));
        assert!(starts_top_window(1));
        assert!(!starts_top_window(2));
        assert!(!starts_top_window(u32::MAX));

        let calls = std::cell::Cell::new(0);
        let exists = |path: &[u8]| {
            calls.set(calls.get() + 1);
            path == b"/a.mp4"
        };
        assert_eq!(
            video_theme_path(false, b"", true, |_| unreachable!()),
            VIDEO_THEME_USE_DEFAULT
        );
        assert_eq!(
            video_theme_path(false, b"", false, |_| unreachable!()),
            VIDEO_THEME_KEEP
        );
        assert_eq!(
            video_theme_path(true, b"{game:path}", false, |_| unreachable!()),
            VIDEO_THEME_USE_PATH
        );
        assert_eq!(
            video_theme_path(true, b"/a.mp4", false, exists),
            VIDEO_THEME_USE_PATH
        );
        assert_eq!(calls.get(), 1);
        assert_eq!(
            video_theme_path(true, b"/missing.mp4", false, exists),
            VIDEO_THEME_USE_DEFAULT
        );
        assert_eq!(calls.get(), 2);
        // An empty path is not a template: it asks whether it exists.
        assert_eq!(
            video_theme_path(true, b"", false, |_| false),
            VIDEO_THEME_USE_DEFAULT
        );
        assert_eq!(calls.get(), 2);

        let forward = video_property_plan(true, false, PROPERTY_TYPE_FLOAT, b"offset");
        assert_eq!(
            (forward.forward_snapshot, forward.action),
            (true, VIDEO_PROPERTY_BASE)
        );
        for name in [&b"offset"[..], b"offsetX", b"offsetY", b"scale"] {
            assert!(video_property_plan(true, false, PROPERTY_TYPE_FLOAT, name).forward_snapshot);
            assert!(!video_property_plan(false, false, PROPERTY_TYPE_FLOAT, name).forward_snapshot);
            assert!(!video_property_plan(true, true, PROPERTY_TYPE_FLOAT, name).forward_snapshot);
        }
        assert!(!video_property_plan(true, false, PROPERTY_TYPE_STRING, b"path").forward_snapshot);
        assert_eq!(
            video_property_plan(true, false, PROPERTY_TYPE_FLOAT, b"offsetX").action,
            VIDEO_PROPERTY_BASE
        );
        assert_eq!(
            video_property_plan(false, false, PROPERTY_TYPE_STRING, b"path").action,
            VIDEO_PROPERTY_PATH
        );
        assert_eq!(
            video_property_plan(false, false, PROPERTY_TYPE_BOOL, b"enabled").action,
            VIDEO_PROPERTY_ENABLED
        );
        assert_eq!(
            video_property_plan(false, false, PROPERTY_TYPE_STRING, b"enabled").action,
            VIDEO_PROPERTY_BASE
        );
        assert_eq!(
            video_property_plan(false, false, PROPERTY_TYPE_BOOL, b"path").action,
            VIDEO_PROPERTY_BASE
        );
        assert_eq!(
            video_property_path(b"/a.mp4", true, b"/default.mp4"),
            b"/a.mp4".to_vec()
        );
        assert_eq!(
            video_property_path(b"/a.mp4", false, b"/default.mp4"),
            b"/default.mp4".to_vec()
        );

        let mut playback = Playback {
            is_delayed: true,
            is_waiting: true,
            ..Playback::default()
        };
        assert_eq!(set_video_enabled(&mut playback, false), VIDEO_ENABLED_STOP);
        assert!(!playback.is_delayed && !playback.is_waiting);
        playback.is_delayed = true;
        playback.is_waiting = true;
        assert_eq!(set_video_enabled(&mut playback, true), VIDEO_ENABLED_THEMED);
        assert!(!playback.is_delayed && !playback.is_waiting);

        assert!(!snapshot_draws(0.0));
        assert!(!snapshot_draws(-0.0));
        assert!(snapshot_draws(0.001));
        assert!(snapshot_draws(-1.0));
        assert!(snapshot_draws(f32::NAN));

        let paint = snapshot_paint(0.5, 255, false, 1.0, true, true);
        let composed = (((f64::from(255u8) / 255.0) * (f64::from(0.5f32) / 255.0)) * 255.0) as f32;
        assert_eq!(paint.opacity, composed as u8);
        assert!(paint.updates_scale);
        assert_eq!(paint.scale, (f64::from(composed) / 255.0) as f32);

        let paint = snapshot_paint(128.0, 200, false, 1.0, false, true);
        assert!(paint.updates_scale);
        assert_eq!(paint.scale, 1.0);
        let paint = snapshot_paint(128.0, 200, false, 1.0, true, false);
        assert_eq!(paint.scale, 1.0);
        let paint = snapshot_paint(128.0, 200, true, 1.0, true, true);
        assert!(!paint.updates_scale);
        let paint = snapshot_paint(128.0, 200, false, 0.5, true, true);
        assert!(!paint.updates_scale);
        assert_eq!(paint.scale, 0.5);
        let exact = snapshot_paint(255.0, 255, false, 1.0, true, true);
        assert_eq!(exact.opacity, 255);
        assert_eq!(exact.scale, 1.0);
        let zero = snapshot_paint(0.0, 255, false, 1.0, true, true);
        assert_eq!((zero.opacity, zero.scale), (0, 0.0));
        // Out of range values no longer cast undefined: they saturate.
        assert_eq!(
            snapshot_paint(f32::NAN, 200, false, 1.0, true, true).opacity,
            0
        );
        assert_eq!(
            snapshot_paint(1000.0, 255, false, 1.0, true, true).opacity,
            255
        );
    }

    #[test]
    fn video_vlc_properties() {
        assert_eq!(video_vlc_property_get(b"shader.strength"), VLC_GET_SHADER);
        assert_eq!(video_vlc_property_get(b"shader.enabled"), VLC_GET_SHADER);
        assert_eq!(video_vlc_property_get(b"shader"), VLC_GET_BASE);
        assert_eq!(video_vlc_property_get(b"size"), VLC_GET_SIZE);
        assert_eq!(video_vlc_property_get(b"maxSize"), VLC_GET_SIZE);
        assert_eq!(video_vlc_property_get(b"minSize"), VLC_GET_SIZE);
        assert_eq!(video_vlc_property_get(b"roundCorners"), VLC_GET_BASE);

        assert_eq!(
            video_vlc_property_set(b"maxSize", PROPERTY_TYPE_PAIR),
            VLC_SET_SIZE_PAIR
        );
        assert_eq!(
            video_vlc_property_set(b"minSize", PROPERTY_TYPE_PAIR),
            VLC_SET_SIZE_PAIR
        );
        assert_eq!(
            video_vlc_property_set(b"maxSize", PROPERTY_TYPE_FLOAT),
            VLC_SET_BASE
        );
        assert_eq!(
            video_vlc_property_set(b"roundCorners", PROPERTY_TYPE_FLOAT),
            VLC_SET_ROUND_CORNERS
        );
        assert_eq!(
            video_vlc_property_set(b"roundCorners", PROPERTY_TYPE_PAIR),
            VLC_SET_BASE
        );
        assert_eq!(
            video_vlc_property_set(b"shader.strength", PROPERTY_TYPE_FLOAT),
            VLC_SET_SHADER_PARAMETER
        );
        assert_eq!(
            video_vlc_property_set(b"shader.strength", PROPERTY_TYPE_PAIR),
            VLC_SET_BASE
        );
        assert_eq!(
            video_vlc_property_set(b"color", PROPERTY_TYPE_FLOAT),
            VLC_SET_BASE
        );
    }

    #[test]
    fn animation_controller() {
        let step = controller_delay(-100, 30);
        assert_eq!((step.time, step.is_waiting), (-70, true));
        let step = controller_delay(-100, 100);
        assert_eq!((step.time, step.is_waiting), (0, false));
        let step = controller_delay(50, -80);
        assert_eq!((step.time, step.is_waiting), (-30, true));

        let progress = controller_progress(50, 100, false);
        assert_eq!((progress.value, progress.is_finished), (0.5, false));
        assert_eq!(controller_progress(100, 100, false).value, 1.0);
        assert!(controller_progress(100, 100, false).is_finished);
        assert!(controller_progress(200, 100, false).is_finished);
        assert_eq!(controller_progress(200, 100, false).value, 1.0);
        assert_eq!(controller_progress(-5, 100, false).value, 0.0);
        let reverse = controller_progress(50, 100, true);
        assert_eq!((reverse.value, reverse.is_finished), (0.5, false));
        let reverse_end = controller_progress(100, 100, true);
        assert_eq!((reverse_end.value, reverse_end.is_finished), (0.0, true));
        let reverse_start = controller_progress(0, 100, true);
        assert_eq!(
            (reverse_start.value, reverse_start.is_finished),
            (1.0, false)
        );
        // A zero duration divides as the old float division did.
        let instant = controller_progress(1, 0, false);
        assert_eq!((instant.value, instant.is_finished), (1.0, true));
        let nan = controller_progress(0, 0, false);
        assert!(nan.value.is_nan() && !nan.is_finished);
        let reverse_nan = controller_progress(0, 0, true);
        assert!(reverse_nan.value.is_nan() && !reverse_nan.is_finished);
        // The old signed overflow wraps in release builds.
        let wrapped = controller_delay(i32::MAX, 1);
        assert_eq!((wrapped.time, wrapped.is_waiting), (i32::MIN, true));
    }

    #[test]
    fn carousel_template() {
        let start = b"\n\t\t\t<theme>\n\t\t\t\t<formatVersion>7</formatVersion>\n\t\t\t\t<view name=\"basic\">\n\t\t\t\t\t<container name=\"default\" extra=\"true\">\n\t\t\t";
        let end = b"</container>\n\t\t\t\t</view>\n\t\t\t</theme>\n\t\t\t";
        let xml = template_xml(b"<text name=\"a\" />");
        let expected = [&start[..], b"<text name=\"a\" />", &end[..]].concat();
        assert_eq!(xml, expected);
        assert_eq!(template_xml(b""), [&start[..], &end[..]].concat());

        let menu = TemplateMenu {
            text_color: 0x112233FF,
            text_selected_color: 0x0000000A,
            text_font_path: b"/fonts/main.ttf",
            text_font_size: 25,
            text_small_color: 0xABCDEF01,
            text_small_selected_color: 0xFFFFFFFF,
            text_small_font_path: b"",
            text_small_font_size: 10,
            screen: [100, 100],
        };
        let variables = template_menu_variables(&menu);
        let expected: Vec<(Vec<u8>, Vec<u8>)> = vec![
            (b"menu.text.color".to_vec(), b"112233FF".to_vec()),
            (b"menu.text.selectedcolor".to_vec(), b"0000000A".to_vec()),
            (b"menu.text.font.path".to_vec(), b"/fonts/main.ttf".to_vec()),
            (b"menu.text.font.size".to_vec(), b"0.250000".to_vec()),
            (b"menu.textsmall.color".to_vec(), b"ABCDEF01".to_vec()),
            (b"menu.textsmall.font.path".to_vec(), b"".to_vec()),
            (b"menu.textsmall.font.size".to_vec(), b"0.100000".to_vec()),
            (
                b"menu.textsmall.selectedcolor".to_vec(),
                b"FFFFFFFF".to_vec(),
            ),
        ];
        assert_eq!(variables, expected);
        assert_eq!(template_font_size(25, [100, 100]), 0.25);
        let hmm = template_menu_variables(&TemplateMenu {
            screen: [0, 0],
            text_font_size: 0,
            text_small_font_size: 5,
            ..menu
        });
        assert_eq!(hmm[3].1, b"-nan".to_vec());
        assert_eq!(hmm[6].1, b"inf".to_vec());
    }
}
