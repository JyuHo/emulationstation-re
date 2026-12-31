//! Pure rules of the base components and of the menus that are still in C++.

use crate::component_tree::Node;
use crate::list::List;
use crate::storyboards::EsStoryPlayer;
use crate::text::{sink, Append, Text, Texts};
use es_utils::component::{Area, Pair};
use es_utils::core_components_a::{
    self, Action, AddRowAction, AppearFrame, AppearStart, ClickEffect, ClipAction, Hover,
    ListMouse, MenuMove, MovePrompt, PictureMode, StackKind, StoryboardSelect, ThemeBar,
};
use es_utils::scrollbar::Scrollbar;
use es_utils::table_widget::Table;
use std::ffi::c_void;

#[no_mangle]
pub extern "C" fn es_components_center(
    position: &Pair,
    size: &Pair,
    origin: &Pair,
    out: &mut Pair,
) {
    *out = core_components_a::center(*position, *size, *origin);
}

#[no_mangle]
pub extern "C" fn es_components_relayout_children(
    has_children: bool,
    old: &Area,
    new: &Area,
) -> bool {
    core_components_a::relayout_children(has_children, *old, *new)
}

#[no_mangle]
pub extern "C" fn es_components_clip_action(
    clips_children: bool,
    clip: &Area,
    launch_transition: bool,
) -> ClipAction {
    core_components_a::render_clip(clips_children, *clip, launch_transition)
}

#[no_mangle]
pub extern "C" fn es_components_custom_clip_active(clip: &Area, launch_transition: bool) -> bool {
    core_components_a::custom_clip_active(*clip, launch_transition)
}

#[no_mangle]
pub extern "C" fn es_components_hover(visible: bool, contains: bool, was_over: bool) -> Hover {
    core_components_a::hover(visible, contains, was_over)
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_components_action(action: Text, has_parent: bool) -> Action {
    // SAFETY: guaranteed by the caller
    core_components_a::action(unsafe { action.get() }, has_parent)
}

#[no_mangle]
pub extern "C" fn es_components_click(
    button: i32,
    has_action: bool,
    pressed: bool,
    was_pressed: bool,
    is_over: bool,
) -> ClickEffect {
    core_components_a::click_effect(button, has_action, pressed, was_pressed, is_over)
}

#[no_mangle]
pub extern "C" fn es_components_list_mouse(
    button: i32,
    pressed: bool,
    has_capture: bool,
) -> ListMouse {
    core_components_a::list_mouse_click(button, pressed, has_capture)
}

/// Gives the name without `_binding` when it ends with it.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_components_binding_name(
    name: Text,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let name = unsafe { name.get() };
    match core_components_a::binding_name(name) {
        Some(base) => {
            // SAFETY: guaranteed by the caller
            let mut append = unsafe { sink(out, append) };
            append(&base);
            true
        }
        None => false,
    }
}

#[no_mangle]
pub extern "C" fn es_components_theme_pos(
    value: &Pair,
    offset: &Pair,
    scale: &Pair,
    out: &mut Pair,
) {
    *out = core_components_a::placed_pair(*value, *offset, *scale);
}

#[no_mangle]
pub extern "C" fn es_components_theme_axis(value: f32, offset: f32, scale: f32) -> f32 {
    core_components_a::placed_axis(value, offset, scale)
}

#[no_mangle]
pub extern "C" fn es_components_theme_scaled(value: f32, scale: f32) -> f32 {
    core_components_a::scaled(value, scale)
}

#[no_mangle]
pub extern "C" fn es_components_theme_scaled_pair(value: &Pair, scale: &Pair, out: &mut Pair) {
    *out = core_components_a::scaled_pair(*value, *scale);
}

#[no_mangle]
pub extern "C" fn es_components_theme_padding(padding: &Area, scale: &Pair, out: &mut Area) {
    *out = core_components_a::padding(*padding, *scale);
}

#[no_mangle]
pub extern "C" fn es_components_theme_origin_applies(flags: u32, has_origin: bool) -> bool {
    core_components_a::origin_applies(flags, has_origin)
}

#[no_mangle]
pub extern "C" fn es_components_theme_z_index(
    flags: u32,
    has_value: bool,
    value: f32,
    default_index: f32,
) -> f32 {
    core_components_a::z_index(flags, has_value, value, default_index)
}

#[no_mangle]
pub extern "C" fn es_components_theme_visible(
    flags: u32,
    has_value: bool,
    value: bool,
    current: bool,
) -> bool {
    core_components_a::visible(flags, has_value, value, current)
}

#[no_mangle]
pub extern "C" fn es_components_theme_opacity(fraction: f32) -> u8 {
    core_components_a::opacity(fraction)
}

#[no_mangle]
pub extern "C" fn es_components_theme_clip_rect(
    flags: u32,
    has_value: bool,
    value: &Area,
    screen: &Pair,
    out: &mut Area,
) {
    *out = core_components_a::clip_rect(flags, has_value, *value, *screen);
}

#[no_mangle]
pub extern "C" fn es_components_theme_clip_children(
    has_value: bool,
    value: bool,
    current: bool,
) -> bool {
    core_components_a::clip_children(has_value, value, current)
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_components_sound_property(name: Text) -> bool {
    // SAFETY: guaranteed by the caller
    core_components_a::sound_property(unsafe { name.get() })
}

#[allow(clippy::too_many_arguments)]
#[no_mangle]
pub extern "C" fn es_components_child_defaults(
    has_pos: bool,
    has_x: bool,
    has_y: bool,
    has_size: bool,
    has_min_size: bool,
    has_max_size: bool,
    has_width: bool,
    has_height: bool,
) -> u8 {
    core_components_a::child_defaults(
        has_pos,
        has_x,
        has_y,
        has_size,
        has_min_size,
        has_max_size,
        has_width,
        has_height,
    )
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_components_child_skipped(kind: Text) -> bool {
    // SAFETY: guaranteed by the caller
    core_components_a::child_skipped(unsafe { kind.get() })
}

#[no_mangle]
pub extern "C" fn es_components_extra_child_visit(
    visible: bool,
    extra_type: u32,
    has_bindings: bool,
) -> u8 {
    core_components_a::extra_child_visit(visible, extra_type, has_bindings)
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_components_help_updates_current(is_current: bool, tag: Text) -> bool {
    // SAFETY: guaranteed by the caller
    core_components_a::help_updates_current(is_current, unsafe { tag.get() })
}

/// # Safety
/// The list of texts is valid.
#[no_mangle]
pub unsafe extern "C" fn es_components_list_move_prompt(count: usize, prompts: Texts) -> bool {
    // SAFETY: guaranteed by the caller
    let prompts = unsafe { prompts.get() };
    core_components_a::list_move_prompt(count, &prompts)
}

/// # Safety
/// The list of texts is valid.
#[no_mangle]
pub unsafe extern "C" fn es_components_grid_move_prompt(
    width: i32,
    height: i32,
    prompts: Texts,
) -> MovePrompt {
    // SAFETY: guaranteed by the caller
    let prompts = unsafe { prompts.get() };
    core_components_a::grid_move_prompt(width, height, &prompts)
}

/// # Safety
/// The list is valid.
#[no_mangle]
pub unsafe extern "C" fn es_components_list_row_height(heights: List<f32>) -> f32 {
    // SAFETY: guaranteed by the caller
    core_components_a::list_row_height(unsafe { heights.get() })
}

/// # Safety
/// The list is valid.
#[no_mangle]
pub unsafe extern "C" fn es_components_tab_width(widths: List<f32>) -> f32 {
    // SAFETY: guaranteed by the caller
    core_components_a::tab_width(unsafe { widths.get() })
}

#[no_mangle]
pub extern "C" fn es_components_list_row_inset(selectable: bool) -> f32 {
    core_components_a::list_row_inset(selectable)
}

#[no_mangle]
pub extern "C" fn es_components_list_row_room(width: f32, selectable: bool) -> f32 {
    core_components_a::list_row_room(width, selectable)
}

/// # Safety
/// The list is valid.
#[no_mangle]
pub unsafe extern "C" fn es_components_sum_numbers(values: List<f32>) -> f32 {
    // SAFETY: guaranteed by the caller
    core_components_a::sum(unsafe { values.get() })
}

#[no_mangle]
pub extern "C" fn es_components_cursor_in_range(cursor: i32, count: i32) -> bool {
    core_components_a::cursor_in_range(cursor, count)
}

#[no_mangle]
pub extern "C" fn es_components_can_say_selected(read_only: bool, cursor: i32, count: i32) -> bool {
    core_components_a::can_say_selected(read_only, cursor, count)
}

#[no_mangle]
pub extern "C" fn es_components_add_row_action(
    cursor: i32,
    count: usize,
    first_selectable: bool,
    is_focused: bool,
    set_cursor_here: bool,
) -> AddRowAction {
    core_components_a::add_row_action(cursor, count, first_selectable, is_focused, set_cursor_here)
}

#[no_mangle]
pub extern "C" fn es_components_remove_last_group(count: usize, last_is_group: bool) -> bool {
    core_components_a::remove_last_group(count, last_is_group)
}

#[no_mangle]
pub extern "C" fn es_components_group_visible(force_visible: bool, theme_visible: bool) -> bool {
    core_components_a::group_visible(force_visible, theme_visible)
}

#[no_mangle]
pub extern "C" fn es_components_rtl_alignment(is_rtl: bool, alignment: i32) -> i32 {
    core_components_a::rtl_alignment(is_rtl, alignment)
}

#[no_mangle]
pub extern "C" fn es_components_tab_uses_normal_color(
    row: i32,
    cursor: i32,
    invert_when_selected: bool,
) -> bool {
    core_components_a::tab_uses_normal_color(row, cursor, invert_when_selected)
}

#[no_mangle]
pub extern "C" fn es_components_grid_separators(node: &mut Node, debug: bool, separator: u32) {
    let (color, is_all) = core_components_a::grid_separators(debug, separator);
    let (table, state) = node.widget::<Table>();
    table.update_lines(state.place.size, color, is_all);
}

#[no_mangle]
pub extern "C" fn es_components_menu_picture(has_image: bool, replace_title: bool) -> PictureMode {
    core_components_a::picture_mode(has_image, replace_title)
}

#[no_mangle]
pub extern "C" fn es_components_menu_description_always(
    has_description: bool,
    multi_line: bool,
) -> bool {
    core_components_a::description_always_updates(has_description, multi_line)
}

#[no_mangle]
pub extern "C" fn es_components_menu_unhandled(
    is_down: bool,
    is_up: bool,
    has_buttons: bool,
) -> MenuMove {
    core_components_a::menu_unhandled(is_down, is_up, has_buttons)
}

#[no_mangle]
pub extern "C" fn es_components_menu_tabs_take(
    has_tabs: bool,
    tab_count: i32,
    selected_is_buttons: bool,
    left_or_right: bool,
) -> bool {
    core_components_a::menu_tabs_take(has_tabs, tab_count, selected_is_buttons, left_or_right)
}

#[no_mangle]
pub extern "C" fn es_components_menu_tabs_consume(is_hat: bool, value: i32) -> bool {
    core_components_a::menu_tabs_consume_result(is_hat, value)
}

/// # Safety
/// The text is valid, and the component is a scrollbar.
#[allow(clippy::too_many_arguments)]
#[no_mangle]
pub unsafe extern "C" fn es_components_scrollbar_from_theme(
    node: &mut Node,
    has_color: bool,
    color: u32,
    has_size: bool,
    size: f32,
    has_corner: bool,
    corner: f32,
    alignment: Text,
) {
    // SAFETY: guaranteed by the caller
    let alignment = unsafe { alignment.get() };
    let style = core_components_a::theme_scrollbar(
        has_color, color, has_size, size, has_corner, corner, alignment,
    );
    let (bar, _) = node.widget::<Scrollbar>();
    apply_theme_bar(bar, style);
}

fn apply_theme_bar(bar: &mut Scrollbar, style: ThemeBar) {
    if let Some(color) = style.color {
        bar.is_enabled = true;
        bar.color = color;
    }
    if let Some(thickness) = style.thickness {
        bar.thickness = thickness;
    }
    if let Some(corner) = style.corner {
        bar.corner = corner;
    }
    bar.side = style.side;
}

/// # Safety
/// The text is valid, and the component is a scrollbar.
#[no_mangle]
pub unsafe extern "C" fn es_components_scrollbar_from_menu(
    node: &mut Node,
    has_theme: bool,
    scrollbar_color: u32,
    text_color: u32,
    size: f32,
    corner: f32,
    alignment: Text,
) {
    // SAFETY: guaranteed by the caller
    let alignment = unsafe { alignment.get() };
    let style = core_components_a::menu_scrollbar(
        has_theme,
        scrollbar_color,
        text_color,
        size,
        corner,
        alignment,
    );
    let (bar, state) = node.widget::<Scrollbar>();
    match style {
        None => bar.is_enabled = false,
        Some(style) => {
            bar.is_enabled = true;
            bar.color = style.color;
            bar.thickness = style.thickness;
            bar.corner = style.corner;
            bar.side = style.side;
            state.place.is_visible = true;
        }
    }
}

#[no_mangle]
pub extern "C" fn es_components_multiline_color(color: u32) -> u32 {
    core_components_a::multi_line_description(color)
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_components_slider_speech(
    value: f32,
    suffix: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let suffix = unsafe { suffix.get() };
    let speech = core_components_a::slider_speech(value, suffix);
    // SAFETY: guaranteed by the caller
    let mut append = unsafe { sink(out, append) };
    append(&speech);
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_components_stack_orientation(orientation: Text) -> bool {
    // SAFETY: guaranteed by the caller
    core_components_a::stack_orientation(unsafe { orientation.get() })
}

#[no_mangle]
pub extern "C" fn es_components_stack_separator(
    value: f32,
    horizontal: bool,
    parent: Option<&Pair>,
    screen: &Pair,
) -> f32 {
    core_components_a::stack_separator(value, horizontal, parent.copied(), *screen)
}

#[no_mangle]
pub extern "C" fn es_components_stack_kind(
    horizontal: bool,
    is_picture: bool,
    is_text_component: bool,
) -> StackKind {
    core_components_a::stack_kind(horizontal, is_picture, is_text_component)
}

#[no_mangle]
pub extern "C" fn es_components_stack_is_text(horizontal: bool, is_text_component: bool) -> bool {
    core_components_a::stack_is_text(horizontal, is_text_component)
}

#[no_mangle]
pub extern "C" fn es_components_stack_child_size(
    horizontal: bool,
    stack_size: &Pair,
    room_width: f32,
    child_size: &Pair,
    out: &mut Pair,
) {
    *out = core_components_a::stack_child_size(horizontal, *stack_size, room_width, *child_size);
}

#[no_mangle]
pub extern "C" fn es_components_stack_picture_max(
    horizontal: bool,
    child_size: &Pair,
    stack_size: &Pair,
    out: &mut Pair,
) {
    *out = core_components_a::stack_picture_max(horizontal, *child_size, *stack_size);
}

#[no_mangle]
pub extern "C" fn es_components_stack_text_size(
    room_width: f32,
    natural_width: f32,
    height: f32,
    out: &mut Pair,
) {
    *out = core_components_a::stack_text_size(room_width, natural_width, height);
}

#[no_mangle]
pub extern "C" fn es_components_stack_needs_layout(
    before: &Pair,
    after: &Pair,
    last: &Pair,
) -> bool {
    core_components_a::stack_needs_layout(*before, *after, *last)
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_components_instant_transition(
    power_saver: Text,
    transition_style: Text,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (power_saver, transition_style) = unsafe { (power_saver.get(), transition_style.get()) };
    core_components_a::instant_transition(power_saver, transition_style)
}

#[no_mangle]
pub extern "C" fn es_components_appear_start(
    from: &Pair,
    to: &Pair,
    flags: u32,
    is_instant: bool,
) -> AppearStart {
    core_components_a::appear_start(*from, *to, flags, is_instant)
}

#[allow(clippy::too_many_arguments)]
#[no_mangle]
pub extern "C" fn es_components_appear_frame(
    from: &Pair,
    to: &Pair,
    uses_opacity: bool,
    uses_scale: bool,
    base_scale: f32,
    base_opacity: u8,
    percent: f32,
    size: &Pair,
    current_scale: f32,
    is_over: bool,
) -> AppearFrame {
    core_components_a::appear_frame(
        *from,
        *to,
        uses_opacity,
        uses_scale,
        base_scale,
        base_opacity,
        percent,
        *size,
        current_scale,
        is_over,
    )
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_components_storyboard_has(
    player: Option<&EsStoryPlayer>,
    name: Text,
    compare_empty_name: bool,
) -> bool {
    // SAFETY: guaranteed by the caller
    let name = unsafe { name.get() };
    let is_for = player.is_some_and(|player| player.event() == name);
    core_components_a::storyboard_has(
        player.is_some(),
        name.is_empty(),
        compare_empty_name,
        is_for,
    )
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_components_storyboard_select(
    player: Option<&EsStoryPlayer>,
    name: Text,
    exists: bool,
) -> StoryboardSelect {
    // SAFETY: guaranteed by the caller
    let name = unsafe { name.get() };
    let is_for = player.is_some_and(|player| player.event() == name);
    core_components_a::storyboard_select(player.is_some(), is_for, exists)
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_components_storyboard_running(
    player: Option<&EsStoryPlayer>,
    name: Text,
) -> bool {
    // SAFETY: guaranteed by the caller
    let name = unsafe { name.get() };
    let is_for = player.is_some_and(|player| player.event() == name);
    let is_playing = player.is_some_and(|player| player.is_playing());
    core_components_a::storyboard_running(player.is_some(), name.is_empty(), is_for, is_playing)
}
