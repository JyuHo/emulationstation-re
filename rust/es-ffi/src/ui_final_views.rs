//! The last rules of the views: the theme elements of the systems, the navigation of the lists and the details of a
//! game.

use crate::text::{append_to_vec, sink, Append, ByValue, Text, Texts};
use es_utils::details_motion::Story;
use es_utils::ui_final_views::{
    self, BackAction, BackFolder, BiosSystem, ChangedList, ExtraPlaylist, FilterOperation,
    LeaveTarget, ParentFolderChoice, RandomImage, SystemHelpPlan, SystemLayout,
    SystemLayoutMetrics, SystemTransition,
};
use std::ffi::c_void;

fn written(write: impl FnOnce(*mut c_void)) -> Vec<u8> {
    let mut out: Vec<u8> = Vec::new();
    write(std::ptr::from_mut(&mut out).cast());
    out
}

/// `EsFinalSystemLayout`.
#[no_mangle]
pub extern "C" fn es_final_system_layout(
    has_text_list: bool,
    has_image_grid: bool,
) -> SystemLayout {
    ui_final_views::system_layout(has_text_list, has_image_grid)
}

/// Gives the transition of the view of the systems.
///
/// # Safety
/// The texts are valid, `transition` points to a writable `SystemTransition`, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_final_system_transition(
    default_kind: Text,
    default_speed: f32,
    default_horizontal: bool,
    has_view: bool,
    view_kind: Text,
    view_speed: f32,
    view_direction: Text,
    transition: *mut SystemTransition,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (default_kind, view_kind, view_direction) =
        unsafe { (default_kind.get(), view_kind.get(), view_direction.get()) };
    let (kind, result) = ui_final_views::system_transition(
        default_kind,
        default_speed,
        default_horizontal,
        has_view,
        view_kind,
        view_speed,
        view_direction,
    );
    // SAFETY: guaranteed by the caller
    unsafe {
        *transition = result;
        sink(out, append)(kind);
    }
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_final_is_static_background(name: Text) -> bool {
    // SAFETY: guaranteed by the caller
    ui_final_views::is_static_background(unsafe { name.get() })
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_final_video_playlist(path: Text) -> ExtraPlaylist {
    // SAFETY: guaranteed by the caller
    ui_final_views::video_playlist(unsafe { path.get() })
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_final_random_image(path: Text) -> RandomImage {
    // SAFETY: guaranteed by the caller
    ui_final_views::random_image(unsafe { path.get() })
}

#[no_mangle]
pub extern "C" fn es_final_system_help_plan(
    netplay: bool,
    has_all_system: bool,
    manufacturer_supported: bool,
    has_groups: bool,
    full_mode: bool,
) -> SystemHelpPlan {
    ui_final_views::system_help_plan(
        netplay,
        has_all_system,
        manufacturer_supported,
        has_groups,
        full_mode,
    )
}

#[no_mangle]
pub extern "C" fn es_final_system_layout_metrics(
    screen: &[f32; 2],
    info_letter_height: f32,
) -> SystemLayoutMetrics {
    ui_final_views::system_layout_metrics(*screen, info_letter_height)
}

#[no_mangle]
pub extern "C" fn es_final_navigation_bar_width(screen_width: f32, letter_s_width: f32) -> f32 {
    ui_final_views::navigation_bar_width(screen_width, letter_s_width)
}

#[no_mangle]
pub extern "C" fn es_final_active_entry(cursor: i32, count: i32) -> i32 {
    ui_final_views::active_entry(cursor, count)
}

#[no_mangle]
pub extern "C" fn es_final_activate_extras(
    activate: bool,
    showing: bool,
    screensaver: bool,
    disabled: bool,
) -> bool {
    ui_final_views::activate_extras(activate, showing, screensaver, disabled)
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_final_is_background_extra(tag: Text) -> bool {
    // SAFETY: guaranteed by the caller
    ui_final_views::is_background_extra(unsafe { tag.get() })
}

#[no_mangle]
pub extern "C" fn es_final_is_wall_extra(
    tiled: bool,
    x: f32,
    y: f32,
    z: f32,
    width: f32,
    height: f32,
    screen_width: f32,
    screen_height: f32,
) -> bool {
    ui_final_views::is_wall_extra(
        tiled,
        [x, y, z],
        [width, height],
        [screen_width, screen_height],
    )
}

#[no_mangle]
pub extern "C" fn es_final_story_name(ByValue(story): ByValue<Story>) -> Text {
    ui_final_views::story_name(story).into()
}

#[no_mangle]
pub extern "C" fn es_final_running_story_count() -> usize {
    ui_final_views::RUNNING_STORIES.len()
}

#[no_mangle]
pub extern "C" fn es_final_running_story_name(index: usize) -> Text {
    ui_final_views::RUNNING_STORIES
        .get(index)
        .map_or((&b""[..]).into(), |name| (*name).into())
}

/// `EsFinalCollectionChild`.
#[repr(C)]
pub struct CollectionChild {
    name: Text,
    is_folder: bool,
}

/// The folder of a collection in the bundle of the custom collections, or -1.
///
/// # Safety
/// The texts and the list are valid.
#[no_mangle]
pub unsafe extern "C" fn es_final_collection_child(
    target: Text,
    children: *const CollectionChild,
    count: usize,
) -> i32 {
    // SAFETY: guaranteed by the caller
    let target = unsafe { target.get() };
    let children = if count == 0 {
        &[][..]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(children, count) }
    };
    let children = children.iter().map(|child| {
        // SAFETY: guaranteed by the caller
        let (name, is_folder) = unsafe { (child.name.get(), child.is_folder) };
        (name, is_folder)
    });
    match ui_final_views::collection_child(target, children) {
        Some(index) => i32::try_from(index).unwrap_or(-1),
        None => -1,
    }
}

#[no_mangle]
pub extern "C" fn es_final_placed_index(id: i32, turn: i32, count: i32) -> i32 {
    ui_final_views::placed_index(id, turn, count)
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_final_immediate_transition(force: bool, style: Text) -> bool {
    // SAFETY: guaranteed by the caller
    ui_final_views::immediate_transition(force, unsafe { style.get() })
}

#[no_mangle]
pub extern "C" fn es_final_fade_color(fade: f32) -> u8 {
    ui_final_views::fade_color(fade)
}

/// `EsFinalBiosHost`.
#[repr(C)]
pub struct BiosHost {
    context: *mut c_void,
    count: unsafe extern "C" fn(*mut c_void) -> usize,
    system_name: unsafe extern "C" fn(*mut c_void, usize, *mut c_void, Append),
    file_count: unsafe extern "C" fn(*mut c_void, usize) -> usize,
    file_status: unsafe extern "C" fn(*mut c_void, usize, usize, *mut c_void, Append),
}

/// Whether the system has a missing BIOS file.
///
/// # Safety
/// `host` is valid, the callbacks accept its context, and the target text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_final_missing_bios(host: *const BiosHost, target: Text) -> bool {
    // SAFETY: guaranteed by the caller
    let (host, target) = unsafe { (&*host, target.get()) };
    // SAFETY: guaranteed by the caller
    let count = unsafe { (host.count)(host.context) };
    let mut systems = Vec::with_capacity(count);
    for system in 0..count {
        let name = written(|out| {
            // SAFETY: guaranteed by the caller
            unsafe { (host.system_name)(host.context, system, out, append_to_vec) }
        });
        // SAFETY: guaranteed by the caller
        let files = unsafe { (host.file_count)(host.context, system) };
        let mut statuses = Vec::with_capacity(files);
        for file in 0..files {
            let status = written(|out| {
                // SAFETY: guaranteed by the caller
                unsafe { (host.file_status)(host.context, system, file, out, append_to_vec) }
            });
            statuses.push(status);
        }
        systems.push(BiosSystem { name, statuses });
    }
    ui_final_views::missing_bios(target, &systems)
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_final_launch_reports_success(source_system_name: Text) -> bool {
    // SAFETY: guaranteed by the caller
    ui_final_views::launch_reports_success(unsafe { source_system_name.get() })
}

#[no_mangle]
pub extern "C" fn es_final_changed_list(cursor_is_placeholder: bool) -> ChangedList {
    ui_final_views::changed_list(cursor_is_placeholder)
}

#[no_mangle]
pub extern "C" fn es_final_shows_parent_folder(show_parent_folder: bool, has_stack: bool) -> bool {
    ui_final_views::shows_parent_folder(show_parent_folder, has_stack)
}

#[no_mangle]
pub extern "C" fn es_final_can_enter_folder(has_folder: bool, child_count: usize) -> bool {
    ui_final_views::can_enter_folder(has_folder, child_count)
}

#[no_mangle]
pub extern "C" fn es_final_back_action(stack_size: usize, has_popup: bool) -> BackAction {
    ui_final_views::back_action(stack_size, has_popup)
}

#[no_mangle]
pub extern "C" fn es_final_back_folder(has_parent: bool, has_group_parent: bool) -> BackFolder {
    ui_final_views::back_folder(has_parent, has_group_parent)
}

#[no_mangle]
pub extern "C" fn es_final_repopulate_uses_top(stack_size: usize, top_is_folder: bool) -> bool {
    ui_final_views::repopulate_uses_top(stack_size, top_is_folder)
}

#[no_mangle]
pub extern "C" fn es_final_leave_target(is_group_child: bool, is_collection: bool) -> LeaveTarget {
    ui_final_views::leave_target(is_group_child, is_collection)
}

#[no_mangle]
pub extern "C" fn es_final_header_uses_stack(
    has_stack: bool,
    is_game_system: bool,
    is_group_system: bool,
) -> bool {
    ui_final_views::header_uses_stack(has_stack, is_game_system, is_group_system)
}

#[no_mangle]
pub extern "C" fn es_final_favorites_filter(is_filtered: bool) -> FilterOperation {
    ui_final_views::favorites_filter(is_filtered)
}

#[no_mangle]
pub extern "C" fn es_final_random_index(total: usize, random: i32) -> i32 {
    ui_final_views::random_index(total, random)
}

/// `EsFinalGameLetterEntry`.
#[repr(C)]
pub struct GameLetterEntry {
    name: Text,
    is_game: bool,
}

/// Gives the first letters of the games of a list.
///
/// # Safety
/// The entries and the texts are valid, and `add` copies the letters before returning.
#[no_mangle]
pub unsafe extern "C" fn es_final_letters_of_games(
    entries: *const GameLetterEntry,
    count: usize,
    out: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, Text),
) {
    let entries = if count == 0 {
        &[][..]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(entries, count) }
    };
    let entries: Vec<(&[u8], bool)> = entries
        .iter()
        .map(|entry| {
            // SAFETY: guaranteed by the caller
            let (name, is_game) = unsafe { (entry.name.get(), entry.is_game) };
            (name, is_game)
        })
        .collect();
    for letter in ui_final_views::letters_of_games(&entries) {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, letter.as_slice().into()) }
    }
}

/// Gives the destination of the parent folder `..`.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_final_parent_folder_choice(
    stack_size: usize,
    neighbor_name: Text,
    system_name: Text,
    out: *mut c_void,
    append: Append,
) -> ParentFolderChoice {
    // SAFETY: guaranteed by the caller
    let (neighbor_name, system_name) = unsafe { (neighbor_name.get(), system_name.get()) };
    let (choice, dest) =
        ui_final_views::parent_folder_choice(stack_size, neighbor_name, system_name);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(dest) }
    choice
}

/// Gives a translated template with its `%s` replaced by a name.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_final_named_template(
    template: Text,
    name: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (template, name) = unsafe { (template.get(), name.get()) };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&ui_final_views::named_template(template, name)) }
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_final_bracketed(text: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let text = unsafe { text.get() };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&ui_final_views::bracketed(text)) }
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_final_prefix_space(
    prefix: Text,
    label: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (prefix, label) = unsafe { (prefix.get(), label.get()) };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&ui_final_views::prefix_space(prefix, label)) }
}

/// The first path that exists, or -1.
///
/// # Safety
/// The texts are valid and `exists` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_final_first_existing(
    paths: Texts,
    context: *mut c_void,
    exists: unsafe extern "C" fn(*mut c_void, Text) -> bool,
) -> i32 {
    // SAFETY: guaranteed by the caller
    let paths = unsafe { paths.get() };
    let found = ui_final_views::first_existing(&paths, |path| {
        // SAFETY: guaranteed by the caller
        unsafe { exists(context, path.into()) }
    });
    match found {
        Some(index) => i32::try_from(index).unwrap_or(-1),
        None => -1,
    }
}

#[no_mangle]
pub extern "C" fn es_final_themed_image_should_load(
    force_load: bool,
    has_element: bool,
    properties: usize,
    has_visible: bool,
    visible: bool,
) -> bool {
    ui_final_views::themed_image_should_load(
        force_load,
        has_element,
        properties,
        has_visible,
        visible,
    )
}

#[no_mangle]
pub extern "C" fn es_final_basic_list_layout(size: &[f32; 2]) -> ui_final_views::LayoutRect {
    ui_final_views::basic_list_layout(*size)
}

#[no_mangle]
pub extern "C" fn es_final_split_list_layout(width: f32) -> ui_final_views::SplitLayout {
    ui_final_views::split_list_layout(width)
}

#[no_mangle]
pub extern "C" fn es_final_detail_image_layout(
    size: &[f32; 2],
    list_y: f32,
) -> ui_final_views::LayoutRect {
    ui_final_views::detail_image_layout(*size, list_y)
}

#[no_mangle]
pub extern "C" fn es_final_detail_video_layout(size: &[f32; 2]) -> ui_final_views::LayoutRect {
    ui_final_views::detail_video_layout(*size)
}

#[no_mangle]
pub extern "C" fn es_final_description_layout(size: &[f32; 2]) -> ui_final_views::LayoutRect {
    ui_final_views::description_layout(*size)
}

#[no_mangle]
pub extern "C" fn es_final_description_y_after_metadata(bottom: f32, screen_height: f32) -> f32 {
    ui_final_views::description_y_after_metadata(bottom, screen_height)
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_final_flag_image(
    flag: Text,
    is_game: bool,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let flag = unsafe { flag.get() };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&ui_final_views::flag_image(flag, is_game)) }
}

#[no_mangle]
pub extern "C" fn es_final_loads_themed_extras(
    has_file: bool,
    is_clearing: bool,
    is_deactivating: bool,
    media_only: bool,
) -> bool {
    ui_final_views::loads_themed_extras(has_file, is_clearing, is_deactivating, media_only)
}

#[no_mangle]
pub extern "C" fn es_final_fade_full_opacity(comes: bool, current_opacity: u8) -> u8 {
    ui_final_views::fade_full_opacity(comes, current_opacity)
}

#[no_mangle]
pub extern "C" fn es_final_quick_button_name(
    ByValue(button): ByValue<es_utils::game_list_view::Button>,
) -> Text {
    ui_final_views::quick_button_name(button).into()
}
