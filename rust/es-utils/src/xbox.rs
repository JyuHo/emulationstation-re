//! The language in the EEPROM of an Xbox, that xemu keeps in a file. It also has the key of the hard disk: the file
//! must never be lost.

use crate::replace::{replace, Kind};
use std::fs::File;
use std::io::{self, ErrorKind, Read};
use std::path::Path;

const SIZE: usize = 0x100;
const CHECKSUM: usize = 0x60;
const USER_SECTION: std::ops::Range<usize> = 0x64..0xC0;
const LANGUAGE: usize = 0x90;

/// The number of a language for the Xbox. None for an automatic or an unknown one.
pub fn language_code(language: &[u8]) -> Option<u32> {
    const LANGUAGES: [&[u8]; 9] = [
        b"en", b"ja", b"de", b"fr", b"es", b"it", b"ko", b"zh", b"pt",
    ];
    (1..)
        .zip(LANGUAGES)
        .find(|(_, name)| *name == language)
        .map(|(code, _)| code)
}

/// The sum of the numbers of a section, plus what went over 32 bits. The file has its complement.
fn checksum(section: &[u8]) -> u32 {
    let (mut sum, mut carries) = (0_u32, 0_u32);
    for number in section.chunks_exact(4) {
        let (next, is_over) = sum.overflowing_add(
            number
                .iter()
                .rev()
                .fold(0, |value, &byte| (value << 8) | u32::from(byte)),
        );
        sum = next;
        carries += u32::from(is_over);
    }
    carries.wrapping_add(sum)
}

fn patch(eeprom: &mut [u8; SIZE], code: u32) {
    eeprom[LANGUAGE..LANGUAGE + 4].copy_from_slice(&code.to_le_bytes());
    let sum = !checksum(&eeprom[USER_SECTION]);
    eeprom[CHECKSUM..CHECKSUM + 4].copy_from_slice(&sum.to_le_bytes());
}

/// Writes the language in an EEPROM. An error leaves the file as it was.
pub fn set_language(path: &Path, language: &[u8]) -> io::Result<()> {
    let code = language_code(language).ok_or(ErrorKind::InvalidInput)?;
    let mut eeprom = [0; SIZE];
    File::open(path)?.read_exact(&mut eeprom)?;
    patch(&mut eeprom, code);
    replace(path, &eeprom, Kind::Usual)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn language_and_checksum() {
        assert_eq!(language_code(b"fr"), Some(4));
        assert_eq!(language_code(b"auto"), None);
        assert_eq!(checksum(&[0xFF, 0xFF, 0xFF, 0xFF, 2, 0, 0, 0]), 2);
        let mut eeprom = [0; SIZE];
        patch(&mut eeprom, 4);
        assert_eq!(eeprom[LANGUAGE], 4);
        assert_eq!(eeprom[CHECKSUM..CHECKSUM + 4], (!4_u32).to_le_bytes());
    }
}
