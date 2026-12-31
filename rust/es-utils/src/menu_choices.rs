//! The names of some choices of the menus, and the lists of what the user turned off.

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
