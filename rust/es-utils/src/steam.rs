//! The titles, the languages and the searches of the Steam store.

use crate::json::Json;
use crate::json_view::View;
use crate::text::{find, replace, trim};

fn parse_id(text: &[u8]) -> u32 {
    let is_number = text.len() <= 10 && text.iter().all(u8::is_ascii_digit);
    let number = std::str::from_utf8(text).ok().filter(|_| is_number);
    number.and_then(|number| number.parse().ok()).unwrap_or(0)
}

/// The app that a file starts: `1245620.steam`, or a file with the number or `steam://rungameid/<number>`. 0 when there
/// is none: a game that is not from Steam has a number of 64 bits.
pub fn app_id(stem: &[u8], content: &[u8]) -> u32 {
    let id = parse_id(stem);
    if id != 0 {
        return id;
    }
    for start in ["steam://rungameid/", "steam://run/", "-applaunch "] {
        if let Some(position) = find(content, start.as_bytes(), 0) {
            let id = &content[position + start.len()..];
            let count = id.iter().take_while(|byte| byte.is_ascii_digit()).count();
            return parse_id(&id[..count]);
        }
    }
    parse_id(trim(content))
}

/// `fr_FR` gives `french`. English for a language that Steam does not have.
pub fn language(locale: &[u8]) -> &'static str {
    #[rustfmt::skip]
    const LANGUAGES: [(&str, &str); 27] = [
        ("ar", "arabic"), ("cs", "czech"), ("de", "german"), ("el", "greek"), ("es", "spanish"), ("es_MX", "latam"),
        ("fi", "finnish"), ("fr", "french"), ("hu", "hungarian"), ("id", "indonesian"), ("it", "italian"),
        ("ja", "japanese"), ("ko", "koreana"), ("nb", "norwegian"), ("nl", "dutch"), ("nn", "norwegian"),
        ("pl", "polish"), ("pt", "portuguese"), ("pt_BR", "brazilian"), ("ro", "romanian"), ("ru", "russian"),
        ("sv", "swedish"), ("tr", "turkish"), ("uk", "ukrainian"), ("vi", "vietnamese"), ("zh", "schinese"),
        ("zh_TW", "tchinese"),
    ];
    let find = |name: &[u8]| {
        LANGUAGES
            .iter()
            .find(|(locale, _)| locale.as_bytes() == name)
    };
    let short = locale
        .split(|&byte| byte == b'_')
        .next()
        .unwrap_or_default();
    find(&locale[..locale.len().min(5)])
        .or_else(|| find(short))
        .map_or("english", |(_, language)| language)
}

/// The words of a title, in lowercase, with the Roman numerals as numbers
fn title_words(title: &[u8]) -> Vec<Vec<u8>> {
    const NUMERALS: [&[u8]; 9] = [
        b"ii", b"iii", b"iv", b"v", b"vi", b"vii", b"viii", b"ix", b"x",
    ];
    // (TM), (R) and the apostrophes do not separate words; the dashes and the space that keeps words together do
    let marks = ["\u{2122}", "\u{AE}", "\u{2019}", "'"].map(|mark| (mark, ""));
    let separators = ["\u{2013}", "\u{2014}", "\u{A0}"].map(|mark| (mark, " "));
    let mut title = title.to_vec();
    for (what, with) in marks.iter().chain(&separators) {
        let mut out = Vec::with_capacity(title.len());
        replace(&title, what.as_bytes(), with.as_bytes(), |piece| {
            out.extend(piece)
        });
        title = out;
    }

    let mut words = Vec::new();
    let is_separator = |byte: &u8| byte.is_ascii() && !byte.is_ascii_alphanumeric();
    for piece in title.split_inclusive(is_separator) {
        let word = piece.strip_suffix(b"&").unwrap_or(piece);
        let end = word.iter().position(is_separator).unwrap_or(word.len());
        let word = word[..end].to_ascii_lowercase();
        if let Some(number) = NUMERALS.iter().position(|numeral| *numeral == word) {
            words.push((number + 2).to_string().into_bytes());
        } else if !word.is_empty() {
            words.push(word);
        }
        if piece.ends_with(b"&") {
            words.push(b"and".to_vec());
        }
    }
    words
}

/// Whether both titles are the same game. The case, the punctuation, the Roman numerals and the names of editions do
/// not count; any other word does.
pub fn is_same_title(left: &[u8], right: &[u8]) -> bool {
    #[rustfmt::skip]
    const EDITION: [&[u8]; 19] = [
        b"anniversary", b"complete", b"cut", b"definitive", b"deluxe", b"directors", b"edition", b"enhanced", b"final",
        b"game", b"gold", b"goty", b"hd", b"of", b"remastered", b"special", b"the", b"ultimate", b"year",
    ];
    let words = |title| {
        let mut words = title_words(title);
        while words.len() > 1
            && words
                .last()
                .is_some_and(|word| EDITION.contains(&&word[..]))
        {
            words.pop();
        }
        words
    };
    let (left, right) = (words(left), words(right));
    !left.is_empty() && left == right
}

/// The results with the right title, then the others when a person is going to choose
pub fn choose<T>(results: Vec<(bool, T)>, keeps_others: bool, count: usize) -> Vec<T> {
    let (same, others): (Vec<_>, Vec<_>) = results.into_iter().partition(|(is_same, _)| *is_same);
    let others = others.into_iter().filter(|_| keeps_others);
    let results = same.into_iter().chain(others).take(count);
    results.map(|(_, result)| result).collect()
}

/// The apps of the answer to a search
pub fn search(json: &[u8], title: &[u8], keeps_others: bool, count: usize) -> Vec<u32> {
    let Ok(json) = Json::parse(json) else {
        return Vec::new();
    };
    let apps = View::root(&json).get("items").items().filter_map(|item| {
        let id = item.get("id").integer().filter(|&id: &u32| id != 0)?;
        let is_same = is_same_title(title, item.get("name").text());
        (item.get("type").text() == b"app").then_some((is_same, id))
    });
    choose(apps.collect(), keeps_others, count)
}

/// The question that asks the store to describe these apps
pub fn items_request(ids: &[u32], language: &str) -> String {
    let ids: Vec<_> = ids.iter().map(|id| format!("{{\"appid\":{id}}}")).collect();
    format!(
        "{{\"ids\":[{}],\"context\":{{\"language\":\"{language}\",\"country_code\":\"US\"}},\
         \"data_request\":{{\"include_assets\":true,\"include_release\":true,\"include_trailers\":true,\
         \"include_basic_info\":true,\"include_screenshots\":true,\"include_reviews\":true,\
         \"include_tag_count\":20}}}}",
        ids.join(",")
    )
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn launchers() {
        assert_eq!(app_id(b"620", b""), 620);
        assert_eq!(app_id(b"Portal 2", b" 620\n"), 620);
        assert_eq!(
            app_id(b"a", b"Exec=steam steam://rungameid/620\nIcon=1"),
            620
        );
        assert_eq!(app_id(b"a", b"steam://rungameid/13835058055282163712"), 0);
        assert_eq!(app_id(b"4294967296", b""), 0);
    }

    #[test]
    fn titles() {
        let is_same = |left: &str, right: &str| is_same_title(left.as_bytes(), right.as_bytes());
        assert!(is_same(
            "The Witcher 3 Wild Hunt",
            "The Witcher® 3: Wild Hunt — Remastered"
        ));
        assert!(is_same(
            "Ori & the Blind Forest",
            "ORI and the Blind Forest: Definitive Edition"
        ));
        assert!(is_same("Baldur's Gate III", "Baldur’s Gate 3"));
        assert!(!is_same("Portal", "Portal 2"));
        assert!(!is_same("", ""));
        assert_eq!(language(b"pt_BR"), "brazilian");
        assert_eq!(language(b"fr_CA"), "french");
    }
}
