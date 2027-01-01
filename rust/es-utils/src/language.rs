//! The languages and the region of a game, that the name of its file tells: `Game (Europe) (En,Fr).zip`.

use crate::metadata::{Id, Metadata};
use crate::{case, path, text};

/// The words that tell a language and a region. One of both can be empty.
struct Tag {
    words: &'static [&'static str],
    language: &'static str,
    region: &'static str,
}

const fn tag(words: &'static [&'static str], language: &'static str, region: &'static str) -> Tag {
    Tag {
        words,
        language,
        region,
    }
}

const TAGS: [Tag; 22] = [
    tag(&["usa", "us", "u"], "en", "us"),
    tag(&["europe", "eu", "e", "ue", "euro"], "", "eu"),
    tag(&["w", "wor", "world"], "en", "wr"),
    tag(&["uk", "gb"], "en", "eu"),
    tag(&["es", "spain", "s"], "es", "eu"),
    tag(&["fr", "france", "fre", "french", "f"], "fr", "eu"),
    tag(&["de", "germany", "d"], "de", "eu"),
    tag(&["it", "italy", "i"], "it", "eu"),
    tag(&["nl", "netherlands"], "nl", "eu"),
    tag(&["gr", "greece"], "gr", "eu"),
    tag(&["no"], "no", "eu"),
    tag(&["sw", "sweden", "se"], "sw", "eu"),
    tag(&["pt", "portugal"], "pt", "eu"),
    tag(&["pl", "poland"], "pl", "eu"),
    tag(&["en"], "en", ""),
    tag(&["jp", "japan", "ja", "j"], "jp", "jp"),
    tag(&["br", "brazil"], "br", "br"),
    tag(&["ru", "r"], "ru", "ru"),
    tag(&["kr", "korea", "k"], "kr", "kr"),
    tag(
        &["cn", "china", "hong", "kong", "ch", "hk", "as", "tw"],
        "cn",
        "cn",
    ),
    tag(&["canada", "ca", "c", "fc"], "fr", "wr"),
    tag(&["in", "india"], "in", "in"),
];

/// Words that tell the region for sure: another one only replaces it if it is the one of the user.
const SURE_REGIONS: [&str; 10] = [
    "usa", "us", "europe", "eu", "brazil", "br", "japan", "jp", "kr", "korea",
];

/// Systems whose games are japanese if nothing tells otherwise.
const JAPANESE_SYSTEMS: [&[u8]; 10] = [
    b"pc88",
    b"pc98",
    b"pcenginecd",
    b"pcfx",
    b"satellaview",
    b"sg1000",
    b"sufami",
    b"wswan",
    b"wswanc",
    b"x68000",
];

/// The language of the texts when the system names none.
pub const FALLBACK_LANGUAGE: &[u8] = b"en_US";

/// `SystemLocale.cpp`: a locale in which gettext translates nothing.
pub fn is_untranslated(locale: &[u8]) -> bool {
    locale == b"C" || locale == b"POSIX" || locale.starts_with(b"C.")
}

fn before_any<'a>(value: &'a [u8], separators: &[u8]) -> &'a [u8] {
    let end = value
        .iter()
        .position(|byte| separators.contains(byte))
        .unwrap_or(value.len());
    &value[..end]
}

/// The language of the environment on Unix: the first non-empty of `LANGUAGE`, `LC_ALL`,
/// `LC_MESSAGES` and `LANG`, cut at the first of `:`, `.` or `@`. `en_US` when it is empty or untranslated.
pub fn unix_language(language: &[u8], lc_all: &[u8], lc_messages: &[u8], lang: &[u8]) -> Vec<u8> {
    let value = [language, lc_all, lc_messages, lang]
        .into_iter()
        .find(|value| !value.is_empty())
        .unwrap_or_default();
    let value = before_any(value, b":.@");
    if value.is_empty() || is_untranslated(value) {
        FALLBACK_LANGUAGE.to_vec()
    } else {
        value.to_vec()
    }
}

/// The language of Windows: `LANGUAGE` when it is not empty, else the locale of the user with
/// `-` replaced by `_`, cut at the first `:`. `en_US` when it is empty.
pub fn windows_language(language: &[u8], user_locale: &[u8]) -> Vec<u8> {
    let value = if language.is_empty() {
        user_locale
            .iter()
            .map(|byte| if *byte == b'-' { b'_' } else { *byte })
            .collect()
    } else {
        language.to_vec()
    };
    let value = before_any(&value, b":");
    if value.is_empty() {
        FALLBACK_LANGUAGE.to_vec()
    } else {
        value.to_vec()
    }
}

/// The language of the texts: the setting when it is not empty, else the one of the system.
pub fn chosen_language(setting: &[u8], system: &[u8]) -> Vec<u8> {
    if setting.is_empty() {
        system.to_vec()
    } else {
        setting.to_vec()
    }
}

/// `EsLocale::isRTL`: Arabic and Hebrew are written from right to left.
pub fn is_rtl(language: &[u8]) -> bool {
    language.starts_with(b"ar") || language.starts_with(b"he")
}

fn tag_of(word: &[u8]) -> Option<&'static Tag> {
    TAGS.iter()
        .find(|tag| tag.words.iter().any(|other| other.as_bytes() == word))
}

/// The language and the region of the user, from `fr_FR`. The region is the one that games have: `eu`.
fn user(locale: &[u8]) -> (Vec<u8>, Vec<u8>) {
    let Some(end) = locale.iter().position(|byte| *byte == b'_') else {
        return (b"en".to_vec(), Vec::new());
    };
    let language = locale[..end].to_ascii_lowercase();
    let country = locale[end + 1..].to_ascii_lowercase();
    let region = tag_of(&country).map(|tag| tag.region.into());
    (language, region.unwrap_or(country))
}

#[derive(Default)]
pub struct Languages {
    /// Empty if it is unknown.
    pub region: &'static str,
    is_region_sure: bool,
    /// Each one is there once.
    pub languages: Vec<&'static str>,
}

impl Languages {
    /// Reads the parts of a name, in small letters, that are in `()`, in `[]` or between `_`.
    pub fn parse(name: &[u8], locale: &[u8]) -> Self {
        let user = user(locale);
        let mut found = Languages::default();
        for (open, close) in [(b"(", b")"), (b"[", b"]"), (b"_", b"_")] {
            text::extract(name, open, close, false, |part| {
                text::split_any(part, b"_, ", true, |word| found.add(word, &user));
            });
        }
        found
    }

    fn add(&mut self, word: &[u8], user: &(Vec<u8>, Vec<u8>)) {
        // "t-fr": a translation, that replaces the languages of the game; "t+fr" adds one
        let is_only_one = word.windows(2).any(|part| part == b"t-");
        let mut name = Vec::new();
        text::replace(word, b"t+", b"", |piece| name.extend_from_slice(piece));
        let mut word = Vec::new();
        text::replace(&name, b"t-", b"", |piece| word.extend_from_slice(piece));

        let Some(tag) = tag_of(&word) else {
            return;
        };
        if !tag.language.is_empty() {
            if is_only_one {
                self.languages.clear();
            }
            self.add_language(tag.language);
        }
        if !tag.region.is_empty() {
            let is_sure = SURE_REGIONS.iter().any(|other| other.as_bytes() == word);
            self.set_region(tag, is_sure, user);
        }
    }

    fn add_language(&mut self, language: &'static str) {
        if !self.languages.contains(&language) {
            self.languages.push(language);
        }
    }

    fn set_region(&mut self, tag: &Tag, is_sure: bool, (language, region): &(Vec<u8>, Vec<u8>)) {
        if !self.is_region_sure {
            self.region = tag.region;
            self.is_region_sure = is_sure;
            return;
        }
        if !is_sure || self.region.as_bytes() == region {
            return;
        }
        let is_user_european = || {
            let is_user = |tag: &Tag| tag.region == "eu" && tag.language.as_bytes() == language;
            TAGS.iter().any(is_user)
        };
        if tag.region.as_bytes() == region
            || tag.language.as_bytes() == language
            || (tag.language.is_empty() && is_user_european())
        {
            self.region = tag.region;
        }
    }

    /// Gives what the name does not tell, from the system of the game.
    pub fn complete(&mut self, name: &[u8], system: &[u8], is_arcade: bool) {
        let is_japanese = JAPANESE_SYSTEMS.contains(&system)
            || (is_arcade && name.windows(5).any(|part| part == b"j.zip"));
        let (region, language) = if is_japanese {
            ("jp", "jp")
        } else if is_arcade {
            ("us", "en")
        } else if system == b"thomson" {
            ("eu", "fr")
        } else {
            ("", "en")
        };
        if self.region.is_empty() {
            self.region = region;
        }
        if self.languages.is_empty() {
            self.add_language(language);
        }
    }
}

/// The name of a game that [`Languages::parse`] reads, or `None` when the game has no language to read: an empty
/// path, or a file of the image viewer. The file name is in small letters. On an arcade or Neo Geo system whose
/// file is not a Japanese one (`j.zip`), the real name that `MameNames` gives the rom is used when it contains a
/// parenthesis, in small letters too.
pub fn prepare_name(
    rom: &[u8],
    is_image_viewer: bool,
    is_arcade_or_neogeo: bool,
    real_name: impl FnOnce(&[u8]) -> Vec<u8>,
) -> Option<Vec<u8>> {
    if rom.is_empty() || is_image_viewer {
        return None;
    }
    let mut file_name = case::lower(path::file_name(rom));
    if is_arcade_or_neogeo && !file_name.windows(5).any(|part| part == b"j.zip") {
        let real_name = case::lower(&real_name(path::stem(rom)));
        if real_name.contains(&b'(') {
            file_name = real_name;
        }
    }
    Some(file_name)
}

/// Whether `detectLanguageAndRegion` reads the name of a game: an overwrite, or no language and no region yet, and
/// neither a collection nor a folder.
pub fn should_detect_language(
    overwrite: bool,
    metadata: &Metadata,
    is_collection: bool,
    is_folder: bool,
) -> bool {
    if !overwrite
        && (!metadata.get(Id::Language).is_empty() || !metadata.get(Id::Region).is_empty())
    {
        return false;
    }
    !(is_collection || is_folder)
}

/// The name of the flag for languages, separated by `,`, and a region.
pub fn flag(languages: &[u8], region: &[u8], locale: &[u8]) -> Vec<u8> {
    let mut list = Vec::new();
    text::split(languages, b',', false, |language| {
        list.push(language.to_vec());
    });
    let end = locale.iter().position(|byte| *byte == b'_');
    let user = end.map_or(locale.to_vec(), |end| locale[..end].to_ascii_lowercase());
    if !user.is_empty() && user != b"en" && list.contains(&user) {
        return user;
    }

    let is_english = list.first().is_some_and(|language| language == b"en");
    let flag: &[u8] = match (list.len(), region) {
        (0, b"") => b"us",
        (_, b"") if is_english => b"us",
        (1, _) if !is_english => languages,
        (1, b"eu") => b"uk",
        (1, b"jp") => b"us",
        (_, b"") => b"eu",
        _ => region,
    };
    flag.to_vec()
}

#[cfg(test)]
mod tests {
    use super::*;

    fn parse(name: &str, locale: &str) -> (&'static str, String) {
        let found = Languages::parse(name.as_bytes(), locale.as_bytes());
        (found.region, found.languages.join(","))
    }

    #[test]
    fn names() {
        for (name, locale, region, languages) in [
            ("game.zip", "fr_FR", "", ""),
            ("game (usa).zip", "fr_FR", "us", "en"),
            (
                "game (japan, europe) (en,fr).zip",
                "fr_FR",
                "eu",
                "jp,en,fr",
            ),
            ("game (japan, usa).zip", "fr_FR", "jp", "jp,en"),
            ("game (japan, usa).zip", "en_US", "us", "jp,en"),
            ("game (japan) [t-fr].zip", "", "jp", "fr"),
            ("game (japan) [t+fr].zip", "", "jp", "jp,fr"),
            ("game_f_.zip", "", "eu", "fr"),
            ("game (india).zip", "", "in", "in"),
            ("game (v1.1).zip", "", "", ""),
        ] {
            assert_eq!(parse(name, locale), (region, languages.into()), "{name}");
        }
    }

    #[test]
    fn systems() {
        for (name, system, is_arcade, region, language) in [
            ("a.zip", "nes", false, "", "en"),
            ("a.zip", "mame", true, "us", "en"),
            ("aj.zip", "mame", true, "jp", "jp"),
            ("aj.zip", "nes", false, "", "en"),
            ("a.zip", "pc98", false, "jp", "jp"),
            ("a.zip", "pc", false, "", "en"),
            ("a.zip", "thomson", false, "eu", "fr"),
        ] {
            let mut found = Languages::default();
            found.complete(name.as_bytes(), system.as_bytes(), is_arcade);
            assert_eq!((found.region, &*found.languages), (region, &[language][..]));
        }
    }

    #[test]
    fn flags() {
        for (languages, region, locale, expected) in [
            ("", "", "fr_FR", "us"),
            ("en,fr", "eu", "fr_FR", "fr"),
            ("en,fr", "eu", "en_US", "eu"),
            ("en", "eu", "", "uk"),
            ("en", "jp", "", "us"),
            ("de", "jp", "", "de"),
            ("fr,de", "", "", "eu"),
            ("en,de", "", "", "us"),
            ("", "br", "", "br"),
        ] {
            let found = flag(languages.as_bytes(), region.as_bytes(), locale.as_bytes());
            assert_eq!(found, expected.as_bytes(), "{languages} {region}");
        }
    }

    #[test]
    fn system_languages() {
        let unix = |a: &str, b: &str, c: &str, d: &str| {
            String::from_utf8(unix_language(
                a.as_bytes(),
                b.as_bytes(),
                c.as_bytes(),
                d.as_bytes(),
            ))
            .unwrap()
        };
        assert_eq!(unix("", "", "", ""), "en_US");
        assert_eq!(unix("", "", "", "fr_FR.UTF-8"), "fr_FR");
        assert_eq!(unix("", "de_DE@euro", "it_IT", "fr_FR"), "de_DE");
        assert_eq!(unix("", "", "pt_BR.UTF-8", "fr_FR"), "pt_BR");
        assert_eq!(unix("es_ES:en_US.UTF-8", "fr_FR", "", ""), "es_ES");
        assert_eq!(unix("C.UTF-8", "fr_FR", "", ""), "en_US");
        assert_eq!(unix("POSIX", "fr_FR", "", ""), "en_US");
        assert_eq!(unix("C", "fr_FR", "", ""), "en_US");
        assert_eq!(unix(":fr_FR", "fr_FR", "", ""), "en_US");
        assert_eq!(unix("fr-FR", "", "", ""), "fr-FR");

        let windows = |language: &str, user: &str| {
            String::from_utf8(windows_language(language.as_bytes(), user.as_bytes())).unwrap()
        };
        assert_eq!(windows("", ""), "en_US");
        assert_eq!(windows("", "fr-FR"), "fr_FR");
        assert_eq!(windows("", "zh-Hans-CN"), "zh_Hans_CN");
        assert_eq!(windows("", "fr-FR:en"), "fr_FR");
        assert_eq!(windows("fr-FR", "de-DE"), "fr-FR");
        assert_eq!(windows("fr_FR.UTF-8", "de-DE"), "fr_FR.UTF-8");
        assert_eq!(windows(":", "fr-FR"), "en_US");

        assert_eq!(chosen_language(b"", b"fr_FR"), b"fr_FR");
        assert_eq!(chosen_language(b"de_DE", b"fr_FR"), b"de_DE");
        for (language, expected) in [
            ("ar", true),
            ("ar_SA", true),
            ("he_IL", true),
            ("fr_FR", false),
            ("", false),
            ("xar", false),
            ("AR_SA", false),
        ] {
            assert_eq!(is_rtl(language.as_bytes()), expected, "{language}");
        }
        for (locale, expected) in [
            ("C", true),
            ("POSIX", true),
            ("C.UTF-8", true),
            ("C.", true),
            ("c", false),
            ("POSIX.1", false),
            ("fr_FR", false),
        ] {
            assert_eq!(is_untranslated(locale.as_bytes()), expected, "{locale}");
        }
    }

    #[test]
    fn names_are_prepared_for_the_parser() {
        let no_real = |_: &[u8]| -> Vec<u8> { panic!("no lookup expected") };
        assert_eq!(prepare_name(b"", false, false, no_real), None);
        assert_eq!(
            prepare_name(b"/roms/snes/Game (USA).zip", true, false, no_real),
            None
        );
        assert_eq!(
            prepare_name(b"/roms/snes/Game (USA).zip", false, false, no_real).unwrap(),
            b"game (usa).zip"
        );
        assert_eq!(
            prepare_name(b"/roms/snes/Game (Europe).ZIP", false, false, no_real).unwrap(),
            b"game (europe).zip"
        );

        // Arcade and Neo Geo ask MameNames unless the file name ends in j.zip (case-insensitively, after lowering).
        let calls = std::cell::Cell::new(0);
        let real = |stem: &[u8]| -> Vec<u8> {
            calls.set(calls.get() + 1);
            match stem {
                b"sf2" => b"Street Fighter (World)".to_vec(),
                b"no_paren" => b"No Parenthesis".to_vec(),
                b"empty" => Vec::new(),
                _ => panic!("unexpected stem"),
            }
        };
        assert_eq!(
            prepare_name(b"/roms/mame/sf2.zip", false, true, real).unwrap(),
            b"street fighter (world)"
        );
        assert_eq!(calls.get(), 1);
        assert_eq!(
            prepare_name(b"/roms/mame/no_paren.zip", false, true, real).unwrap(),
            b"no_paren.zip"
        );
        assert_eq!(
            prepare_name(b"/roms/mame/empty.zip", false, true, real).unwrap(),
            b"empty.zip"
        );
        calls.set(0);
        assert_eq!(
            prepare_name(b"/roms/mame/GameJ.ZIP", false, true, real).unwrap(),
            b"gamej.zip"
        );
        assert_eq!(calls.get(), 0);
        assert_eq!(
            prepare_name(b"/roms/mame/sf2j.zip", false, true, real).unwrap(),
            b"sf2j.zip"
        );
        assert_eq!(calls.get(), 0);
        // A path with a j.zip in a folder: the old search is on the file name only.
        assert_eq!(
            prepare_name(b"/roms/j.zip/sf2.zip", false, true, real).unwrap(),
            b"street fighter (world)"
        );
        // Not arcade: no MameNames lookup.
        calls.set(0);
        assert_eq!(
            prepare_name(b"/roms/snes/sf2.zip", false, false, real).unwrap(),
            b"sf2.zip"
        );
        assert_eq!(calls.get(), 0);
    }

    #[test]
    fn language_detection_is_skipped_for_collections_and_folders() {
        let empty = Metadata::default();
        assert!(should_detect_language(false, &empty, false, false));
        assert!(!should_detect_language(false, &empty, true, false));
        assert!(!should_detect_language(false, &empty, false, true));
        assert!(!should_detect_language(true, &empty, true, true));
        assert!(!should_detect_language(true, &empty, false, true));

        let mut filled = Metadata::default();
        filled.set(Id::Language, b"en", None, b"");
        assert!(!should_detect_language(false, &filled, false, false));
        assert!(should_detect_language(true, &filled, false, false));
        let mut region = Metadata::default();
        region.set(Id::Region, b"us", None, b"");
        assert!(!should_detect_language(false, &region, false, false));
    }
}
