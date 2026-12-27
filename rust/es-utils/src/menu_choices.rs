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

/// A system in the page that indexes the games.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct Indexed {
    pub has_netplay: bool,
    pub has_achievements: bool,
    /// ES knows which machine it is.
    pub has_platform: bool,
    /// The user was in its list of games, or in the one of its group.
    pub is_open: bool,
}

/// Whether a system is in the page, and if it is checked. The page is the one of NetPlay, of the achievements, or both.
/// `is_any_open`: the user comes from the list of a system, that is then the only one checked.
pub fn index(
    system: Indexed,
    for_netplay: bool,
    for_achievements: bool,
    is_any_open: bool,
) -> Option<bool> {
    let is_shown = for_netplay && system.has_netplay || for_achievements && system.has_achievements;
    is_shown.then_some(system.has_platform && (system.is_open || !is_any_open))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn only_the_open_system_is_checked() {
        let system = Indexed {
            has_netplay: true,
            has_achievements: false,
            has_platform: true,
            is_open: false,
        };
        assert_eq!(index(system, true, false, false), Some(true));
        assert_eq!(index(system, true, true, true), Some(false));
        assert_eq!(index(system, false, true, false), None);
        let open = Indexed {
            is_open: true,
            ..system
        };
        assert_eq!(index(open, true, false, true), Some(true));
        let unknown = Indexed {
            has_platform: false,
            ..open
        };
        assert_eq!(index(unknown, true, false, true), Some(false));
    }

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
