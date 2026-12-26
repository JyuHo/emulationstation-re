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

#[cfg(test)]
mod tests {
    use super::*;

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
