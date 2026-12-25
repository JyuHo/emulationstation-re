//! The first letters of the games of a list, to jump from one to another.

use crate::korean::{is_korean, Korean};
use crate::unicode::Codes;
use std::collections::BTreeSet;

/// The letter of a name: in capitals, or the first consonant of a Korean syllable. None for a Korean vowel alone.
/// Only the first byte counts for the other ones: it puts the Chinese and Japanese names in a few groups.
fn letter(name: &[u8]) -> Option<Vec<u8>> {
    if !is_korean(name, true) {
        return name.first().map(|byte| vec![byte.to_ascii_uppercase()]);
    }
    match Codes::new(name).next().and_then(Korean::new)? {
        Korean::Consonant(letter)
        | Korean::Syllable {
            initial: letter, ..
        } => Some(letter.to_string().into_bytes()),
        Korean::Vowel(_) => None,
    }
}

/// Those of a list, sorted.
pub fn letters(names: &[&[u8]]) -> BTreeSet<Vec<u8>> {
    names.iter().filter_map(|name| letter(name)).collect()
}

/// The first game of the last group with this letter. The names without a letter do not count.
pub fn find(names: &[&[u8]], wanted: &[u8]) -> Option<usize> {
    let games = names
        .iter()
        .enumerate()
        .rev()
        .filter_map(|(game, name)| Some((game, letter(name)?)));
    games
        .skip_while(|(_, letter)| letter != wanted)
        .take_while(|(_, letter)| letter == wanted)
        .last()
        .map(|(game, _)| game)
}

/// The letter some places after the one of a name. The end is followed by the start.
pub fn after(letters: &[&[u8]], name: &[u8], by: i32) -> Option<usize> {
    let current = match letter(name) {
        Some(letter) => letters.iter().position(|other| *other == letter)?,
        None if name.is_empty() || letters.is_empty() => return None,
        None => 0,
    };
    let next = current as i32 + by;
    Some(if next < 0 {
        letters.len() - 1
    } else if next as usize >= letters.len() {
        0
    } else {
        next as usize
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn jumps() {
        let names = [
            "1942", "asterix", "Aladdin", "", "Zelda", "한국", "ㅏ", "하나", "가",
        ]
        .map(str::as_bytes);
        let letters = letters(&names);
        assert_eq!(
            letters,
            ["1", "A", "Z", "ㄱ", "ㅎ"]
                .map(|letter| letter.as_bytes().to_vec())
                .into()
        );
        assert_eq!(
            (
                find(&names, b"A"),
                find(&names, "ㅎ".as_bytes()),
                find(&names, b"B")
            ),
            (Some(1), Some(5), None)
        );

        let letters: Vec<&[u8]> = letters.iter().map(Vec::as_slice).collect();
        let after = |name: &str, by| after(&letters, name.as_bytes(), by);
        assert_eq!(
            (
                after("aa", 1),
                after("1", -1),
                after("히", 1),
                after("B", 1)
            ),
            (Some(2), Some(4), Some(0), None)
        );
        assert_eq!((after("ㅏ", 1), after("", 1)), (Some(1), None));
    }
}
