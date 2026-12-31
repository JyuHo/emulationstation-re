//! The last rules of the pages and views of the interface that were still written in C++: the lists of the settings
//! and of the themes, the facts of the menus, the badges and details of the game lists, the reloads and the preloads
//! of the views, the actions of NetPlay and RomM, and the selection of the keyboard on the screen.

use crate::case;
use crate::game_details::{Answer, Badge, Fact};
use crate::menu_choices;
use crate::numbers::to_integer;
use crate::settings_page::tr;

/// The bits of the main menu. They are the ones of `EsMainFacts` in `es_rust_option_menus.h`.
pub const MAIN_KODI: u32 = 1 << 0;
pub const MAIN_ACHIEVEMENTS: u32 = 1 << 1;
pub const MAIN_ONLINE: u32 = 1 << 2;
pub const MAIN_FULL: u32 = 1 << 3;
pub const MAIN_GAME_SETTINGS: u32 = 1 << 4;
pub const MAIN_EMULATORS: u32 = 1 << 5;
pub const MAIN_THEMES: u32 = 1 << 6;
pub const MAIN_CAN_UNLOCK: u32 = 1 << 7;

/// The bits of the quit menu. They are the ones of `EsQuitFacts` in `es_rust_option_menus.h`.
pub const QUIT_QUICK: u32 = 1 << 0;
pub const QUIT_SONG: u32 = 1 << 1;
pub const QUIT_MANUAL: u32 = 1 << 2;
pub const QUIT_CAN_EXIT: u32 = 1 << 3;
pub const QUIT_CAN_SUSPEND: u32 = 1 << 4;

/// Whether the grouped systems page saves new "ungroup" settings, and what it writes. A group that is no longer shown
/// has its own setting cleared; a listed system that the user took out of its group (or put back) gets its setting and
/// asks for the systems to be reloaded. Returns whether anything among the listed systems changed.
pub fn grouped_saves(
    groups: &[&[u8]],
    listed: &[&[u8]],
    chosen: &[&[u8]],
    is_ungrouped: impl Fn(&[u8]) -> bool,
    mut write: impl FnMut(&[u8], bool),
) -> bool {
    for group in groups {
        if is_ungrouped(group) && !listed.contains(group) {
            write(group, false);
        }
    }
    let mut reload = false;
    for name in listed {
        let is_alone = !chosen.contains(name);
        if is_ungrouped(name) == is_alone {
            continue;
        }
        write(name, is_alone);
        reload = true;
    }
    reload
}

/// Whether a system is checked in the list of grouped systems: it stays in its group when neither it nor its group is
/// ungrouped.
pub fn grouped_system_checked(group_ungrouped: bool, system_ungrouped: bool) -> bool {
    !group_ungrouped && !system_ungrouped
}

/// The kind of a choice list of a custom feature.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum FeatureChoiceKind {
    Default,
    Shaders,
    VideoFilters,
    Decorations,
    VideoModes,
    Runners,
}

/// Adds the choices of a custom feature to its list: automatic first, none when there are items, then the items. On the
/// first fill of the video modes, the stored and inherited values stand in until the modes arrive. Returns whether the
/// first choice must be selected. `add` takes the label, whether C++ translates it, the value and whether it is chosen.
pub fn feature_choices(
    kind: FeatureChoiceKind,
    stored: &[u8],
    inherited: &[u8],
    items: &[(&[u8], &[u8])],
    initial: bool,
    mut add: impl FnMut(&[u8], bool, &[u8], bool),
) -> bool {
    let mut any = false;
    let mut push = |label: &[u8], translated: bool, value: &[u8], chosen: bool| {
        any |= chosen;
        add(label, translated, value, chosen);
    };
    let auto_value: &[u8] = if kind == FeatureChoiceKind::Default {
        b""
    } else {
        b"auto"
    };
    let auto_chosen = stored.is_empty() || stored == b"auto";
    let auto = tr("AUTO");
    push(auto.text.as_bytes(), true, auto_value, auto_chosen);
    match kind {
        FeatureChoiceKind::Shaders
        | FeatureChoiceKind::VideoFilters
        | FeatureChoiceKind::Decorations => {
            if !items.is_empty() {
                let none = tr("NONE");
                push(none.text.as_bytes(), true, b"none", stored == b"none");
                for (label, value) in items {
                    push(label, false, value, stored == *value);
                }
            }
        }
        FeatureChoiceKind::VideoModes if initial => {
            if !stored.is_empty() && stored != b"auto" {
                push(stored, false, stored, true);
            }
            if !inherited.is_empty() && inherited != b"auto" && inherited != stored {
                push(inherited, false, inherited, false);
            }
        }
        FeatureChoiceKind::VideoModes | FeatureChoiceKind::Runners | FeatureChoiceKind::Default => {
            for (label, value) in items {
                push(label, false, value, stored == *value);
            }
        }
    }
    !any
}

/// What an audio setting chooses when it is empty: "auto".
pub fn audio_selected(setting: &[u8]) -> &[u8] {
    if setting.is_empty() {
        b"auto"
    } else {
        setting
    }
}

/// The choices of an audio device or profile. `available` are the lines of the system, "device<tab>name". The chosen
/// one is added alone when the system does not list it. Returns whether it was found in the lines.
pub fn sound_choices(
    setting: &[u8],
    available: &[&[u8]],
    mut add: impl FnMut(Vec<u8>, Vec<u8>, bool),
) -> bool {
    let selected = audio_selected(setting);
    let mut found = false;
    for line in available {
        let id = menu_choices::sound_id(line);
        let is_chosen = selected == id;
        found |= is_chosen;
        add(menu_choices::sound_name(line), id.to_vec(), is_chosen);
    }
    if !found {
        add(selected.to_vec(), selected.to_vec(), true);
    }
    found
}

/// Whether the only-favorites setting can be used, and whether it must be turned off because the playlist is empty.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct FavoritesMusic {
    pub should_use: bool,
    pub reset_setting: bool,
}

pub fn favorites_music(setting_on: bool, has_favorites: bool) -> FavoritesMusic {
    FavoritesMusic {
        should_use: setting_on && has_favorites,
        reset_setting: setting_on && !has_favorites,
    }
}

/// Whether saving the switch turns the favorite playlist on.
pub fn favorites_music_saved(switch_on: bool, has_favorites: bool) -> bool {
    switch_on && has_favorites
}

/// The facts of the quit menu.
pub fn quit_facts(
    is_quick: bool,
    song_playing: bool,
    song_has_name: bool,
    pdf_script: bool,
    manual_exists: bool,
    can_exit: bool,
    can_suspend: bool,
) -> u32 {
    let mut facts = 0;
    if is_quick {
        facts |= QUIT_QUICK;
        if song_playing && song_has_name {
            facts |= QUIT_SONG;
        }
        if pdf_script && manual_exists {
            facts |= QUIT_MANUAL;
        }
    }
    if can_exit {
        facts |= QUIT_CAN_EXIT;
    }
    if can_suspend {
        facts |= QUIT_CAN_SUSPEND;
    }
    facts
}

pub fn main_achievements(
    script_supported: bool,
    enabled: bool,
    menu_item: bool,
    username: &[u8],
) -> bool {
    script_supported && enabled && menu_item && !username.is_empty()
}

pub fn main_emulator_choice(
    is_collection: bool,
    emulator_count: usize,
    first_core_count: usize,
) -> bool {
    !is_collection && emulator_count > 0 && (emulator_count > 1 || first_core_count > 1)
}

#[allow(clippy::too_many_arguments)]
pub fn main_facts(
    kodi: bool,
    achievements: bool,
    online: bool,
    full: bool,
    game_settings: bool,
    emulators: bool,
    themes: bool,
    can_unlock: bool,
) -> u32 {
    let mut facts = 0;
    if kodi {
        facts |= MAIN_KODI;
    }
    if achievements {
        facts |= MAIN_ACHIEVEMENTS;
    }
    if online {
        facts |= MAIN_ONLINE;
    }
    if full {
        facts |= MAIN_FULL;
    }
    if game_settings {
        facts |= MAIN_GAME_SETTINGS;
    }
    if emulators {
        facts |= MAIN_EMULATORS;
    }
    if themes {
        facts |= MAIN_THEMES;
    }
    if can_unlock {
        facts |= MAIN_CAN_UNLOCK;
    }
    facts
}

/// The label of a subset option in the theme page, and whether it must be translated. A subset without a display name
/// is called "THEME <NAME>".
pub fn subset_label(subset: &[u8], display_name: &[u8]) -> (Vec<u8>, bool) {
    if display_name.is_empty() {
        let mut label = b"THEME ".to_vec();
        label.extend_from_slice(&case::upper(subset));
        (label, true)
    } else {
        (display_name.to_vec(), false)
    }
}

/// The place of the chosen value of a subset, or -1 when it is not one of `names`. On a system page, an empty value
/// of the system takes the value that is chosen for all the systems.
pub fn subset_choice_index(
    is_system: bool,
    per_system_setting: &[u8],
    common_setting: &[u8],
    names: &[&[u8]],
) -> i32 {
    let selected = if is_system && !per_system_setting.is_empty() {
        per_system_setting
    } else {
        common_setting
    };
    match names.iter().position(|name| *name == selected) {
        Some(place) => i32::try_from(place).unwrap_or(-1),
        None => -1,
    }
}

/// The name of the usual value of a subset on a system page, in capitals, when this choice is it.
pub fn subset_default_name(
    is_system: bool,
    common_setting: &[u8],
    theme_default: &[u8],
    item_name: &[u8],
    item_display_name: &[u8],
) -> Option<Vec<u8>> {
    if !is_system {
        return None;
    }
    let usual = if common_setting.is_empty() {
        theme_default
    } else {
        common_setting
    };
    (item_name == usual).then(|| case::upper(item_display_name))
}

/// The names of the views to which a subset applies, separated by commas, in capitals. Empty names are left out.
pub fn subset_prefix(display_names: &[&[u8]]) -> Vec<u8> {
    let present: Vec<&[u8]> = display_names
        .iter()
        .copied()
        .filter(|name| !name.is_empty())
        .collect();
    if present.is_empty() {
        return Vec::new();
    }
    let mut joined = Vec::new();
    for (place, name) in present.iter().enumerate() {
        if place > 0 {
            joined.extend_from_slice(b", ");
        }
        joined.extend_from_slice(name);
    }
    case::upper(&joined)
}

/// The groups of the subset options page.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum SubsetGroup {
    None,
    GamelistThemeOptions,
    ThemeOptions,
}

/// The title of the group that a subset opens, if it opens one. The subsets that apply to views come first in their own
/// group; the others are in the theme options group. A subset without a display name is always in the theme options.
pub fn subset_group(
    has_display_name: bool,
    has_applies_to: bool,
    has_theme_group: &mut bool,
    has_applies_group: &mut bool,
) -> SubsetGroup {
    if has_display_name {
        if has_applies_to && !*has_applies_group {
            *has_applies_group = true;
            SubsetGroup::GamelistThemeOptions
        } else if !has_applies_to && !*has_theme_group {
            *has_theme_group = true;
            SubsetGroup::ThemeOptions
        } else {
            SubsetGroup::None
        }
    } else if !*has_theme_group {
        *has_theme_group = true;
        SubsetGroup::ThemeOptions
    } else {
        SubsetGroup::None
    }
}

/// How a subset row is shown.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum SubsetRowKind {
    Label,
    Description,
    Spacer,
}

/// The kind of a subset row: a blank line for a single "-" subset, a description for a row with a view or a default
/// value, and a label otherwise.
pub fn subset_row_kind(
    display_name: &[u8],
    prefix: &[u8],
    default_name: &[u8],
    item_count: usize,
) -> SubsetRowKind {
    if display_name.is_empty() {
        SubsetRowKind::Label
    } else if display_name == b"-" && item_count <= 1 {
        SubsetRowKind::Spacer
    } else if !prefix.is_empty() || !default_name.is_empty() {
        SubsetRowKind::Description
    } else {
        SubsetRowKind::Label
    }
}

/// The name of a file extension in the list of the extensions of a system: in lowercase and without its dots.
pub fn extension_name(extension: &[u8]) -> Vec<u8> {
    let without_dots: Vec<u8> = extension
        .iter()
        .copied()
        .filter(|byte| *byte != b'.')
        .collect();
    case::lower(&without_dots)
}

/// Whether an extension name is in the hidden extensions setting ("zip;iso").
pub fn extension_hidden(hidden_setting: &[u8], name: &[u8]) -> bool {
    let mut hidden = false;
    crate::text::split(hidden_setting, b';', false, |item| hidden |= item == name);
    hidden
}

/// The choices of an installed option: automatic, none, then the installed names in capitals. Returns whether the
/// first choice must be selected because none of them is. The label is already in capitals, and translated by C++.
pub fn installed_choices<'a>(
    current: &[u8],
    names: &[&'a [u8]],
    mut add: impl FnMut(Vec<u8>, bool, &'a [u8], bool),
) -> bool {
    let auto = current.is_empty() || current == b"auto";
    let none = current == b"none";
    let mut any = auto || none;
    add(b"AUTO".to_vec(), true, b"auto", auto);
    add(b"NONE".to_vec(), true, b"none", none);
    for name in names {
        let chosen = current == *name;
        any |= chosen;
        add(case::upper(name), true, name, chosen);
    }
    !any
}

/// What a list of the settings page does when its current value is not one of its choices.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum UnknownChoiceAction {
    Keep,
    AddValue,
    SelectFirst,
}

/// The action for a value that is not in the choices of a row.
pub fn unknown_choice_action(
    has_selection: bool,
    unknown: u8,
    value: &[u8],
) -> UnknownChoiceAction {
    // EsRowUnknown: First, Auto, Nothing, Added
    if has_selection || unknown == 2 {
        UnknownChoiceAction::Keep
    } else if unknown == 3 && to_integer(value) > 0 {
        UnknownChoiceAction::AddValue
    } else {
        UnknownChoiceAction::SelectFirst
    }
}

/// The value that a text switch writes when it moves: None if it did not move.
pub fn text_switch_write<'a>(
    was_on: bool,
    is_on: bool,
    on: &'a [u8],
    off: &'a [u8],
) -> Option<&'a [u8]> {
    (is_on != was_on).then_some(if is_on { on } else { off })
}

/// The badges that are visible, for the facts that are asked only once. `badges`: the fact and whether it must be true
/// (or false when it is false). Returns one visibility per badge, in the same order. `ask` is called once per distinct
/// fact, in the order in which the facts are first met.
pub fn badges_visible(badges: &[(Fact, bool)], mut ask: impl FnMut(Fact) -> Answer) -> Vec<bool> {
    let mut answers: Vec<(Fact, Answer)> = Vec::new();
    let mut visible = Vec::with_capacity(badges.len());
    for &(fact, when) in badges {
        let answer = match answers.iter().find(|(known, _)| *known == fact) {
            Some((_, answer)) => *answer,
            None => {
                let answer = ask(fact);
                answers.push((fact, answer));
                answer
            }
        };
        visible.push(
            Badge {
                when,
                ..crate::game_details::BADGES[0]
            }
            .is_visible(answer),
        );
    }
    visible
}

/// What the details of the selected game show after the cursor of a list moved.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct DetailsFollow {
    pub is_clearing: bool,
    pub move_by: i32,
    pub shows_selected: bool,
}

/// The rule of the inline `follow` of the detailed container host.
pub fn details_follow(
    list_size: usize,
    cursor_index: i32,
    last_cursor: i32,
    scrolling_velocity: i32,
    is_scrolling: bool,
) -> DetailsFollow {
    DetailsFollow {
        is_clearing: list_size == 0 && cursor_index == 0 && scrolling_velocity == 0,
        move_by: cursor_index.wrapping_sub(last_cursor),
        shows_selected: !is_scrolling,
    }
}

/// A system as the preload of the interface sees it.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct PreloadSystem {
    pub is_group_child: bool,
    pub visible: bool,
}

/// What the preload does for a system.
#[derive(Clone, Copy, Debug, PartialEq)]
pub enum PreloadStep {
    Skip,
    Load { progress: Option<f32> },
}

/// What the preload of `ViewController::preload` does for each system, in their order. `splash`: the progress is shown
/// every four steps.
pub fn preload_plan(systems: &[PreloadSystem], splash: bool) -> Vec<PreloadStep> {
    let mut plan = Vec::with_capacity(systems.len());
    let mut count = 1;
    let max = systems.len() + 1;
    for system in systems {
        if system.is_group_child || !system.visible {
            if splash {
                count += 1;
            }
            plan.push(PreloadStep::Skip);
            continue;
        }
        if splash {
            count += 1;
            let progress = (count % 4 == 0).then(|| count as f32 / max as f32);
            plan.push(PreloadStep::Load { progress });
        } else {
            plan.push(PreloadStep::Load { progress: None });
        }
    }
    plan
}

/// The progress shown while the themes are loaded, or None when the count is done.
pub fn reload_theme_progress(processed: i32, count: i32) -> Option<f32> {
    (processed >= 0 && processed < count).then(|| processed as f32 / count as f32)
}

/// What `ViewController::reloadAll` shows once the lists are made again.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum ReloadRestore {
    GameList,
    SystemSelect,
    First,
}

pub fn reload_restore(game_list: bool, system_select: bool, has_system: bool) -> ReloadRestore {
    if game_list {
        ReloadRestore::GameList
    } else if system_select && has_system {
        ReloadRestore::SystemSelect
    } else {
        ReloadRestore::First
    }
}

/// Whether a cursor of the old game lists is put back after a reload.
pub fn reload_cursor_restored(preload_ui: bool, game_list: bool, same_system: bool) -> bool {
    preload_ui || (game_list && same_system)
}

/// The settings of `reloadAllGames` while the game lists are read again.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct ReloadGameSettings {
    pub parse_gamelist_only: bool,
    pub ignore_gamelist: bool,
    pub remove_multi_disk_content: bool,
    pub pack_gamelists: bool,
    pub build_multi_disk_content_cache: bool,
}

/// The settings to write before a reload of the game lists. None when `update` is false.
pub fn reload_games_before(update: bool, parse_gamelist_only: bool) -> Option<ReloadGameSettings> {
    update.then_some(ReloadGameSettings {
        parse_gamelist_only: false,
        ignore_gamelist: false,
        remove_multi_disk_content: true,
        pack_gamelists: parse_gamelist_only,
        build_multi_disk_content_cache: true,
    })
}

/// The settings to put back after a reload of the game lists. None when `update` is false.
pub fn reload_games_after(
    update: bool,
    parse_gamelist_only: bool,
    ignore_gamelist: bool,
    remove_multi_disk_content: bool,
) -> Option<ReloadGameSettings> {
    update.then_some(ReloadGameSettings {
        parse_gamelist_only,
        ignore_gamelist,
        remove_multi_disk_content,
        pack_gamelists: false,
        build_multi_disk_content_cache: false,
    })
}

/// The lobby of RetroArch when the setting is empty.
pub const NETPLAY_LOBBY: &[u8] = b"https://lobby.libretro.com/list/";
pub const NETPLAY_PORT: i32 = 55435;
pub const NETPLAY_LAN_TIME: i32 = 20000;

pub fn netplay_lobby_url(setting: &[u8]) -> &[u8] {
    if setting.is_empty() {
        NETPLAY_LOBBY
    } else {
        setting
    }
}

/// The port of the local network of NetPlay: the setting when it is positive, 55435 otherwise.
pub fn netplay_lan_port(setting: &[u8]) -> u16 {
    let port = to_integer(setting);
    if port > 0 {
        port as u16
    } else {
        NETPLAY_PORT as u16
    }
}

/// A game as the comparison of the answers of the local network sees it.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct LanGame<'a> {
    pub is_lan: bool,
    pub ip: &'a [u8],
    pub port: i32,
    pub user: &'a [u8],
    pub crc: &'a [u8],
}

pub fn same_lan_game(a: &LanGame, b: &LanGame) -> bool {
    a.is_lan && b.is_lan && a.ip == b.ip && a.port == b.port && a.user == b.user && a.crc == b.crc
}

/// What the NetPlay page does when it looks at its request.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum NetplayRequestStep {
    Wait,
    Finish,
    StartRead,
    Fail,
}

pub fn netplay_request_step(
    reading: bool,
    is_read: bool,
    status_progress: bool,
    status_success: bool,
) -> NetplayRequestStep {
    if reading {
        if is_read {
            NetplayRequestStep::Finish
        } else {
            NetplayRequestStep::Wait
        }
    } else if status_progress {
        NetplayRequestStep::Wait
    } else if status_success {
        NetplayRequestStep::StartRead
    } else {
        NetplayRequestStep::Fail
    }
}

/// Whether the page asks the local network again this frame.
pub fn netplay_lan_read_due(time_ms: i32, reading: bool) -> bool {
    time_ms < NETPLAY_LAN_TIME && !reading
}

/// What a RomM save check asks on the interface.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum RommSaveAction {
    Resume,
    AskConflict,
    Error,
}

pub fn romm_save_action(check: u8) -> RommSaveAction {
    // Romm::SaveCheck: Ready, Conflict, Failed
    match check {
        0 => RommSaveAction::Resume,
        1 => RommSaveAction::AskConflict,
        _ => RommSaveAction::Error,
    }
}

/// Whether the launch of a game checks its BIOS files with RomM.
pub fn romm_bios_should_check(has_game: bool, should_check: bool) -> bool {
    has_game && should_check
}

/// Whether the RomM save check runs before a launch.
pub fn romm_saves_should_check(has_game: bool, is_enabled: bool) -> bool {
    has_game && is_enabled
}

/// What the pairing of a device does after the first answer of the server.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum RommPairingPlan {
    Unreachable,
    Code,
    Pairing,
}

pub fn romm_pairing_plan(reachable: bool, supports_device_pairing: bool) -> RommPairingPlan {
    if !reachable {
        RommPairingPlan::Unreachable
    } else if !supports_device_pairing {
        RommPairingPlan::Code
    } else {
        RommPairingPlan::Pairing
    }
}

/// The keyboard on the screen of the key layout: the key that starts selected.
pub fn keyboard_initial_key<'a>(active_keys: &[&'a [u8]]) -> &'a [u8] {
    active_keys.first().copied().unwrap_or(b"KEY_ENTER")
}

/// The keys that are returned when the keyboard on the screen accepts its selection: the selected keys and the
/// current one, sorted; "KEY_NONE" clears the selection.
pub fn keyboard_accepted(selected: &[&[u8]], current: &[u8]) -> Vec<Vec<u8>> {
    if current == b"KEY_NONE" {
        return Vec::new();
    }
    let mut keys: Vec<Vec<u8>> = selected.iter().map(|key| key.to_vec()).collect();
    if !keys.iter().any(|key| key.as_slice() == current) {
        keys.push(current.to_vec());
    }
    keys.sort();
    keys
}

/// The keys after the combination button toggles the current key, sorted.
pub fn keyboard_toggled(selected: &[&[u8]], current: &[u8]) -> Vec<Vec<u8>> {
    let mut keys: Vec<Vec<u8>> = selected.iter().map(|key| key.to_vec()).collect();
    if let Some(place) = keys.iter().position(|key| key.as_slice() == current) {
        keys.remove(place);
    } else {
        keys.push(current.to_vec());
    }
    keys.sort();
    keys
}

/// Which editor a text row of a page opens.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum TextEditorKind {
    Custom,
    FileBrowser,
    OnScreenKeyboard,
    TextPopup,
}

pub fn text_editor_kind(has_custom: bool, is_folder: bool, use_osk: bool) -> TextEditorKind {
    if has_custom {
        TextEditorKind::Custom
    } else if is_folder {
        TextEditorKind::FileBrowser
    } else if use_osk {
        TextEditorKind::OnScreenKeyboard
    } else {
        TextEditorKind::TextPopup
    }
}

/// The mask of the settings a page writes when its row changed.
pub fn row_variables(marks: u8) -> Vec<&'static str> {
    const VARIABLES: [(u8, &str); 5] = [
        (1, "reloadAll"),
        (2, "reloadCollections"),
        (4, "reloadGames"),
        (8, "reboot"),
        (16, "reloadSystems"),
    ];
    VARIABLES
        .iter()
        .filter(|(mark, _)| marks & mark != 0)
        .map(|(_, name)| *name)
        .collect()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn ungrouped_systems_are_saved_one_by_one() {
        let groups = [&b"sega"[..], b"gone"];
        let listed = [&b"gg"[..], b"sg1000"];
        let chosen = [&b"gg"[..]];
        let mut writes: Vec<(Vec<u8>, bool)> = Vec::new();
        let states = |name: &[u8]| match name {
            b"gone" => true,
            b"gg" => true,
            b"sg1000" => false,
            _ => false,
        };
        let reload = grouped_saves(&groups, &listed, &chosen, states, |name, value| {
            writes.push((name.to_vec(), value))
        });
        assert!(reload);
        assert_eq!(
            writes,
            [
                (b"gone".to_vec(), false),
                (b"gg".to_vec(), false),
                (b"sg1000".to_vec(), true)
            ]
        );

        let mut none = Vec::new();
        let stable = |name: &[u8]| name == b"gg";
        let reload = grouped_saves(&[b"sega"], &[b"gg"], &[], stable, |name, value| {
            none.push((name.to_vec(), value))
        });
        assert!(!reload);
        assert!(none.is_empty());
    }

    #[test]
    fn audio_choices_fall_back_to_the_current_value() {
        assert_eq!(audio_selected(b""), b"auto");
        assert_eq!(audio_selected(b"hdmi"), b"hdmi");
        let mut choices = Vec::new();
        let found = sound_choices(b"", &[&b"sink.1\tSpeakers"[..]], |name, id, chosen| {
            choices.push((name, id, chosen))
        });
        assert!(!found);
        assert_eq!(
            choices,
            [
                (b"Speakers".to_vec(), b"sink.1".to_vec(), false),
                (b"auto".to_vec(), b"auto".to_vec(), true)
            ]
        );

        choices.clear();
        let found = sound_choices(b"sink.1", &[b"sink.1\tSpeakers"], |name, id, chosen| {
            choices.push((name, id, chosen))
        });
        assert!(found);
        assert_eq!(choices, [(b"Speakers".to_vec(), b"sink.1".to_vec(), true)]);

        assert_eq!(
            favorites_music(true, false),
            FavoritesMusic {
                should_use: false,
                reset_setting: true
            }
        );
        assert_eq!(
            favorites_music(true, true),
            FavoritesMusic {
                should_use: true,
                reset_setting: false
            }
        );
        assert_eq!(
            favorites_music(false, true),
            FavoritesMusic {
                should_use: false,
                reset_setting: false
            }
        );
        assert!(!favorites_music_saved(true, false));
        assert!(favorites_music_saved(true, true));
        assert!(!favorites_music_saved(false, true));
    }

    #[test]
    fn menu_facts() {
        assert_eq!(quit_facts(false, true, true, true, true, false, false), 0);
        assert_eq!(
            quit_facts(true, false, true, false, true, false, false),
            QUIT_QUICK
        );
        assert_eq!(
            quit_facts(true, true, false, true, true, false, false),
            QUIT_QUICK | QUIT_MANUAL
        );
        assert_eq!(
            quit_facts(true, true, true, true, true, true, true),
            QUIT_QUICK | QUIT_SONG | QUIT_MANUAL | QUIT_CAN_EXIT | QUIT_CAN_SUSPEND
        );
        assert!(main_achievements(true, true, true, b"ann"));
        assert!(!main_achievements(true, true, true, b""));
        assert!(!main_achievements(false, true, true, b"ann"));
        assert!(!main_achievements(true, false, true, b"ann"));
        assert!(!main_achievements(true, true, false, b"ann"));
        assert!(main_emulator_choice(false, 2, 1));
        assert!(main_emulator_choice(false, 1, 2));
        assert!(!main_emulator_choice(false, 1, 1));
        assert!(!main_emulator_choice(false, 0, 0));
        assert!(!main_emulator_choice(true, 2, 2));
        assert_eq!(
            main_facts(true, false, true, false, true, false, true, false),
            MAIN_KODI | MAIN_ONLINE | MAIN_GAME_SETTINGS | MAIN_THEMES
        );
        assert_eq!(
            main_facts(true, true, true, true, true, true, true, true),
            MAIN_KODI
                | MAIN_ACHIEVEMENTS
                | MAIN_ONLINE
                | MAIN_FULL
                | MAIN_GAME_SETTINGS
                | MAIN_EMULATORS
                | MAIN_THEMES
                | MAIN_CAN_UNLOCK
        );
    }

    #[test]
    fn theme_subset_rules() {
        assert_eq!(
            subset_label(b"colorset", b""),
            (b"THEME COLORSET".to_vec(), true)
        );
        assert_eq!(
            subset_label(b"colorset", b"Mine".as_slice()),
            (b"Mine".to_vec(), false)
        );
        assert_eq!(subset_label(b"", b""), (b"THEME ".to_vec(), true));

        let names = [&b"a"[..], b"b", b"c"];
        assert_eq!(subset_choice_index(false, b"z", b"b", &names), 1);
        assert_eq!(subset_choice_index(true, b"c", b"b", &names), 2);
        assert_eq!(subset_choice_index(true, b"", b"b", &names), 1);
        assert_eq!(subset_choice_index(false, b"z", b"x", &names), -1);

        assert_eq!(
            subset_default_name(true, b"b", b"c", b"b", b"Mine"),
            Some(b"MINE".to_vec())
        );
        assert_eq!(
            subset_default_name(true, b"", b"c", b"c", b"Mine"),
            Some(b"MINE".to_vec())
        );
        assert_eq!(subset_default_name(true, b"b", b"c", b"c", b"Mine"), None);
        assert_eq!(subset_default_name(false, b"b", b"c", b"b", b"Mine"), None);

        assert_eq!(subset_prefix(&[]), b"");
        assert_eq!(subset_prefix(&[b"", b"grid"]), b"GRID");
        assert_eq!(subset_prefix(&[b"grid", b"", b"video"]), b"GRID, VIDEO");

        let (mut theme, mut applies) = (false, false);
        assert_eq!(
            subset_group(true, true, &mut theme, &mut applies),
            SubsetGroup::GamelistThemeOptions
        );
        assert_eq!(
            subset_group(true, true, &mut theme, &mut applies),
            SubsetGroup::None
        );
        assert_eq!(
            subset_group(true, false, &mut theme, &mut applies),
            SubsetGroup::ThemeOptions
        );
        assert_eq!(
            subset_group(true, false, &mut theme, &mut applies),
            SubsetGroup::None
        );
        let (mut theme, mut applies) = (false, false);
        assert_eq!(
            subset_group(false, true, &mut theme, &mut applies),
            SubsetGroup::ThemeOptions
        );
        assert_eq!(
            subset_group(false, true, &mut theme, &mut applies),
            SubsetGroup::None
        );

        assert_eq!(subset_row_kind(b"", b"", b"", 0), SubsetRowKind::Label);
        assert_eq!(subset_row_kind(b"-", b"", b"", 1), SubsetRowKind::Spacer);
        assert_eq!(subset_row_kind(b"-", b"", b"", 2), SubsetRowKind::Label);
        assert_eq!(
            subset_row_kind(b"Mine", b"GRID", b"", 2),
            SubsetRowKind::Description
        );
        assert_eq!(
            subset_row_kind(b"Mine", b"", b"DEFAULT", 2),
            SubsetRowKind::Description
        );
        assert_eq!(subset_row_kind(b"Mine", b"", b"", 2), SubsetRowKind::Label);
    }

    #[test]
    fn extension_and_installed_options() {
        assert_eq!(extension_name(b".ZIP"), b"zip");
        assert_eq!(extension_name(b".tar.gz"), b"targz");
        assert!(extension_hidden(b"zip;iso", b"iso"));
        assert!(!extension_hidden(b"zip;iso", b"nes"));
        assert!(!extension_hidden(b"", b"zip"));

        let mut entries = Vec::new();
        let needs_first = installed_choices(
            b"auto",
            &[&b"crt"[..], b"scan"],
            |label, translated, value, chosen| {
                entries.push((label, translated, value.to_vec(), chosen));
            },
        );
        assert!(!needs_first);
        assert_eq!(
            entries,
            [
                (b"AUTO".to_vec(), true, b"auto".to_vec(), true),
                (b"NONE".to_vec(), true, b"none".to_vec(), false),
                (b"CRT".to_vec(), true, b"crt".to_vec(), false),
                (b"SCAN".to_vec(), true, b"scan".to_vec(), false),
            ]
        );
        let mut selected = Vec::new();
        let needs_first = installed_choices(b"none", &[b"crt"], |_, _, _, chosen| {
            if chosen {
                selected.push(b"none".to_vec());
            }
        });
        assert!(!needs_first);
        assert_eq!(selected, [b"none".to_vec()]);
        let mut any = false;
        let needs_first = installed_choices(b"unknown", &[b"crt"], |_, _, _, chosen| any |= chosen);
        assert!(needs_first && !any);
    }

    #[test]
    fn choices_of_the_settings_page() {
        assert_eq!(
            unknown_choice_action(true, 3, b"5"),
            UnknownChoiceAction::Keep
        );
        assert_eq!(
            unknown_choice_action(false, 2, b"5"),
            UnknownChoiceAction::Keep
        );
        assert_eq!(
            unknown_choice_action(false, 0, b"5"),
            UnknownChoiceAction::SelectFirst
        );
        assert_eq!(
            unknown_choice_action(false, 1, b"5"),
            UnknownChoiceAction::SelectFirst
        );
        assert_eq!(
            unknown_choice_action(false, 3, b"5"),
            UnknownChoiceAction::AddValue
        );
        assert_eq!(
            unknown_choice_action(false, 3, b"0"),
            UnknownChoiceAction::SelectFirst
        );
        assert_eq!(
            unknown_choice_action(false, 3, b"-2"),
            UnknownChoiceAction::SelectFirst
        );
        assert_eq!(text_switch_write(true, true, b"on", b"off"), None);
        assert_eq!(
            text_switch_write(false, true, b"on", b"off"),
            Some(b"on".as_slice())
        );
        assert_eq!(
            text_switch_write(true, false, b"on", b"off"),
            Some(b"off".as_slice())
        );
        assert_eq!(row_variables(1 | 16), ["reloadAll", "reloadSystems"]);
        assert!(row_variables(0).is_empty());
        assert_eq!(
            row_variables(0xff),
            [
                "reloadAll",
                "reloadCollections",
                "reloadGames",
                "reboot",
                "reloadSystems"
            ]
        );
    }

    #[test]
    fn badges_ask_each_fact_once() {
        let badges = [
            (Fact::KidGame, true),
            (Fact::Favorite, true),
            (Fact::KidGame, false),
            (Fact::Favorite, true),
        ];
        let mut asked = Vec::new();
        let visible = badges_visible(&badges, |fact| {
            asked.push(fact);
            match fact {
                Fact::KidGame => Answer::Yes,
                _ => Answer::No,
            }
        });
        assert_eq!(asked, [Fact::KidGame, Fact::Favorite]);
        assert_eq!(visible, [true, false, false, false]);
        assert_eq!(
            badges_visible(&[(Fact::Manual, true)], |_| Answer::None),
            [false]
        );
    }

    #[test]
    fn details_follow_rule() {
        let follow = details_follow(0, 0, 0, 0, false);
        assert_eq!(
            follow,
            DetailsFollow {
                is_clearing: true,
                move_by: 0,
                shows_selected: true
            }
        );
        let follow = details_follow(0, 0, 3, 0, true);
        assert!(follow.is_clearing);
        assert_eq!(follow.move_by, -3);
        assert!(!follow.shows_selected);
        assert!(!details_follow(0, 1, 3, 0, true).is_clearing);
        assert!(details_follow(5, 2, 1, 0, false).shows_selected);
        assert!(!details_follow(5, 2, 1, 0, true).shows_selected);
        assert_eq!(details_follow(5, 2, 1, 0, false).move_by, 1);
        assert!(!details_follow(0, 1, 0, 0, false).is_clearing);
        assert!(!details_follow(0, 0, 0, 1, false).is_clearing);
    }

    #[test]
    fn preload_and_reload_flow() {
        let systems = [
            PreloadSystem {
                is_group_child: false,
                visible: true,
            },
            PreloadSystem {
                is_group_child: true,
                visible: true,
            },
            PreloadSystem {
                is_group_child: false,
                visible: true,
            },
            PreloadSystem {
                is_group_child: false,
                visible: false,
            },
            PreloadSystem {
                is_group_child: false,
                visible: true,
            },
            PreloadSystem {
                is_group_child: false,
                visible: true,
            },
        ];
        let plan = preload_plan(&systems, true);
        assert_eq!(
            plan,
            [
                PreloadStep::Load { progress: None },
                PreloadStep::Skip,
                PreloadStep::Load {
                    progress: Some(4.0 / 7.0)
                },
                PreloadStep::Skip,
                PreloadStep::Load { progress: None },
                PreloadStep::Load { progress: None },
            ]
        );
        let plan = preload_plan(&systems, false);
        assert!(plan.iter().all(|step| matches!(
            step,
            PreloadStep::Skip | PreloadStep::Load { progress: None }
        )));
        assert_eq!(preload_plan(&[], true), []);
        assert_eq!(
            preload_plan(
                &[PreloadSystem {
                    is_group_child: false,
                    visible: true
                }],
                true
            ),
            [PreloadStep::Load { progress: None }]
        );

        assert_eq!(reload_theme_progress(-1, 5), None);
        assert_eq!(reload_theme_progress(0, 5), Some(0.0));
        assert_eq!(reload_theme_progress(4, 5), Some(4.0 / 5.0));
        assert_eq!(reload_theme_progress(5, 5), None);
        assert_eq!(reload_theme_progress(0, 0), None);

        assert_eq!(reload_restore(true, false, false), ReloadRestore::GameList);
        assert_eq!(
            reload_restore(false, true, true),
            ReloadRestore::SystemSelect
        );
        assert_eq!(reload_restore(false, true, false), ReloadRestore::First);
        assert_eq!(reload_restore(false, false, true), ReloadRestore::First);

        assert!(reload_cursor_restored(true, false, false));
        assert!(reload_cursor_restored(false, true, true));
        assert!(!reload_cursor_restored(false, true, false));
        assert!(!reload_cursor_restored(false, false, true));

        assert_eq!(reload_games_before(false, true), None);
        assert_eq!(reload_games_after(false, true, true, false), None);
        let before = reload_games_before(true, true).unwrap();
        assert_eq!(
            before,
            ReloadGameSettings {
                parse_gamelist_only: false,
                ignore_gamelist: false,
                remove_multi_disk_content: true,
                pack_gamelists: true,
                build_multi_disk_content_cache: true,
            }
        );
        let after = reload_games_after(true, true, false, false).unwrap();
        assert_eq!(
            after,
            ReloadGameSettings {
                parse_gamelist_only: true,
                ignore_gamelist: false,
                remove_multi_disk_content: false,
                pack_gamelists: false,
                build_multi_disk_content_cache: false,
            }
        );
    }

    #[test]
    fn netplay_actions() {
        assert_eq!(netplay_lobby_url(b""), NETPLAY_LOBBY);
        assert_eq!(netplay_lobby_url(b"https://a"), b"https://a");
        assert_eq!(netplay_lan_port(b""), 55435);
        assert_eq!(netplay_lan_port(b"0"), 55435);
        assert_eq!(netplay_lan_port(b"-5"), 55435);
        assert_eq!(netplay_lan_port(b"1234"), 1234);
        assert_eq!(netplay_lan_port(b"70000"), 70000i32 as u16);

        let a = LanGame {
            is_lan: true,
            ip: b"1.2.3.4",
            port: 55435,
            user: b"ann",
            crc: b"ABCD",
        };
        assert!(same_lan_game(&a, &a));
        assert!(!same_lan_game(&a, &LanGame { is_lan: false, ..a }));
        assert!(!same_lan_game(&a, &LanGame { port: 1, ..a }));
        assert!(!same_lan_game(
            &a,
            &LanGame {
                ip: b"1.2.3.5",
                ..a
            }
        ));
        assert!(!same_lan_game(&a, &LanGame { user: b"bob", ..a }));
        assert!(!same_lan_game(&a, &LanGame { crc: b"AAAA", ..a }));

        use NetplayRequestStep::*;
        assert_eq!(netplay_request_step(true, false, true, true), Wait);
        assert_eq!(netplay_request_step(true, true, false, false), Finish);
        assert_eq!(netplay_request_step(false, false, true, true), Wait);
        assert_eq!(netplay_request_step(false, false, false, true), StartRead);
        assert_eq!(netplay_request_step(false, false, false, false), Fail);
        assert!(netplay_lan_read_due(19999, false));
        assert!(!netplay_lan_read_due(20000, false));
        assert!(!netplay_lan_read_due(0, true));
    }

    #[test]
    fn romm_actions() {
        assert_eq!(romm_save_action(0), RommSaveAction::Resume);
        assert_eq!(romm_save_action(1), RommSaveAction::AskConflict);
        assert_eq!(romm_save_action(2), RommSaveAction::Error);
        assert_eq!(romm_save_action(9), RommSaveAction::Error);
        assert!(romm_bios_should_check(true, true));
        assert!(!romm_bios_should_check(false, true));
        assert!(!romm_bios_should_check(true, false));
        assert!(romm_saves_should_check(true, true));
        assert!(!romm_saves_should_check(false, true));
        assert!(!romm_saves_should_check(true, false));
        assert_eq!(romm_pairing_plan(false, true), RommPairingPlan::Unreachable);
        assert_eq!(romm_pairing_plan(true, false), RommPairingPlan::Code);
        assert_eq!(romm_pairing_plan(true, true), RommPairingPlan::Pairing);
    }

    #[test]
    fn feature_choices_follow_the_control() {
        let choices = |kind, stored: &[u8], inherited: &[u8], items: &[(&[u8], &[u8])], initial| {
            let mut entries = Vec::new();
            let needs_first = feature_choices(
                kind,
                stored,
                inherited,
                items,
                initial,
                |label, translated, value, chosen| {
                    entries.push((label.to_vec(), translated, value.to_vec(), chosen));
                },
            );
            (entries, needs_first)
        };
        let items = [
            (b"CRT".as_slice(), b"crt".as_slice()),
            (b"SCAN".as_slice(), b"scan".as_slice()),
        ];
        let (entries, needs_first) =
            choices(FeatureChoiceKind::Shaders, b"auto", b"", &items, false);
        assert!(!needs_first);
        assert_eq!(
            entries,
            [
                (b"AUTO".to_vec(), true, b"auto".to_vec(), true),
                (b"NONE".to_vec(), true, b"none".to_vec(), false),
                (b"CRT".to_vec(), false, b"crt".to_vec(), false),
                (b"SCAN".to_vec(), false, b"scan".to_vec(), false),
            ]
        );
        let (entries, needs_first) = choices(FeatureChoiceKind::Shaders, b"none", b"", &[], false);
        assert!(needs_first);
        assert_eq!(entries, [(b"AUTO".to_vec(), true, b"auto".to_vec(), false)]);
        let (entries, needs_first) =
            choices(FeatureChoiceKind::Shaders, b"none", b"", &items, false);
        assert!(!needs_first);
        assert!(entries[1].3 && entries[1].2 == b"none");

        let (entries, needs_first) = choices(FeatureChoiceKind::Default, b"", b"", &[], false);
        assert!(!needs_first);
        assert_eq!(entries, [(b"AUTO".to_vec(), true, b"".to_vec(), true)]);
        let (entries, _) = choices(FeatureChoiceKind::Runners, b"scan", b"", &items, false);
        assert_eq!(entries.len(), 3);
        assert!(!entries[0].3 && entries[2].3);

        let (entries, needs_first) = choices(FeatureChoiceKind::VideoModes, b"x", b"y", &[], true);
        assert!(!needs_first);
        assert_eq!(
            entries,
            [
                (b"AUTO".to_vec(), true, b"auto".to_vec(), false),
                (b"x".to_vec(), false, b"x".to_vec(), true),
                (b"y".to_vec(), false, b"y".to_vec(), false),
            ]
        );
        let (entries, _) = choices(FeatureChoiceKind::VideoModes, b"x", b"x", &[], true);
        assert_eq!(entries.len(), 2);
        let (entries, _) = choices(FeatureChoiceKind::VideoModes, b"auto", b"y", &[], true);
        assert_eq!(entries.len(), 2);
        assert!(entries[0].3 && entries[1].2 == b"y");
        let (entries, _) = choices(FeatureChoiceKind::VideoModes, b"crt", b"", &items, false);
        assert_eq!(
            entries,
            [
                (b"AUTO".to_vec(), true, b"auto".to_vec(), false),
                (b"CRT".to_vec(), false, b"crt".to_vec(), true),
                (b"SCAN".to_vec(), false, b"scan".to_vec(), false),
            ]
        );
    }

    #[test]
    fn grouped_systems_are_checked_when_neither_level_is_ungrouped() {
        assert!(grouped_system_checked(false, false));
        assert!(!grouped_system_checked(true, false));
        assert!(!grouped_system_checked(false, true));
        assert!(!grouped_system_checked(true, true));
    }

    #[test]
    fn keyboard_selection_and_editors() {
        assert_eq!(keyboard_initial_key(&[]), b"KEY_ENTER");
        assert_eq!(keyboard_initial_key(&[b"KEY_A", b"KEY_B"]), b"KEY_A");
        assert_eq!(
            keyboard_accepted(&[b"KEY_B", b"KEY_A"], b"KEY_A"),
            [b"KEY_A".to_vec(), b"KEY_B".to_vec()]
        );
        assert_eq!(
            keyboard_accepted(&[b"KEY_B", b"KEY_A"], b"KEY_C"),
            [b"KEY_A".to_vec(), b"KEY_B".to_vec(), b"KEY_C".to_vec()]
        );
        assert!(keyboard_accepted(&[b"KEY_A"], b"KEY_NONE").is_empty());
        assert_eq!(
            keyboard_toggled(&[b"KEY_B"], b"KEY_A"),
            [b"KEY_A".to_vec(), b"KEY_B".to_vec()]
        );
        assert_eq!(
            keyboard_toggled(&[b"KEY_B", b"KEY_A"], b"KEY_B"),
            [b"KEY_A".to_vec()]
        );
        assert_eq!(text_editor_kind(true, true, true), TextEditorKind::Custom);
        assert_eq!(
            text_editor_kind(false, true, true),
            TextEditorKind::FileBrowser
        );
        assert_eq!(
            text_editor_kind(false, false, true),
            TextEditorKind::OnScreenKeyboard
        );
        assert_eq!(
            text_editor_kind(false, false, false),
            TextEditorKind::TextPopup
        );
    }
}
