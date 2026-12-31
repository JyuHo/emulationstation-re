//! The names of some choices of the menus, and the lists of what the user turned off.

use crate::path::{parent, stem};
use crate::settings_page::{tr, Label};
use crate::text::until_zero;

/// The parts of a line of the sound system, like `device<tab>name`. The first one is the identifier.
fn parts(line: &[u8]) -> impl Iterator<Item = &[u8]> {
    until_zero(line).split(|byte| *byte == b'\t')
}

/// The identifier of a line of the sound system.
pub fn sound_id(line: &[u8]) -> &[u8] {
    parts(line).next().unwrap_or_default()
}

/// The name of a device or of a profile. The name of the Bluetooth card is left out: the next part is clearer.
pub fn sound_name(line: &[u8]) -> Vec<u8> {
    let names: Vec<&[u8]> = parts(line).skip(1).collect();
    let is_card = |name: &[u8]| name.windows(10).any(|at| at == b"bluez_card");
    match names.split_first() {
        None => line.to_vec(),
        Some((card, names)) if is_card(card) && !names.is_empty() => names.join(&b' '),
        Some(_) => names.join(&b' '),
    }
}

/// The names of `all` that are not in `kept`, as `a;b`.
pub fn left_out(all: &[&[u8]], kept: &[&[u8]]) -> Vec<u8> {
    let names: Vec<&[u8]> = all
        .iter()
        .copied()
        .filter(|name| !kept.contains(name))
        .collect();
    names.join(&b';')
}

/// A language that the settings page offers.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Language {
    pub code: &'static str,
    pub label: &'static str,
    /// Arabic and Hebrew are written from right to left.
    pub is_rtl: bool,
}

const fn language(code: &'static str, label: &'static str) -> Language {
    Language {
        code,
        label,
        is_rtl: false,
    }
}

pub const LANGUAGES: &[Language] = &[
    Language {
        is_rtl: true,
        ..language("ar_YE", "العربية")
    },
    language("ca_ES", "CATALÀ"),
    language("cs_CZ", "ČEŠTINA"),
    language("cy_GB", "CYMRAEG"),
    language("de_DE", "DEUTSCH"),
    language("el_GR", "ΕΛΛΗΝΙΚΆ"),
    language("en_US", "ENGLISH (US)"),
    language("en_GB", "ENGLISH (UK)"),
    language("es_ES", "ESPAÑOL"),
    language("es_MX", "ESPAÑOL MEXICANO"),
    language("eu_ES", "EUSKARA"),
    language("fi_FI", "SUOMI"),
    language("fr_FR", "FRANÇAIS"),
    language("gl_ES", "GALEGO"),
    Language {
        is_rtl: true,
        ..language("he_IL", "עברית")
    },
    language("hu_HU", "MAGYAR"),
    language("id_ID", "BAHASA INDONESIA"),
    language("it_IT", "ITALIANO"),
    language("ja_JP", "日本語"),
    language("ko_KR", "한국어"),
    language("nb_NO", "NORSK BOKMÅL"),
    language("nl_NL", "NEDERLANDS"),
    language("nn_NO", "NORSK NYNORSK"),
    language("oc_FR", "OCCITAN"),
    language("pl_PL", "POLSKI"),
    language("pt_BR", "PORTUGUÊS BRASILEIRO"),
    language("pt_PT", "PORTUGUÊS"),
    language("ro_RO", "ROMÂNĂ"),
    language("ru_RU", "РУССКИЙ"),
    language("sk_SK", "SLOVENČINA"),
    language("sv_SE", "SVENSKA"),
    language("tr_TR", "TÜRKÇE"),
    language("uk_UA", "УКРАЇНСЬКА"),
    language("vi_VN", "TIẾNG VIỆT"),
    language("zh_CN", "简体中文"),
    language("zh_TW", "正體中文"),
];

/// Whether the language of the settings is selected. A few locales also accept their short form.
pub fn language_selected(code: &[u8], current: &[u8]) -> bool {
    match code {
        b"en_US" => current == b"en_US" || current == b"en",
        b"es_ES" => current == b"es_ES" || current == b"es",
        b"fr_FR" => current == b"fr_FR" || current == b"fr",
        b"ko_KR" => current == b"ko_KR" || current == b"ko",
        _ => current == code,
    }
}

/// A system in the page that indexes the games.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct Indexed {
    pub has_netplay: bool,
    pub has_achievements: bool,
    /// ES knows which machine it is.
    pub has_platform: bool,
    /// The user was in its list of games, or in the one of its group.
    pub is_open: bool,
}

/// Whether a system is in the page, and if it is checked. The page is the one of NetPlay, of the achievements, or both.
/// `is_any_open`: the user comes from the list of a system, that is then the only one checked.
pub fn index(
    system: Indexed,
    for_netplay: bool,
    for_achievements: bool,
    is_any_open: bool,
) -> Option<bool> {
    let is_shown = for_netplay && system.has_netplay || for_achievements && system.has_achievements;
    is_shown.then_some(system.has_platform && (system.is_open || !is_any_open))
}

/// The time zone that the page chooses: the current one if it is available, Europe/Paris otherwise.
pub fn timezone_selected<'a>(current: &'a [u8], available: &[&[u8]]) -> &'a [u8] {
    if current.is_empty() || !available.contains(&current) {
        b"Europe/Paris"
    } else {
        current
    }
}

/// A choice of a page, with its translated label.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct NamedChoice {
    pub label: Label,
    pub value: &'static str,
}

const POWER_SAVERS: [NamedChoice; 4] = [
    NamedChoice {
        label: tr("DISABLED"),
        value: "disabled",
    },
    NamedChoice {
        label: tr("DEFAULT"),
        value: "default",
    },
    NamedChoice {
        label: tr("ENHANCED"),
        value: "enhanced",
    },
    NamedChoice {
        label: tr("INSTANT"),
        value: "instant",
    },
];

/// The choices of the power saving mode, and the one that is selected. A value that is not in the list leaves none
/// selected, as addRange did.
pub fn power_saver_choices(current: &[u8]) -> Vec<(NamedChoice, bool)> {
    POWER_SAVERS
        .iter()
        .map(|choice| (*choice, choice.value.as_bytes() == current))
        .collect()
}

/// Choosing instant power saving turns the sounds off, unless they were already on instant.
pub fn power_saver_turns_sounds_off(current: &[u8], selected: &[u8]) -> bool {
    current != b"instant" && selected == b"instant"
}

/// Only Basic and Full are applied at once: the other modes ask for the code before locking the interface.
pub fn ui_mode_needs_confirmation(selected: &[u8]) -> bool {
    !matches!(selected, b"Basic" | b"Full")
}

/// Leaving the kid mode is immediate from Basic: the other modes ask for the code.
pub fn exit_kid_mode_direct(mode: &[u8]) -> bool {
    mode == b"Basic"
}

const LOG_LEVELS: [NamedChoice; 5] = [
    NamedChoice {
        label: tr("default"),
        value: "default",
    },
    NamedChoice {
        label: tr("disabled"),
        value: "disabled",
    },
    NamedChoice {
        label: tr("warning"),
        value: "warning",
    },
    NamedChoice {
        label: tr("error"),
        value: "error",
    },
    NamedChoice {
        label: tr("debug"),
        value: "debug",
    },
];

/// The log level to show: an empty setting is the default one.
pub fn log_level_current(setting: &[u8]) -> &[u8] {
    if setting.is_empty() {
        b"default"
    } else {
        setting
    }
}

/// The value of the setting for a chosen level: the default level is kept as an empty string.
pub fn log_level_setting(selected: &[u8]) -> &[u8] {
    if selected == b"default" {
        b""
    } else {
        selected
    }
}

pub fn log_level_choices(current_setting: &[u8]) -> Vec<(NamedChoice, bool)> {
    let current = log_level_current(current_setting);
    LOG_LEVELS
        .iter()
        .map(|choice| (*choice, choice.value.as_bytes() == current))
        .collect()
}

/// The suffix of the label of a brightness device: only the devices after the first have their number.
pub fn brightness_suffix(number: usize) -> Vec<u8> {
    if number > 1 {
        format!(" {number}").into_bytes()
    } else {
        Vec::new()
    }
}

/// The setting that keeps the brightness of a device.
pub fn brightness_setting(number: usize) -> Vec<u8> {
    if number > 1 {
        format!("display.brightness{number}").into_bytes()
    } else {
        b"display.brightness".to_vec()
    }
}

/// The name of a game started by ES at startup: its file name without extension, then the folder it is in.
pub fn boot_game_label(path: &[u8]) -> Vec<u8> {
    let folder = parent(path);
    [stem(path), b" [", stem(folder), b"]"].concat()
}

/// The RetroAchievements entry of the game settings: the account is configured, and the menu is not hidden.
pub fn game_achievements_entry_shown(global_on: bool, menu_item: bool, has_username: bool) -> bool {
    global_on && !menu_item && has_username
}

/// The controllers are configured automatically unless a global option already does it, and only if some system has
/// compatible cores.
pub fn autoconfig_controllers_shown(has_global_option: bool, any_compatible: bool) -> bool {
    !has_global_option && any_compatible
}

/// A system has its own page of advanced configuration unless it is a collection, is not a game system, is ignored, or has
/// nothing to configure.
pub fn system_configuration_shown(
    is_collection: bool,
    is_game_system: bool,
    ignore_platform: bool,
    has_features: bool,
    has_emulator_selection: bool,
) -> bool {
    !is_collection && is_game_system && !ignore_platform && (has_features || has_emulator_selection)
}

/// A system is in the emulator settings page when it has a choice of emulator or of core.
pub fn emulator_settings_shown(
    is_collection: bool,
    emulator_count: usize,
    first_core_count: usize,
) -> bool {
    !is_collection && emulator_count != 0 && !(emulator_count == 1 && first_core_count <= 1)
}

/// The decorations are those of RetroArch, or the standalone bezels when they are enabled.
pub fn decorations_available(
    is_retroarch: bool,
    retroarch_supported: bool,
    is_standalone_bezel: bool,
    bezel_enabled: bool,
) -> bool {
    if is_retroarch {
        retroarch_supported
    } else {
        is_standalone_bezel && bezel_enabled
    }
}

/// The choices of the update channel, and the one that is selected.
pub fn update_channel_choices(current: &[u8]) -> Vec<(NamedChoice, bool)> {
    const CHANNELS: [NamedChoice; 2] = [
        NamedChoice {
            label: tr("STABLE"),
            value: "stable",
        },
        NamedChoice {
            label: tr("BETA"),
            value: "beta",
        },
    ];
    CHANNELS
        .iter()
        .map(|choice| (*choice, choice.value.as_bytes() == current))
        .collect()
}

/// Whether the emulator is RetroArch, by its name in the settings.
pub fn is_retroarch_emulator(emulator: &[u8]) -> bool {
    matches!(emulator, b"libretro" | b"retroarch")
}

/// Whether the emulator draws its own bezels.
pub fn is_standalone_bezel_emulator(emulator: &[u8]) -> bool {
    matches!(emulator, b"pcsx2" | b"dolphin" | b"duckstation")
}

/// Whether an option of the features page offers the decorations of the emulator. The bezel backend is only asked
/// when the emulator is one that has standalone bezels.
pub fn feature_decorations_shown_with(
    emulator: &[u8],
    is_global: bool,
    bezel_enabled: impl FnOnce() -> bool,
) -> bool {
    is_global
        || is_retroarch_emulator(emulator)
        || (is_standalone_bezel_emulator(emulator) && bezel_enabled())
}

/// Whether an option of the features page offers the decorations of the emulator.
pub fn feature_decorations_shown(emulator: &[u8], is_global: bool, bezel_enabled: bool) -> bool {
    feature_decorations_shown_with(emulator, is_global, || bezel_enabled)
}

/// The code and the label of a line of the keyboard layouts or variants, `code<tab>label`.
pub fn keyboard_entry(entry: &[u8]) -> (&[u8], &[u8]) {
    match entry.iter().position(|byte| *byte == b'\t') {
        Some(tab) => (&entry[..tab], &entry[tab + 1..]),
        None => (entry, entry),
    }
}

/// A line of the choices of a keyboard layout or variant.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct KeyboardEntry<'a> {
    pub code: &'a [u8],
    pub label: &'a [u8],
    pub selected: bool,
}

/// The keyboard layouts offered, with the current one added at the end when the system does not know it.
pub fn keyboard_layouts<'a>(entries: &[&'a [u8]], current: &'a [u8]) -> Vec<KeyboardEntry<'a>> {
    let mut found = false;
    let mut choices: Vec<KeyboardEntry<'a>> = entries
        .iter()
        .map(|entry| {
            let (code, label) = keyboard_entry(entry);
            found |= code == current;
            KeyboardEntry {
                code,
                label,
                selected: code == current,
            }
        })
        .collect();
    if !found {
        choices.push(KeyboardEntry {
            code: current,
            label: current,
            selected: true,
        });
    }
    choices
}

/// The choices of the variants of a layout. NONE is selected when the selected variant is not one of them.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct KeyboardVariants<'a> {
    pub none_selected: bool,
    pub entries: Vec<KeyboardEntry<'a>>,
}

pub fn keyboard_variants<'a>(entries: &[&'a [u8]], selected: &[u8]) -> KeyboardVariants<'a> {
    let found = entries
        .iter()
        .any(|entry| keyboard_entry(entry).0 == selected);
    let entries = entries
        .iter()
        .map(|entry| {
            let (code, label) = keyboard_entry(entry);
            KeyboardEntry {
                code,
                label,
                selected: found && code == selected,
            }
        })
        .collect();
    KeyboardVariants {
        none_selected: !found,
        entries,
    }
}

/// Whether a change of the keyboard layout or variant must be applied.
pub fn keyboard_changed(
    layout: &[u8],
    variant: &[u8],
    current_layout: &[u8],
    current_variant: &[u8],
) -> bool {
    layout != current_layout || variant != current_variant
}

/// Whether an entry of a list that starts with AUTO is selected: the first matching value, or AUTO when none matches.
/// `place` is -1 for AUTO, or the index in `values`.
pub fn auto_choice_selected(values: &[&[u8]], current: &[u8], place: i32) -> bool {
    let any_matches = values.iter().any(|value| *value == current);
    if any_matches {
        place >= 0
            && values
                .get(place as usize)
                .is_some_and(|value| *value == current)
    } else {
        place == -1
    }
}

/// An emulator of the page of a system or a game, and its cores.
pub struct EmulatorChoice<'a> {
    pub name: &'a [u8],
    pub cores: Vec<&'a [u8]>,
}

/// A choice of emulator or core, ready to be added to an option list.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct EmulatorChoiceRow {
    pub label: Vec<u8>,
    pub label_is_translated: bool,
    pub value: Vec<u8>,
    pub is_chosen: bool,
}

/// The choices of emulator and core of a configuration page. The value of a core is `emulator/core`; where the names are
/// the same the label is just the name, otherwise it is `emulator: core name` with the underscores of the core replaced
/// by spaces. AUTO is chosen when nothing matches.
pub fn configuration_emulator_choices(
    emulators: &[EmulatorChoice],
    current_emulator: &[u8],
    current_core: &[u8],
) -> Vec<EmulatorChoiceRow> {
    let mut rows = vec![EmulatorChoiceRow {
        label: b"AUTO".to_vec(),
        label_is_translated: true,
        value: Vec::new(),
        is_chosen: false,
    }];
    for emulator in emulators {
        if emulator.cores.is_empty() {
            rows.push(EmulatorChoiceRow {
                label: emulator.name.to_vec(),
                label_is_translated: false,
                value: emulator.name.to_vec(),
                is_chosen: emulator.name == current_emulator,
            });
            continue;
        }
        for core in &emulator.cores {
            let label = if emulator.name == *core {
                emulator.name.to_vec()
            } else {
                let spaced = core
                    .iter()
                    .map(|byte| if *byte == b'_' { b' ' } else { *byte });
                let mut label = emulator.name.to_vec();
                label.extend_from_slice(b": ");
                label.extend(spaced);
                label
            };
            rows.push(EmulatorChoiceRow {
                label,
                label_is_translated: false,
                value: [emulator.name, b"/", core].concat(),
                is_chosen: emulator.name == current_emulator && *core == current_core,
            });
        }
    }
    let any_chosen = rows.iter().skip(1).any(|row| row.is_chosen);
    rows[0].is_chosen = !any_chosen;
    rows
}

/// A row of a list that starts with AUTO, with the name of a choice.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ChoiceRow<'a> {
    pub label: &'a [u8],
    pub value: &'a [u8],
    pub is_chosen: bool,
    pub is_translated: bool,
}

/// The rows of a list that starts with AUTO: AUTO first, chosen when no value matches, then each value. Duplicate
/// values that match were all chosen.
pub fn auto_choice_rows<'a>(values: &[&'a [u8]], current: &[u8]) -> Vec<ChoiceRow<'a>> {
    let any_matches = values.iter().any(|value| *value == current);
    let mut rows = vec![ChoiceRow {
        label: b"AUTO",
        value: b"",
        is_chosen: !any_matches,
        is_translated: true,
    }];
    for value in values {
        rows.push(ChoiceRow {
            label: value,
            value,
            is_chosen: *value == current,
            is_translated: false,
        });
    }
    rows
}

/// The emulator and the core of a chosen value `emulator/core`. The parts are the ones of the chosen text.
pub fn split_emulator_choice(selected: &[u8]) -> (&[u8], &[u8]) {
    let text = until_zero(selected);
    if text.is_empty() {
        return (b"", b"");
    }
    let mut parts = text.split(|byte| *byte == b'/');
    let emulator = parts.next().unwrap_or_default();
    let core = parts.next().unwrap_or_default();
    (emulator, core)
}

/// The systems whose games the page of the hashes shows: the one of the list of games, or those of its group.
pub fn hash_open_systems(
    is_game_list: bool,
    system_name: Option<&[u8]>,
    is_group: bool,
    children: &[&[u8]],
) -> Vec<Vec<u8>> {
    let Some(name) = system_name.filter(|_| is_game_list) else {
        return Vec::new();
    };
    if !is_group {
        return vec![name.to_vec()];
    }
    children.iter().map(|child| child.to_vec()).collect()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn only_the_open_system_is_checked() {
        let system = Indexed {
            has_netplay: true,
            has_achievements: false,
            has_platform: true,
            is_open: false,
        };
        assert_eq!(index(system, true, false, false), Some(true));
        assert_eq!(index(system, true, true, true), Some(false));
        assert_eq!(index(system, false, true, false), None);
        let open = Indexed {
            is_open: true,
            ..system
        };
        assert_eq!(index(open, true, false, true), Some(true));
        let unknown = Indexed {
            has_platform: false,
            ..open
        };
        assert_eq!(index(unknown, true, false, true), Some(false));
    }

    #[test]
    fn languages_and_aliases() {
        assert_eq!(LANGUAGES.len(), 36);
        assert_eq!(LANGUAGES[0].code, "ar_YE");
        assert!(LANGUAGES[0].is_rtl);
        assert_eq!(LANGUAGES[14].code, "he_IL");
        assert!(LANGUAGES[14].is_rtl);
        assert_eq!(LANGUAGES[35].code, "zh_TW");
        assert!(language_selected(b"fr_FR", b"fr"));
        assert!(language_selected(b"ko_KR", b"ko"));
        assert!(language_selected(b"en_US", b"en"));
        assert!(!language_selected(b"en_GB", b"en"));
        assert!(!language_selected(b"de_DE", b"de"));
    }

    #[test]
    fn sounds() {
        let name = |line: &str| String::from_utf8(sound_name(line.as_bytes())).unwrap();
        assert_eq!(name("sink.1\tSpeakers"), "Speakers");
        assert_eq!(name("sink.1\tHDMI\t2"), "HDMI 2");
        assert_eq!(
            name("card\tbluez_card.00\tHeadset\tHigh quality"),
            "Headset High quality"
        );
        assert_eq!(
            name("card\tbluez_card.00 - Headset"),
            "bluez_card.00 - Headset"
        );
        assert_eq!(name("alone"), "alone");
        assert_eq!(
            (sound_id(b"sink.1\tSpeakers"), sound_id(b"alone")),
            (&b"sink.1"[..], &b"alone"[..])
        );
    }

    #[test]
    fn turned_off() {
        assert_eq!(left_out(&[b"nes", b"snes", b"gba"], &[b"snes"]), b"nes;gba");
        assert!(left_out(&[b"nes"], &[b"nes"]).is_empty());
    }
}

#[cfg(test)]
mod page_choices_tests {
    use super::*;

    #[test]
    fn an_unknown_time_zone_takes_paris() {
        let available: [&[u8]; 3] = [b"Europe/Paris", b"UTC", b"America/New_York"];
        assert_eq!(timezone_selected(b"UTC", &available), b"UTC");
        assert_eq!(timezone_selected(b"", &available), b"Europe/Paris");
        assert_eq!(
            timezone_selected(b"Asia/Tokyo", &available),
            b"Europe/Paris"
        );
        assert_eq!(timezone_selected(b"Europe/Paris", &[]), b"Europe/Paris");
    }

    #[test]
    fn the_power_saver_turns_the_sounds_off_once() {
        let choices = power_saver_choices(b"default");
        assert_eq!(choices.len(), 4);
        assert_eq!(
            choices
                .iter()
                .filter(|(_, is_chosen)| *is_chosen)
                .map(|(choice, _)| choice.value)
                .collect::<Vec<_>>(),
            ["default"]
        );
        assert_eq!(choices[0].0.label.text, "DISABLED");
        assert!(choices[0].0.label.is_translated);
        assert!(power_saver_choices(b"unknown")
            .iter()
            .all(|(_, chosen)| !chosen));
        assert!(power_saver_turns_sounds_off(b"default", b"instant"));
        assert!(!power_saver_turns_sounds_off(b"instant", b"instant"));
        assert!(!power_saver_turns_sounds_off(b"instant", b"enhanced"));
    }

    #[test]
    fn restricted_modes_ask_before_locking_the_interface() {
        assert!(!ui_mode_needs_confirmation(b"Basic"));
        assert!(!ui_mode_needs_confirmation(b"Full"));
        assert!(ui_mode_needs_confirmation(b"Kids"));
        assert!(ui_mode_needs_confirmation(b"Kiosk"));
        assert!(exit_kid_mode_direct(b"Basic"));
        assert!(!exit_kid_mode_direct(b"Full"));
        assert!(!exit_kid_mode_direct(b"Kids"));
    }

    #[test]
    fn the_default_log_level_is_kept_empty() {
        assert_eq!(log_level_current(b""), b"default");
        assert_eq!(log_level_current(b"debug"), b"debug");
        assert_eq!(log_level_setting(b"default"), b"");
        assert_eq!(log_level_setting(b"warning"), b"warning");
        let choices = log_level_choices(b"");
        assert_eq!(choices.len(), 5);
        assert!(choices[0].1);
        assert_eq!(choices[0].0.value, "default");
        let chosen: Vec<&str> = log_level_choices(b"error")
            .into_iter()
            .filter(|(_, chosen)| *chosen)
            .map(|(choice, _)| choice.value)
            .collect();
        assert_eq!(chosen, ["error"]);
    }

    #[test]
    fn brightness_numbers_are_only_for_the_devices_after_the_first() {
        assert_eq!(brightness_suffix(1), b"");
        assert_eq!(brightness_suffix(2), b" 2");
        assert_eq!(brightness_setting(1), b"display.brightness");
        assert_eq!(brightness_setting(3), b"display.brightness3");
    }

    #[test]
    fn the_boot_game_keeps_its_stem_and_the_stem_of_its_folder() {
        assert_eq!(
            boot_game_label(b"/roms/snes/Mario (USA).zip"),
            b"Mario (USA) [snes]"
        );
        assert_eq!(boot_game_label(b"game.rom"), b"game []");
    }

    #[test]
    fn the_pages_show_their_entries_under_the_right_conditions() {
        assert!(game_achievements_entry_shown(true, false, true));
        assert!(!game_achievements_entry_shown(true, true, true));
        assert!(!game_achievements_entry_shown(true, false, false));
        assert!(!game_achievements_entry_shown(false, false, true));

        assert!(autoconfig_controllers_shown(false, true));
        assert!(!autoconfig_controllers_shown(true, true));
        assert!(!autoconfig_controllers_shown(false, false));

        assert!(system_configuration_shown(false, true, false, false, true));
        assert!(!system_configuration_shown(true, true, false, true, true));
        assert!(!system_configuration_shown(false, false, false, true, true));
        assert!(!system_configuration_shown(false, true, true, true, true));
        assert!(!system_configuration_shown(
            false, true, false, false, false
        ));

        assert!(emulator_settings_shown(false, 2, 1));
        assert!(emulator_settings_shown(false, 1, 2));
        assert!(!emulator_settings_shown(true, 2, 1));
        assert!(!emulator_settings_shown(false, 0, 0));
        assert!(!emulator_settings_shown(false, 1, 1));

        assert!(decorations_available(true, true, false, false));
        assert!(!decorations_available(true, false, true, true));
        assert!(decorations_available(false, true, true, true));
        assert!(!decorations_available(false, true, true, false));
        assert!(!decorations_available(false, true, false, true));
    }

    #[test]
    fn a_choice_with_auto_selects_the_current_value_or_auto() {
        let values: [&[u8]; 3] = [b"mame", b"libretro", b"mame"];
        assert!(auto_choice_selected(&values, b"libretro", 1));
        assert!(!auto_choice_selected(&values, b"libretro", -1));
        assert!(!auto_choice_selected(&values, b"libretro", 0));
        // Duplicate emulators were both selected
        assert!(auto_choice_selected(&values, b"mame", 0));
        assert!(auto_choice_selected(&values, b"mame", 2));
        assert!(!auto_choice_selected(&values, b"mame", 1));
        assert!(auto_choice_selected(&values, b"other", -1));
        assert!(!auto_choice_selected(&values, b"other", 0));
        assert!(auto_choice_selected(&[], b"", -1));
        assert!(!auto_choice_selected(&[], b"", 0));
    }

    #[test]
    fn the_configuration_choices_join_emulators_and_cores() {
        let emulators = [
            EmulatorChoice {
                name: b"mame",
                cores: vec![b"mame".as_slice()],
            },
            EmulatorChoice {
                name: b"libretro",
                cores: vec![b"fbneo".as_slice(), b"mame_2003_plus".as_slice()],
            },
            EmulatorChoice {
                name: b"retroarch",
                cores: vec![],
            },
        ];
        let rows = configuration_emulator_choices(&emulators, b"libretro", b"mame_2003_plus");
        assert_eq!(rows.len(), 5);
        assert_eq!(rows[0].label, b"AUTO");
        assert!(rows[0].label_is_translated);
        assert!(!rows[0].is_chosen);
        assert_eq!(rows[1].label, b"mame");
        assert_eq!(rows[1].value, b"mame/mame");
        assert!(!rows[1].label_is_translated);
        assert_eq!(rows[2].label, b"libretro: fbneo");
        assert_eq!(rows[2].value, b"libretro/fbneo");
        assert_eq!(rows[3].label, b"libretro: mame 2003 plus");
        assert_eq!(rows[3].value, b"libretro/mame_2003_plus");
        assert!(rows[3].is_chosen);
        assert_eq!(rows[4].label, b"retroarch");
        assert_eq!(rows[4].value, b"retroarch");

        let none = configuration_emulator_choices(&emulators, b"gone", b"core");
        assert!(none[0].is_chosen);
        assert!(none[1..].iter().all(|row| !row.is_chosen));
        let no_core = configuration_emulator_choices(&emulators, b"libretro", b"gone");
        assert!(no_core[0].is_chosen);

        assert_eq!(
            split_emulator_choice(b"libretro/mame_2003_plus"),
            (&b"libretro"[..], &b"mame_2003_plus"[..])
        );
        assert_eq!(
            split_emulator_choice(b"retroarch"),
            (&b"retroarch"[..], &b""[..])
        );
        assert_eq!(split_emulator_choice(b""), (&b""[..], &b""[..]));
        assert_eq!(split_emulator_choice(b"a/b/c"), (&b"a"[..], &b"b"[..]));
        assert_eq!(split_emulator_choice(b"a/"), (&b"a"[..], &b""[..]));
    }
}

#[cfg(test)]
mod choice_rows_tests {
    use super::*;

    #[test]
    fn a_list_with_auto_chooses_the_value_or_auto() {
        let values: [&[u8]; 3] = [b"mame", b"libretro", b"mame"];
        let rows = auto_choice_rows(&values, b"libretro");
        assert_eq!(rows.len(), 4);
        assert_eq!(rows[0].label, b"AUTO");
        assert!(rows[0].is_translated);
        assert!(!rows[0].is_chosen);
        assert!(rows[2].is_chosen);
        assert!(rows[1..].iter().all(|row| !row.is_translated));
        let selected: Vec<usize> = rows
            .iter()
            .enumerate()
            .filter(|(_, row)| row.is_chosen)
            .map(|(place, _)| place)
            .collect();
        assert_eq!(selected, [2]);

        let duplicates = auto_choice_rows(&values, b"mame");
        let selected: Vec<usize> = duplicates
            .iter()
            .enumerate()
            .filter(|(_, row)| row.is_chosen)
            .map(|(place, _)| place)
            .collect();
        assert_eq!(selected, [1, 3]);

        let none = auto_choice_rows(&values, b"other");
        let selected: Vec<usize> = none
            .iter()
            .enumerate()
            .filter(|(_, row)| row.is_chosen)
            .map(|(place, _)| place)
            .collect();
        assert_eq!(selected, [0]);
        assert!(auto_choice_rows(&[], b"x")[0].is_chosen);
    }
}

#[cfg(test)]
mod hash_choices_tests {
    use super::*;

    #[test]
    fn the_hash_page_opens_the_system_of_the_list_or_its_group() {
        assert!(hash_open_systems(false, Some(b"nes"), false, &[]).is_empty());
        assert!(hash_open_systems(true, None, false, &[]).is_empty());
        assert_eq!(
            hash_open_systems(true, Some(b"nes"), false, &[b"ignored".as_slice()]),
            vec![b"nes".to_vec()]
        );
        assert_eq!(
            hash_open_systems(
                true,
                Some(b"sega"),
                true,
                &[b"megadrive".as_slice(), b"mastersystem"]
            ),
            vec![b"megadrive".to_vec(), b"mastersystem".to_vec()]
        );
        assert!(hash_open_systems(true, Some(b"empty"), true, &[]).is_empty());
    }
}

#[cfg(test)]
mod final_guard_tests {
    use super::*;

    #[test]
    fn the_update_channels_are_offered_with_the_current_one_selected() {
        let channels = update_channel_choices(b"beta");
        assert_eq!(channels.len(), 2);
        assert_eq!(channels[0].0.label.text, "STABLE");
        assert_eq!(channels[0].0.value, "stable");
        assert!(!channels[0].1);
        assert_eq!(channels[1].0.label.text, "BETA");
        assert_eq!(channels[1].0.value, "beta");
        assert!(channels[1].1);
        assert!(channels[0].0.label.is_translated);
        assert!(update_channel_choices(b"")
            .iter()
            .all(|(_, chosen)| !chosen));
        assert!(update_channel_choices(b"unknown")
            .iter()
            .all(|(_, chosen)| !chosen));
    }

    #[test]
    fn the_emulators_are_known_by_their_name() {
        assert!(is_retroarch_emulator(b"libretro"));
        assert!(is_retroarch_emulator(b"retroarch"));
        assert!(!is_retroarch_emulator(b"RetroArch"));
        assert!(!is_retroarch_emulator(b"mame"));
        assert!(is_standalone_bezel_emulator(b"pcsx2"));
        assert!(is_standalone_bezel_emulator(b"dolphin"));
        assert!(is_standalone_bezel_emulator(b"duckstation"));
        assert!(!is_standalone_bezel_emulator(b"retroarch"));

        assert!(feature_decorations_shown(b"mame", true, false));
        assert!(feature_decorations_shown(b"libretro", false, false));
        assert!(feature_decorations_shown(b"retroarch", false, false));
        assert!(feature_decorations_shown(b"dolphin", false, true));
        assert!(!feature_decorations_shown(b"dolphin", false, false));
        assert!(!feature_decorations_shown(b"mame", false, true));

        let mut asked = false;
        assert!(feature_decorations_shown_with(b"mame", true, || {
            asked = true;
            false
        }));
        assert!(!asked);
        assert!(feature_decorations_shown_with(b"retroarch", false, || {
            asked = true;
            false
        }));
        assert!(!asked);
        assert!(!feature_decorations_shown_with(b"pcsx2", false, || {
            asked = true;
            false
        }));
        assert!(asked);
    }

    #[test]
    fn the_keyboard_layouts_and_variants() {
        assert_eq!(keyboard_entry(b"fr\tFrench"), (&b"fr"[..], &b"French"[..]));
        assert_eq!(keyboard_entry(b"us"), (&b"us"[..], &b"us"[..]));
        assert_eq!(keyboard_entry(b"fr\t"), (&b"fr"[..], &b""[..]));
        assert_eq!(keyboard_entry(b""), (&b""[..], &b""[..]));

        let lines: [&[u8]; 2] = [b"az\tAZERTY", b"fr\tFrench"];
        let layouts = keyboard_layouts(&lines, b"fr");
        assert_eq!(layouts.len(), 2);
        assert_eq!(
            layouts[1],
            KeyboardEntry {
                code: b"fr",
                label: b"French",
                selected: true
            }
        );
        assert!(!layouts[0].selected);
        let fallback = keyboard_layouts(&lines, b"de");
        assert_eq!(fallback.len(), 3);
        assert_eq!(
            fallback[2],
            KeyboardEntry {
                code: b"de",
                label: b"de",
                selected: true
            }
        );

        let variants = keyboard_variants(&lines, b"fr");
        assert!(!variants.none_selected);
        assert_eq!(variants.entries.len(), 2);
        assert!(variants.entries[1].selected);
        assert!(!variants.entries[0].selected);
        let none = keyboard_variants(&lines, b"");
        assert!(none.none_selected);
        assert!(none.entries.iter().all(|entry| !entry.selected));
        let unknown = keyboard_variants(&lines, b"gone");
        assert!(unknown.none_selected);
        assert!(keyboard_variants(&[], b"").none_selected);

        assert!(keyboard_changed(b"fr", b"", b"us", b""));
        assert!(keyboard_changed(b"us", b"oss", b"us", b""));
        assert!(!keyboard_changed(b"us", b"", b"us", b""));
    }
}
