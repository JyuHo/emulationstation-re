//! Rules of the components of `es-core` that stay in C++: the carousel theme, the tiles and the grids of pictures,
//! the videos, the status strip, the frames behind the nine patches and the small formatting and layout rules of
//! the other components. C++ keeps the objects, the files, SDL, VLC and the drawing.

// ---------- Carousel ----------

/// `CarouselType` of `CarouselComponent.h`.
pub const CAROUSEL_HORIZONTAL: u8 = 0;
pub const CAROUSEL_VERTICAL: u8 = 1;
pub const CAROUSEL_VERTICAL_WHEEL: u8 = 2;
pub const CAROUSEL_HORIZONTAL_WHEEL: u8 = 3;

pub fn carousel_kind(name: &[u8]) -> u8 {
    match name {
        b"vertical" => CAROUSEL_VERTICAL,
        b"vertical_wheel" => CAROUSEL_VERTICAL_WHEEL,
        b"horizontal_wheel" => CAROUSEL_HORIZONTAL_WHEEL,
        _ => CAROUSEL_HORIZONTAL,
    }
}

/// `Alignment` of `Font.h`: left, center, right, top, bottom.
pub const ALIGN_LEFT: u8 = 0;
pub const ALIGN_CENTER: u8 = 1;
pub const ALIGN_RIGHT: u8 = 2;
pub const ALIGN_TOP: u8 = 3;
pub const ALIGN_BOTTOM: u8 = 4;

pub fn carousel_alignment(name: &[u8]) -> u8 {
    match name {
        b"left" => ALIGN_LEFT,
        b"right" => ALIGN_RIGHT,
        b"top" => ALIGN_TOP,
        b"bottom" => ALIGN_BOTTOM,
        _ => ALIGN_CENTER,
    }
}

/// `CarouselImageSource` of `CarouselComponent.h`.
pub const CAROUSEL_SOURCE_TEXT: u8 = 0;
pub const CAROUSEL_SOURCE_THUMBNAIL: u8 = 1;
pub const CAROUSEL_SOURCE_IMAGE: u8 = 2;
pub const CAROUSEL_SOURCE_MARQUEE: u8 = 3;
pub const CAROUSEL_SOURCE_FANART: u8 = 4;
pub const CAROUSEL_SOURCE_TITLESHOT: u8 = 5;
pub const CAROUSEL_SOURCE_BOXART: u8 = 6;
pub const CAROUSEL_SOURCE_CARTRIDGE: u8 = 7;
pub const CAROUSEL_SOURCE_BOXBACK: u8 = 8;
pub const CAROUSEL_SOURCE_MIX: u8 = 9;

pub fn carousel_image_source(name: &[u8]) -> u8 {
    match name {
        b"text" => CAROUSEL_SOURCE_TEXT,
        b"image" => CAROUSEL_SOURCE_IMAGE,
        b"marquee" => CAROUSEL_SOURCE_MARQUEE,
        b"fanart" => CAROUSEL_SOURCE_FANART,
        b"titleshot" => CAROUSEL_SOURCE_TITLESHOT,
        b"boxart" => CAROUSEL_SOURCE_BOXART,
        b"cartridge" => CAROUSEL_SOURCE_CARTRIDGE,
        b"boxback" => CAROUSEL_SOURCE_BOXBACK,
        b"mix" => CAROUSEL_SOURCE_MIX,
        _ => CAROUSEL_SOURCE_THUMBNAIL,
    }
}

/// The theme writes `gradientType`; the field is `isHorizontal`, which is false for "horizontal" and true otherwise.
pub fn carousel_gradient_horizontal(gradient_type: &[u8]) -> bool {
    gradient_type != b"horizontal"
}

/// The size that the theme values of the carousel are relative to.
pub fn carousel_theme_size(is_gamecarousel: bool, size: [f32; 2], screen: [f32; 2]) -> [f32; 2] {
    if is_gamecarousel {
        size
    } else {
        screen
    }
}

/// The same from the name of the view: only the game carousel scales its values with its own size.
pub fn carousel_theme_size_for_view(view: &[u8], size: [f32; 2], screen: [f32; 2]) -> [f32; 2] {
    carousel_theme_size(view == b"gamecarousel", size, screen)
}

/// `Math::round` of ES truncates toward zero after adding 0.5 in a double.
fn round_to_int(value: f32) -> i32 {
    let rounded = (f64::from(value) + 0.5) as i32;
    (rounded as f32) as i32
}

pub fn carousel_shown(max_logo_count: f32) -> i32 {
    round_to_int(max_logo_count)
}

/// The side of the carousel where the logos are, as `EsCarouselSide`: start, center, end.
pub const CAROUSEL_SIDE_START: u8 = 0;
pub const CAROUSEL_SIDE_CENTER: u8 = 1;
pub const CAROUSEL_SIDE_END: u8 = 2;

pub fn carousel_side(vertical: bool, alignment: u8) -> u8 {
    if alignment == if vertical { ALIGN_LEFT } else { ALIGN_TOP } {
        CAROUSEL_SIDE_START
    } else if alignment == if vertical { ALIGN_RIGHT } else { ALIGN_BOTTOM } {
        CAROUSEL_SIDE_END
    } else {
        CAROUSEL_SIDE_CENTER
    }
}

/// The media property of a logo for the source that the theme asks.
pub fn carousel_media_name(source: u8) -> &'static [u8] {
    match source {
        CAROUSEL_SOURCE_THUMBNAIL => b"thumbnail",
        CAROUSEL_SOURCE_IMAGE => b"image",
        CAROUSEL_SOURCE_FANART => b"fanart",
        CAROUSEL_SOURCE_TITLESHOT => b"titleshot",
        CAROUSEL_SOURCE_BOXART => b"boxart",
        CAROUSEL_SOURCE_CARTRIDGE => b"cartridge",
        CAROUSEL_SOURCE_BOXBACK => b"boxback",
        CAROUSEL_SOURCE_MIX => b"mix",
        _ => b"marquee",
    }
}

pub fn carousel_logo_as_image(source: u8, has_path: bool, path_exists: bool) -> bool {
    source != CAROUSEL_SOURCE_TEXT && has_path && path_exists
}

pub fn carousel_logo_rotates_by_target(source: u8, size: [f32; 2], logo: [f32; 2]) -> bool {
    source == CAROUSEL_SOURCE_IMAGE && size[0] != logo[0] && size[1] != logo[1]
}

pub fn carousel_logo_origin(vertical: bool, alignment: u8) -> [f32; 2] {
    if vertical {
        match alignment {
            ALIGN_LEFT => [0.0, 0.5],
            ALIGN_RIGHT => [1.0, 0.5],
            _ => [0.5, 0.5],
        }
    } else {
        match alignment {
            ALIGN_TOP => [0.5, 0.0],
            ALIGN_BOTTOM => [0.5, 1.0],
            _ => [0.5, 0.5],
        }
    }
}

pub fn carousel_logo_position(logo: [f32; 2], origin: [f32; 2]) -> [f32; 2] {
    [logo[0] * origin[0], logo[1] * origin[1]]
}

/// Whether the logo at `index` is updated, as the camera shows it or it is the selected one.
pub fn carousel_logo_updated(
    index: i32,
    count: i32,
    start: i32,
    visible: i32,
    cursor: i32,
) -> bool {
    let offset = if index < start {
        index + count - start
    } else {
        index - start
    };
    offset < visible || index == cursor
}

pub fn carousel_slides(move_carousel: bool, power_saver_instant: bool) -> bool {
    move_carousel && !power_saver_instant
}

pub fn carousel_transition_duration(slides: bool, system_instant: bool, speed: f32) -> i32 {
    if slides || !system_instant {
        speed as i32
    } else {
        1
    }
}

// ---------- Tiles of a grid ----------

/// `EsTileFit` of `es_rust_tile.h`.
pub const TILE_INSIDE: u8 = 0;
pub const TILE_COVER: u8 = 1;
pub const TILE_STRETCH: u8 = 2;
pub const TILE_OTHER: u8 = 3;

pub fn tile_fit_from_theme(size_mode: &[u8]) -> u8 {
    match size_mode {
        b"maxSize" => TILE_INSIDE,
        b"minSize" => TILE_COVER,
        b"size" => TILE_STRETCH,
        _ => TILE_OTHER,
    }
}

pub fn tile_default_size(screen: [f32; 2]) -> [f32; 2] {
    [screen[0] * 0.22, screen[1] * 0.22]
}

pub fn tile_is_default_picture(is_default: bool, path: &[u8]) -> bool {
    is_default || path == b":/folder.svg" || path == b":/cartridge.svg"
}

/// `GridTileComponent::applyThemeToLook` tests x, y, w and y again: z is not looked at.
pub fn tile_padding_scales(padding: [f32; 4]) -> bool {
    let small = |value: f32| value.abs() < 1.0;
    small(padding[0]) && small(padding[1]) && small(padding[3]) && small(padding[1])
}

pub fn tile_label_visible(visible: bool, has_size: bool, size_height: f32) -> bool {
    visible && !(has_size && size_height == 0.0)
}

pub fn tile_label_merged(has_pos: bool, has_size: bool, default_width: f32) -> bool {
    has_pos || (has_size && default_width == 0.0)
}

/// The whole selected size is used when its width is larger than the tile's, whatever its height.
pub fn tile_largest_size(size: [f32; 2], selected: [f32; 2]) -> [f32; 2] {
    if selected[0] > size[0] {
        selected
    } else {
        size
    }
}

pub fn tile_label_shown(has_text: bool, visible: bool, is_default_picture: bool) -> bool {
    has_text && (visible || is_default_picture)
}

pub fn tile_video_hides_picture(
    is_default_picture: bool,
    is_cover: bool,
    is_selected: bool,
    has_video: bool,
    playing: bool,
    fading: bool,
) -> bool {
    let is_min_size = !is_default_picture && is_cover;
    let is_video_over = is_selected && has_video && playing && !fading;
    is_min_size && is_video_over
}

pub fn tile_slides(
    allow_animation: bool,
    showing: bool,
    allow_animations: bool,
    selected: bool,
    has_position: bool,
) -> bool {
    allow_animation && showing && allow_animations && (!selected || has_position)
}

// ---------- Grids of pictures ----------

/// `ImageSource` of `ImageGridComponent.h`.
pub const IMAGE_SOURCE_THUMBNAIL: u8 = 0;
pub const IMAGE_SOURCE_IMAGE: u8 = 1;
pub const IMAGE_SOURCE_MARQUEE: u8 = 2;
pub const IMAGE_SOURCE_MARQUEEORTEXT: u8 = 3;
pub const IMAGE_SOURCE_FANART: u8 = 4;
pub const IMAGE_SOURCE_TITLESHOT: u8 = 5;
pub const IMAGE_SOURCE_BOXART: u8 = 6;
pub const IMAGE_SOURCE_CARTRIDGE: u8 = 7;
pub const IMAGE_SOURCE_BOXBACK: u8 = 8;
pub const IMAGE_SOURCE_MIX: u8 = 9;

pub fn grid_image_source(name: &[u8]) -> u8 {
    match name {
        b"image" => IMAGE_SOURCE_IMAGE,
        b"marquee" => IMAGE_SOURCE_MARQUEE,
        b"marqueeortext" => IMAGE_SOURCE_MARQUEEORTEXT,
        b"fanart" => IMAGE_SOURCE_FANART,
        b"titleshot" => IMAGE_SOURCE_TITLESHOT,
        b"boxart" => IMAGE_SOURCE_BOXART,
        b"cartridge" => IMAGE_SOURCE_CARTRIDGE,
        b"boxback" => IMAGE_SOURCE_BOXBACK,
        b"mix" => IMAGE_SOURCE_MIX,
        _ => IMAGE_SOURCE_THUMBNAIL,
    }
}

pub fn grid_video_delay_allowed(delay: f32) -> bool {
    delay >= 0.0
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct GridScrollDirection {
    pub center: u8,
    pub is_vertical: bool,
}

/// `EsGridCenter` of `es_rust_grid.h`.
pub const GRID_CENTER_FULL: u8 = 0;
pub const GRID_CENTER_PARTIAL: u8 = 1;
pub const GRID_CENTER_NEVER: u8 = 2;

pub fn grid_scroll_direction(name: &[u8]) -> GridScrollDirection {
    match name {
        b"horizontal" => GridScrollDirection {
            center: GRID_CENTER_PARTIAL,
            is_vertical: false,
        },
        b"horizontalCenter" => GridScrollDirection {
            center: GRID_CENTER_FULL,
            is_vertical: false,
        },
        b"verticalCenter" => GridScrollDirection {
            center: GRID_CENTER_FULL,
            is_vertical: true,
        },
        _ => GridScrollDirection {
            center: GRID_CENTER_NEVER,
            is_vertical: true,
        },
    }
}

pub fn grid_center_selection(name: &[u8]) -> u8 {
    match name {
        b"true" => GRID_CENTER_FULL,
        b"partial" => GRID_CENTER_PARTIAL,
        _ => GRID_CENTER_NEVER,
    }
}

pub fn grid_scroll_loop(center: u8, has_loop: bool, is_loop: bool) -> bool {
    center != GRID_CENTER_NEVER && has_loop && is_loop
}

pub fn grid_scaled_dimension(value: f32, screen: f32) -> f32 {
    if value.abs() < 1.0 {
        value * screen
    } else {
        value
    }
}

/// The columns and the rows from `autoLayout`, where the missing one follows the shape of the screen.
pub fn grid_auto_layout(
    layout: [f32; 2],
    screen_proportion: f32,
    has_cell_proportion: bool,
    cell_proportion: f32,
) -> [f32; 2] {
    let cell = if has_cell_proportion && cell_proportion != 0.0 {
        cell_proportion
    } else {
        1.0
    };
    let mut result = layout;
    if result[1] == 0.0 {
        result[1] = round_to_int(result[0] / screen_proportion * cell) as f32;
    } else if result[0] == 0.0 {
        result[0] = round_to_int(result[1] * screen_proportion / cell) as f32;
    }
    result
}

pub fn grid_margin_scales(margin: [f32; 2]) -> bool {
    margin[0].abs() < 1.0 && margin[1].abs() < 1.0
}

/// `ImageGridComponent::applyThemeLayout` looks at all four sides.
pub fn grid_padding_scales(padding: [f32; 4]) -> bool {
    padding.iter().all(|value| value.abs() < 1.0)
}

pub fn grid_cursor_after_order(order: &[i32], cursor: i32) -> i32 {
    let count = order.len() as i32;
    if cursor < 0 || cursor >= count {
        return cursor;
    }
    let mut positions = vec![0i32; order.len()];
    for (place, old) in order.iter().enumerate() {
        if *old < 0 || *old >= count {
            return cursor;
        }
        positions[*old as usize] = place as i32;
    }
    positions[cursor as usize]
}

#[derive(Clone, Copy, Debug)]
pub struct TileMediaInput<'a> {
    pub label: &'a [u8],
    pub image_path: &'a [u8],
    pub marquee_path: &'a [u8],
    pub video_path: &'a [u8],
    pub default_logo_background: &'a [u8],
    pub default_game_texture: &'a [u8],
    pub default_folder_texture: &'a [u8],
    pub favorite: bool,
    pub has_favorite_media: bool,
    pub is_audio: bool,
    pub is_video: bool,
    pub preload_medias: bool,
    pub virtual_folder: bool,
    pub folder: bool,
    pub has_marquee: bool,
    pub is_min_size_tile: bool,
    pub allow_video: bool,
    pub image_source: u8,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct TileMediaChoice {
    pub label: Vec<u8>,
    pub image_path: Vec<u8>,
    pub image_is_default: bool,
    pub force_marquee: Option<Vec<u8>>,
    pub force_empty_marquee: bool,
    pub update_marquee: bool,
    pub marquee_path: Vec<u8>,
    pub video_path: Vec<u8>,
    pub video_has_delay: bool,
}

const FAVORITE_GLYPH: &[u8] = b"\xef\x80\x86 ";

/// The label of a tile: the glyph of a favorite goes away when the tile has no favorite media of its own.
pub fn tile_label(label: &[u8], favorite: bool, has_favorite_media: bool) -> Vec<u8> {
    if (!favorite || has_favorite_media) && label.starts_with(FAVORITE_GLYPH) {
        label[FAVORITE_GLYPH.len()..].to_vec()
    } else {
        label.to_vec()
    }
}

/// Which media a tile of a grid loads, as `ImageGridComponent::loadTile` chooses.
pub fn tile_media(input: &TileMediaInput<'_>, exists: impl Fn(&[u8]) -> bool) -> TileMediaChoice {
    let mut label = tile_label(input.label, input.favorite, input.has_favorite_media);

    let mut image_path = input.image_path.to_vec();
    let mut video_path = input.video_path.to_vec();
    if input.is_audio && video_path.is_empty() {
        video_path = image_path.clone();
        if exists(b":/mp3.jpg") {
            image_path = b":/mp3.jpg".to_vec();
        }
    } else if input.is_video && video_path.is_empty() {
        video_path = image_path.clone();
        image_path.clear();
    }

    let has_image = if input.preload_medias {
        !image_path.is_empty()
    } else {
        exists(&image_path)
    };

    let mut force_marquee = None;
    let mut set_marquee = true;
    let image_is_default;
    let chosen_image;
    if has_image {
        if input.virtual_folder {
            label.clear();
            if !input.default_logo_background.is_empty() && input.is_min_size_tile {
                chosen_image = input.default_logo_background.to_vec();
                image_is_default = false;
                force_marquee = Some(image_path.clone());
                set_marquee = false;
            } else {
                chosen_image = image_path.clone();
                image_is_default = true;
            }
        } else {
            chosen_image = image_path.clone();
            image_is_default = false;
        }
        if input.image_source == IMAGE_SOURCE_MARQUEEORTEXT {
            label.clear();
        }
    } else if input.image_source == IMAGE_SOURCE_MARQUEEORTEXT {
        chosen_image = Vec::new();
        image_is_default = false;
    } else if input.folder {
        chosen_image = input.default_folder_texture.to_vec();
        image_is_default = input.default_folder_texture == b":/folder.svg";
    } else if !input.default_logo_background.is_empty()
        && input.has_marquee
        && !input.marquee_path.is_empty()
        && exists(input.marquee_path)
    {
        chosen_image = input.default_logo_background.to_vec();
        image_is_default = false;
    } else {
        chosen_image = input.default_game_texture.to_vec();
        image_is_default = input.default_game_texture == b":/cartridge.svg";
    }

    let mut force_empty_marquee = false;
    let mut update_marquee = false;
    let mut marquee_path = Vec::new();
    if set_marquee {
        if !input.default_logo_background.is_empty() && input.is_min_size_tile {
            force_empty_marquee = true;
        }
        if input.has_marquee {
            update_marquee = true;
            let has_marquee_media = if input.preload_medias {
                !input.marquee_path.is_empty()
            } else {
                exists(input.marquee_path)
            };
            if has_marquee_media {
                marquee_path = input.marquee_path.to_vec();
            }
        }
    }

    let mut video_has_delay = false;
    let chosen_video = if input.allow_video {
        let has_video_media = if input.preload_medias {
            !video_path.is_empty()
        } else {
            exists(&video_path)
        };
        if has_video_media {
            video_has_delay = true;
            video_path
        } else {
            Vec::new()
        }
    } else {
        Vec::new()
    };

    TileMediaChoice {
        label,
        image_path: chosen_image,
        image_is_default,
        force_marquee,
        force_empty_marquee,
        update_marquee,
        marquee_path,
        video_path: chosen_video,
        video_has_delay,
    }
}

// ---------- Videos and their VLC backend ----------

pub fn video_snapshot_source(name: &[u8]) -> u8 {
    match name {
        b"image" => IMAGE_SOURCE_IMAGE,
        b"marquee" => IMAGE_SOURCE_MARQUEE,
        b"fanart" => IMAGE_SOURCE_FANART,
        b"titleshot" => IMAGE_SOURCE_TITLESHOT,
        b"boxart" => IMAGE_SOURCE_BOXART,
        b"cartridge" => IMAGE_SOURCE_CARTRIDGE,
        b"boxback" => IMAGE_SOURCE_BOXBACK,
        b"mix" => IMAGE_SOURCE_MIX,
        _ => IMAGE_SOURCE_THUMBNAIL,
    }
}

pub fn video_loops(has_loops: bool, loops: f32) -> i32 {
    if has_loops {
        loops as i32
    } else {
        -1
    }
}

fn min_f32(a: f32, b: f32) -> f32 {
    if a < b {
        a
    } else {
        b
    }
}

fn max_f32(a: f32, b: f32) -> f32 {
    if a > b {
        a
    } else {
        b
    }
}

/// `Math::clamp(0, 1, value)` of ES, with its comparison order.
pub fn clamp_unit(value: f32) -> f32 {
    max_f32(min_f32(value, 1.0), 0.0)
}

pub fn video_show_snapshots(show_no_video: bool, show_delay: bool, start_delay: u32) -> bool {
    show_no_video || (show_delay && start_delay != 0)
}

pub fn video_snapshot_visible(
    show_no_video: bool,
    path_empty: bool,
    is_delayed: bool,
    fade: f32,
    show_delay: bool,
) -> bool {
    (show_no_video && path_empty) || ((is_delayed || fade < 1.0) && show_delay)
}

pub fn vlc_audio_muted(
    play_audio: bool,
    screensaver_mode: bool,
    video_audio: bool,
    screensaver_video_mute: bool,
) -> bool {
    !play_audio
        || (!screensaver_mode && !video_audio)
        || (screensaver_video_mute && screensaver_mode)
}

pub fn vlc_audio_fallback(
    width: u32,
    height: u32,
    is_audio: bool,
    play_audio: bool,
    screensaver_mode: bool,
    video_audio: bool,
) -> bool {
    width == 0 && height == 0 && is_audio && play_audio && !screensaver_mode && video_audio
}

pub fn vlc_start_time(
    has_playlist: bool,
    start_delay: u32,
    show_snapshot_delay: bool,
    show_snapshot_no_video: bool,
) -> bool {
    has_playlist && start_delay == 0 && !show_snapshot_delay && !show_snapshot_no_video
}

pub const VLC_CANCEL: u8 = 0;
pub const VLC_STOP: u8 = 1;
pub const VLC_PROCEED: u8 = 2;

pub fn vlc_start_outcome(
    is_playing: bool,
    has_vlc: bool,
    video_previews: bool,
    path_empty: bool,
) -> u8 {
    if is_playing || !has_vlc || !video_previews {
        VLC_CANCEL
    } else if path_empty {
        VLC_STOP
    } else {
        VLC_PROCEED
    }
}

pub fn vlc_update_stops(video_previews: bool, is_playing: bool) -> bool {
    !video_previews && is_playing
}

pub fn vlc_parse_finished(is_parsing: bool, has_media: bool, parsed_status: bool) -> bool {
    is_parsing && has_media && parsed_status
}

pub fn vlc_should_notify_started(
    has_shown_context: bool,
    is_playing: bool,
    is_waiting: bool,
) -> bool {
    has_shown_context && !is_playing && is_waiting
}

pub fn vlc_loop_allowed(
    is_playing: bool,
    has_player: bool,
    has_media: bool,
    is_parsing: bool,
) -> bool {
    is_playing && has_player && has_media && !is_parsing
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct VlcLoopStep {
    pub current_loop: i32,
    pub stop: bool,
}

pub fn vlc_loop_step(loops: i32, current_loop: i32) -> VlcLoopStep {
    if loops >= 0 {
        let current_loop = current_loop + 1;
        VlcLoopStep {
            current_loop,
            stop: current_loop > loops,
        }
    } else {
        VlcLoopStep {
            current_loop,
            stop: false,
        }
    }
}

pub fn vlc_idle(is_playing: bool, is_waiting: bool, is_delayed: bool) -> bool {
    !is_playing && !is_waiting && !is_delayed
}

pub fn vlc_is_paused(
    is_playing: bool,
    is_waiting: bool,
    is_delayed: bool,
    has_media: bool,
) -> bool {
    vlc_idle(is_playing, is_waiting, is_delayed) && has_media
}

pub const VLC_PAUSE_IDLE: u8 = 0;
pub const VLC_PAUSE_STOP: u8 = 1;
pub const VLC_PAUSE_KEEP: u8 = 2;

pub fn vlc_pause_plan(
    is_playing: bool,
    is_waiting: bool,
    is_delayed: bool,
    has_player: bool,
    has_media: bool,
) -> u8 {
    if vlc_idle(is_playing, is_waiting, is_delayed) {
        VLC_PAUSE_IDLE
    } else if !has_player || !has_media {
        VLC_PAUSE_STOP
    } else {
        VLC_PAUSE_KEEP
    }
}

pub const VLC_RESUME_PLAYING: u8 = 0;
pub const VLC_RESUME_RESTART: u8 = 1;
pub const VLC_RESUME_KEEP: u8 = 2;

pub fn vlc_resume_plan(is_playing: bool, has_player: bool, has_media: bool) -> u8 {
    if is_playing {
        VLC_RESUME_PLAYING
    } else if !has_player || !has_media {
        VLC_RESUME_RESTART
    } else {
        VLC_RESUME_KEEP
    }
}

pub fn vlc_stop_needed(has_player: bool, has_media: bool, has_context: bool) -> bool {
    has_player || has_media || has_context
}

pub fn vlc_resize_needed(has_texture: bool, width: u32, height: u32) -> bool {
    has_texture && (width != 0 || height != 0)
}

pub fn vlc_render_allowed(
    plays: bool,
    has_texture: bool,
    has_video_path: bool,
    same_path: bool,
    texture_loaded: bool,
) -> bool {
    plays || (has_texture && has_video_path && same_path && texture_loaded)
}

pub fn vlc_plays(is_playing: bool, has_context: bool, is_parsing: bool) -> bool {
    is_playing && has_context && !is_parsing
}

pub fn vlc_has_effect(start_delay: u32, is_animated: bool, has_scale: bool) -> bool {
    start_delay > 0 && !(is_animated && has_scale)
}

pub fn vlc_has_own_opacity(is_animated: bool, has_opacity: bool) -> bool {
    is_animated && has_opacity
}

pub fn film_effect_scales(effect: u8) -> bool {
    effect != 0
}

pub fn vlc_on_show_pauses_storyboard(has_storyboard: bool, start_delay: u32) -> bool {
    has_storyboard && start_delay > 0
}

pub fn round_corners_cut(radius: f32, shader_supports: bool) -> bool {
    radius > 0.0 && shader_supports
}

pub fn vlc_optimize_bounds(screen: [f32; 2], target: [f32; 2]) -> [f32; 2] {
    let target_set = target[0] != 0.0 || target[1] != 0.0;
    if target_set && (target[0] < screen[0] || target[1] < screen[1]) {
        target
    } else {
        screen
    }
}

// ---------- Status strip ----------

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct ActivityGeometry {
    pub spacing: f32,
    pub size: [f32; 2],
    pub position: [f32; 3],
}

pub fn activity_default_geometry(screen: [f32; 2], players: i32) -> ActivityGeometry {
    let spacing = (screen[1] / 200.0) as i32 as f32;
    let item_size = screen[1] / 100.0;
    let width = item_size * players as f32 + spacing * (players - 1) as f32;
    let margin = (screen[1] / 280.0) as i32 as f32;
    ActivityGeometry {
        spacing,
        size: [width, item_size],
        position: [margin, screen[1] - item_size - margin, 0.0],
    }
}

pub const PLAYER_PAD_TIME_MS: i32 = 150;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ActivityPadStart {
    pub key_state: i32,
    pub timeout: i32,
}

pub fn activity_pad_press(is_hotkey: bool) -> ActivityPadStart {
    ActivityPadStart {
        key_state: if is_hotkey { 2 } else { 1 },
        timeout: PLAYER_PAD_TIME_MS,
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ActivityPadTick {
    pub key_state: i32,
    pub timeout: i32,
}

pub fn activity_pad_tick(key_state: i32, timeout: i32, delta: i32) -> ActivityPadTick {
    if timeout == 0 {
        return ActivityPadTick { key_state, timeout };
    }
    let timeout = timeout - delta;
    if timeout <= 0 {
        ActivityPadTick {
            key_state: 0,
            timeout: 0,
        }
    } else {
        ActivityPadTick { key_state, timeout }
    }
}

pub fn activity_side(alignment: u8) -> u8 {
    if alignment == ALIGN_CENTER || alignment == ALIGN_RIGHT {
        alignment
    } else {
        ALIGN_LEFT
    }
}

pub fn activity_font_size(height: f32, small_screen: bool) -> f32 {
    height * if small_screen { 0.55 } else { 0.70 }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ActivityPadInput {
    pub present: bool,
    pub battery_level: i32,
    pub is_wheel: bool,
    pub key_state: i32,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ActivityGunInput {
    pub is_mouse: bool,
    pub is_down: bool,
}

pub const ACTIVITY_CONTROLLERS: u32 = 1;
pub const ACTIVITY_BATTERY: u32 = 2;
pub const ACTIVITY_NETWORK: u32 = 4;
pub const ACTIVITY_PLANEMODE: u32 = 8;

pub const ACTIVITY_PICTURE_PAD: u8 = 0;
pub const ACTIVITY_PICTURE_WHEEL: u8 = 1;
pub const ACTIVITY_PICTURE_GUN: u8 = 2;
pub const ACTIVITY_PICTURE_PLANEMODE: u8 = 3;
pub const ACTIVITY_PICTURE_NETWORK: u8 = 4;
pub const ACTIVITY_PICTURE_BATTERY: u8 = 5;

pub const ACTIVITY_COLOR_NORMAL: u8 = 0;
pub const ACTIVITY_COLOR_ACTIVE: u8 = 1;
pub const ACTIVITY_COLOR_HOTKEY: u8 = 2;

pub const ACTIVITY_TEXT_NONE: u8 = 0;
pub const ACTIVITY_TEXT_PAD_PERCENT: u8 = 1;
pub const ACTIVITY_TEXT_BATTERY_PERCENT: u8 = 2;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ActivityItemChoice {
    pub picture: u8,
    pub color: u8,
    pub shape: u8,
    pub text_kind: u8,
    pub text_value: i32,
}

impl ActivityItemChoice {
    pub fn has_text(&self) -> bool {
        self.text_kind != ACTIVITY_TEXT_NONE
    }

    /// The text written beside the item, as the status strip formats it.
    pub fn text(&self) -> Vec<u8> {
        match self.text_kind {
            ACTIVITY_TEXT_PAD_PERCENT => format!("{}% ", self.text_value).into_bytes(),
            ACTIVITY_TEXT_BATTERY_PERCENT => format!("{}%", self.text_value).into_bytes(),
            _ => Vec::new(),
        }
    }
}

#[derive(Clone, Copy, Debug)]
pub struct ActivityItemsInput<'a> {
    pub view: u32,
    pub show_controller_activity: bool,
    pub show_controller_battery: bool,
    pub show_network: bool,
    pub network_connected: bool,
    pub planemode_enabled: bool,
    pub has_planemode_image: bool,
    pub has_network_image: bool,
    pub battery_has: bool,
    pub battery_level: i32,
    pub has_battery_image: bool,
    pub show_battery: &'a [u8],
}

pub fn activity_items(
    settings: &ActivityItemsInput<'_>,
    pads: &[ActivityPadInput],
    guns: &[ActivityGunInput],
) -> Vec<ActivityItemChoice> {
    let mut items = Vec::new();
    if settings.view & ACTIVITY_CONTROLLERS != 0 && settings.show_controller_activity {
        for pad in pads.iter().filter(|pad| pad.present) {
            let color = match pad.key_state {
                0 => ACTIVITY_COLOR_NORMAL,
                1 => ACTIVITY_COLOR_ACTIVE,
                _ => ACTIVITY_COLOR_HOTKEY,
            };
            let has_text = settings.show_controller_battery && pad.battery_level >= 0;
            items.push(ActivityItemChoice {
                picture: if pad.is_wheel {
                    ACTIVITY_PICTURE_WHEEL
                } else {
                    ACTIVITY_PICTURE_PAD
                },
                color,
                shape: if pad.is_wheel { 2 } else { 1 },
                text_kind: if has_text {
                    ACTIVITY_TEXT_PAD_PERCENT
                } else {
                    ACTIVITY_TEXT_NONE
                },
                text_value: if has_text { pad.battery_level } else { 0 },
            });
        }

        for gun in guns.iter().filter(|gun| !gun.is_mouse) {
            items.push(ActivityItemChoice {
                picture: ACTIVITY_PICTURE_GUN,
                color: if gun.is_down {
                    ACTIVITY_COLOR_ACTIVE
                } else {
                    ACTIVITY_COLOR_NORMAL
                },
                shape: 1,
                text_kind: ACTIVITY_TEXT_NONE,
                text_value: 0,
            });
        }
    }

    if settings.show_network {
        if settings.view & ACTIVITY_PLANEMODE != 0
            && settings.planemode_enabled
            && settings.has_planemode_image
        {
            items.push(ActivityItemChoice {
                picture: ACTIVITY_PICTURE_PLANEMODE,
                color: ACTIVITY_COLOR_NORMAL,
                shape: 0,
                text_kind: ACTIVITY_TEXT_NONE,
                text_value: 0,
            });
        } else if settings.view & ACTIVITY_NETWORK != 0
            && settings.network_connected
            && settings.has_network_image
        {
            items.push(ActivityItemChoice {
                picture: ACTIVITY_PICTURE_NETWORK,
                color: ACTIVITY_COLOR_NORMAL,
                shape: 0,
                text_kind: ACTIVITY_TEXT_NONE,
                text_value: 0,
            });
        }
    }

    if settings.view & ACTIVITY_BATTERY != 0
        && settings.battery_has
        && settings.has_battery_image
        && !settings.show_battery.is_empty()
    {
        let has_text = settings.show_battery == b"text";
        items.push(ActivityItemChoice {
            picture: ACTIVITY_PICTURE_BATTERY,
            color: ACTIVITY_COLOR_NORMAL,
            shape: 0,
            text_kind: if has_text {
                ACTIVITY_TEXT_BATTERY_PERCENT
            } else {
                ACTIVITY_TEXT_NONE
            },
            text_value: if has_text { settings.battery_level } else { 0 },
        });
    }
    items
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct BatteryIndicatorPlace {
    pub position: [f32; 2],
    pub size: [f32; 2],
}

pub fn battery_indicator_place(screen: [f32; 2], small_screen: bool) -> BatteryIndicatorPlace {
    let (width, height) = (f64::from(screen[0]), f64::from(screen[1]));
    let (x, y, w, h) = if small_screen {
        (width * 0.915, height * 0.013, width * 0.07, height * 0.07)
    } else {
        (
            width * 0.955,
            height * 0.0125,
            width * 0.033,
            height * 0.033,
        )
    };
    BatteryIndicatorPlace {
        position: [x as f32, y as f32],
        size: [w as f32, h as f32],
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct BatteryChangePlan {
    pub apply: bool,
    pub clear_battery: bool,
    pub reset_font: bool,
    pub reset_picture: bool,
}

pub fn battery_change_plan(
    has_battery_view: bool,
    old_has: bool,
    old_charging: bool,
    old_level: i32,
    new_has: bool,
    new_charging: bool,
    new_level: i32,
) -> BatteryChangePlan {
    if !has_battery_view {
        return BatteryChangePlan {
            apply: false,
            clear_battery: true,
            reset_font: false,
            reset_picture: false,
        };
    }
    if old_has == new_has && old_charging == new_charging && old_level == new_level {
        return BatteryChangePlan {
            apply: false,
            clear_battery: false,
            reset_font: false,
            reset_picture: false,
        };
    }
    BatteryChangePlan {
        apply: true,
        clear_battery: false,
        reset_font: old_level != new_level,
        reset_picture: old_has != new_has || old_charging != new_charging,
    }
}

// ---------- Nine patches, frames and notifications ----------

pub fn nine_patch_padding_scales(padding: [f32; 4]) -> bool {
    padding.iter().all(|value| value.abs() < 1.0)
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct FrameBehindPlan {
    pub left: f32,
    pub top: f32,
    pub width: f32,
    pub height: f32,
    pub x: i32,
    pub y: i32,
    pub w: i32,
    pub h: i32,
    pub clip_left: i32,
    pub clip_top: i32,
    pub clip_width: i32,
    pub clip_height: i32,
}

pub fn frame_behind_plan(rect: [i32; 4], corner: [f32; 2], screen: [i32; 2]) -> FrameBehindPlan {
    let left = rect[0] as f32 + corner[0] / 2.0;
    let top = rect[1] as f32 + corner[1] / 2.0;
    let width = rect[2] as f32 - corner[0];
    let height = rect[3] as f32 - corner[1];
    let x = max_f32(0.0, left - 50.0) as i32;
    let y = max_f32(0.0, top - 50.0) as i32;
    let w = min_f32(screen[0] as f32, width + 2.0 * 50.0) as i32;
    let h = min_f32(screen[1] as f32, height + 2.0 * 50.0) as i32;
    FrameBehindPlan {
        left,
        top,
        width,
        height,
        x,
        y,
        w,
        h,
        clip_left: left as i32,
        clip_top: top as i32,
        clip_width: width as i32,
        clip_height: height as i32,
    }
}

pub fn frame_behind_forgets(kept: bool, animated: bool) -> bool {
    !kept || animated
}

pub fn async_notification_position(screen: [f32; 2], size: [f32; 2]) -> [f32; 2] {
    [screen[0] * 0.99 - size[0], screen[1] * 0.02]
}

pub fn volume_info_position(screen: [f32; 2]) -> [f32; 2] {
    [screen[0] * 0.02, screen[1] * 0.04]
}

// ---------- Switches and buttons ----------

pub const SWITCH_FALSE: u8 = 0;
pub const SWITCH_TRUE: u8 = 1;
pub const SWITCH_AUTO: u8 = 2;

pub fn switch_text_value(is_on: bool, has_auto: bool, is_auto: bool) -> u8 {
    if has_auto && is_auto {
        SWITCH_AUTO
    } else if is_on {
        SWITCH_TRUE
    } else {
        SWITCH_FALSE
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct SwitchSetValue {
    pub is_auto: bool,
    pub update_on: bool,
    pub is_on: bool,
}

pub fn switch_set_value(has_auto: bool, value: &[u8]) -> SwitchSetValue {
    let is_auto = has_auto && value == b"auto";
    if is_auto {
        SwitchSetValue {
            is_auto: true,
            update_on: false,
            is_on: false,
        }
    } else {
        SwitchSetValue {
            is_auto: false,
            update_on: true,
            is_on: value == b"true",
        }
    }
}

pub const SWITCH_SAY_AUTO: u8 = 0;
pub const SWITCH_SAY_ENABLED: u8 = 1;
pub const SWITCH_SAY_DISABLED: u8 = 2;

pub fn switch_say_choice(is_on: bool, has_auto: bool, is_auto: bool) -> u8 {
    if has_auto && is_auto {
        SWITCH_SAY_AUTO
    } else if is_on {
        SWITCH_SAY_ENABLED
    } else {
        SWITCH_SAY_DISABLED
    }
}

pub fn button_press_allowed(enabled: bool, has_function: bool) -> bool {
    enabled && has_function
}

// ---------- Images and texts ----------

pub fn slider_width(screen_width: f32, small_screen: bool) -> f32 {
    screen_width * if small_screen { 0.25 } else { 0.15 }
}

pub fn image_is_template_path(path: &[u8]) -> bool {
    path.first() == Some(&b'{')
}

pub const IMAGE_PLAYLIST_NONE: u8 = 0;
pub const IMAGE_PLAYLIST_ANIMATED: u8 = 1;
pub const IMAGE_PLAYLIST_M3U: u8 = 2;

pub fn image_playlist_kind(extension_lower: &[u8]) -> u8 {
    match extension_lower {
        b".gif" | b".apng" => IMAGE_PLAYLIST_ANIMATED,
        b".m3u" => IMAGE_PLAYLIST_M3U,
        _ => IMAGE_PLAYLIST_NONE,
    }
}

pub const IMAGE_LOAD_NONE: u8 = 0;
pub const IMAGE_LOAD_DEFAULT: u8 = 1;
pub const IMAGE_LOAD_CACHE: u8 = 2;
pub const IMAGE_LOAD_PATH: u8 = 3;

pub fn image_load_choice(
    path_empty: bool,
    check_file_exists: bool,
    path_exists: bool,
    default_nonempty: bool,
    default_exists: bool,
    playlist_has_cache: bool,
) -> u8 {
    if path_empty || (check_file_exists && !path_exists) {
        if default_nonempty && default_exists {
            IMAGE_LOAD_DEFAULT
        } else {
            IMAGE_LOAD_NONE
        }
    } else if playlist_has_cache {
        IMAGE_LOAD_CACHE
    } else {
        IMAGE_LOAD_PATH
    }
}

pub struct ImageLoadInput<'a> {
    pub path: &'a [u8],
    pub check_file_exists: bool,
    pub default_path: &'a [u8],
    pub playlist_has_cache: bool,
}

/// The source to load for an image, asking `exists` only about the paths that are tried.
pub fn image_load_file_choice(input: &ImageLoadInput<'_>, exists: impl Fn(&[u8]) -> bool) -> u8 {
    let path_empty = input.path.is_empty();
    let mut path_exists = !path_empty;
    if path_exists && input.check_file_exists {
        path_exists = exists(input.path);
    }
    let missing = path_empty || (input.check_file_exists && !path_exists);
    let default_nonempty = !input.default_path.is_empty();
    let default_exists = missing && default_nonempty && exists(input.default_path);
    image_load_choice(
        path_empty,
        input.check_file_exists,
        path_exists,
        default_nonempty,
        default_exists,
        input.playlist_has_cache,
    )
}

pub fn image_can_wait(is_loaded_first: bool, dynamic: bool, fades: bool) -> bool {
    !is_loaded_first && dynamic && !fades
}

pub fn image_default_path_shown(
    old_default: &[u8],
    new_path: &[u8],
    path_empty: bool,
    new_path_exists: bool,
) -> bool {
    old_default != new_path && !new_path.is_empty() && new_path_exists && path_empty
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct PlaylistTick {
    pub advance: bool,
    pub timer: f32,
}

pub fn playlist_tick(timer: f32, delta: i32, delay: i32) -> PlaylistTick {
    let timer = timer + delta as f32;
    if timer >= delay as f32 {
        PlaylistTick {
            advance: true,
            timer: 0.0,
        }
    } else {
        PlaylistTick {
            advance: false,
            timer,
        }
    }
}

pub fn text_horizontal_side(alignment: u8) -> i8 {
    if alignment == ALIGN_LEFT {
        -1
    } else if alignment == ALIGN_RIGHT {
        1
    } else {
        0
    }
}

pub fn text_vertical_side(alignment: u8) -> i8 {
    if alignment == ALIGN_BOTTOM {
        1
    } else if alignment == ALIGN_CENTER {
        0
    } else {
        -1
    }
}

/// `TextComponent::AutoScrollType`: none, horizontal, vertical.
pub fn text_auto_scroll_mode(value: &[u8]) -> u8 {
    match value {
        b"horizontal" => 1,
        b"vertical" => 2,
        _ => 0,
    }
}

/// `TextComponent::MultiLineType`: auto, multiline, single line.
pub fn text_multi_line_mode(value: &[u8]) -> u8 {
    match value {
        b"true" => 1,
        b"false" => 2,
        _ => 0,
    }
}

pub fn text_single_line_length(text: &[u8], single_line: bool) -> usize {
    if single_line {
        text.iter()
            .position(|byte| *byte == b'\n')
            .unwrap_or(text.len())
    } else {
        text.len()
    }
}

pub fn text_font_choice(
    path: &[u8],
    size: i32,
    has_font: bool,
    current_size: i32,
    current_path: &[u8],
    default_path: &[u8],
    medium_size: i32,
) -> (i32, Vec<u8>) {
    let size = if size > 0 {
        size
    } else if has_font {
        current_size
    } else {
        medium_size
    };
    let path = if !path.is_empty() {
        path.to_vec()
    } else if has_font {
        current_path.to_vec()
    } else {
        default_path.to_vec()
    };
    (size, path)
}

/// -1 when the theme does not know it, else the `Alignment` value.
pub fn align_horizontal_from_theme(name: &[u8]) -> i8 {
    match name {
        b"left" => ALIGN_LEFT as i8,
        b"center" => ALIGN_CENTER as i8,
        b"right" => ALIGN_RIGHT as i8,
        _ => -1,
    }
}

pub fn align_vertical_from_theme(name: &[u8]) -> i8 {
    match name {
        b"top" => ALIGN_TOP as i8,
        b"center" => ALIGN_CENTER as i8,
        b"bottom" => ALIGN_BOTTOM as i8,
        _ => -1,
    }
}

pub fn help_hit_area(
    rect: [i32; 4],
    has_font: bool,
    font_height: f32,
    screen_height: i32,
    position_y: f32,
) -> [i32; 4] {
    let [mut x, y, mut w, mut h] = rect;
    if has_font && font_height > screen_height as f32 - position_y {
        h = screen_height - y;
    }
    if x < 20 {
        w += x;
        x = 0;
    }
    [x, y, w, h]
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn carousel_theme_mappings() {
        assert_eq!(
            (
                carousel_kind(b"vertical"),
                carousel_kind(b"vertical_wheel"),
                carousel_kind(b"horizontal_wheel"),
                carousel_kind(b"unknown"),
                carousel_kind(b"")
            ),
            (
                CAROUSEL_VERTICAL,
                CAROUSEL_VERTICAL_WHEEL,
                CAROUSEL_HORIZONTAL_WHEEL,
                CAROUSEL_HORIZONTAL,
                CAROUSEL_HORIZONTAL
            )
        );
        assert_eq!(
            (
                carousel_alignment(b"left"),
                carousel_alignment(b"right"),
                carousel_alignment(b"top"),
                carousel_alignment(b"bottom"),
                carousel_alignment(b"other")
            ),
            (
                ALIGN_LEFT,
                ALIGN_RIGHT,
                ALIGN_TOP,
                ALIGN_BOTTOM,
                ALIGN_CENTER
            )
        );
        assert_eq!(
            (
                carousel_image_source(b"text"),
                carousel_image_source(b"image"),
                carousel_image_source(b"marquee"),
                carousel_image_source(b"fanart"),
                carousel_image_source(b"titleshot"),
                carousel_image_source(b"boxart"),
                carousel_image_source(b"cartridge"),
                carousel_image_source(b"boxback"),
                carousel_image_source(b"mix"),
                carousel_image_source(b"other")
            ),
            (
                CAROUSEL_SOURCE_TEXT,
                CAROUSEL_SOURCE_IMAGE,
                CAROUSEL_SOURCE_MARQUEE,
                CAROUSEL_SOURCE_FANART,
                CAROUSEL_SOURCE_TITLESHOT,
                CAROUSEL_SOURCE_BOXART,
                CAROUSEL_SOURCE_CARTRIDGE,
                CAROUSEL_SOURCE_BOXBACK,
                CAROUSEL_SOURCE_MIX,
                CAROUSEL_SOURCE_THUMBNAIL
            )
        );
        assert!(!carousel_gradient_horizontal(b"horizontal"));
        assert!(carousel_gradient_horizontal(b"vertical"));
        assert!(carousel_gradient_horizontal(b""));
        assert_eq!(
            carousel_theme_size(true, [640.0, 480.0], [1280.0, 720.0]),
            [640.0, 480.0]
        );
        assert_eq!(
            carousel_theme_size(false, [640.0, 480.0], [1280.0, 720.0]),
            [1280.0, 720.0]
        );
        assert_eq!(
            (
                carousel_shown(2.4),
                carousel_shown(2.5),
                carousel_shown(-0.5),
                carousel_shown(-1.5)
            ),
            (2, 3, 0, -1)
        );
        // `Math::round` adds 0.5 in a double, so the next float below 0.5 gives 0
        assert_eq!(carousel_shown(f32::from_bits(0x3eff_ffff)), 0);
    }

    #[test]
    fn carousel_logos() {
        assert_eq!(
            (
                carousel_side(false, ALIGN_LEFT),
                carousel_side(false, ALIGN_TOP),
                carousel_side(false, ALIGN_BOTTOM),
                carousel_side(true, ALIGN_LEFT),
                carousel_side(true, ALIGN_RIGHT),
                carousel_side(true, ALIGN_CENTER)
            ),
            (
                CAROUSEL_SIDE_CENTER,
                CAROUSEL_SIDE_START,
                CAROUSEL_SIDE_END,
                CAROUSEL_SIDE_START,
                CAROUSEL_SIDE_END,
                CAROUSEL_SIDE_CENTER
            )
        );
        assert_eq!(
            [
                carousel_media_name(CAROUSEL_SOURCE_TEXT),
                carousel_media_name(CAROUSEL_SOURCE_THUMBNAIL),
                carousel_media_name(CAROUSEL_SOURCE_IMAGE),
                carousel_media_name(CAROUSEL_SOURCE_FANART),
                carousel_media_name(CAROUSEL_SOURCE_TITLESHOT),
                carousel_media_name(CAROUSEL_SOURCE_BOXART),
                carousel_media_name(CAROUSEL_SOURCE_CARTRIDGE),
                carousel_media_name(CAROUSEL_SOURCE_BOXBACK),
                carousel_media_name(CAROUSEL_SOURCE_MIX),
            ],
            [
                &b"marquee"[..],
                &b"thumbnail"[..],
                &b"image"[..],
                &b"fanart"[..],
                &b"titleshot"[..],
                &b"boxart"[..],
                &b"cartridge"[..],
                &b"boxback"[..],
                &b"mix"[..]
            ]
        );
        assert!(!carousel_logo_as_image(CAROUSEL_SOURCE_TEXT, true, true));
        assert!(carousel_logo_as_image(CAROUSEL_SOURCE_IMAGE, true, true));
        assert!(!carousel_logo_as_image(CAROUSEL_SOURCE_IMAGE, false, true));
        assert!(!carousel_logo_as_image(CAROUSEL_SOURCE_IMAGE, true, false));
        assert!(carousel_logo_rotates_by_target(
            CAROUSEL_SOURCE_IMAGE,
            [640.0, 480.0],
            [100.0, 100.0]
        ));
        assert!(!carousel_logo_rotates_by_target(
            CAROUSEL_SOURCE_THUMBNAIL,
            [640.0, 480.0],
            [100.0, 100.0]
        ));
        assert!(!carousel_logo_rotates_by_target(
            CAROUSEL_SOURCE_IMAGE,
            [640.0, 480.0],
            [640.0, 100.0]
        ));
        assert_eq!(carousel_logo_origin(true, ALIGN_LEFT), [0.0, 0.5]);
        assert_eq!(carousel_logo_origin(true, ALIGN_RIGHT), [1.0, 0.5]);
        assert_eq!(carousel_logo_origin(true, ALIGN_TOP), [0.5, 0.5]);
        assert_eq!(carousel_logo_origin(false, ALIGN_TOP), [0.5, 0.0]);
        assert_eq!(carousel_logo_origin(false, ALIGN_BOTTOM), [0.5, 1.0]);
        assert_eq!(
            carousel_logo_position([200.0, 100.0], [0.5, 0.25]),
            [100.0, 25.0]
        );
        assert!(carousel_logo_updated(4, 5, 4, 2, 0));
        assert!(carousel_logo_updated(0, 5, 4, 2, 1));
        assert!(!carousel_logo_updated(1, 5, 4, 2, 0));
        assert!(carousel_logo_updated(1, 5, 4, 2, 1));
        assert!(carousel_slides(true, false));
        assert!(!carousel_slides(true, true));
        assert!(!carousel_slides(false, false));
        assert_eq!(carousel_transition_duration(false, false, 500.7), 500);
        assert_eq!(carousel_transition_duration(true, true, 500.7), 500);
        assert_eq!(carousel_transition_duration(false, true, 500.7), 1);
    }

    #[test]
    fn tile_rules() {
        assert_eq!(
            (
                tile_fit_from_theme(b"maxSize"),
                tile_fit_from_theme(b"minSize"),
                tile_fit_from_theme(b"size"),
                tile_fit_from_theme(b"other")
            ),
            (TILE_INSIDE, TILE_COVER, TILE_STRETCH, TILE_OTHER)
        );
        assert_eq!(tile_default_size([1000.0, 500.0]), [220.0, 110.0]);
        assert!(tile_is_default_picture(false, b":/folder.svg"));
        assert!(tile_is_default_picture(false, b":/cartridge.svg"));
        assert!(tile_is_default_picture(true, b"x.png"));
        assert!(!tile_is_default_picture(false, b"x.png"));
        assert!(tile_padding_scales([0.5, 0.5, 5.0, 0.5]));
        assert!(!tile_padding_scales([0.5, 1.0, 0.5, 0.5]));
        assert!(!tile_padding_scales([0.5, 0.5, 0.5, 1.0]));
        assert!(tile_label_visible(true, false, 0.0));
        assert!(!tile_label_visible(true, true, 0.0));
        assert!(tile_label_visible(true, true, 12.0));
        assert!(!tile_label_visible(false, true, 12.0));
        assert!(tile_label_merged(true, false, 12.0));
        assert!(tile_label_merged(false, true, 0.0));
        assert!(!tile_label_merged(false, true, 12.0));
        assert!(!tile_label_merged(false, false, 0.0));
        assert_eq!(
            tile_largest_size([200.0, 100.0], [300.0, 10.0]),
            [300.0, 10.0]
        );
        assert_eq!(
            tile_largest_size([200.0, 100.0], [100.0, 500.0]),
            [200.0, 100.0]
        );
        assert_eq!(
            tile_label(b"\xef\x80\x86 Favorite", false, false),
            b"Favorite"
        );
        assert_eq!(
            tile_label(b"\xef\x80\x86 Favorite", true, true),
            b"Favorite"
        );
        assert_eq!(
            tile_label(b"\xef\x80\x86 Favorite", true, false),
            b"\xef\x80\x86 Favorite"
        );
        assert_eq!(tile_label(b"Game", false, false), b"Game");
        assert!(tile_label_shown(true, true, false));
        assert!(tile_label_shown(true, false, true));
        assert!(!tile_label_shown(false, true, true));
        assert!(tile_video_hides_picture(
            false, true, true, true, true, false
        ));
        assert!(!tile_video_hides_picture(
            true, true, true, true, true, false
        ));
        assert!(!tile_video_hides_picture(
            false, true, true, true, true, true
        ));
        assert!(!tile_video_hides_picture(
            false, false, true, true, true, false
        ));
        assert!(tile_slides(true, true, true, true, true));
        assert!(tile_slides(true, true, true, false, false));
        assert!(!tile_slides(true, true, true, true, false));
        assert!(!tile_slides(false, true, true, true, true));
    }

    #[test]
    fn grid_rules() {
        assert_eq!(
            (
                grid_image_source(b"image"),
                grid_image_source(b"marquee"),
                grid_image_source(b"marqueeortext"),
                grid_image_source(b"fanart"),
                grid_image_source(b"titleshot"),
                grid_image_source(b"boxart"),
                grid_image_source(b"cartridge"),
                grid_image_source(b"boxback"),
                grid_image_source(b"mix"),
                grid_image_source(b"other")
            ),
            (1, 2, 3, 4, 5, 6, 7, 8, 9, 0)
        );
        assert!(grid_video_delay_allowed(0.0));
        assert!(grid_video_delay_allowed(2.0));
        assert!(!grid_video_delay_allowed(-1.0));
        assert_eq!(
            grid_scroll_direction(b"horizontal"),
            GridScrollDirection {
                center: GRID_CENTER_PARTIAL,
                is_vertical: false
            }
        );
        assert_eq!(
            grid_scroll_direction(b"horizontalCenter"),
            GridScrollDirection {
                center: GRID_CENTER_FULL,
                is_vertical: false
            }
        );
        assert_eq!(
            grid_scroll_direction(b"verticalCenter"),
            GridScrollDirection {
                center: GRID_CENTER_FULL,
                is_vertical: true
            }
        );
        assert_eq!(
            grid_scroll_direction(b"vertical"),
            GridScrollDirection {
                center: GRID_CENTER_NEVER,
                is_vertical: true
            }
        );
        assert_eq!(
            (
                grid_center_selection(b"true"),
                grid_center_selection(b"partial"),
                grid_center_selection(b"false")
            ),
            (GRID_CENTER_FULL, GRID_CENTER_PARTIAL, GRID_CENTER_NEVER)
        );
        assert!(grid_scroll_loop(GRID_CENTER_FULL, true, true));
        assert!(!grid_scroll_loop(GRID_CENTER_FULL, true, false));
        assert!(!grid_scroll_loop(GRID_CENTER_NEVER, true, true));
        assert_eq!(grid_scaled_dimension(0.25, 720.0), 180.0);
        assert_eq!(grid_scaled_dimension(1.0, 720.0), 1.0);
        assert_eq!(grid_scaled_dimension(-0.5, 720.0), -360.0);
        assert_eq!(grid_auto_layout([4.0, 0.0], 2.0, false, 0.0), [4.0, 2.0]);
        assert_eq!(grid_auto_layout([0.0, 2.0], 2.0, false, 0.0), [4.0, 2.0]);
        assert_eq!(grid_auto_layout([0.0, 2.0], 2.0, true, 1.0), [4.0, 2.0]);
        assert_eq!(grid_auto_layout([2.5, 0.0], 2.0, true, 0.0), [2.5, 1.0]);
        assert_eq!(grid_auto_layout([3.0, 0.0], 2.0, false, 0.0), [3.0, 2.0]);
        assert_eq!(grid_auto_layout([0.0, 0.0], 2.0, false, 0.0), [0.0, 0.0]);
        assert_eq!(
            grid_auto_layout([f32::from_bits(0x3eff_ffff), 0.0], 1.0, false, 0.0),
            [f32::from_bits(0x3eff_ffff), 0.0]
        );
        assert!(grid_margin_scales([0.5, -0.5]));
        assert!(!grid_margin_scales([0.5, 1.0]));
        assert!(grid_padding_scales([0.5, 0.5, 0.5, 0.5]));
        assert!(!grid_padding_scales([0.5, 0.5, 1.0, 0.5]));
        assert!(nine_patch_padding_scales([0.5, 0.5, 0.5, 0.5]));
        assert!(!nine_patch_padding_scales([0.5, 0.5, 1.0, 0.5]));
        assert_eq!(grid_cursor_after_order(&[2, 0, 1], 0), 1);
        assert_eq!(grid_cursor_after_order(&[2, 0, 1], 2), 0);
        assert_eq!(grid_cursor_after_order(&[2, 0, 1], 5), 5);
        assert_eq!(grid_cursor_after_order(&[], 0), 0);
    }

    fn media_input<'a>() -> TileMediaInput<'a> {
        TileMediaInput {
            label: b"Game",
            image_path: b"/games/game.png",
            marquee_path: b"/games/logo.png",
            video_path: b"/games/video.mp4",
            default_logo_background: b"/theme/logo.png",
            default_game_texture: b":/cartridge.svg",
            default_folder_texture: b":/folder.svg",
            favorite: false,
            has_favorite_media: false,
            is_audio: false,
            is_video: false,
            preload_medias: true,
            virtual_folder: false,
            folder: false,
            has_marquee: true,
            is_min_size_tile: false,
            allow_video: true,
            image_source: IMAGE_SOURCE_THUMBNAIL,
        }
    }

    #[test]
    fn tile_media_paths() {
        let input = media_input();
        let choice = tile_media(&input, |_| true);
        assert_eq!(choice.label, b"Game");
        assert_eq!(choice.image_path, b"/games/game.png");
        assert!(!choice.image_is_default);
        assert!(choice.update_marquee);
        assert_eq!(choice.marquee_path, b"/games/logo.png");
        assert!(choice.video_has_delay);
        assert_eq!(choice.video_path, b"/games/video.mp4");

        let audio = TileMediaInput {
            image_path: b"/games/song.flac",
            marquee_path: b"/games/logo.png",
            video_path: b"",
            is_audio: true,
            ..media_input()
        };
        let choice = tile_media(&audio, |path| path == b":/mp3.jpg");
        assert_eq!(choice.image_path, b":/mp3.jpg");
        assert_eq!(choice.video_path, b"/games/song.flac");
        assert!(!choice.image_is_default);

        let audio_without_art = TileMediaInput {
            image_path: b"/games/song.flac",
            video_path: b"",
            is_audio: true,
            ..media_input()
        };
        let choice = tile_media(&audio_without_art, |_| false);
        assert_eq!(choice.image_path, b"/games/song.flac");
        assert_eq!(choice.video_path, b"/games/song.flac");

        let video = TileMediaInput {
            image_path: b"/games/clip.mp4",
            video_path: b"",
            is_video: true,
            has_marquee: false,
            ..media_input()
        };
        let choice = tile_media(&video, |_| false);
        assert_eq!(choice.image_path, b":/cartridge.svg");
        assert!(choice.image_is_default);
        assert_eq!(choice.video_path, b"/games/clip.mp4");
        assert!(choice.video_has_delay);
        assert_eq!(choice.label, b"Game");
    }

    #[test]
    fn tile_media_folders_and_marquees() {
        let input = TileMediaInput {
            label: b"\xef\x80\x86 Favorite",
            favorite: false,
            has_favorite_media: false,
            folder: true,
            image_path: b"",
            marquee_path: b"",
            video_path: b"",
            ..media_input()
        };
        let choice = tile_media(&input, |_| false);
        assert_eq!(choice.label, b"Favorite");
        assert_eq!(choice.image_path, b":/folder.svg");
        assert!(choice.image_is_default);
        assert!(choice.update_marquee);
        assert_eq!(choice.marquee_path, b"");
        assert!(!choice.video_has_delay);
        assert_eq!(choice.video_path, b"");

        let favorite_media = TileMediaInput {
            has_favorite_media: true,
            ..TileMediaInput {
                label: b"\xef\x80\x86 Favorite",
                favorite: true,
                ..input
            }
        };
        let choice = tile_media(&favorite_media, |_| false);
        assert_eq!(choice.label, b"Favorite");

        let kept_glyph = TileMediaInput {
            label: b"\xef\x80\x86 Favorite",
            favorite: true,
            has_favorite_media: false,
            image_path: b"/games/a.png",
            ..media_input()
        };
        let choice = tile_media(&kept_glyph, |_| true);
        assert_eq!(choice.label, b"\xef\x80\x86 Favorite");
        assert_eq!(choice.image_path, b"/games/a.png");

        let virtual_folder = TileMediaInput {
            virtual_folder: true,
            is_min_size_tile: true,
            image_path: b"/games/folder.png",
            ..media_input()
        };
        let choice = tile_media(&virtual_folder, |_| true);
        assert_eq!(choice.label, b"");
        assert_eq!(choice.image_path, b"/theme/logo.png");
        assert!(!choice.image_is_default);
        assert_eq!(choice.force_marquee, Some(b"/games/folder.png".to_vec()));
        assert!(!choice.force_empty_marquee);
        assert!(!choice.update_marquee);
        let choice = tile_media(
            &TileMediaInput {
                virtual_folder: true,
                is_min_size_tile: false,
                image_path: b"/games/folder.png",
                ..media_input()
            },
            |_| true,
        );
        assert_eq!(choice.image_path, b"/games/folder.png");
        assert!(choice.image_is_default);
        assert_eq!(choice.label, b"");

        let missing_game = TileMediaInput {
            image_path: b"/games/missing.png",
            folder: false,
            preload_medias: false,
            ..media_input()
        };
        let choice = tile_media(&missing_game, |_| false);
        assert_eq!(choice.image_path, b":/cartridge.svg");
        assert!(choice.image_is_default);

        let missing_marquee_fallback = TileMediaInput {
            image_path: b"/games/missing.png",
            has_marquee: true,
            marquee_path: b"/games/logo.png",
            preload_medias: false,
            ..media_input()
        };
        let choice = tile_media(&missing_marquee_fallback, |path| path == b"/games/logo.png");
        assert_eq!(choice.image_path, b"/theme/logo.png");
        assert!(!choice.image_is_default);
        assert!(choice.update_marquee);
        assert_eq!(choice.marquee_path, b"/games/logo.png");

        let marquee_text = TileMediaInput {
            image_source: IMAGE_SOURCE_MARQUEEORTEXT,
            preload_medias: false,
            image_path: b"/games/missing.png",
            ..media_input()
        };
        let choice = tile_media(&marquee_text, |_| false);
        assert_eq!(choice.image_path, b"");
        assert!(!choice.image_is_default);
        assert_eq!(choice.label, b"Game");

        let no_video = TileMediaInput {
            allow_video: false,
            ..media_input()
        };
        let choice = tile_media(&no_video, |_| true);
        assert_eq!(choice.video_path, b"");
        assert!(!choice.video_has_delay);
    }

    #[test]
    fn video_rules() {
        assert_eq!(video_snapshot_source(b"image"), IMAGE_SOURCE_IMAGE);
        assert_eq!(video_snapshot_source(b"marquee"), IMAGE_SOURCE_MARQUEE);
        assert_eq!(video_snapshot_source(b"fanart"), IMAGE_SOURCE_FANART);
        assert_eq!(video_snapshot_source(b"titleshot"), IMAGE_SOURCE_TITLESHOT);
        assert_eq!(video_snapshot_source(b"boxart"), IMAGE_SOURCE_BOXART);
        assert_eq!(video_snapshot_source(b"cartridge"), IMAGE_SOURCE_CARTRIDGE);
        assert_eq!(video_snapshot_source(b"boxback"), IMAGE_SOURCE_BOXBACK);
        assert_eq!(video_snapshot_source(b"mix"), IMAGE_SOURCE_MIX);
        assert_eq!(video_snapshot_source(b"other"), IMAGE_SOURCE_THUMBNAIL);
        assert_eq!((video_loops(false, 3.0), video_loops(true, 2.9)), (-1, 2));
        assert_eq!(video_loops(true, -1.5), -1);
        assert_eq!(clamp_unit(-1.0), 0.0);
        assert_eq!(clamp_unit(0.5), 0.5);
        assert_eq!(clamp_unit(2.0), 1.0);
        assert_eq!(clamp_unit(f32::NAN), 1.0);
        assert!(video_show_snapshots(true, false, 0));
        assert!(video_show_snapshots(false, true, 1));
        assert!(!video_show_snapshots(false, true, 0));
        assert!(video_snapshot_visible(true, true, false, 1.0, false));
        assert!(video_snapshot_visible(false, false, true, 1.0, true));
        assert!(video_snapshot_visible(false, false, false, 0.5, true));
        assert!(!video_snapshot_visible(false, false, false, 1.0, true));
        assert!(!video_snapshot_visible(false, false, false, 0.5, false));
    }

    #[test]
    fn vlc_rules() {
        assert!(vlc_audio_muted(false, false, true, false));
        assert!(vlc_audio_muted(true, false, false, false));
        assert!(vlc_audio_muted(true, true, true, true));
        assert!(!vlc_audio_muted(true, false, true, true));
        assert!(!vlc_audio_muted(true, true, true, false));
        assert!(vlc_audio_fallback(0, 0, true, true, false, true));
        assert!(!vlc_audio_fallback(1, 0, true, true, false, true));
        assert!(!vlc_audio_fallback(0, 0, false, true, false, true));
        assert!(vlc_start_time(true, 0, false, false));
        assert!(!vlc_start_time(true, 1, false, false));
        assert!(!vlc_start_time(true, 0, true, false));
        assert!(!vlc_start_time(false, 0, false, false));
        assert_eq!(vlc_start_outcome(true, true, true, true), VLC_CANCEL);
        assert_eq!(vlc_start_outcome(false, false, true, false), VLC_CANCEL);
        assert_eq!(vlc_start_outcome(false, true, false, false), VLC_CANCEL);
        assert_eq!(vlc_start_outcome(false, true, true, true), VLC_STOP);
        assert_eq!(vlc_start_outcome(false, true, true, false), VLC_PROCEED);
        assert!(vlc_update_stops(false, true));
        assert!(!vlc_update_stops(false, false));
        assert!(!vlc_update_stops(true, true));
        assert!(vlc_parse_finished(true, true, true));
        assert!(!vlc_parse_finished(true, false, true));
        assert!(vlc_should_notify_started(true, false, true));
        assert!(!vlc_should_notify_started(true, true, true));
        assert!(vlc_loop_allowed(true, true, true, false));
        assert!(!vlc_loop_allowed(true, true, true, true));
        assert_eq!(
            vlc_loop_step(2, 5),
            VlcLoopStep {
                current_loop: 6,
                stop: true
            }
        );
        assert_eq!(
            vlc_loop_step(2, 0),
            VlcLoopStep {
                current_loop: 1,
                stop: false
            }
        );
        assert_eq!(
            vlc_loop_step(-1, 5),
            VlcLoopStep {
                current_loop: 5,
                stop: false
            }
        );
        assert!(vlc_idle(false, false, false));
        assert!(!vlc_idle(false, true, false));
        assert!(vlc_is_paused(false, false, false, true));
        assert!(!vlc_is_paused(false, false, false, false));
        assert_eq!(
            vlc_pause_plan(false, false, false, true, true),
            VLC_PAUSE_IDLE
        );
        assert_eq!(
            vlc_pause_plan(true, false, false, false, true),
            VLC_PAUSE_STOP
        );
        assert_eq!(
            vlc_pause_plan(true, false, false, true, false),
            VLC_PAUSE_STOP
        );
        assert_eq!(
            vlc_pause_plan(true, false, false, true, true),
            VLC_PAUSE_KEEP
        );
        assert_eq!(vlc_resume_plan(true, true, true), VLC_RESUME_PLAYING);
        assert_eq!(vlc_resume_plan(false, false, true), VLC_RESUME_RESTART);
        assert_eq!(vlc_resume_plan(false, true, true), VLC_RESUME_KEEP);
        assert!(!vlc_stop_needed(false, false, false));
        assert!(vlc_stop_needed(false, false, true));
        assert!(vlc_resize_needed(true, 1, 0));
        assert!(!vlc_resize_needed(true, 0, 0));
        assert!(!vlc_resize_needed(false, 10, 10));
        assert!(vlc_render_allowed(true, false, false, false, false));
        assert!(vlc_render_allowed(false, true, true, true, true));
        assert!(!vlc_render_allowed(false, true, true, false, true));
        assert!(vlc_plays(true, true, false));
        assert!(!vlc_plays(true, true, true));
        assert!(vlc_has_effect(1, true, false));
        assert!(!vlc_has_effect(1, true, true));
        assert!(!vlc_has_effect(0, false, false));
        assert!(vlc_has_own_opacity(true, true));
        assert!(!vlc_has_own_opacity(true, false));
        assert!(film_effect_scales(1));
        assert!(!film_effect_scales(0));
        assert!(vlc_on_show_pauses_storyboard(true, 1));
        assert!(!vlc_on_show_pauses_storyboard(true, 0));
        assert!(round_corners_cut(1.0, true));
        assert!(!round_corners_cut(0.0, true));
        assert!(!round_corners_cut(1.0, false));
        assert_eq!(
            vlc_optimize_bounds([1920.0, 1080.0], [1280.0, 720.0]),
            [1280.0, 720.0]
        );
        assert_eq!(
            vlc_optimize_bounds([1920.0, 1080.0], [0.0, 0.0]),
            [1920.0, 1080.0]
        );
        assert_eq!(
            vlc_optimize_bounds([1920.0, 1080.0], [1920.0, 720.0]),
            [1920.0, 720.0]
        );
    }

    #[test]
    fn activity_rules() {
        let geometry = activity_default_geometry([1280.0, 720.0], 8);
        assert_eq!(geometry.spacing, 3.0);
        assert_eq!(geometry.size, [7.2 * 8.0 + 3.0 * 7.0, 7.2]);
        assert_eq!(geometry.position, [2.0, 720.0 - 7.2 - 2.0, 0.0]);
        let small = activity_default_geometry([1000.0, 281.0], 2);
        assert_eq!(small.spacing, 1.0);
        assert_eq!(small.size, [2.81 * 2.0 + 1.0, 2.81]);
        assert_eq!(small.position, [1.0, 281.0 - 2.81 - 1.0, 0.0]);
        assert_eq!(
            activity_pad_press(false),
            ActivityPadStart {
                key_state: 1,
                timeout: 150
            }
        );
        assert_eq!(
            activity_pad_press(true),
            ActivityPadStart {
                key_state: 2,
                timeout: 150
            }
        );
        assert_eq!(
            activity_pad_tick(2, 100, 30),
            ActivityPadTick {
                key_state: 2,
                timeout: 70
            }
        );
        assert_eq!(
            activity_pad_tick(1, 30, 30),
            ActivityPadTick {
                key_state: 0,
                timeout: 0
            }
        );
        assert_eq!(
            activity_pad_tick(1, 0, 30),
            ActivityPadTick {
                key_state: 1,
                timeout: 0
            }
        );
        assert_eq!(
            (
                activity_side(ALIGN_LEFT),
                activity_side(ALIGN_CENTER),
                activity_side(ALIGN_RIGHT),
                activity_side(ALIGN_TOP)
            ),
            (ALIGN_LEFT, ALIGN_CENTER, ALIGN_RIGHT, ALIGN_LEFT)
        );
        assert_eq!(activity_font_size(20.0, true), 11.0);
        assert_eq!(activity_font_size(20.0, false), 14.0);
    }

    #[test]
    fn activity_item_choices() {
        let settings = ActivityItemsInput {
            view: ACTIVITY_CONTROLLERS | ACTIVITY_BATTERY | ACTIVITY_NETWORK | ACTIVITY_PLANEMODE,
            show_controller_activity: true,
            show_controller_battery: true,
            show_network: true,
            network_connected: true,
            planemode_enabled: false,
            has_planemode_image: true,
            has_network_image: true,
            battery_has: true,
            battery_level: 50,
            has_battery_image: true,
            show_battery: b"text",
        };
        let pads = [
            ActivityPadInput {
                present: true,
                battery_level: 75,
                is_wheel: false,
                key_state: 1,
            },
            ActivityPadInput {
                present: false,
                battery_level: 0,
                is_wheel: false,
                key_state: 0,
            },
            ActivityPadInput {
                present: true,
                battery_level: -1,
                is_wheel: true,
                key_state: 2,
            },
        ];
        let guns = [
            ActivityGunInput {
                is_mouse: true,
                is_down: true,
            },
            ActivityGunInput {
                is_mouse: false,
                is_down: true,
            },
            ActivityGunInput {
                is_mouse: false,
                is_down: false,
            },
        ];
        let items = activity_items(&settings, &pads, &guns);
        assert_eq!(items.len(), 6);
        assert_eq!(
            items[0],
            ActivityItemChoice {
                picture: ACTIVITY_PICTURE_PAD,
                color: ACTIVITY_COLOR_ACTIVE,
                shape: 1,
                text_kind: ACTIVITY_TEXT_PAD_PERCENT,
                text_value: 75,
            }
        );
        assert_eq!(items[1].picture, ACTIVITY_PICTURE_WHEEL);
        assert_eq!(items[1].color, ACTIVITY_COLOR_HOTKEY);
        assert_eq!(items[1].shape, 2);
        assert_eq!(items[1].text_kind, ACTIVITY_TEXT_NONE);
        assert_eq!(items[2].picture, ACTIVITY_PICTURE_GUN);
        assert_eq!(items[2].color, ACTIVITY_COLOR_ACTIVE);
        assert_eq!(items[2].shape, 1);
        assert_eq!(items[3].picture, ACTIVITY_PICTURE_GUN);
        assert_eq!(items[3].color, ACTIVITY_COLOR_NORMAL);
        assert_eq!(items[4].picture, ACTIVITY_PICTURE_NETWORK);
        assert_eq!(items[5].picture, ACTIVITY_PICTURE_BATTERY);
        assert_eq!(items[5].text_kind, ACTIVITY_TEXT_BATTERY_PERCENT);
        assert_eq!(items[5].text_value, 50);
        assert!(items[0].has_text());
        assert_eq!(items[0].text(), b"75% ");
        assert!(!items[1].has_text());
        assert_eq!(items[1].text(), b"");
        assert_eq!(items[5].text(), b"50%");

        let plane = ActivityItemsInput {
            view: ACTIVITY_PLANEMODE,
            planemode_enabled: true,
            ..settings
        };
        let items = activity_items(&plane, &[], &[]);
        assert_eq!(items.len(), 1);
        assert_eq!(items[0].picture, ACTIVITY_PICTURE_PLANEMODE);

        let no_plane_view = ActivityItemsInput {
            view: ACTIVITY_NETWORK,
            planemode_enabled: true,
            ..settings
        };
        let items = activity_items(&no_plane_view, &[], &[]);
        assert_eq!(items[0].picture, ACTIVITY_PICTURE_NETWORK);

        let off = ActivityItemsInput {
            show_controller_activity: false,
            show_controller_battery: false,
            show_network: false,
            battery_has: false,
            show_battery: b"percentage",
            ..settings
        };
        assert!(activity_items(&off, &pads, &guns).is_empty());

        let no_battery_text = ActivityItemsInput {
            show_controller_battery: false,
            view: ACTIVITY_CONTROLLERS,
            ..settings
        };
        let items = activity_items(&no_battery_text, &pads, &[]);
        assert_eq!(items[0].text_kind, ACTIVITY_TEXT_NONE);
    }

    #[test]
    fn battery_rules() {
        let normal = battery_indicator_place([1280.0, 720.0], false);
        assert_eq!(
            normal.position,
            [(1280.0f64 * 0.955) as f32, (720.0f64 * 0.0125) as f32]
        );
        assert_eq!(
            normal.size,
            [(1280.0f64 * 0.033) as f32, (720.0f64 * 0.033) as f32]
        );
        let small = battery_indicator_place([1280.0, 720.0], true);
        assert_eq!(
            small.position,
            [(1280.0f64 * 0.915) as f32, (720.0f64 * 0.013) as f32]
        );
        assert_eq!(
            small.size,
            [(1280.0f64 * 0.07) as f32, (720.0f64 * 0.07) as f32]
        );
        assert_eq!(
            battery_change_plan(true, true, false, 50, true, false, 50),
            BatteryChangePlan {
                apply: false,
                clear_battery: false,
                reset_font: false,
                reset_picture: false
            }
        );
        assert_eq!(
            battery_change_plan(true, true, false, 50, true, true, 60),
            BatteryChangePlan {
                apply: true,
                clear_battery: false,
                reset_font: true,
                reset_picture: true
            }
        );
        assert_eq!(
            battery_change_plan(true, true, false, 50, true, false, 60),
            BatteryChangePlan {
                apply: true,
                clear_battery: false,
                reset_font: true,
                reset_picture: false
            }
        );
        assert_eq!(
            battery_change_plan(false, true, false, 50, false, false, 0),
            BatteryChangePlan {
                apply: false,
                clear_battery: true,
                reset_font: false,
                reset_picture: false
            }
        );
    }

    #[test]
    fn frame_behind_rules() {
        let plan = frame_behind_plan([100, 50, 200, 100], [16.0, 16.0], [1280, 720]);
        assert_eq!(
            (plan.left, plan.top, plan.width, plan.height),
            (108.0, 58.0, 184.0, 84.0)
        );
        assert_eq!((plan.x, plan.y, plan.w, plan.h), (58, 8, 284, 184));
        assert_eq!(
            (
                plan.clip_left,
                plan.clip_top,
                plan.clip_width,
                plan.clip_height
            ),
            (108, 58, 184, 84)
        );
        let negative = frame_behind_plan([10, 10, 20, 20], [30.0, 10.0], [1280, 720]);
        assert_eq!(
            (negative.left, negative.top, negative.width, negative.height),
            (25.0, 15.0, -10.0, 10.0)
        );
        assert_eq!(
            (negative.x, negative.y, negative.w, negative.h),
            (0, 0, 90, 110)
        );
        assert_eq!(
            (
                negative.clip_left,
                negative.clip_top,
                negative.clip_width,
                negative.clip_height
            ),
            (25, 15, -10, 10)
        );
        let clipped = frame_behind_plan([1000, 600, 1000, 1000], [0.0, 0.0], [1280, 720]);
        assert_eq!(
            (clipped.x, clipped.y, clipped.w, clipped.h),
            (950, 550, 1100, 720)
        );
        assert!(frame_behind_forgets(false, false));
        assert!(frame_behind_forgets(true, true));
        assert!(!frame_behind_forgets(true, false));
    }

    #[test]
    fn notification_positions() {
        assert_eq!(
            async_notification_position([1280.0, 720.0], [200.0, 100.0]),
            [1280.0 * 0.99 - 200.0, 720.0 * 0.02]
        );
        assert_eq!(
            volume_info_position([1280.0, 720.0]),
            [1280.0 * 0.02, 720.0 * 0.04]
        );
        assert_eq!(
            (
                switch_text_value(true, false, false),
                switch_text_value(false, false, false),
                switch_text_value(false, true, true),
                switch_text_value(true, true, true)
            ),
            (SWITCH_TRUE, SWITCH_FALSE, SWITCH_AUTO, SWITCH_AUTO)
        );
        assert_eq!(
            switch_set_value(false, b"auto"),
            SwitchSetValue {
                is_auto: false,
                update_on: true,
                is_on: false
            }
        );
        assert_eq!(
            switch_set_value(true, b"auto"),
            SwitchSetValue {
                is_auto: true,
                update_on: false,
                is_on: false
            }
        );
        assert_eq!(
            switch_set_value(true, b"true"),
            SwitchSetValue {
                is_auto: false,
                update_on: true,
                is_on: true
            }
        );
        assert_eq!(switch_say_choice(true, true, true), SWITCH_SAY_AUTO);
        assert_eq!(switch_say_choice(true, true, false), SWITCH_SAY_ENABLED);
        assert_eq!(switch_say_choice(false, true, false), SWITCH_SAY_DISABLED);
        assert!(button_press_allowed(true, true));
        assert!(!button_press_allowed(false, true));
        assert!(!button_press_allowed(true, false));
        assert_eq!(slider_width(1280.0, true), 320.0);
        assert_eq!(slider_width(1280.0, false), 192.0);
    }

    #[test]
    fn image_rules() {
        assert!(image_is_template_path(b"{game:path}"));
        assert!(!image_is_template_path(b""));
        assert!(!image_is_template_path(b"/games/a.png"));
        assert_eq!(image_playlist_kind(b".gif"), IMAGE_PLAYLIST_ANIMATED);
        assert_eq!(image_playlist_kind(b".apng"), IMAGE_PLAYLIST_ANIMATED);
        assert_eq!(image_playlist_kind(b".m3u"), IMAGE_PLAYLIST_M3U);
        assert_eq!(image_playlist_kind(b".png"), IMAGE_PLAYLIST_NONE);
        assert_eq!(
            image_load_choice(true, true, false, true, true, true),
            IMAGE_LOAD_DEFAULT
        );
        assert_eq!(
            image_load_choice(true, true, false, false, true, true),
            IMAGE_LOAD_NONE
        );
        assert_eq!(
            image_load_choice(false, true, false, true, true, false),
            IMAGE_LOAD_DEFAULT
        );
        assert_eq!(
            image_load_choice(false, true, true, false, false, true),
            IMAGE_LOAD_CACHE
        );
        assert_eq!(
            image_load_choice(false, false, false, false, false, false),
            IMAGE_LOAD_PATH
        );
        let calls = std::cell::RefCell::new(Vec::new());
        let exists = |path: &[u8]| -> bool {
            calls.borrow_mut().push(path.to_vec());
            path == b"/good.png" || path == b"/default.png"
        };
        let input = ImageLoadInput {
            path: b"/good.png",
            check_file_exists: true,
            default_path: b"/default.png",
            playlist_has_cache: true,
        };
        assert_eq!(image_load_file_choice(&input, exists), IMAGE_LOAD_CACHE);
        assert_eq!(*calls.borrow(), vec![b"/good.png".to_vec()]);
        calls.borrow_mut().clear();
        assert_eq!(
            image_load_file_choice(
                &ImageLoadInput {
                    path: b"/missing.png",
                    check_file_exists: true,
                    default_path: b"/default.png",
                    playlist_has_cache: true,
                },
                exists,
            ),
            IMAGE_LOAD_DEFAULT
        );
        assert_eq!(
            *calls.borrow(),
            vec![b"/missing.png".to_vec(), b"/default.png".to_vec()]
        );
        calls.borrow_mut().clear();
        assert_eq!(
            image_load_file_choice(
                &ImageLoadInput {
                    path: b"/missing.png",
                    check_file_exists: false,
                    default_path: b"/default.png",
                    playlist_has_cache: false,
                },
                exists,
            ),
            IMAGE_LOAD_PATH
        );
        assert!(calls.borrow().is_empty());
        assert!(image_can_wait(false, true, false));
        assert!(!image_can_wait(true, true, false));
        assert!(!image_can_wait(false, true, true));
        assert!(image_default_path_shown(b"a", b"b", true, true));
        assert!(!image_default_path_shown(b"a", b"a", true, true));
        assert!(!image_default_path_shown(b"a", b"b", false, true));
        assert!(!image_default_path_shown(b"a", b"b", true, false));
        assert!(!image_default_path_shown(b"a", b"", true, true));
        assert_eq!(
            playlist_tick(0.0, 30, 100),
            PlaylistTick {
                advance: false,
                timer: 30.0
            }
        );
        assert_eq!(
            playlist_tick(80.0, 20, 100),
            PlaylistTick {
                advance: true,
                timer: 0.0
            }
        );
        assert_eq!(playlist_tick(80.0, 10, 100).timer, 90.0);
    }

    #[test]
    fn text_rules() {
        assert_eq!(text_horizontal_side(ALIGN_LEFT), -1);
        assert_eq!(text_horizontal_side(ALIGN_CENTER), 0);
        assert_eq!(text_horizontal_side(ALIGN_RIGHT), 1);
        assert_eq!(text_horizontal_side(ALIGN_TOP), 0);
        assert_eq!(text_vertical_side(ALIGN_TOP), -1);
        assert_eq!(text_vertical_side(ALIGN_CENTER), 0);
        assert_eq!(text_vertical_side(ALIGN_BOTTOM), 1);
        assert_eq!(text_vertical_side(ALIGN_LEFT), -1);
        assert_eq!(text_auto_scroll_mode(b"horizontal"), 1);
        assert_eq!(text_auto_scroll_mode(b"vertical"), 2);
        assert_eq!(text_auto_scroll_mode(b"other"), 0);
        assert_eq!(text_multi_line_mode(b"true"), 1);
        assert_eq!(text_multi_line_mode(b"false"), 2);
        assert_eq!(text_multi_line_mode(b"other"), 0);
        assert_eq!(text_single_line_length(b"one\ntwo", false), 7);
        assert_eq!(text_single_line_length(b"one\ntwo", true), 3);
        assert_eq!(text_single_line_length(b"one", true), 3);
        assert_eq!(
            text_font_choice(b"/new.ttf", 30, true, 20, b"/old.ttf", b"/def.ttf", 15),
            (30, b"/new.ttf".to_vec())
        );
        assert_eq!(
            text_font_choice(b"", 0, true, 20, b"/old.ttf", b"/def.ttf", 15),
            (20, b"/old.ttf".to_vec())
        );
        assert_eq!(
            text_font_choice(b"", 0, false, 0, b"", b"/def.ttf", 15),
            (15, b"/def.ttf".to_vec())
        );
        assert_eq!(align_horizontal_from_theme(b"left"), 0);
        assert_eq!(align_horizontal_from_theme(b"center"), 1);
        assert_eq!(align_horizontal_from_theme(b"right"), 2);
        assert_eq!(align_horizontal_from_theme(b"top"), -1);
        assert_eq!(align_vertical_from_theme(b"top"), 3);
        assert_eq!(align_vertical_from_theme(b"center"), 1);
        assert_eq!(align_vertical_from_theme(b"bottom"), 4);
        assert_eq!(align_vertical_from_theme(b"left"), -1);
        assert_eq!(
            help_hit_area([100, 20, 300, 100], false, 0.0, 720, 0.0),
            [100, 20, 300, 100]
        );
        assert_eq!(
            help_hit_area([10, 20, 300, 100], false, 0.0, 720, 0.0),
            [0, 20, 310, 100]
        );
        assert_eq!(
            help_hit_area([-5, 20, 300, 100], false, 0.0, 720, 0.0),
            [0, 20, 295, 100]
        );
        assert_eq!(
            help_hit_area([100, 20, 300, 100], true, 40.0, 720, 700.0),
            [100, 20, 300, 700]
        );
        assert_eq!(
            help_hit_area([100, 20, 300, 100], true, 10.0, 720, 700.0),
            [100, 20, 300, 100]
        );
    }
}
