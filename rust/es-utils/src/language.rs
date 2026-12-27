//! The languages and the region of a game, that the name of its file tells: `Game (Europe) (En,Fr).zip`.

use crate::text;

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
}
