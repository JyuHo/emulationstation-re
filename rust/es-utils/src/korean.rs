//! Korean letters: finding the first letter of a name, and typing syllables letter by letter.
//!
//! A syllable is one character made of an initial consonant, a vowel, and sometimes a final consonant:
//! 한 is ㅎ, ㅏ and ㄴ. The names below are the usual ones in English for chosung, joongsung and jongsung.

use crate::unicode::Codes;

const INITIALS: [char; 19] = [
    'ㄱ', 'ㄲ', 'ㄴ', 'ㄷ', 'ㄸ', 'ㄹ', 'ㅁ', 'ㅂ', 'ㅃ', 'ㅅ', 'ㅆ', 'ㅇ', 'ㅈ', 'ㅉ', 'ㅊ', 'ㅋ',
    'ㅌ', 'ㅍ', 'ㅎ',
];

const FINALS: [char; 27] = [
    'ㄱ', 'ㄲ', 'ㄳ', 'ㄴ', 'ㄵ', 'ㄶ', 'ㄷ', 'ㄹ', 'ㄺ', 'ㄻ', 'ㄼ', 'ㄽ', 'ㄾ', 'ㄿ', 'ㅀ', 'ㅁ',
    'ㅂ', 'ㅄ', 'ㅅ', 'ㅆ', 'ㅇ', 'ㅈ', 'ㅊ', 'ㅋ', 'ㅌ', 'ㅍ', 'ㅎ',
];

/// Two letters typed one after the other, and the letter they make.
type Pair = (char, char, char);

const CONSONANT_PAIRS: [Pair; 11] = [
    ('ㄱ', 'ㅅ', 'ㄳ'),
    ('ㄴ', 'ㅈ', 'ㄵ'),
    ('ㄴ', 'ㅎ', 'ㄶ'),
    ('ㄹ', 'ㄱ', 'ㄺ'),
    ('ㄹ', 'ㅁ', 'ㄻ'),
    ('ㄹ', 'ㅂ', 'ㄼ'),
    ('ㄹ', 'ㅅ', 'ㄽ'),
    ('ㄹ', 'ㅌ', 'ㄾ'),
    ('ㄹ', 'ㅍ', 'ㄿ'),
    ('ㄹ', 'ㅎ', 'ㅀ'),
    ('ㅂ', 'ㅅ', 'ㅄ'),
];

const VOWEL_PAIRS: [Pair; 7] = [
    ('ㅗ', 'ㅏ', 'ㅘ'),
    ('ㅗ', 'ㅐ', 'ㅙ'),
    ('ㅗ', 'ㅣ', 'ㅚ'),
    ('ㅜ', 'ㅓ', 'ㅝ'),
    ('ㅜ', 'ㅔ', 'ㅞ'),
    ('ㅜ', 'ㅣ', 'ㅟ'),
    ('ㅡ', 'ㅣ', 'ㅢ'),
];

const FIRST_VOWEL: u32 = 'ㅏ' as u32; // the 21 vowels follow each other in Unicode
const VOWELS: u32 = 21;
const FIRST_SYLLABLE: u32 = '가' as u32;

/// A Korean character.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Korean {
    Consonant(char),
    Vowel(char),
    Syllable {
        initial: char,
        vowel: char,
        last: Option<char>,
    },
}

impl Korean {
    /// `None` if the character is not Korean.
    pub fn new(code: u32) -> Option<Korean> {
        let letter = char::from_u32(code)?;
        match letter {
            'ㄱ'..='ㅎ' => Some(Korean::Consonant(letter)),
            'ㅏ'..='ㅣ' => Some(Korean::Vowel(letter)),
            '가'..='힣' => {
                let index = code - FIRST_SYLLABLE;
                let finals = FINALS.len() as u32 + 1; // no final counts as one
                let vowel = char::from_u32(FIRST_VOWEL + index / finals % VOWELS)?;
                let last = (index % finals).checked_sub(1);
                Some(Korean::Syllable {
                    initial: INITIALS[(index / finals / VOWELS) as usize],
                    vowel,
                    last: last.map(|i| FINALS[i as usize]),
                })
            }
            _ => None,
        }
    }
}

/// True if the first character of `text`, or the last one, is Korean.
pub fn is_korean(text: &[u8], first: bool) -> bool {
    let start = if first {
        0
    } else {
        text.iter().rposition(|b| b & 0xc0 != 0x80).unwrap_or(0)
    };
    let code = Codes::new(&text[start..]).next();
    text.len() >= 3 && code.and_then(Korean::new).is_some()
}

/// The syllable made of these letters, if they can make one.
fn syllable(initial: char, vowel: char, last: Option<char>) -> Option<char> {
    let initial = INITIALS.iter().position(|c| *c == initial)? as u32;
    let vowel = u32::from(vowel).checked_sub(FIRST_VOWEL)?;
    let last = match last {
        None => 0,
        Some(last) => FINALS.iter().position(|c| *c == last)? as u32 + 1,
    };
    let finals = FINALS.len() as u32 + 1;
    char::from_u32(FIRST_SYLLABLE + (initial * VOWELS + vowel) * finals + last)
}

fn joined(pairs: &[Pair], first: char, second: char) -> Option<char> {
    let pair = pairs.iter().find(|p| (p.0, p.1) == (first, second))?;
    Some(pair.2)
}

/// The two consonants a final is made of, or none and the final itself.
fn separated(last: char) -> (Option<char>, char) {
    match CONSONANT_PAIRS.iter().find(|pair| pair.2 == last) {
        Some(pair) => (Some(pair.0), pair.1),
        None => (None, last),
    }
}

/// What the character `before` the cursor becomes when `typed` is typed after it: one character if they
/// join, two if not. `None` if `typed` is not a letter.
pub fn type_letter(before: u32, typed: u32) -> Option<String> {
    let before_char = char::from_u32(before)?;
    let joined = match (Korean::new(before)?, Korean::new(typed)?) {
        (_, Korean::Syllable { .. }) => return None,
        (before, Korean::Consonant(typed)) => add_consonant(before, typed),
        (before, Korean::Vowel(typed)) => add_vowel(before, typed),
    };
    joined.or_else(|| Some(String::from_iter([before_char, char::from_u32(typed)?])))
}

fn add_consonant(before: Korean, typed: char) -> Option<String> {
    let character = match before {
        Korean::Consonant(first) => joined(&CONSONANT_PAIRS, first, typed),
        Korean::Vowel(_) => None,
        Korean::Syllable {
            initial,
            vowel,
            last,
        } => {
            let last = match last {
                None => typed,
                Some(last) => joined(&CONSONANT_PAIRS, last, typed)?,
            };
            syllable(initial, vowel, Some(last))
        }
    };
    character.map(String::from)
}

/// A vowel takes the consonant before it to start its own syllable: 한 then ㅏ gives 하나.
fn add_vowel(before: Korean, typed: char) -> Option<String> {
    match before {
        Korean::Consonant(consonant) => {
            let (stays, moves) = separated(consonant);
            let new = syllable(moves, typed, None)?;
            Some(stays.into_iter().chain([new]).collect())
        }
        Korean::Vowel(first) => joined(&VOWEL_PAIRS, first, typed).map(String::from),
        Korean::Syllable {
            initial,
            vowel,
            last: None,
        } => syllable(initial, joined(&VOWEL_PAIRS, vowel, typed)?, None).map(String::from),
        Korean::Syllable {
            initial,
            vowel,
            last: Some(last),
        } => {
            let (stays, moves) = separated(last);
            let first = syllable(initial, vowel, stays)?;
            Some(String::from_iter([first, syllable(moves, typed, None)?]))
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    /// Types letters one by one at the end of a text.
    fn type_all(letters: &str) -> String {
        letters.chars().fold(String::new(), |mut text, letter| {
            let joined = text
                .chars()
                .last()
                .and_then(|before| type_letter(u32::from(before), u32::from(letter)));
            match joined {
                Some(joined) => {
                    text.pop();
                    text + &joined
                }
                None => {
                    text.push(letter);
                    text
                }
            }
        })
    }

    #[test]
    fn typing() {
        assert_eq!(type_all("ㅎㅏㄴㄱㅡㄹ"), "한글");
        assert_eq!(type_all("ㅎㅏㄴㅏ"), "하나");
        assert_eq!(type_all("ㄷㅏㄹㄱ"), "닭");
        assert_eq!(type_all("ㄷㅏㄹㄱㅣ"), "달기");
        assert_eq!(type_all("ㄱㅗㅏ"), "과");
        assert_eq!(type_all("ㄱㅏㄸㅏ"), "가따");
        assert_eq!(type_all("ㄱㅅㅏ"), "ㄱ사");
        assert_eq!(type_all("ㅏㅏ"), "ㅏㅏ");
    }

    #[test]
    fn every_syllable_splits_and_joins() {
        for code in u32::from('가')..=u32::from('힣') {
            let Some(Korean::Syllable {
                initial,
                vowel,
                last,
            }) = Korean::new(code)
            else {
                panic!("{code:x}");
            };
            assert_eq!(syllable(initial, vowel, last), char::from_u32(code));
        }
    }

    #[test]
    fn recognizing() {
        assert!(is_korean("한a".as_bytes(), true));
        assert!(!is_korean("한a".as_bytes(), false));
        assert!(is_korean("aㅎ".as_bytes(), false));
        assert!(!is_korean("日本".as_bytes(), true));
        assert!(!is_korean(b"", true));
        assert!(!is_korean(b"\x80\x80\x80", false));
    }
}
