//! Pure rules of the base components and of the menus that are still in C++: layout, theme values, mouse and
//! focus decisions, help prompts, menus, scrollbars, stack panels and animations.

use crate::component::{self, Area, Pair};
use crate::scrollbar::Side;
use crate::text;

pub const EXTRA_CHILDREN: u32 = 3;
pub const ALIGN_LEFT: i32 = 0;
pub const ALIGN_RIGHT: i32 = 2;

/// `ThemeFlags` of ThemeData.h.
pub const THEME_POSITION: u32 = 1 << 1;
pub const THEME_SIZE: u32 = 1 << 2;
pub const THEME_ORIGIN: u32 = 1 << 3;
pub const THEME_Z_INDEX: u32 = 1 << 13;
pub const THEME_VISIBLE: u32 = 1 << 15;

/// `AnimateFlags` of GuiComponent.h.
pub const ANIMATE_POSITION: u32 = 1;
pub const ANIMATE_SCALE: u32 = 2;
pub const ANIMATE_OPACITY: u32 = 4;

pub const HOVER_ENTER: u8 = 1;
pub const HOVER_MOVE: u8 = 2;
pub const HOVER_LEAVE: u8 = 4;

pub const CHILD_DEFAULT_POS: u8 = 1;
pub const CHILD_DEFAULT_SIZE: u8 = 2;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum StackKind {
    Picture,
    Text,
    Normal,
}

pub const STACK_PICTURE: StackKind = StackKind::Picture;
pub const STACK_TEXT: StackKind = StackKind::Text;
pub const STACK_NORMAL: StackKind = StackKind::Normal;

/// Where the middle of a component is, with its origin as a part of its size.
pub fn center(position: Pair, size: Pair, origin: Pair) -> Pair {
    [
        position[0] - size[0] * origin[0] + size[0] / 2.0,
        position[1] - size[1] * origin[1] + size[1] / 2.0,
    ]
}

/// Whether the children have to be laid out again after the client size changed.
pub fn relayout_children(has_children: bool, old: Area, new: Area) -> bool {
    has_children && old != new
}

pub fn clip_is_empty(clip: Area) -> bool {
    clip == [0.0; 4]
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum ClipAction {
    None,
    Children,
    Rect,
}

pub fn render_clip(clips_children: bool, clip: Area, launch_transition: bool) -> ClipAction {
    if clips_children {
        ClipAction::Children
    } else if !clip_is_empty(clip) && !launch_transition {
        ClipAction::Rect
    } else {
        ClipAction::None
    }
}

pub fn custom_clip_active(clip: Area, launch_transition: bool) -> bool {
    !clip_is_empty(clip) && !launch_transition
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct Hover {
    pub is_over: bool,
    pub events: u8,
}

pub fn hover(visible: bool, contains: bool, was_over: bool) -> Hover {
    if !visible {
        return Hover {
            is_over: false,
            events: if was_over { HOVER_LEAVE } else { 0 },
        };
    }
    if contains {
        let events = HOVER_MOVE | if was_over { 0 } else { HOVER_ENTER };
        Hover {
            is_over: true,
            events,
        }
    } else if was_over {
        Hover {
            is_over: false,
            events: HOVER_LEAVE,
        }
    } else {
        Hover {
            is_over: false,
            events: 0,
        }
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Action {
    Ignored,
    Handled,
    Forward,
}

pub fn action(name: &[u8], has_parent: bool) -> Action {
    if name == b"none" {
        Action::Handled
    } else if has_parent {
        Action::Forward
    } else {
        Action::Ignored
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum ClickEffect {
    Ignored,
    Captured,
    Released,
    ReleasedAndActed,
    Consumed,
}

pub fn click_effect(
    button: i32,
    has_action: bool,
    pressed: bool,
    was_pressed: bool,
    is_over: bool,
) -> ClickEffect {
    if button != 1 || !has_action {
        return ClickEffect::Ignored;
    }
    if pressed {
        return ClickEffect::Captured;
    }
    if was_pressed {
        if is_over {
            ClickEffect::ReleasedAndActed
        } else {
            ClickEffect::Released
        }
    } else {
        ClickEffect::Consumed
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum ListMouse {
    Ignored,
    Press,
    Release,
    Consumed,
}

pub fn list_mouse_click(button: i32, pressed: bool, has_capture: bool) -> ListMouse {
    if button != 1 {
        ListMouse::Ignored
    } else if pressed {
        ListMouse::Press
    } else if has_capture {
        ListMouse::Release
    } else {
        ListMouse::Consumed
    }
}

/// The property name without `_binding` when it ends with it, as the themes write their expressions.
pub fn binding_name(name: &[u8]) -> Option<Vec<u8>> {
    let suffix = b"_binding";
    if !name.ends_with(suffix) {
        return None;
    }
    let mut out = Vec::new();
    text::replace(name, suffix, b"", |piece| out.extend_from_slice(piece));
    Some(out)
}

/// A position in its parent: a part of the parent plus its corner.
pub fn placed_pair(value: Pair, start: Pair, scale: Pair) -> Pair {
    let placed = component::in_parent(
        [value[0], value[1], 0.0, 0.0],
        [start[0], start[1], scale[0], scale[1]],
    );
    [placed[0], placed[1]]
}

pub fn placed_axis(value: f32, start: f32, scale: f32) -> f32 {
    value * scale + start
}

pub fn scaled_pair(value: Pair, scale: Pair) -> Pair {
    [value[0] * scale[0], value[1] * scale[1]]
}

pub fn scaled(value: f32, scale: f32) -> f32 {
    value * scale
}

pub fn padding(padding: Area, scale: Pair) -> Area {
    if padding.iter().all(|value| value.abs() < 1.0) {
        [
            padding[0] * scale[0],
            padding[1] * scale[1],
            padding[2] * scale[0],
            padding[3] * scale[1],
        ]
    } else {
        padding
    }
}

pub fn origin_applies(flags: u32, has_origin: bool) -> bool {
    has_origin
        && ((flags & THEME_ORIGIN) != 0
            || ((flags & THEME_POSITION) != 0 && (flags & THEME_SIZE) != 0))
}

pub fn z_index(flags: u32, has_value: bool, value: f32, default_index: f32) -> f32 {
    if (flags & THEME_Z_INDEX) != 0 && has_value {
        value
    } else {
        default_index
    }
}

pub fn visible(flags: u32, has_value: bool, value: bool, current: bool) -> bool {
    if (flags & THEME_VISIBLE) != 0 {
        !has_value || value
    } else {
        current
    }
}

/// The opacity of a theme, as a byte.
pub fn opacity(fraction: f32) -> u8 {
    (f64::from(fraction) * 255.0) as i32 as u8
}

pub fn clip_rect(flags: u32, has_value: bool, value: Area, screen: Pair) -> Area {
    if (flags & THEME_POSITION) != 0 && has_value {
        std::array::from_fn(|i| value[i] * screen[i % 2])
    } else {
        [0.0; 4]
    }
}

pub fn clip_children(has_value: bool, value: bool, current: bool) -> bool {
    if has_value {
        value
    } else {
        current
    }
}

pub fn sound_property(name: &[u8]) -> bool {
    name == b"sound"
}

#[allow(clippy::too_many_arguments)]
pub fn child_defaults(
    has_pos: bool,
    has_x: bool,
    has_y: bool,
    has_size: bool,
    has_min_size: bool,
    has_max_size: bool,
    has_width: bool,
    has_height: bool,
) -> u8 {
    let mut defaults = 0;
    if !(has_pos || has_x || has_y) {
        defaults |= CHILD_DEFAULT_POS;
    }
    if !(has_size || has_min_size || has_max_size || has_width || has_height) {
        defaults |= CHILD_DEFAULT_SIZE;
    }
    defaults
}

pub fn child_skipped(kind: &[u8]) -> bool {
    kind == b"shader"
}

pub fn extra_child_visit(visible: bool, extra_type: u32, has_bindings: bool) -> u8 {
    if !visible {
        0
    } else if extra_type == EXTRA_CHILDREN || has_bindings {
        1 | 2
    } else {
        1
    }
}

pub fn help_updates_current(is_current: bool, tag: &[u8]) -> bool {
    is_current && tag != b"GuiLoading"
}

pub fn list_move_prompt(count: usize, prompts: &[&[u8]]) -> bool {
    if count <= 1 {
        return false;
    }
    !prompts
        .iter()
        .any(|prompt| *prompt == b"up/down" || *prompt == b"up/down/left/right")
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum MovePrompt {
    None,
    UpDown,
    LeftRight,
    All,
}

pub fn grid_move_prompt(width: i32, height: i32, prompts: &[&[u8]]) -> MovePrompt {
    let mut can_scroll_vert = height > 1;
    let mut can_scroll_horiz = width > 1;
    for prompt in prompts {
        if *prompt == b"up/down/left/right" {
            can_scroll_horiz = false;
            can_scroll_vert = false;
            break;
        } else if *prompt == b"up/down" {
            can_scroll_vert = false;
        } else if *prompt == b"left/right" {
            can_scroll_horiz = false;
        }
    }
    if can_scroll_horiz && can_scroll_vert {
        MovePrompt::All
    } else if can_scroll_horiz {
        MovePrompt::LeftRight
    } else if can_scroll_vert {
        MovePrompt::UpDown
    } else {
        MovePrompt::None
    }
}

pub fn list_row_height(heights: &[f32]) -> f32 {
    match heights {
        [] => 0.0,
        [height] => *height,
        _ => heights.iter().fold(
            0.0,
            |height, &value| {
                if value > height {
                    value
                } else {
                    height
                }
            },
        ),
    }
}

pub fn tab_width(widths: &[f32]) -> f32 {
    widths.iter().fold(
        0.0,
        |width, &value| {
            if value > width {
                value
            } else {
                width
            }
        },
    )
}

/// What a selectable row leaves on its left, as a part of `COMPONENT_LIST_ROW_PADDING`.
pub fn list_row_inset(selectable: bool) -> f32 {
    if selectable {
        10.0
    } else {
        0.0
    }
}

/// What is left for the elements of a row of the list.
pub fn list_row_room(width: f32, selectable: bool) -> f32 {
    width - if selectable { 20.0 } else { 0.0 }
}

pub fn sum(values: &[f32]) -> f32 {
    values.iter().fold(0.0, |total, value| total + value)
}

pub fn cursor_in_range(cursor: i32, count: i32) -> bool {
    cursor >= 0 && cursor < count
}

pub fn can_say_selected(read_only: bool, cursor: i32, count: i32) -> bool {
    !read_only && cursor_in_range(cursor, count)
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum AddRowAction {
    None,
    SelectLast,
    Refresh,
}

pub fn add_row_action(
    cursor: i32,
    count: usize,
    first_selectable: bool,
    is_focused: bool,
    set_cursor_here: bool,
) -> AddRowAction {
    if set_cursor_here || (cursor == 0 && count == 2 && !first_selectable) {
        AddRowAction::SelectLast
    } else if is_focused && cursor == 0 && count == 1 {
        AddRowAction::Refresh
    } else {
        AddRowAction::None
    }
}

pub fn remove_last_group(count: usize, last_is_group: bool) -> bool {
    count > 0 && last_is_group
}

pub fn group_visible(force_visible: bool, theme_visible: bool) -> bool {
    force_visible || theme_visible
}

pub fn rtl_alignment(is_rtl: bool, alignment: i32) -> i32 {
    if is_rtl && alignment == ALIGN_LEFT {
        ALIGN_RIGHT
    } else {
        alignment
    }
}

pub fn tab_uses_normal_color(row: i32, cursor: i32, invert_when_selected: bool) -> bool {
    row != cursor || invert_when_selected
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum PictureMode {
    None,
    Beside,
    Instead,
}

pub fn picture_mode(has_image: bool, replace_title: bool) -> PictureMode {
    if !has_image {
        PictureMode::None
    } else if replace_title {
        PictureMode::Instead
    } else {
        PictureMode::Beside
    }
}

pub fn description_always_updates(has_description: bool, multi_line: bool) -> bool {
    has_description && !multi_line
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum MenuMove {
    None,
    Down,
    UpWithButtons,
    UpToList,
}

pub fn menu_unhandled(is_down: bool, is_up: bool, has_buttons: bool) -> MenuMove {
    if is_down {
        MenuMove::Down
    } else if is_up {
        if has_buttons {
            MenuMove::UpWithButtons
        } else {
            MenuMove::UpToList
        }
    } else {
        MenuMove::None
    }
}

pub fn menu_tabs_take(
    has_tabs: bool,
    tab_count: i32,
    selected_is_buttons: bool,
    left_or_right: bool,
) -> bool {
    has_tabs && tab_count > 0 && !selected_is_buttons && left_or_right
}

pub fn menu_tabs_consume_result(is_hat: bool, value: i32) -> bool {
    !is_hat || value != 0
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct MenuBar {
    pub color: u32,
    pub thickness: f32,
    pub corner: f32,
    pub side: Side,
}

pub fn menu_scrollbar(
    has_theme: bool,
    scrollbar_color: u32,
    text_color: u32,
    thickness: f32,
    corner: f32,
    alignment: &[u8],
) -> Option<MenuBar> {
    if !has_theme || scrollbar_color == 0 {
        return None;
    }
    let color = if scrollbar_color == 1 {
        (text_color & 0xFFFF_FF00) | 0x50
    } else {
        scrollbar_color
    };
    Some(MenuBar {
        color,
        thickness,
        corner,
        side: Side::read(alignment),
    })
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct ThemeBar {
    pub color: Option<u32>,
    pub thickness: Option<f32>,
    pub corner: Option<f32>,
    pub side: Side,
}

pub fn theme_scrollbar(
    has_color: bool,
    color: u32,
    has_size: bool,
    size: f32,
    has_corner: bool,
    corner: f32,
    alignment: &[u8],
) -> ThemeBar {
    ThemeBar {
        color: has_color.then_some(color),
        thickness: has_size.then_some(size),
        corner: has_corner.then_some(corner),
        side: Side::read(alignment),
    }
}

pub const MULTI_LINE_DESCRIPTION_OPACITY: u8 = 192;

/// `color` with its opacity multiplied by `opacity / 255`, as `HtmlColor::applyColorOpacity` did.
pub fn with_opacity(color: u32, opacity: u8) -> u32 {
    let alpha = ((color & 0xFF) * u32::from(opacity) / 255) as u8;
    (color & 0xFFFF_FF00) | u32::from(alpha)
}

pub fn multi_line_description(color: u32) -> u32 {
    with_opacity(color, MULTI_LINE_DESCRIPTION_OPACITY)
}

pub fn stack_orientation(text: &[u8]) -> bool {
    text != b"vertical"
}

pub fn stack_separator(value: f32, horizontal: bool, parent: Option<Pair>, screen: Pair) -> f32 {
    if (0.0..1.0).contains(&value) {
        let scale = parent.unwrap_or(screen);
        value * if horizontal { scale[1] } else { scale[0] }
    } else {
        value
    }
}

pub fn stack_kind(horizontal: bool, is_picture: bool, is_text_component: bool) -> StackKind {
    if is_picture {
        STACK_PICTURE
    } else if horizontal && is_text_component {
        STACK_TEXT
    } else {
        STACK_NORMAL
    }
}

pub fn stack_is_text(horizontal: bool, is_text_component: bool) -> bool {
    horizontal && is_text_component
}

pub fn stack_child_size(
    horizontal: bool,
    stack_size: Pair,
    room_width: f32,
    child_size: Pair,
) -> Pair {
    if horizontal {
        [room_width, stack_size[1]]
    } else {
        [stack_size[0], child_size[1]]
    }
}

pub fn stack_picture_max(horizontal: bool, child_size: Pair, stack_size: Pair) -> Pair {
    if horizontal {
        [child_size[0], stack_size[1]]
    } else {
        [stack_size[0], child_size[1]]
    }
}

pub fn stack_text_size(room_width: f32, natural_width: f32, height: f32) -> Pair {
    let width = if room_width < natural_width {
        room_width
    } else {
        natural_width
    };
    [width, height]
}

pub fn stack_needs_layout(before: Pair, after: Pair, last: Pair) -> bool {
    before != after || (last != [0.0; 2] && last != after)
}

pub fn instant_transition(power_saver: &[u8], transition_style: &[u8]) -> bool {
    power_saver == b"instant" || transition_style == b"instant"
}

#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct AppearStart {
    pub from: Pair,
    pub is_instant: bool,
    pub uses_opacity: bool,
    pub uses_scale: bool,
}

pub fn appear_start(from: Pair, to: Pair, flags: u32, is_instant: bool) -> AppearStart {
    let from = if (flags & ANIMATE_POSITION) == 0 {
        to
    } else {
        from
    };
    AppearStart {
        from,
        is_instant,
        uses_opacity: (flags & ANIMATE_OPACITY) == ANIMATE_OPACITY,
        uses_scale: (flags & ANIMATE_SCALE) == ANIMATE_SCALE,
    }
}

#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct AppearFrame {
    pub has_opacity: bool,
    pub opacity: u8,
    pub has_scale: bool,
    pub scale: f32,
    pub has_position: bool,
    pub position: Pair,
}

#[allow(clippy::too_many_arguments)]
pub fn appear_frame(
    from: Pair,
    to: Pair,
    uses_opacity: bool,
    uses_scale: bool,
    base_scale: f32,
    base_opacity: u8,
    percent: f32,
    size: Pair,
    current_scale: f32,
    is_over: bool,
) -> AppearFrame {
    let opacity = (percent * f32::from(base_opacity)) as u8;
    let scale = percent * base_scale;
    let effective_scale = if uses_scale { scale } else { current_scale };
    let has_position = effective_scale != 0.0 || is_over;
    let position = if has_position {
        component::between(
            component::while_growing(from, size, effective_scale),
            component::while_growing(to, size, effective_scale),
            percent,
        )
    } else {
        [0.0; 2]
    };
    AppearFrame {
        has_opacity: uses_opacity,
        opacity,
        has_scale: uses_scale,
        scale,
        has_position,
        position,
    }
}

/// A value of a slider as speech, rounded to a whole number like `snprintf("%.0f")`, and its suffix.
pub fn slider_speech(value: f32, suffix: &[u8]) -> Vec<u8> {
    let mut text = if value.is_nan() {
        if value.is_sign_negative() {
            "-nan".to_string()
        } else {
            "nan".to_string()
        }
    } else {
        format!("{value:.0}")
    };
    if text.len() > 31 {
        text.truncate(31);
    }
    let mut out = text.into_bytes();
    out.extend_from_slice(suffix);
    out
}

pub fn storyboard_has(
    has_player: bool,
    name_empty: bool,
    compare_empty_name: bool,
    is_for: bool,
) -> bool {
    has_player && ((name_empty && !compare_empty_name) || is_for)
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum StoryboardSelect {
    Already,
    Missing,
    Replace,
}

pub fn storyboard_select(has_player: bool, is_for: bool, exists: bool) -> StoryboardSelect {
    if has_player && is_for {
        StoryboardSelect::Already
    } else if !exists {
        StoryboardSelect::Missing
    } else {
        StoryboardSelect::Replace
    }
}

/// The color of the separators of a grid, and whether all cells are outlined.
pub fn grid_separators(debug: bool, separator: u32) -> (u32, bool) {
    if debug {
        (0xFFFF_00FF, true)
    } else {
        (separator, false)
    }
}

pub fn storyboard_running(
    has_player: bool,
    name_empty: bool,
    is_for: bool,
    is_playing: bool,
) -> bool {
    (has_player && (name_empty || is_for)) && is_playing
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn center_uses_origin_and_size() {
        assert_eq!(
            center([100.0, 50.0], [40.0, 20.0], [0.5, 0.5]),
            [100.0, 50.0]
        );
        assert_eq!(center([10.0, 20.0], [40.0, 20.0], [0.0, 1.0]), [30.0, 10.0]);
    }

    #[test]
    fn children_are_laid_out_when_the_client_changes() {
        let old = [0.0, 0.0, 100.0, 50.0];
        assert!(relayout_children(true, old, [0.0, 0.0, 90.0, 50.0]));
        assert!(!relayout_children(false, old, [0.0, 0.0, 90.0, 50.0]));
        assert!(!relayout_children(true, old, old));
    }

    #[test]
    fn clipping_choices() {
        let clip = [1.0, 2.0, 3.0, 4.0];
        assert_eq!(render_clip(true, clip, true), ClipAction::Children);
        assert_eq!(render_clip(false, clip, false), ClipAction::Rect);
        assert_eq!(render_clip(false, clip, true), ClipAction::None);
        assert_eq!(render_clip(false, [0.0; 4], false), ClipAction::None);
        assert!(custom_clip_active(clip, false));
        assert!(!custom_clip_active(clip, true));
        assert!(!custom_clip_active([0.0; 4], false));
        assert!(clip_is_empty([0.0, 0.0, 0.0, 0.0]));
        assert!(!clip_is_empty([0.0, 0.0, 1.0, 0.0]));
    }

    #[test]
    fn mouse_hover_events() {
        assert_eq!(
            hover(true, true, false),
            Hover {
                is_over: true,
                events: HOVER_ENTER | HOVER_MOVE
            }
        );
        assert_eq!(
            hover(true, true, true),
            Hover {
                is_over: true,
                events: HOVER_MOVE
            }
        );
        assert_eq!(
            hover(true, false, true),
            Hover {
                is_over: false,
                events: HOVER_LEAVE
            }
        );
        assert_eq!(
            hover(true, false, false),
            Hover {
                is_over: false,
                events: 0
            }
        );
        assert_eq!(
            hover(false, true, true),
            Hover {
                is_over: false,
                events: HOVER_LEAVE
            }
        );
        assert_eq!(
            hover(false, true, false),
            Hover {
                is_over: false,
                events: 0
            }
        );
    }

    #[test]
    fn actions_and_clicks() {
        assert_eq!(action(b"none", false), Action::Handled);
        assert_eq!(action(b"back", true), Action::Forward);
        assert_eq!(action(b"back", false), Action::Ignored);

        assert_eq!(
            click_effect(2, true, true, false, true),
            ClickEffect::Ignored
        );
        assert_eq!(
            click_effect(1, false, true, false, true),
            ClickEffect::Ignored
        );
        assert_eq!(
            click_effect(1, true, true, false, true),
            ClickEffect::Captured
        );
        assert_eq!(
            click_effect(1, true, false, true, true),
            ClickEffect::ReleasedAndActed
        );
        assert_eq!(
            click_effect(1, true, false, true, false),
            ClickEffect::Released
        );
        assert_eq!(
            click_effect(1, true, false, false, true),
            ClickEffect::Consumed
        );

        assert_eq!(list_mouse_click(0, true, true), ListMouse::Ignored);
        assert_eq!(list_mouse_click(1, true, false), ListMouse::Press);
        assert_eq!(list_mouse_click(1, false, true), ListMouse::Release);
        assert_eq!(list_mouse_click(1, false, false), ListMouse::Consumed);
    }

    #[test]
    fn binding_names_remove_every_suffix_part() {
        assert_eq!(binding_name(b"color_binding"), Some(b"color".to_vec()));
        assert_eq!(binding_name(b"_binding_binding"), Some(Vec::<u8>::new()));
        assert_eq!(binding_name(b"a_bindingb_binding"), Some(b"ab".to_vec()));
        assert_eq!(binding_name(b"color"), None);
        assert_eq!(binding_name(b""), None);
    }

    #[test]
    fn theme_layout_values() {
        assert_eq!(
            placed_pair([0.25, 0.5], [10.0, 20.0], [200.0, 80.0]),
            [60.0, 60.0]
        );
        assert_eq!(placed_axis(0.5, 10.0, 200.0), 110.0);
        assert_eq!(scaled_pair([0.25, 0.5], [200.0, 80.0]), [50.0, 40.0]);
        assert_eq!(scaled(0.5, 80.0), 40.0);
    }

    #[test]
    fn theme_padding_pixels_or_parts() {
        let parts = padding([0.1, 0.2, 0.3, 0.4], [200.0, 100.0]);
        assert_eq!((parts[0], parts[1], parts[3]), (20.0, 20.0, 40.0));
        assert!((parts[2] - 60.0).abs() < 0.001);
        // One value in pixels keeps all four in pixels.
        assert_eq!(
            padding([0.1, 0.2, 1.5, 0.4], [200.0, 100.0]),
            [0.1, 0.2, 1.5, 0.4]
        );
        // Exactly one is a pixel value.
        assert_eq!(
            padding([1.0, 0.2, 0.3, 0.4], [200.0, 100.0]),
            [1.0, 0.2, 0.3, 0.4]
        );
    }

    #[test]
    fn theme_flags_and_defaults() {
        assert!(origin_applies(THEME_ORIGIN, true));
        assert!(!origin_applies(THEME_ORIGIN, false));
        assert!(origin_applies(THEME_POSITION | THEME_SIZE, true));
        assert!(!origin_applies(THEME_POSITION, true));
        assert!(!origin_applies(
            THEME_ORIGIN | THEME_POSITION | THEME_SIZE,
            false
        ));

        assert_eq!(z_index(THEME_Z_INDEX, true, 4.0, 1.0), 4.0);
        assert_eq!(z_index(THEME_Z_INDEX, false, 4.0, 1.0), 1.0);
        assert_eq!(z_index(0, true, 4.0, 1.0), 1.0);

        assert!(visible(THEME_VISIBLE, false, false, false));
        assert!(visible(THEME_VISIBLE, true, true, false));
        assert!(!visible(THEME_VISIBLE, true, false, true));
        assert!(visible(0, true, false, true));
        assert!(!visible(0, true, true, false));

        assert_eq!(opacity(0.0), 0);
        assert_eq!(opacity(0.5), 127);
        assert_eq!(opacity(1.0), 255);

        let screen = [1280.0, 720.0];
        assert_eq!(
            clip_rect(THEME_POSITION, true, [0.1, 0.2, 0.3, 0.4], screen),
            [128.0, 144.0, 384.0, 288.0]
        );
        assert_eq!(clip_rect(0, true, [0.1, 0.2, 0.3, 0.4], screen), [0.0; 4]);
        assert_eq!(clip_rect(THEME_POSITION, false, [1.0; 4], screen), [0.0; 4]);

        assert!(clip_children(true, true, false));
        assert!(!clip_children(true, false, true));
        assert!(clip_children(false, false, true));
        assert!(sound_property(b"sound"));
        assert!(!sound_property(b"sound_binding"));
    }

    #[test]
    fn themed_child_defaults_and_visit() {
        assert_eq!(
            child_defaults(false, false, false, false, false, false, false, false),
            CHILD_DEFAULT_POS | CHILD_DEFAULT_SIZE
        );
        assert_eq!(
            child_defaults(true, false, false, false, false, false, true, false),
            0
        );
        assert_eq!(
            child_defaults(false, false, false, true, false, false, false, false),
            CHILD_DEFAULT_POS
        );
        assert_eq!(
            child_defaults(true, false, false, false, false, false, false, false),
            CHILD_DEFAULT_SIZE
        );
        assert_eq!(
            child_defaults(false, false, true, false, true, false, false, false),
            0
        );
        assert!(child_skipped(b"shader"));
        assert!(!child_skipped(b"text"));

        assert_eq!(extra_child_visit(false, EXTRA_CHILDREN, true), 0);
        assert_eq!(extra_child_visit(true, EXTRA_CHILDREN, false), 3);
        assert_eq!(extra_child_visit(true, 0, true), 3);
        assert_eq!(extra_child_visit(true, 0, false), 1);
    }

    #[test]
    fn help_prompts_follow_the_grid_and_existing_prompts() {
        assert!(help_updates_current(true, b"GuiMenu"));
        assert!(!help_updates_current(false, b"GuiMenu"));
        assert!(!help_updates_current(true, b"GuiLoading"));

        assert!(!list_move_prompt(0, &[]));
        assert!(!list_move_prompt(1, &[]));
        assert!(list_move_prompt(2, &[b"back".as_slice()]));
        assert!(!list_move_prompt(2, &[b"up/down".as_slice()]));
        assert!(!list_move_prompt(2, &[b"up/down/left/right".as_slice()]));

        assert_eq!(grid_move_prompt(1, 1, &[]), MovePrompt::None);
        assert_eq!(grid_move_prompt(2, 1, &[]), MovePrompt::LeftRight);
        assert_eq!(grid_move_prompt(1, 2, &[]), MovePrompt::UpDown);
        assert_eq!(grid_move_prompt(2, 2, &[]), MovePrompt::All);
        assert_eq!(
            grid_move_prompt(2, 2, &[b"up/down".as_slice()]),
            MovePrompt::LeftRight
        );
        assert_eq!(
            grid_move_prompt(2, 2, &[b"left/right".as_slice()]),
            MovePrompt::UpDown
        );
        assert_eq!(
            grid_move_prompt(
                2,
                2,
                &[b"up/down/left/right".as_slice(), b"left/right".as_slice()]
            ),
            MovePrompt::None
        );
    }

    #[test]
    fn list_and_tab_measurements() {
        assert_eq!(list_row_height(&[]), 0.0);
        assert_eq!(list_row_height(&[12.0]), 12.0);
        assert_eq!(list_row_height(&[-3.0]), -3.0);
        assert_eq!(list_row_height(&[10.0, 30.0, 20.0]), 30.0);
        assert_eq!(list_row_height(&[-1.0, -2.0]), 0.0);

        assert_eq!(tab_width(&[]), 0.0);
        assert_eq!(tab_width(&[-5.0, 10.0, 4.0]), 10.0);
        assert_eq!(list_row_inset(true), 10.0);
        assert_eq!(list_row_inset(false), 0.0);
        assert_eq!(list_row_room(300.0, true), 280.0);
        assert_eq!(list_row_room(300.0, false), 300.0);
        assert_eq!(sum(&[1.0, 2.0, 3.5]), 6.5);
        assert_eq!(sum(&[]), 0.0);
    }

    #[test]
    fn list_cursor_and_rows() {
        assert!(cursor_in_range(0, 2));
        assert!(cursor_in_range(1, 2));
        assert!(!cursor_in_range(-1, 2));
        assert!(!cursor_in_range(2, 2));
        assert!(!cursor_in_range(0, 0));
        assert!(can_say_selected(false, 1, 2));
        assert!(!can_say_selected(true, 1, 2));
        assert!(!can_say_selected(false, -1, 2));

        assert_eq!(
            add_row_action(0, 2, false, false, false),
            AddRowAction::SelectLast
        );
        assert_eq!(
            add_row_action(1, 2, false, false, false),
            AddRowAction::None
        );
        assert_eq!(add_row_action(0, 2, true, true, false), AddRowAction::None);
        assert_eq!(
            add_row_action(0, 1, true, true, false),
            AddRowAction::Refresh
        );
        assert_eq!(add_row_action(0, 1, true, false, false), AddRowAction::None);
        assert_eq!(
            add_row_action(1, 3, true, false, true),
            AddRowAction::SelectLast
        );
        assert_eq!(
            add_row_action(0, 0, true, true, true),
            AddRowAction::SelectLast
        );

        assert!(remove_last_group(2, true));
        assert!(!remove_last_group(0, true));
        assert!(!remove_last_group(2, false));
        assert!(group_visible(true, false));
        assert!(!group_visible(false, false));
        assert!(group_visible(false, true));

        assert_eq!(rtl_alignment(true, ALIGN_LEFT), ALIGN_RIGHT);
        assert_eq!(rtl_alignment(true, 1), 1);
        assert_eq!(rtl_alignment(false, ALIGN_LEFT), ALIGN_LEFT);
        assert!(tab_uses_normal_color(0, 1, false));
        assert!(tab_uses_normal_color(1, 1, true));
        assert!(!tab_uses_normal_color(1, 1, false));
    }

    #[test]
    fn grid_separators_color() {
        assert_eq!(grid_separators(false, 0x1122_3344), (0x1122_3344, false));
        assert_eq!(grid_separators(true, 0x1122_3344), (0xFFFF_00FF, true));
    }

    #[test]
    fn menu_rules() {
        assert_eq!(picture_mode(false, false), PictureMode::None);
        assert_eq!(picture_mode(false, true), PictureMode::None);
        assert_eq!(picture_mode(true, false), PictureMode::Beside);
        assert_eq!(picture_mode(true, true), PictureMode::Instead);

        assert!(description_always_updates(true, false));
        assert!(!description_always_updates(true, true));
        assert!(!description_always_updates(false, false));

        assert_eq!(menu_unhandled(true, true, true), MenuMove::Down);
        assert_eq!(menu_unhandled(false, true, true), MenuMove::UpWithButtons);
        assert_eq!(menu_unhandled(false, true, false), MenuMove::UpToList);
        assert_eq!(menu_unhandled(false, false, true), MenuMove::None);

        assert!(menu_tabs_take(true, 2, false, true));
        assert!(!menu_tabs_take(false, 2, false, true));
        assert!(!menu_tabs_take(true, 0, false, true));
        assert!(!menu_tabs_take(true, 2, true, true));
        assert!(!menu_tabs_take(true, 2, false, false));
        assert!(menu_tabs_consume_result(false, 0));
        assert!(menu_tabs_consume_result(true, 1));
        assert!(!menu_tabs_consume_result(true, 0));
    }

    #[test]
    fn scrollbar_setup() {
        assert!(menu_scrollbar(false, 1, 0, 0.02, 0.5, b"").is_none());
        assert!(menu_scrollbar(true, 0, 0, 0.02, 0.5, b"").is_none());
        let automatic = menu_scrollbar(true, 1, 0x1122_3380, 0.02, 0.5, b"outerleft").unwrap();
        assert_eq!(automatic.color, 0x1122_3350);
        assert!(automatic.side.is_outer && automatic.side.is_reversed);
        assert_eq!(automatic.thickness, 0.02);
        assert_eq!(automatic.corner, 0.5);
        let fixed = menu_scrollbar(true, 0xABCD_EF12, 0, 0.03, 0.25, b"left").unwrap();
        assert_eq!(fixed.color, 0xABCD_EF12);

        let bar = theme_scrollbar(true, 0x1234, true, 0.02, true, 0.3, b"outer");
        assert_eq!(bar.color, Some(0x1234));
        assert_eq!(bar.thickness, Some(0.02));
        assert_eq!(bar.corner, Some(0.3));
        assert!(bar.side.is_outer);
        let empty = theme_scrollbar(false, 0, false, 1.0, false, 2.0, b"");
        assert_eq!(empty.color, None);
        assert_eq!(empty.thickness, None);
        assert_eq!(empty.corner, None);
    }

    #[test]
    fn multiline_description_color() {
        assert_eq!(with_opacity(0x1122_33FF, 192), 0x1122_33C0);
        assert_eq!(with_opacity(0x0000_0000, 192), 0x0000_0000);
        assert_eq!(with_opacity(0xFFFF_FFFF, 255), 0xFFFF_FFFF);
        assert_eq!(multi_line_description(0x1122_3380), 0x1122_3360);
        assert_eq!(multi_line_description(0x1122_33FF), 0x1122_33C0);
    }

    #[test]
    fn stack_panel_rules() {
        assert!(stack_orientation(b"horizontal"));
        assert!(stack_orientation(b""));
        assert!(!stack_orientation(b"vertical"));

        assert_eq!(
            stack_separator(0.5, true, Some([100.0, 40.0]), [300.0, 200.0]),
            20.0
        );
        assert_eq!(
            stack_separator(0.5, false, Some([100.0, 40.0]), [300.0, 200.0]),
            50.0
        );
        assert_eq!(stack_separator(0.5, true, None, [300.0, 200.0]), 100.0);
        assert_eq!(
            stack_separator(10.0, true, Some([100.0, 40.0]), [300.0, 200.0]),
            10.0
        );
        assert_eq!(
            stack_separator(0.0, true, Some([100.0, 40.0]), [300.0, 200.0]),
            0.0
        );
        assert_eq!(
            stack_separator(1.0, true, Some([100.0, 40.0]), [300.0, 200.0]),
            1.0
        );

        assert_eq!(stack_kind(true, true, true), STACK_PICTURE);
        assert_eq!(stack_kind(true, false, true), STACK_TEXT);
        assert_eq!(stack_kind(false, false, true), STACK_NORMAL);
        assert!(stack_is_text(true, true));
        assert!(!stack_is_text(false, true));

        assert_eq!(
            stack_child_size(true, [100.0, 50.0], 30.0, [20.0, 10.0]),
            [30.0, 50.0]
        );
        assert_eq!(
            stack_child_size(false, [100.0, 50.0], 30.0, [20.0, 10.0]),
            [100.0, 10.0]
        );
        assert_eq!(
            stack_picture_max(true, [20.0, 10.0], [100.0, 50.0]),
            [20.0, 50.0]
        );
        assert_eq!(
            stack_picture_max(false, [20.0, 10.0], [100.0, 50.0]),
            [100.0, 10.0]
        );
        assert_eq!(stack_text_size(80.0, 50.0, 30.0), [50.0, 30.0]);
        assert_eq!(stack_text_size(40.0, 50.0, 30.0), [40.0, 30.0]);
        assert_eq!(stack_text_size(50.0, 50.0, 30.0), [50.0, 30.0]);

        assert!(stack_needs_layout([1.0, 2.0], [1.0, 3.0], [0.0, 0.0]));
        assert!(!stack_needs_layout([1.0, 2.0], [1.0, 2.0], [1.0, 2.0]));
        assert!(!stack_needs_layout([1.0, 2.0], [1.0, 2.0], [0.0, 0.0]));
        assert!(stack_needs_layout([1.0, 2.0], [1.0, 2.0], [3.0, 4.0]));
    }

    #[test]
    fn animation_appearance() {
        assert!(instant_transition(b"instant", b"normal"));
        assert!(instant_transition(b"normal", b"instant"));
        assert!(!instant_transition(b"normal", b"slide"));

        let start = appear_start([10.0, 20.0], [30.0, 40.0], ANIMATE_OPACITY, false);
        assert_eq!(start.from, [30.0, 40.0]);
        assert!(start.uses_opacity && !start.uses_scale && !start.is_instant);
        let moved = appear_start([10.0, 20.0], [30.0, 40.0], ANIMATE_SCALE, false);
        assert_eq!(moved.from, [30.0, 40.0]);
        assert!(moved.uses_scale && !moved.uses_opacity);
        let both = appear_start(
            [10.0, 20.0],
            [30.0, 40.0],
            ANIMATE_POSITION | ANIMATE_SCALE | ANIMATE_OPACITY,
            true,
        );
        assert_eq!(both.from, [10.0, 20.0]);
        assert!(both.is_instant && both.uses_opacity && both.uses_scale);

        let frame = appear_frame(
            [10.0, 20.0],
            [30.0, 40.0],
            true,
            true,
            2.0,
            200,
            0.5,
            [100.0, 50.0],
            1.0,
            false,
        );
        assert!(frame.has_opacity && frame.opacity == 100);
        assert!(frame.has_scale && frame.scale == 1.0);
        assert!(frame.has_position);
        let expected_from = component::while_growing([10.0, 20.0], [100.0, 50.0], 1.0);
        let expected_to = component::while_growing([30.0, 40.0], [100.0, 50.0], 1.0);
        assert_eq!(
            frame.position,
            component::between(expected_from, expected_to, 0.5)
        );

        let no_scale = appear_frame(
            [10.0, 20.0],
            [30.0, 40.0],
            false,
            true,
            2.0,
            200,
            0.0,
            [100.0, 50.0],
            1.0,
            false,
        );
        assert!(!no_scale.has_position);
        assert_eq!(no_scale.scale, 0.0);
        let over = appear_frame(
            [10.0, 20.0],
            [30.0, 40.0],
            false,
            true,
            2.0,
            200,
            0.0,
            [100.0, 50.0],
            1.0,
            true,
        );
        assert!(over.has_position);
        assert_eq!(
            over.position,
            component::while_growing([10.0, 20.0], [100.0, 50.0], 0.0)
        );

        let current = appear_frame(
            [10.0, 20.0],
            [30.0, 40.0],
            false,
            false,
            2.0,
            200,
            0.5,
            [100.0, 50.0],
            0.0,
            false,
        );
        assert!(!current.has_scale && !current.has_opacity && !current.has_position);
        assert_eq!(current.scale, 1.0, "computed but unused when not scaling");
    }

    #[test]
    fn slider_speech_matches_printf_rounding() {
        assert_eq!(slider_speech(0.0, b"%"), b"0%");
        assert_eq!(slider_speech(-0.4, b""), b"-0");
        assert_eq!(slider_speech(2.5, b" ms"), b"2 ms");
        assert_eq!(slider_speech(99.5, b""), b"100");
        assert_eq!(slider_speech(-12.7, b""), b"-13");
        assert_eq!(slider_speech(1e20, b""), b"100000002004087734272");
        assert_eq!(slider_speech(f32::NAN, b""), b"nan");
        assert_eq!(slider_speech(-f32::NAN, b""), b"-nan");
        assert_eq!(slider_speech(f32::INFINITY, b""), b"inf");
        assert_eq!(
            slider_speech(f32::MAX, b"").len(),
            31,
            "snprintf cut at 31 bytes"
        );
    }

    #[test]
    fn storyboards_rules() {
        assert!(storyboard_has(true, true, false, false));
        assert!(!storyboard_has(true, true, true, false));
        assert!(storyboard_has(true, false, true, true));
        assert!(!storyboard_has(false, true, false, true));

        assert_eq!(
            storyboard_select(true, true, false),
            StoryboardSelect::Already
        );
        assert_eq!(
            storyboard_select(true, false, false),
            StoryboardSelect::Missing
        );
        assert_eq!(
            storyboard_select(true, false, true),
            StoryboardSelect::Replace
        );
        assert_eq!(
            storyboard_select(false, false, true),
            StoryboardSelect::Replace
        );

        assert!(storyboard_running(true, true, false, true));
        assert!(storyboard_running(true, false, true, true));
        assert!(!storyboard_running(true, false, false, true));
        assert!(!storyboard_running(true, false, true, false));
        assert!(!storyboard_running(false, true, true, true));
    }
}
