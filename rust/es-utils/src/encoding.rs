//! Texts that are not in UTF-8, made so.

/// Any number is accepted, even if no letter has it.
pub fn push_utf8(out: &mut Vec<u8>, letter: u32) {
    let next = |shift: u32| 0x80 | ((letter >> shift) & 0x3F) as u8;
    match letter {
        0..0x80 => out.push(letter as u8),
        0x80..0x800 => out.extend([0xC0 | (letter >> 6) as u8, next(0)]),
        0x800..0x10000 => out.extend([0xE0 | (letter >> 12) as u8, next(6), next(0)]),
        _ => out.extend([0xF0 | (letter >> 18) as u8, next(12), next(6), next(0)]),
    }
}

pub fn from_latin1(data: &[u8]) -> Vec<u8> {
    let mut out = Vec::with_capacity(data.len());
    data.iter()
        .for_each(|byte| push_utf8(&mut out, (*byte).into()));
    out
}

pub fn from_utf32(data: &[u8], read: fn([u8; 4]) -> u32) -> Vec<u8> {
    let mut out = Vec::with_capacity(data.len());
    for unit in data.chunks_exact(4) {
        push_utf8(&mut out, read([unit[0], unit[1], unit[2], unit[3]]));
    }
    out
}

/// Halves of letters alone are left out.
pub fn from_utf16(data: &[u8], read: fn([u8; 2]) -> u16) -> Vec<u8> {
    let units = data.chunks_exact(2).map(|unit| read([unit[0], unit[1]]));
    let mut out = Vec::with_capacity(data.len());
    for letter in char::decode_utf16(units).flatten() {
        push_utf8(&mut out, letter.into());
    }
    out
}
