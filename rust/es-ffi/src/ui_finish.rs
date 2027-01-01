//! The last rules of the pages and views of the interface.

use crate::settings_page::Label;
use crate::text::{sink, Append, ByValue, Text, Texts};
use es_utils::game_details::{Answer, Fact};
use es_utils::screen_keyboard::{self, Place};
use es_utils::theme_page::Shown;
use es_utils::ui_finish::{self, LanGame, PreloadStep, PreloadSystem, ReloadGameSettings};
use std::ffi::c_void;

/// Writes the values of the grouped systems page. Returns whether the listed systems changed.
///
/// # Safety
/// The texts and callbacks are valid. `isUngrouped` accepts `context` and any text; `write` copies its name.
#[no_mangle]
pub unsafe extern "C" fn es_collection_grouped_saves(
    groups: Texts,
    listed: Texts,
    chosen: Texts,
    context: *mut c_void,
    is_ungrouped: unsafe extern "C" fn(*mut c_void, Text) -> bool,
    write: unsafe extern "C" fn(*mut c_void, Text, bool),
) -> bool {
    // SAFETY: guaranteed by the caller
    let (groups, listed, chosen) = unsafe { (groups.get(), listed.get(), chosen.get()) };
    let context = context as usize;
    let write = |name: &[u8], value: bool| {
        // SAFETY: guaranteed by the caller
        unsafe { write(context as *mut c_void, Text::from(name), value) };
    };
    ui_finish::grouped_saves(
        &groups,
        &listed,
        &chosen,
        |name| {
            // SAFETY: guaranteed by the caller
            unsafe { is_ungrouped(context as *mut c_void, Text::from(name)) }
        },
        write,
    )
}

/// Whether a system is checked in the list of grouped systems.
#[no_mangle]
pub extern "C" fn es_grouped_system_checked(group_ungrouped: bool, system_ungrouped: bool) -> bool {
    ui_finish::grouped_system_checked(group_ungrouped, system_ungrouped)
}

/// The choices of an audio device or profile.
///
/// # Safety
/// The texts are valid, and `add` copies the texts before returning.
#[no_mangle]
pub unsafe extern "C" fn es_sound_choices(
    selected: Text,
    available: Texts,
    context: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, Text, Text, bool),
) {
    // SAFETY: guaranteed by the caller
    let (selected, available) = unsafe { (selected.get(), available.get()) };
    ui_finish::sound_choices(selected, &available, |name, id, is_chosen| {
        // SAFETY: the texts live until the end of this call
        unsafe {
            add(
                context,
                name.as_slice().into(),
                id.as_slice().into(),
                is_chosen,
            )
        };
    });
}

/// The setting of the favorites playlist and whether it must be turned off.
#[repr(C)]
pub struct FavoritesMusic {
    should_use: bool,
    reset_setting: bool,
}

#[no_mangle]
pub extern "C" fn es_favorites_music(setting_on: bool, has_favorites: bool) -> FavoritesMusic {
    let music = ui_finish::favorites_music(setting_on, has_favorites);
    FavoritesMusic {
        should_use: music.should_use,
        reset_setting: music.reset_setting,
    }
}

#[no_mangle]
pub extern "C" fn es_favorites_music_saved(switch_on: bool, has_favorites: bool) -> bool {
    ui_finish::favorites_music_saved(switch_on, has_favorites)
}

/// The facts of the quit menu.
#[no_mangle]
pub extern "C" fn es_quit_facts(
    is_quick: bool,
    song_playing: bool,
    song_has_name: bool,
    pdf_script: bool,
    manual_exists: bool,
    can_exit: bool,
    can_suspend: bool,
) -> u32 {
    ui_finish::quit_facts(
        is_quick,
        song_playing,
        song_has_name,
        pdf_script,
        manual_exists,
        can_exit,
        can_suspend,
    )
}

/// Whether Kodi can be opened.
#[no_mangle]
pub extern "C" fn es_main_kodi(enabled: bool, script_supported: bool) -> bool {
    enabled && script_supported
}

/// Whether the RetroAchievements entry of the main menu is shown.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_main_achievements(
    script_supported: bool,
    enabled: bool,
    menu_item: bool,
    username: Text,
) -> bool {
    // SAFETY: guaranteed by the caller
    let username = unsafe { username.get() };
    ui_finish::main_achievements(script_supported, enabled, menu_item, username)
}

/// Whether a system has several emulators or an emulator has several cores.
#[no_mangle]
pub extern "C" fn es_main_emulator_choice(
    is_collection: bool,
    emulator_count: usize,
    first_core_count: usize,
) -> bool {
    ui_finish::main_emulator_choice(is_collection, emulator_count, first_core_count)
}

/// The facts of the main menu.
#[allow(clippy::too_many_arguments)]
#[no_mangle]
pub extern "C" fn es_main_facts(
    kodi: bool,
    achievements: bool,
    online: bool,
    full: bool,
    game_settings: bool,
    emulators: bool,
    themes: bool,
    can_unlock: bool,
) -> u32 {
    ui_finish::main_facts(
        kodi,
        achievements,
        online,
        full,
        game_settings,
        emulators,
        themes,
        can_unlock,
    )
}

/// The label of a subset option and whether it must be translated.
///
/// # Safety
/// The texts are valid, and `append` copies what it receives.
#[no_mangle]
pub unsafe extern "C" fn es_theme_subset_label(
    subset: Text,
    display_name: Text,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (subset, display_name) = unsafe { (subset.get(), display_name.get()) };
    let (label, is_translated) = ui_finish::subset_label(subset, display_name);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&label) };
    is_translated
}

/// The place of the chosen value of a subset, or -1.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_theme_subset_choice_index(
    is_system: bool,
    per_system_setting: Text,
    common_setting: Text,
    names: Texts,
) -> i32 {
    let (per_system_setting, common_setting, names) =
        // SAFETY: guaranteed by the caller
        unsafe { (per_system_setting.get(), common_setting.get(), names.get()) };
    ui_finish::subset_choice_index(is_system, per_system_setting, common_setting, &names)
}

/// The usual value of a subset on a system page, when it is this item.
///
/// # Safety
/// The texts are valid, and `append` copies what it receives.
#[no_mangle]
pub unsafe extern "C" fn es_theme_subset_default_name(
    is_system: bool,
    common_setting: Text,
    theme_default: Text,
    item_name: Text,
    item_display_name: Text,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (common_setting, theme_default, item_name, item_display_name) = unsafe {
        (
            common_setting.get(),
            theme_default.get(),
            item_name.get(),
            item_display_name.get(),
        )
    };
    let Some(name) = ui_finish::subset_default_name(
        is_system,
        common_setting,
        theme_default,
        item_name,
        item_display_name,
    ) else {
        return false;
    };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&name) };
    true
}

/// The names of the views to which a subset applies.
///
/// # Safety
/// The texts are valid, and `append` copies what it receives.
#[no_mangle]
pub unsafe extern "C" fn es_theme_subset_prefix(
    display_names: Texts,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let display_names = unsafe { display_names.get() };
    let prefix = ui_finish::subset_prefix(&display_names);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&prefix) };
}

/// Which group a subset opens.
///
/// # Safety
/// The two booleans are valid.
#[no_mangle]
pub unsafe extern "C" fn es_theme_subset_group(
    has_display_name: bool,
    has_applies_to: bool,
    has_theme_group: *mut bool,
    has_applies_group: *mut bool,
) -> ui_finish::SubsetGroup {
    // SAFETY: guaranteed by the caller
    let (has_theme, has_applies) = unsafe { (&mut *has_theme_group, &mut *has_applies_group) };
    ui_finish::subset_group(has_display_name, has_applies_to, has_theme, has_applies)
}

/// How a subset row is shown.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_theme_subset_row_kind(
    display_name: Text,
    prefix: Text,
    default_name: Text,
    item_count: usize,
) -> ui_finish::SubsetRowKind {
    let (display_name, prefix, default_name) =
        // SAFETY: guaranteed by the caller
        unsafe { (display_name.get(), prefix.get(), default_name.get()) };
    ui_finish::subset_row_kind(display_name, prefix, default_name, item_count)
}

/// The name of a file extension in the list of the extensions.
///
/// # Safety
/// The text is valid, and `append` copies what it receives.
#[no_mangle]
pub unsafe extern "C" fn es_extension_name(extension: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let extension = unsafe { extension.get() };
    let name = ui_finish::extension_name(extension);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&name) };
}

/// Whether an extension is hidden.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_extension_hidden(hidden_setting: Text, name: Text) -> bool {
    // SAFETY: guaranteed by the caller
    let (hidden_setting, name) = unsafe { (hidden_setting.get(), name.get()) };
    ui_finish::extension_hidden(hidden_setting, name)
}

/// The choices of an installed option list. Returns whether the first choice must be selected.
///
/// # Safety
/// The texts are valid, and `add` copies the texts before returning.
#[no_mangle]
pub unsafe extern "C" fn es_installed_choices(
    current: Text,
    names: Texts,
    context: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, Label, Text, bool),
) -> bool {
    // SAFETY: guaranteed by the caller
    let (current, names) = unsafe { (current.get(), names.get()) };
    ui_finish::installed_choices(current, &names, |label, is_translated, value, is_chosen| {
        let shown = Shown {
            text: &label,
            is_translated,
        };
        let label = Label::from(shown);
        // SAFETY: the texts live until the end of this call
        unsafe { add(context, label, value.into(), is_chosen) };
    })
}

#[repr(C)]
pub struct FeatureChoiceItem {
    label: Text,
    value: Text,
}

/// Adds the choices of a custom feature to its list. Returns whether the first choice must be selected.
///
/// # Safety
/// The texts are valid, and `add` copies the texts before returning.
#[no_mangle]
pub unsafe extern "C" fn es_feature_choices(
    ByValue(kind): ByValue<ui_finish::FeatureChoiceKind>,
    stored: Text,
    inherited: Text,
    items: *const FeatureChoiceItem,
    count: usize,
    initial: bool,
    context: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, Label, Text, bool),
) -> bool {
    // SAFETY: guaranteed by the caller
    let (stored, inherited) = unsafe { (stored.get(), inherited.get()) };
    let items = if count == 0 {
        &[][..]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(items, count) }
    };
    let mut pairs = Vec::with_capacity(items.len());
    for item in items {
        // SAFETY: guaranteed by the caller
        let (label, value) = unsafe { (item.label.get(), item.value.get()) };
        pairs.push((label, value));
    }
    ui_finish::feature_choices(
        kind,
        stored,
        inherited,
        &pairs,
        initial,
        |label, is_translated, value, is_chosen| {
            let shown = Shown {
                text: label,
                is_translated,
            };
            let label = Label::from(shown);
            // SAFETY: the texts live until the end of this call
            unsafe { add(context, label, value.into(), is_chosen) };
        },
    )
}

/// What a list of the settings page does with a value that is not one of its choices.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_settings_unknown_action(
    has_selection: bool,
    unknown: u8,
    value: Text,
) -> ui_finish::UnknownChoiceAction {
    // SAFETY: guaranteed by the caller
    let value = unsafe { value.get() };
    ui_finish::unknown_choice_action(has_selection, unknown, value)
}

/// The value that a text switch writes, when it moves.
///
/// # Safety
/// The texts are valid, and `out` is written with a part of them.
#[no_mangle]
pub unsafe extern "C" fn es_text_switch_write(
    was_on: bool,
    is_on: bool,
    on: Text,
    off: Text,
    out: &mut Text,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (on, off) = unsafe { (on.get(), off.get()) };
    let Some(value) = ui_finish::text_switch_write(was_on, is_on, on, off) else {
        return false;
    };
    *out = value.into();
    true
}

/// Gives the variables of a page that a mark of a row changes.
///
/// # Safety
/// `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_settings_row_variables(
    marks: u8,
    out: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, Text),
) {
    for name in ui_finish::row_variables(marks) {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, name.as_bytes().into()) };
    }
}

#[repr(C)]
pub struct GameBadgeData {
    _name: Text,
    fact: Fact,
    when: bool,
    component: *const c_void,
}

/// Shows the badges of a game: the facts are asked once each, and only the badges that the theme has are shown.
///
/// # Safety
/// `badges` has `count` entries, `ask` accepts `ask_context`, `show` accepts `show_context`, and `show` accepts an
/// index of `badges`.
#[no_mangle]
pub unsafe extern "C" fn es_game_badges_update(
    badges: *const GameBadgeData,
    count: usize,
    ask_context: *mut c_void,
    ask: unsafe extern "C" fn(*mut c_void, Fact) -> Answer,
    show_context: *const c_void,
    show: unsafe extern "C" fn(*const c_void, usize, bool),
) {
    if count == 0 {
        return;
    }
    // SAFETY: guaranteed by the caller
    let badges = unsafe { std::slice::from_raw_parts(badges, count) };
    let mut facts = Vec::with_capacity(count);
    let mut places = Vec::with_capacity(count);
    for (place, badge) in badges.iter().enumerate() {
        if badge.component.is_null() {
            continue;
        }
        facts.push((badge.fact, badge.when));
        places.push(place);
    }
    let visible = ui_finish::badges_visible(&facts, |fact| {
        // SAFETY: guaranteed by the caller
        unsafe { ask(ask_context, fact) }
    });
    for (place, is_visible) in places.into_iter().zip(visible) {
        // SAFETY: guaranteed by the caller
        unsafe { show(show_context, place, is_visible) };
    }
}

/// What the details show after the cursor of a list moved.
#[no_mangle]
pub extern "C" fn es_details_follow(
    list_size: usize,
    cursor_index: i32,
    last_cursor: i32,
    scrolling_velocity: i32,
    is_scrolling: bool,
) -> ui_finish::DetailsFollow {
    ui_finish::details_follow(
        list_size,
        cursor_index,
        last_cursor,
        scrolling_velocity,
        is_scrolling,
    )
}

/// A system as the preload of the interface sees it.
#[repr(C)]
pub struct PreloadSystemView {
    is_group_child: bool,
    visible: bool,
}

/// Gives what the preload does for each system.
///
/// # Safety
/// `systems` has `count` entries, and `add` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_view_preload_plan(
    systems: *const PreloadSystemView,
    count: usize,
    splash: bool,
    context: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, usize, bool, bool, f32),
) {
    let systems = if count == 0 {
        &[][..]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(systems, count) }
    };
    let flags: Vec<PreloadSystem> = systems
        .iter()
        .map(|system| PreloadSystem {
            is_group_child: system.is_group_child,
            visible: system.visible,
        })
        .collect();
    for (index, step) in ui_finish::preload_plan(&flags, splash)
        .into_iter()
        .enumerate()
    {
        match step {
            PreloadStep::Skip => {
                // SAFETY: guaranteed by the caller
                unsafe { add(context, index, false, false, 0.0) };
            }
            PreloadStep::Load { progress } => {
                let (has_progress, value) = progress.map_or((false, 0.0), |p| (true, p));
                // SAFETY: guaranteed by the caller
                unsafe { add(context, index, true, has_progress, value) };
            }
        }
    }
}

/// The progress shown while the themes are loaded. False when the count is done.
#[no_mangle]
pub extern "C" fn es_view_reload_theme_progress(
    processed: i32,
    count: i32,
    progress: &mut f32,
) -> bool {
    match ui_finish::reload_theme_progress(processed, count) {
        Some(value) => {
            *progress = value;
            true
        }
        None => false,
    }
}

/// What the view controller shows once the lists are made again.
#[no_mangle]
pub extern "C" fn es_view_reload_restore(
    game_list: bool,
    system_select: bool,
    has_system: bool,
) -> ui_finish::ReloadRestore {
    ui_finish::reload_restore(game_list, system_select, has_system)
}

/// Whether a cursor of the old lists is put back after a reload.
#[no_mangle]
pub extern "C" fn es_view_reload_cursor_restored(
    preload_ui: bool,
    game_list: bool,
    same_system: bool,
) -> bool {
    ui_finish::reload_cursor_restored(preload_ui, game_list, same_system)
}

#[repr(C)]
pub struct ReloadGameSettingsView {
    parse_gamelist_only: bool,
    ignore_gamelist: bool,
    remove_multi_disk_content: bool,
    pack_gamelists: bool,
    build_multi_disk_content_cache: bool,
}

impl From<ReloadGameSettings> for ReloadGameSettingsView {
    fn from(settings: ReloadGameSettings) -> Self {
        Self {
            parse_gamelist_only: settings.parse_gamelist_only,
            ignore_gamelist: settings.ignore_gamelist,
            remove_multi_disk_content: settings.remove_multi_disk_content,
            pack_gamelists: settings.pack_gamelists,
            build_multi_disk_content_cache: settings.build_multi_disk_content_cache,
        }
    }
}

/// The settings to write before a reload of the game lists.
#[no_mangle]
pub extern "C" fn es_view_reload_games_before(
    update: bool,
    parse_gamelist_only: bool,
    out: &mut ReloadGameSettingsView,
) -> bool {
    match ui_finish::reload_games_before(update, parse_gamelist_only) {
        Some(settings) => {
            *out = settings.into();
            true
        }
        None => false,
    }
}

/// The settings to put back after a reload of the game lists.
#[no_mangle]
pub extern "C" fn es_view_reload_games_after(
    update: bool,
    parse_gamelist_only: bool,
    ignore_gamelist: bool,
    remove_multi_disk_content: bool,
    out: &mut ReloadGameSettingsView,
) -> bool {
    match ui_finish::reload_games_after(
        update,
        parse_gamelist_only,
        ignore_gamelist,
        remove_multi_disk_content,
    ) {
        Some(settings) => {
            *out = settings.into();
            true
        }
        None => false,
    }
}

/// The lobby of RetroArch when the setting is empty.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_netplay_lobby_url(setting: Text) -> Text {
    // SAFETY: guaranteed by the caller
    let setting = unsafe { setting.get() };
    ui_finish::netplay_lobby_url(setting).into()
}

/// The port of the local network of NetPlay.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_netplay_lan_port(setting: Text) -> u16 {
    // SAFETY: guaranteed by the caller
    let setting = unsafe { setting.get() };
    ui_finish::netplay_lan_port(setting)
}

#[repr(C)]
pub struct LanGameView {
    is_lan: bool,
    port: i32,
    ip: Text,
    user: Text,
    crc: Text,
}

/// Whether two games of the local network are the same.
///
/// # Safety
/// The texts of both games are valid.
#[no_mangle]
pub unsafe extern "C" fn es_netplay_same_lan_game(a: &LanGameView, b: &LanGameView) -> bool {
    // SAFETY: guaranteed by the caller
    let (a_ip, a_user, a_crc, b_ip, b_user, b_crc) = unsafe {
        (
            a.ip.get(),
            a.user.get(),
            a.crc.get(),
            b.ip.get(),
            b.user.get(),
            b.crc.get(),
        )
    };
    let a = LanGame {
        is_lan: a.is_lan,
        ip: a_ip,
        port: a.port,
        user: a_user,
        crc: a_crc,
    };
    let b = LanGame {
        is_lan: b.is_lan,
        ip: b_ip,
        port: b.port,
        user: b_user,
        crc: b_crc,
    };
    ui_finish::same_lan_game(&a, &b)
}

/// What the NetPlay page does when it looks at its request.
#[no_mangle]
pub extern "C" fn es_netplay_request_step(
    reading: bool,
    is_read: bool,
    status_progress: bool,
    status_success: bool,
) -> ui_finish::NetplayRequestStep {
    ui_finish::netplay_request_step(reading, is_read, status_progress, status_success)
}

/// Whether the page asks the local network again this frame.
#[no_mangle]
pub extern "C" fn es_netplay_lan_read_due(time_ms: i32, reading: bool) -> bool {
    ui_finish::netplay_lan_read_due(time_ms, reading)
}

/// What a RomM save check asks.
#[no_mangle]
pub extern "C" fn es_romm_save_action(check: u8) -> ui_finish::RommSaveAction {
    ui_finish::romm_save_action(check)
}

/// Whether the launch checks the BIOS files with RomM.
#[no_mangle]
pub extern "C" fn es_romm_bios_should_check(has_game: bool, should_check: bool) -> bool {
    ui_finish::romm_bios_should_check(has_game, should_check)
}

/// Whether the saves of RomM are checked before a launch.
#[no_mangle]
pub extern "C" fn es_romm_saves_should_check(has_game: bool, is_enabled: bool) -> bool {
    ui_finish::romm_saves_should_check(has_game, is_enabled)
}

/// What the pairing does after the first answer of the server.
#[no_mangle]
pub extern "C" fn es_romm_pairing_plan(
    reachable: bool,
    supports_device_pairing: bool,
) -> ui_finish::RommPairingPlan {
    ui_finish::romm_pairing_plan(reachable, supports_device_pairing)
}

/// The key of the keyboard on the screen that starts selected.
///
/// # Safety
/// The list of texts is valid.
#[no_mangle]
pub unsafe extern "C" fn es_keyboard_initial_place(active_keys: Texts) -> Place {
    // SAFETY: guaranteed by the caller
    let active_keys = unsafe { active_keys.get() };
    let key = ui_finish::keyboard_initial_key(&active_keys);
    screen_keyboard::find_key(key).unwrap_or(Place { x: 0, y: 0 })
}

/// Gives the keys accepted by the keyboard on the screen.
///
/// # Safety
/// The texts are valid, and `add` copies the keys before returning.
#[no_mangle]
pub unsafe extern "C" fn es_keyboard_accepted(
    selected: Texts,
    current: Text,
    out: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, Text),
) {
    // SAFETY: guaranteed by the caller
    let (selected, current) = unsafe { (selected.get(), current.get()) };
    for key in ui_finish::keyboard_accepted(&selected, current) {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, key.as_slice().into()) };
    }
}

/// Gives the keys after the combination button toggles the current one.
///
/// # Safety
/// The texts are valid, and `add` copies the keys before returning.
#[no_mangle]
pub unsafe extern "C" fn es_keyboard_toggled(
    selected: Texts,
    current: Text,
    out: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, Text),
) {
    // SAFETY: guaranteed by the caller
    let (selected, current) = unsafe { (selected.get(), current.get()) };
    for key in ui_finish::keyboard_toggled(&selected, current) {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, key.as_slice().into()) };
    }
}

/// Which editor a text row opens.
#[no_mangle]
pub extern "C" fn es_text_editor_kind(
    has_custom: bool,
    is_folder: bool,
    use_osk: bool,
) -> ui_finish::TextEditorKind {
    ui_finish::text_editor_kind(has_custom, is_folder, use_osk)
}
