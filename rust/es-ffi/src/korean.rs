//! Korean letters.

use crate::text::{sink, Append, Text};
use es_utils::korean::{self, Korean};
use std::ffi::{c_char, c_void};

/// The letters from U+3131 to U+3163, each as a C string: four bytes with the zero.
const LETTERS: &str = "ㄱ\0ㄲ\0ㄳ\0ㄴ\0ㄵ\0ㄶ\0ㄷ\0ㄸ\0ㄹ\0ㄺ\0ㄻ\0ㄼ\0ㄽ\0ㄾ\0ㄿ\0ㅀ\0ㅁ\0\
     ㅂ\0ㅃ\0ㅄ\0ㅅ\0ㅆ\0ㅇ\0ㅈ\0ㅉ\0ㅊ\0ㅋ\0ㅌ\0ㅍ\0ㅎ\0ㅏ\0ㅐ\0ㅑ\0ㅒ\0\
     ㅓ\0ㅔ\0ㅕ\0ㅖ\0ㅗ\0ㅘ\0ㅙ\0ㅚ\0ㅛ\0ㅜ\0ㅝ\0ㅞ\0ㅟ\0ㅠ\0ㅡ\0ㅢ\0ㅣ\0";

/// The letters of a character, as C strings that are never freed. Null for those it does not have.
#[repr(C)]
pub struct KoreanLetters {
    initial: *const c_char,
    vowel: *const c_char,
    last: *const c_char,
}

fn c_letter(letter: char) -> *const c_char {
    let index = (u32::from(letter) - u32::from('ㄱ')) as usize * 4;
    LETTERS[index..].as_ptr().cast()
}

#[no_mangle]
pub extern "C" fn es_korean_letters(code: u32) -> KoreanLetters {
    let (initial, vowel, last) = match Korean::new(code) {
        None => (None, None, None),
        Some(Korean::Consonant(letter)) => (Some(letter), None, None),
        Some(Korean::Vowel(letter)) => (None, Some(letter), None),
        Some(Korean::Syllable {
            initial,
            vowel,
            last,
        }) => (Some(initial), Some(vowel), last),
    };
    let pointer = |letter: Option<char>| letter.map_or(std::ptr::null(), c_letter);
    KoreanLetters {
        initial: pointer(initial),
        vowel: pointer(vowel),
        last: pointer(last),
    }
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_text_is_korean(text: Text, first: bool) -> bool {
    // SAFETY: guaranteed by the caller
    korean::is_korean(unsafe { text.get() }, first)
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_korean_type(
    before: u32,
    typed: u32,
    out: *mut c_void,
    append: Append,
) -> bool {
    let Some(text) = korean::type_letter(before, typed) else {
        return false;
    };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(text.as_bytes()) };
    true
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn letters_are_in_order() {
        assert_eq!(LETTERS.len(), 51 * 4);
        for (i, letter) in ('ㄱ'..='ㅣ').enumerate() {
            assert_eq!(LETTERS[i * 4..].chars().next(), Some(letter));
            assert_eq!(LETTERS.as_bytes()[i * 4 + 3], 0);
        }
    }
}
