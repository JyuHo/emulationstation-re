//! The checks that the network thread repeats: the battery of the pads, the token of RetroAchievements.

/// A pad as the watcher saw it.
pub struct Pad<'a> {
    pub id: i32,
    pub name: &'a [u8],
    pub device: &'a [u8],
    pub status: &'a [u8],
    pub path: &'a [u8],
    pub battery: i32,
}

/// A charging pad reports -1 for its battery.
pub fn pad_battery(status: &[u8], battery: i32) -> i32 {
    if status == b"Charging" {
        -1
    } else {
        battery
    }
}

/// Whether anything the watcher shows changed between two readings.
pub fn pad_changed(old: &Pad, new: &Pad) -> bool {
    old.id != new.id
        || old.name != new.name
        || old.device != new.device
        || old.status != new.status
        || old.path != new.path
        || old.battery != new.battery
}

/// Whether a tested account gave a new token to save.
pub fn token_changed(token: &[u8], saved: &[u8]) -> bool {
    token != saved
}

#[cfg(test)]
mod tests {
    use super::*;

    const PAD: Pad = Pad {
        id: 1,
        name: b"Pad",
        device: b"dev",
        status: b"Discharging",
        path: b"/dev/input/event0",
        battery: 80,
    };

    #[test]
    fn battery_of_a_charging_pad() {
        assert_eq!(pad_battery(b"Charging", 80), -1);
        assert_eq!(pad_battery(b"Discharging", 80), 80);
        assert_eq!(pad_battery(b"", 0), 0);
    }

    #[test]
    fn pad_changes_as_detected() {
        let same = Pad { ..PAD };
        assert!(!pad_changed(&PAD, &same));
        assert!(pad_changed(&PAD, &Pad { id: 2, ..PAD }));
        assert!(pad_changed(
            &PAD,
            &Pad {
                name: b"Other",
                ..PAD
            }
        ));
        assert!(pad_changed(
            &PAD,
            &Pad {
                device: b"x",
                ..PAD
            }
        ));
        assert!(pad_changed(
            &PAD,
            &Pad {
                status: b"Charging",
                ..PAD
            }
        ));
        assert!(pad_changed(&PAD, &Pad { path: b"/x", ..PAD }));
        assert!(pad_changed(&PAD, &Pad { battery: 0, ..PAD }));
    }

    #[test]
    fn tokens() {
        assert!(!token_changed(b"abc", b"abc"));
        assert!(token_changed(b"abc", b"abd"));
        assert!(token_changed(b"abc", b""));
        assert!(!token_changed(b"", b""));
    }
}
