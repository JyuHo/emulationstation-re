//! The remaining rules of the pages of the interface: their rows, their texts, their places and what their buttons do.
//! C++ keeps the components, translates the texts and draws.

use crate::settings_page::Label;
use crate::text::{sink, Append, ByValue, Text, Texts};
use es_utils::achievements_page as achievement_pages;
use es_utils::challenge_page::{self, PeriodText, State as ChallengeState};
use es_utils::collections;
use es_utils::control_center::{self as center_rules, GpuMemoryCache, GpuStep, KeyMap};
use es_utils::game_actions;
use es_utils::inputs;
use es_utils::key_editor::{self, EntryLayout, HelpAction, MouseRow, Rows as KeyRows};
use es_utils::memory;
use es_utils::menu_choices;
use es_utils::online_pages::{self as online, Area, ChallengeButton, HomePanel};
use es_utils::online_versus as versus_rules;
use es_utils::option_menus::{self, OptionsInput};
use es_utils::services;
use es_utils::side_panel_state::Key;
use es_utils::system_information;
use es_utils::theme_page::{self, Shown, View as ThemeView};
use std::ffi::c_void;
use std::path::Path;
use std::sync::{Mutex, OnceLock};
use std::time::Instant;

/// Gives the tabs of the page of the keyboard mappings.
///
/// # Safety
/// `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_key_tabs(
    is_editable: bool,
    player_2: bool,
    player_3: bool,
    player_4: bool,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, label: Label, id: Text, is_first: bool),
) {
    for (place, tab) in key_editor::tabs(is_editable, [player_2, player_3, player_4])
        .into_iter()
        .enumerate()
    {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, tab.label.into(), tab.id.as_bytes().into(), place == 0) }
    }
}

#[no_mangle]
pub extern "C" fn es_key_entry_layout(
    text_height: f32,
    has_combinations: bool,
    window_width: f32,
) -> EntryLayout {
    key_editor::entry_layout(text_height, has_combinations, window_width)
}

#[no_mangle]
pub extern "C" fn es_key_page(
    screen_width: f32,
    screen_height: f32,
    full_screen: bool,
) -> key_editor::Page {
    key_editor::page(screen_width, screen_height, full_screen)
}

#[no_mangle]
pub extern "C" fn es_key_page_rows(
    screen_height: f32,
    size_height: f32,
    title_height: f32,
    subtitle_height: f32,
    has_tabs: bool,
    buttons_height: f32,
) -> KeyRows {
    key_editor::page_rows(
        screen_height,
        size_height,
        title_height,
        subtitle_height,
        has_tabs,
        buttons_height,
    )
}

#[no_mangle]
pub extern "C" fn es_key_mouse_row(is_editable: bool, stick: Text) -> MouseRow {
    // SAFETY: guaranteed by the caller
    key_editor::mouse_row(is_editable, unsafe { stick.get() })
}

/// # Safety
/// The text is valid and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_key_mouse_choices(
    stick: Text,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, label: Label, value: Text, is_chosen: bool),
) {
    // SAFETY: guaranteed by the caller
    let stick = unsafe { stick.get() };
    for (choice, chosen) in key_editor::mouse_choices(stick) {
        // SAFETY: guaranteed by the caller
        unsafe {
            add(
                out,
                choice.label.into(),
                choice.value.as_bytes().into(),
                chosen,
            )
        }
    }
}

#[no_mangle]
pub extern "C" fn es_key_mouse_text(stick: Text) -> Label {
    // SAFETY: guaranteed by the caller
    key_editor::mouse_text(unsafe { stick.get() }).into()
}

/// # Safety
/// `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_key_help_actions(
    has_selection: bool,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, action: HelpAction),
) {
    for action in key_editor::help_actions(has_selection) {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, action) }
    }
}

#[no_mangle]
pub extern "C" fn es_key_starts_combinations(
    buttons: usize,
    is_editable: bool,
    has_combinations: bool,
) -> bool {
    key_editor::starts_combinations(buttons, is_editable, has_combinations)
}

/// The collection that an options page edits.
///
/// # Safety
/// The texts are valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_custom_collection_name(
    editing_system: Text,
    bundle_name: Text,
    cursor_is_folder: bool,
    cursor_name: Text,
    cursor_system_name: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (editing, bundle, name, system, mut out) = unsafe {
        (
            editing_system.get(),
            bundle_name.get(),
            cursor_name.get(),
            cursor_system_name.get(),
            sink(out, append),
        )
    };
    out(&collections::custom_collection_name(
        editing,
        bundle,
        cursor_is_folder,
        name,
        system,
    ));
}

/// A custom collection of the page of a game. `EsGameCollectionInfo`.
#[repr(C)]
pub struct GameCollectionInfo {
    name: Text,
    is_dynamic: bool,
    is_enabled: bool,
    is_included: bool,
}

impl GameCollectionInfo {
    /// # Safety
    /// The text is valid during the call.
    unsafe fn read(&self) -> option_menus::CollectionInfo<'_> {
        // SAFETY: guaranteed by the caller
        let name = unsafe { self.name.get() };
        option_menus::CollectionInfo {
            name,
            is_dynamic: self.is_dynamic,
            is_enabled: self.is_enabled,
            is_included: self.is_included,
        }
    }
}

#[repr(C)]
pub struct GameCollectionEntry {
    kind: option_menus::CollectionEntryKind,
    label: Label,
    target: Label,
    collection: Text,
}

/// Gives the entries of the collection submenu of a game.
///
/// # Safety
/// The collection texts are valid and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_collection_entries(
    is_favorite: bool,
    collections: *const GameCollectionInfo,
    count: usize,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, entry: *const GameCollectionEntry),
) {
    let infos = if count == 0 {
        &[]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(collections, count) }
    };
    // SAFETY: guaranteed by the caller
    let infos: Vec<option_menus::CollectionInfo> =
        unsafe { infos.iter().map(|info| info.read()).collect() };
    for entry in option_menus::collection_entries(is_favorite, &infos) {
        let target: Label = Shown {
            text: entry.target.as_slice(),
            is_translated: entry.target_is_translated,
        }
        .into();
        let view = GameCollectionEntry {
            kind: entry.kind,
            label: entry.label.into(),
            target,
            collection: entry.collection.as_slice().into(),
        };
        // SAFETY: guaranteed by the caller; the fields are valid during the call
        unsafe { add(out, &view) }
    }
}

#[no_mangle]
pub extern "C" fn es_collection_dialog_wanted(
    is_static: bool,
    is_enabled: bool,
    is_included: bool,
) -> bool {
    option_menus::collection_dialog_wanted(is_static, is_enabled, is_included)
}

type Say = unsafe extern "C" fn(out: *mut c_void, piece: Label);

/// The description of the achievements entry of a game. True when the entry has no description.
///
/// # Safety
/// The texts are valid and `say` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_achievements_description(
    supported: bool,
    core: Text,
    emulator: Text,
    compatible_cores: Text,
    out: *mut c_void,
    say: Say,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (core, emulator, compatible) =
        unsafe { (core.get(), emulator.get(), compatible_cores.get()) };
    let mut emit = |piece: &[u8], is_translated: bool| {
        let label: Label = Shown {
            text: piece,
            is_translated,
        }
        .into();
        // SAFETY: guaranteed by the caller
        unsafe { say(out, label) }
    };
    option_menus::achievements_row(supported, core, emulator, compatible, &mut emit)
}

#[no_mangle]
pub extern "C" fn es_game_options_panel(
    screen_width: f32,
    screen_height: f32,
    full_screen: bool,
    text_s_width: f32,
    menu_width: f32,
    menu_height: f32,
) -> option_menus::GameOptionsPanel {
    option_menus::game_options_panel(
        screen_width,
        screen_height,
        full_screen,
        text_s_width,
        menu_width,
        menu_height,
    )
}

#[repr(C)]
pub struct GameListViewText {
    name: Text,
    display_name: Text,
}

#[repr(C)]
pub struct GameListStyle {
    label: Label,
    value: Text,
    is_chosen: bool,
}

/// Gives the styles of the view options of a system. Returns whether one is chosen; if not, C++ selects the first.
///
/// # Safety
/// The view texts are valid and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_list_styles(
    views: *const GameListViewText,
    count: usize,
    view_mode: Text,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, style: *const GameListStyle),
) -> bool {
    let views = if count == 0 {
        &[]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(views, count) }
    };
    // SAFETY: guaranteed by the caller
    let views: Vec<ThemeView> = unsafe {
        views
            .iter()
            .map(|view| ThemeView {
                name: view.name.get(),
                display_name: view.display_name.get(),
            })
            .collect()
    };
    // SAFETY: guaranteed by the caller
    let view_mode = unsafe { view_mode.get() };
    let (styles, found) = theme_page::list_styles(&views, view_mode);
    for style in styles {
        let view = GameListStyle {
            label: Label::from(style.label),
            value: style.value.into(),
            is_chosen: style.is_chosen,
        };
        // SAFETY: guaranteed by the caller
        unsafe { add(out, &view) }
    }
    found
}

#[no_mangle]
pub extern "C" fn es_gamelist_save_sort(from_placeholder: bool, is_bundle: bool) -> bool {
    option_menus::save_sort(from_placeholder, is_bundle)
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_gamelist_view_clears_subsets(
    current_mode: Text,
    selected_mode: Text,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (current, selected) = unsafe { (current_mode.get(), selected_mode.get()) };
    option_menus::clears_subsets(current, selected)
}

/// # Safety
/// The text is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_gamelist_subset_prefix(
    theme_folder: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (folder, mut out) = unsafe { (theme_folder.get(), sink(out, append)) };
    out(&option_menus::subset_prefix(folder));
}

#[no_mangle]
pub extern "C" fn es_gamelist_close_effects(
    view_mode_changed: bool,
    filters_changed: bool,
    is_collection: bool,
    is_bundle: bool,
) -> option_menus::CloseEffects {
    option_menus::close_effects(view_mode_changed, filters_changed, is_collection, is_bundle)
}

#[no_mangle]
pub extern "C" fn es_gamelist_filter_removes_index(is_filtered: bool) -> bool {
    option_menus::filter_removes_index(is_filtered)
}

#[no_mangle]
pub extern "C" fn es_gamelist_sort_id(current: u32, count: usize) -> u32 {
    option_menus::sort_id(current, count)
}

#[no_mangle]
pub extern "C" fn es_system_information_own_lines(width: f32, menu_width: f32) -> bool {
    system_information::own_lines(width, menu_width)
}

#[no_mangle]
pub extern "C" fn es_achievement_pages_center(
    screen_width: f32,
    screen_height: f32,
    full_screen: bool,
) -> achievement_pages::Placement {
    achievement_pages::center(screen_width, screen_height, full_screen)
}

/// Gives the panels of the home of ES-ONLINE.
///
/// # Safety
/// `colors` and `openness` point to `count` items and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_online_home_layout(
    screen: Area,
    colors: *const u32,
    openness: *const f32,
    count: usize,
    has_waiting: bool,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, index: usize, panel: *const HomePanel),
) {
    let (colors, openness) = if count == 0 {
        (&[][..], &[][..])
    } else {
        // SAFETY: guaranteed by the caller
        unsafe {
            (
                std::slice::from_raw_parts(colors, count),
                std::slice::from_raw_parts(openness, count),
            )
        }
    };
    for (index, panel) in online::home_panels(screen, colors, openness, has_waiting)
        .iter()
        .enumerate()
    {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, index, panel) }
    }
}

#[no_mangle]
pub extern "C" fn es_online_profile_avatar_area(index: usize) -> Area {
    online::profile_avatar_area(index)
}

#[no_mangle]
pub extern "C" fn es_online_profile_avatar_sprite(index: usize) -> Area {
    online::profile_avatar_sprite(index)
}

#[no_mangle]
pub extern "C" fn es_online_profile_avatar_label(index: usize) -> Area {
    online::profile_avatar_label(index)
}

#[no_mangle]
pub extern "C" fn es_online_profile_color_area(index: usize) -> Area {
    online::profile_color_area(index)
}

#[no_mangle]
pub extern "C" fn es_online_profile_color_areas(
    index: usize,
    is_chosen: bool,
) -> online::ColorAreas {
    online::profile_color_areas(index, is_chosen)
}

#[no_mangle]
pub extern "C" fn es_online_key_action_area(index: usize) -> Area {
    online::key_action_area(index)
}

#[no_mangle]
pub extern "C" fn es_online_ranking_line_area(index: usize) -> Area {
    online::ranking_line_area(index)
}

#[no_mangle]
pub extern "C" fn es_online_ranking_place_format(
    missing: i64,
) -> es_utils::online_versus::RankingFormat {
    online::ranking_place_format(missing)
}

#[no_mangle]
pub extern "C" fn es_online_challenge_button(has_game: bool, is_running: bool) -> ChallengeButton {
    online::challenge_button(has_game, is_running)
}

#[no_mangle]
pub extern "C" fn es_online_challenge_row_area(index: usize) -> Area {
    online::challenge_row_area(index)
}

#[no_mangle]
pub extern "C" fn es_online_challenge_result_x(index: usize) -> f32 {
    online::challenge_result_x(index)
}

#[no_mangle]
pub extern "C" fn es_online_versus_card_area(place: usize) -> Area {
    online::versus_card_area(place)
}

#[no_mangle]
pub extern "C" fn es_online_versus_action_area(details: Area, index: usize, count: usize) -> Area {
    online::versus_action_area(details, index, count)
}

/// # Safety
/// `shown` points to `count` places.
#[no_mangle]
pub unsafe extern "C" fn es_online_versus_filtered_position(
    shown: *const usize,
    count: usize,
    has_before: bool,
    before_all_index: usize,
) -> usize {
    let shown = if count == 0 {
        &[]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(shown, count) }
    };
    versus_rules::versus_filtered_position(shown, has_before.then_some(before_all_index))
}

#[no_mangle]
pub extern "C" fn es_online_versus_ranking_available(is_coop: bool, game_count: usize) -> bool {
    versus_rules::versus_ranking_available(is_coop, game_count)
}

#[no_mangle]
pub extern "C" fn es_online_services_allowed(is_kid: bool, is_kiosk: bool) -> bool {
    online::services_allowed(is_kid, is_kiosk)
}

/// # Safety
/// The text is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_online_main_menu_marker(
    online_enabled: bool,
    achievements_menu: bool,
    achievements_global: bool,
    username: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (username, mut out) = unsafe { (username.get(), sink(out, append)) };
    out(&online::main_menu_marker(
        online_enabled,
        achievements_menu,
        achievements_global,
        username,
    ));
}

#[no_mangle]
pub extern "C" fn es_online_services_mask(
    has_achievements_script: bool,
    has_netplay_script: bool,
    netplay_activated: bool,
) -> u8 {
    online::services_mask(
        has_achievements_script,
        has_netplay_script,
        netplay_activated,
    )
}

#[no_mangle]
pub extern "C" fn es_versus_host_needs_network_choice(is_flycast: bool) -> bool {
    versus_rules::host_needs_network_choice(is_flycast)
}

#[no_mangle]
pub extern "C" fn es_versus_host_waits(is_flycast: bool, on_internet: bool) -> bool {
    versus_rules::host_waits(is_flycast, on_internet)
}

#[no_mangle]
pub extern "C" fn es_versus_search_outcome(
    has_match: bool,
    has_error: bool,
    is_refused: bool,
) -> versus_rules::SearchOutcome {
    versus_rules::search_outcome(has_match, has_error, is_refused)
}

#[no_mangle]
pub extern "C" fn es_versus_search_cancels(is_back: bool, is_down: bool) -> bool {
    versus_rules::search_cancels(is_back, is_down)
}

#[no_mangle]
pub extern "C" fn es_versus_join_needs_no_match_error(has_match: bool, has_error: bool) -> bool {
    versus_rules::join_needs_no_match_error(has_match, has_error)
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_versus_join_asks_question(question: Text) -> bool {
    // SAFETY: guaranteed by the caller
    versus_rules::join_asks_question(unsafe { question.get() })
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_challenge_show_text(
    timed: bool,
    score: i64,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { sink(out, append) };
    out(&challenge_page::show_score(timed, score));
}

#[no_mangle]
pub extern "C" fn es_challenge_period_text(
    ByValue(state): ByValue<ChallengeState>,
    days: i64,
) -> PeriodText {
    challenge_page::period_text(state, days)
}

#[no_mangle]
pub extern "C" fn es_challenge_session_text(
    readable: bool,
    saved: bool,
    valid: usize,
    runs: usize,
    timed: bool,
    best: i64,
) -> challenge_page::SessionResult {
    challenge_page::session_text(readable, saved, valid, runs, timed, best)
}

/// The part of the name before its first `, `. The result points into the given text.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_challenge_title(name: Text) -> Text {
    // SAFETY: guaranteed by the caller
    challenge_page::title(unsafe { name.get() }).into()
}

/// # Safety
/// The texts are valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_challenge_subtitle(
    news: Text,
    rules: Text,
    describe: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (news, rules, describe, mut out) =
        unsafe { (news.get(), rules.get(), describe.get(), sink(out, append)) };
    out(&challenge_page::subtitle([news, rules, describe]));
}

#[no_mangle]
pub extern "C" fn es_challenge_play_description(timed: bool) -> Label {
    challenge_page::play_description(timed).into()
}

/// # Safety
/// The texts are valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_challenge_missing_game(
    system_name: Text,
    first_game: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (system, game, mut out) =
        unsafe { (system_name.get(), first_game.get(), sink(out, append)) };
    out(&challenge_page::missing_game_description(system, game));
}

/// # Safety
/// `score_at` accepts `ranking` and returns the score at `index < count`; `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_challenge_launch_scores(
    count: usize,
    ranking: *mut c_void,
    score_at: unsafe extern "C" fn(ranking: *mut c_void, index: usize) -> i64,
    has_best: bool,
    best: i64,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, score: i64),
) {
    let scores: Vec<i64> = (0..count)
        // SAFETY: guaranteed by the caller
        .map(|index| unsafe { score_at(ranking, index) })
        .collect();
    for score in challenge_page::launch_scores(&scores, has_best.then_some(best)) {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, score) }
    }
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_challenge_run_suffixes(
    finished: bool,
    refused: Text,
    sent: bool,
) -> u8 {
    // SAFETY: guaranteed by the caller
    challenge_page::run_suffixes(finished, unsafe { refused.get() }, sent)
}

#[no_mangle]
pub extern "C" fn es_challenge_rank(
    previous_rank: i64,
    index: usize,
    score: i64,
    has_previous: bool,
    previous_score: i64,
    is_official: bool,
) -> i64 {
    challenge_page::rank(
        previous_rank,
        index,
        score,
        has_previous.then_some(previous_score),
        is_official,
    )
}

#[no_mangle]
pub extern "C" fn es_challenge_shown_runs(count: usize) -> usize {
    challenge_page::shown_runs(count)
}

#[no_mangle]
pub extern "C" fn es_challenge_shown_scores(count: usize) -> usize {
    challenge_page::shown_scores(count)
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_controller_player_missing(place: i32, chosen_name: Text) -> bool {
    // SAFETY: guaranteed by the caller
    inputs::player_missing(place, unsafe { chosen_name.get() })
}

#[no_mangle]
pub extern "C" fn es_controller_player_default_selected(place: i32, is_missing: bool) -> bool {
    inputs::player_default_selected(place, is_missing)
}

#[no_mangle]
pub extern "C" fn es_controller_player_pad_selected(place: i32, pad_index: usize) -> bool {
    inputs::player_pad_selected(place, pad_index)
}

#[repr(u8)]
pub enum ControllerPadSaveKind {
    Unchanged,
    Default,
    Pad,
}

#[repr(C)]
pub struct ControllerPadSave {
    kind: ControllerPadSaveKind,
    pad: usize,
}

#[no_mangle]
pub extern "C" fn es_controller_pad_save(
    changed: bool,
    selected: i32,
    pad_count: usize,
) -> ControllerPadSave {
    match inputs::pad_save(changed, selected, pad_count) {
        inputs::PadSave::Unchanged => ControllerPadSave {
            kind: ControllerPadSaveKind::Unchanged,
            pad: 0,
        },
        inputs::PadSave::Default => ControllerPadSave {
            kind: ControllerPadSaveKind::Default,
            pad: 0,
        },
        inputs::PadSave::Pad(pad) => ControllerPadSave {
            kind: ControllerPadSaveKind::Pad,
            pad,
        },
    }
}

/// # Safety
/// The text is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_controller_pad_label(
    device_index: i32,
    name: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (name, mut out) = unsafe { (name.get(), sink(out, append)) };
    out(&inputs::pad_label(device_index, name));
}

/// # Safety
/// The text is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_controller_pad_setting_key(
    player: i32,
    field: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (field, mut out) = unsafe { (field.get(), sink(out, append)) };
    out(&inputs::pad_setting_key(player, field));
}

#[no_mangle]
pub extern "C" fn es_controller_default_pad_name() -> Text {
    Text::from(inputs::DEFAULT_PAD_NAME)
}

#[no_mangle]
pub extern "C" fn es_controllers_settings_label() -> Label {
    use es_utils::settings_page::controllers;
    controllers::settings_label().into()
}

#[no_mangle]
pub extern "C" fn es_controllers_has_gyro(pad_count: usize) -> bool {
    use es_utils::settings_page::controllers;
    controllers::has_gyro(pad_count)
}

struct GpuRuntime {
    start: Instant,
    cache: GpuMemoryCache,
    nvidia: memory::Usage,
}

static GPU_RUNTIME: OnceLock<Mutex<GpuRuntime>> = OnceLock::new();

fn elapsed_nanos(start: Instant) -> u64 {
    u64::try_from(start.elapsed().as_nanos()).unwrap_or(u64::MAX)
}

/// The memory of the graphics card: sysfs is tried first, then nvidia-smi is kept for five seconds.
#[no_mangle]
pub extern "C" fn es_control_center_gpu_vram() -> memory::Usage {
    let runtime = GPU_RUNTIME.get_or_init(|| {
        Mutex::new(GpuRuntime {
            start: Instant::now(),
            cache: GpuMemoryCache::default(),
            nvidia: memory::Usage::default(),
        })
    });
    let mut state = match runtime.lock() {
        Ok(state) => state,
        Err(poisoned) => poisoned.into_inner(),
    };
    let start = state.start;
    let step = center_rules::gpu_step(&mut state.cache, elapsed_nanos(start));
    if step == GpuStep::ReadCards {
        let cards = memory::read_cards(Path::new("/sys/class/drm"));
        if cards.total > 0.0 {
            return cards;
        }
        center_rules::gpu_cards_empty(&mut state.cache);
        state.nvidia = memory::read_nvidia();
        center_rules::gpu_nvidia_read(&mut state.cache, elapsed_nanos(start));
        return state.nvidia;
    }
    if step == GpuStep::ReadNvidia {
        state.nvidia = memory::read_nvidia();
        center_rules::gpu_nvidia_read(&mut state.cache, elapsed_nanos(start));
    }
    state.nvidia
}

#[no_mangle]
pub extern "C" fn es_control_center_memory_percent(total: f64, percent: i32) -> i32 {
    center_rules::memory_percent(total, percent)
}

#[repr(C)]
pub struct ControlCenterMainRow {
    label: Label,
    share: f32,
    is_dim: bool,
}

/// Gives the main rows of the panel.
///
/// # Safety
/// `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_control_center_main_rows(
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, row: *const ControlCenterMainRow),
) {
    for row in center_rules::main_rows() {
        let view = ControlCenterMainRow {
            label: row.label.into(),
            share: f32::from(row.share_percent) / 100.0,
            is_dim: row.is_dim,
        };
        // SAFETY: guaranteed by the caller
        unsafe { add(out, &view) }
    }
}

#[no_mangle]
pub extern "C" fn es_control_center_panel_key(keys: &KeyMap) -> Key {
    center_rules::panel_key(*keys)
}

#[no_mangle]
pub extern "C" fn es_service_list_kept_cursor(cursor: i32, count: usize) -> i32 {
    services::kept_cursor(cursor, count)
}

/// Gives the systems whose games the page of the hashes shows.
///
/// # Safety
/// The texts are valid and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_hash_open_systems(
    is_game_list: bool,
    has_system: bool,
    system_name: Text,
    is_group: bool,
    children: Texts,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, name: Text),
) {
    // SAFETY: guaranteed by the caller
    let name = if has_system {
        // SAFETY: guaranteed by the caller
        Some(unsafe { system_name.get() })
    } else {
        None
    };
    // SAFETY: guaranteed by the caller
    let children = unsafe { children.get() };
    for system in menu_choices::hash_open_systems(is_game_list, name, is_group, &children) {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, system.as_slice().into()) }
    }
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_game_actions_map_is_image(path: Text) -> bool {
    // SAFETY: guaranteed by the caller
    game_actions::map_is_image(unsafe { path.get() })
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_game_actions_netplay_connected(ip: Text) -> bool {
    // SAFETY: guaranteed by the caller
    game_actions::netplay_connected(unsafe { ip.get() })
}

#[no_mangle]
pub extern "C" fn es_game_options_input(
    back_or_select: bool,
    is_down: bool,
    x: bool,
    has_advanced: bool,
) -> OptionsInput {
    option_menus::game_options_input(back_or_select, is_down, x, has_advanced)
}

#[no_mangle]
pub extern "C" fn es_list_options_input(back_or_select: bool, is_down: bool) -> bool {
    option_menus::list_options_input(back_or_select, is_down)
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_collection_can_delete(name: Text, bundle_name: Text) -> bool {
    // SAFETY: guaranteed by the caller
    let (name, bundle) = unsafe { (name.get(), bundle_name.get()) };
    collections::can_delete_collection(name, bundle)
}

#[no_mangle]
pub extern "C" fn es_online_opponent_bar_width(left: i32, patience: i32) -> f32 {
    versus_rules::opponent_bar_width(left, patience)
}

/// Gives the prompts of the help bar of the page of the keyboard mappings.
///
/// # Safety
/// `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_key_help_prompts(
    has_selection: bool,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, button: Text, label: Label),
) {
    for prompt in key_editor::help_prompts(has_selection) {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, prompt.button.as_bytes().into(), prompt.label.into()) }
    }
}
