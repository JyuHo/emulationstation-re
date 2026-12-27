//! The names of the saved states. A pattern of `es_savestates.cfg`, such as `{{romfilename}}.state{{slot}}`, is a text
//! with parts between `{{` and `}}` that change with the game and with the slot.

use crate::text::{replace, until_zero};

/// What a part of a pattern accepts
#[derive(Clone, Copy)]
enum Part<'a> {
    Text(&'a [u8]),
    /// The name of the game, or what replaces it for an emulator
    Name,
    /// Hexadecimal digits, always as many
    Hexadecimal(usize),
    Digits,
    /// Nothing at the end of the name, or digits
    OptionalDigits,
    TwoDigits,
}

/// The parts that hold the name of the game: `replace_game` puts the name in their place
const NAMES: [&str; 9] = [
    "romfilename",
    "gamekey",
    "ps2serial",
    "ps1serial",
    "pspprefix",
    "n64prefix",
    "n64name",
    "3dsprogramid",
    "dolphinid",
];

fn part(name: &[u8]) -> Option<Part<'static>> {
    match name {
        b"3dsprogramid" => Some(Part::Hexadecimal(16)),
        b"crc" => Some(Part::Hexadecimal(8)),
        b"slot" => Some(Part::OptionalDigits),
        b"slot0" => Some(Part::Digits),
        b"slot00" | b"slot2d" => Some(Part::TwoDigits),
        _ => {
            let is_name = NAMES.iter().any(|other| other.as_bytes() == name);
            is_name.then_some(Part::Name)
        }
    }
}

fn find(text: &[u8], what: &[u8]) -> Option<usize> {
    text.windows(what.len()).position(|part| part == what)
}

/// An unknown part is a text, with its braces.
fn parts(pattern: &[u8]) -> Vec<Part<'_>> {
    let mut parts = Vec::new();
    let mut rest = pattern;
    while let Some(start) = find(rest, b"{{") {
        let Some(length) = find(&rest[start + 2..], b"}}") else {
            break;
        };
        let end = start + 2 + length;
        parts.push(Part::Text(&rest[..start]));
        parts.push(part(&rest[start + 2..end]).unwrap_or(Part::Text(&rest[start..end + 2])));
        rest = &rest[end + 2..];
    }
    parts.push(Part::Text(rest));
    parts
}

fn count(text: &[u8], is_right: impl Fn(&u8) -> bool) -> usize {
    text.iter().take_while(|byte| is_right(byte)).count()
}

/// Finds what each part of the pattern is in the text, up to its end. A part takes as much as it can, as long as the
/// ones after it still have their place.
fn matches<'a>(parts: &[Part], text: &'a [u8], found: &mut Vec<&'a [u8]>) -> bool {
    let Some((part, others)) = parts.split_first() else {
        return text.is_empty();
    };
    let digits = count(text, u8::is_ascii_digit);
    let lengths = match *part {
        Part::Text(expected) => {
            let rest = text.strip_prefix(expected);
            return rest.is_some_and(|rest| matches(others, rest, found));
        }
        Part::Name => 0..=count(text, |byte| !b"\r\n".contains(byte)),
        Part::Digits => 1..=digits,
        Part::OptionalDigits => usize::from(!text.is_empty())..=digits,
        Part::TwoDigits if digits >= 2 => 2..=2,
        Part::Hexadecimal(size) if count(text, u8::is_ascii_hexdigit) >= size => size..=size,
        Part::TwoDigits | Part::Hexadecimal(_) => return false,
    };
    lengths.rev().any(|length| {
        found.push(&text[..length]);
        let is_right = matches(others, &text[length..], found);
        if !is_right {
            found.pop();
        }
        is_right
    })
}

/// The whole name, then its parts, if it has the form of the pattern
pub fn read<'a>(pattern: &[u8], name: &'a [u8]) -> Option<Vec<&'a [u8]>> {
    let mut found = vec![name];
    matches(&parts(pattern), name, &mut found).then_some(found)
}

fn replace_part(text: &[u8], part: &str, with: &[u8]) -> Vec<u8> {
    let mut result = Vec::new();
    let add = |piece: &[u8]| result.extend_from_slice(piece);
    let part = format!("{{{{{part}}}}}");
    replace(text, part.as_bytes(), until_zero(with), add);
    result
}

/// Puts the name of a game in a pattern. `checksum` is the one that PCSX2 adds.
pub fn replace_game(pattern: &[u8], game: &[u8], checksum: &[u8]) -> Vec<u8> {
    let replaced = NAMES.iter().fold(pattern.to_vec(), |text, part| {
        replace_part(&text, part, game)
    });
    replace_part(&replaced, "crc", checksum)
}

/// Puts a slot in a pattern. Without slot, it is the state that ES makes when the game ends.
pub fn replace_slot(pattern: &[u8], slot: Option<i32>) -> Vec<u8> {
    let (short, number, long) = match slot {
        None => (".auto".into(), ".auto".into(), ".auto".into()),
        Some(0) => (String::new(), "0".to_string(), "00".to_string()),
        Some(slot) => (slot.to_string(), slot.to_string(), format!("{slot:0>2}")),
    };
    let values = [
        ("slot", &short),
        ("slot0", &number),
        ("slot00", &long),
        ("slot2d", &long),
    ];
    let put =
        |text: Vec<u8>, (part, value): (&str, &String)| replace_part(&text, part, value.as_bytes());
    values.into_iter().fold(pattern.to_vec(), put)
}

#[cfg(test)]
mod tests {
    use super::*;

    fn read_text(pattern: &str, name: &str) -> Option<Vec<String>> {
        let found = read(pattern.as_bytes(), name.as_bytes())?;
        let texts = found[1..].iter();
        Some(
            texts
                .map(|text| String::from_utf8_lossy(text).into_owned())
                .collect(),
        )
    }

    #[test]
    fn parts_of_a_name() {
        let read = |pattern, name| read_text(pattern, name).map(|parts| parts.join("|"));
        let retroarch = "{{romfilename}}.state{{slot}}";
        assert_eq!(read(retroarch, "Game.state").unwrap(), "Game|");
        assert_eq!(
            read(retroarch, "Game.state.state12").unwrap(),
            "Game.state|12"
        );
        assert_eq!(read(retroarch, "Game.state.auto"), None);
        assert_eq!(read(retroarch, "Game.state1.png"), None);
        let pcsx2 = "{{ps2serial}} ({{crc}}).{{slot00}}.p2s";
        let name = "SLUS-21423 (7EA439F5).07.p2s";
        assert_eq!(read(pcsx2, name).unwrap(), "SLUS-21423|7EA439F5|07");
        assert_eq!(read(pcsx2, "SLUS-21423 (7EA439F5).7.p2s"), None);
        assert_eq!(
            read("{{pspprefix}}_{{slot0}}.ppst", "A_1_0.ppst").unwrap(),
            "A_1|0"
        );
        assert_eq!(read("{{other}}{{", "{{other}}{{").unwrap(), "");
    }

    #[test]
    fn name_for_a_game_and_a_slot() {
        let name = |pattern: &str, slot| {
            let pattern = replace_game(pattern.as_bytes(), b"Game", b"CRC");
            String::from_utf8(replace_slot(&pattern, slot)).unwrap()
        };
        assert_eq!(name("{{romfilename}}.state{{slot}}", Some(0)), "Game.state");
        assert_eq!(
            name("{{romfilename}}.state{{slot}}", None),
            "Game.state.auto"
        );
        assert_eq!(
            name("{{gamekey}} ({{crc}}).{{slot00}}", Some(3)),
            "Game (CRC).03"
        );
        assert_eq!(name("{{slot0}}-{{slot2d}}", Some(12)), "12-12");
    }
}
