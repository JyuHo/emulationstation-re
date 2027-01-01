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

/// Replaces the battery of every reading with what ES shows: -1 while charging.
pub fn normalize_pads(pads: &mut [Pad]) {
    for pad in pads {
        pad.battery = pad_battery(pad.status, pad.battery);
    }
}

/// Whether the list of pads changed between two readings, as their hosts keep them (normalized).
pub fn pads_changed(old: &[Pad], new: &[Pad]) -> bool {
    if old.len() != new.len() {
        return true;
    }
    old.iter().zip(new).any(|(old, new)| pad_changed(old, new))
}

/// Normalizes the new reading of the pads, then tells whether the list changed since the old one. The host keeps the
/// normalized reading, so the next call compares two normalized lists.
pub fn update_pads(old: &[Pad], new: &mut [Pad]) -> bool {
    normalize_pads(new);
    pads_changed(old, new)
}

/// Whether the RetroAchievements token has to be checked: the service is enabled and has credentials.
pub fn cheevos_check_enabled(enabled: bool, username: &[u8], password: &[u8]) -> bool {
    enabled && !username.is_empty() && !password.is_empty()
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
    #[test]
    fn lists_of_pads_and_credentials() {
        let other = Pad {
            name: b"Other",
            ..PAD
        };
        assert!(!pads_changed(&[PAD], &[PAD]));
        assert!(pads_changed(&[PAD], &[PAD, PAD]));
        assert!(pads_changed(&[PAD], &[other]));
        let charging = Pad {
            status: b"Charging",
            battery: 80,
            ..PAD
        };
        assert!(pads_changed(&[PAD], &[charging]));
        let charged = Pad { battery: 80, ..PAD };
        assert!(!pads_changed(&[charged], &[PAD]));
        assert!(!cheevos_check_enabled(false, b"u", b"p"));
        assert!(!cheevos_check_enabled(true, b"", b"p"));
        assert!(!cheevos_check_enabled(true, b"u", b""));
        assert!(cheevos_check_enabled(true, b"u", b"p"));
    }

    #[test]
    fn updating_readings_normalizes_them_once() {
        let mut new = [Pad {
            status: b"Charging",
            battery: 80,
            ..PAD
        }];
        let old = [Pad {
            status: b"Charging",
            battery: -1,
            ..PAD
        }];
        assert!(!update_pads(&old, &mut new));
        assert_eq!(new[0].battery, -1);
        // pads_changed compares what the host keeps, without normalizing again
        let raw = Pad {
            status: b"Charging",
            battery: 80,
            ..PAD
        };
        assert!(pads_changed(&old, &[raw]));
        assert!(!pads_changed(&old, &new));

        let mut first = [Pad {
            status: b"Charging",
            battery: 80,
            ..PAD
        }];
        assert!(update_pads(&[], &mut first));
        assert_eq!(first[0].battery, -1);
        let mut second = [Pad {
            status: b"Charging",
            battery: 55,
            ..PAD
        }];
        assert!(!update_pads(&first, &mut second));
        assert_eq!(second[0].battery, -1);
    }
}
