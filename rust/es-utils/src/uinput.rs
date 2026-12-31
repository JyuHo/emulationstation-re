//! The virtual keyboard that sends the key shortcuts that load and save states.

/// Linux key codes of the keys that the shortcuts use.
pub const KEY_LEFTCTRL: i32 = 29;
pub const KEY_LEFTSHIFT: i32 = 42;
pub const KEY_F1: i32 = 59;
pub const KEY_F12: i32 = 88;

/// A key event and the time to wait after it, in microseconds.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct Step {
    pub code: i32,
    pub value: i32,
    pub delay_us: u32,
}

/// The keys that the virtual keyboard declares. The loops keep the numeric ranges of the original code.
pub fn key_bits() -> Vec<i32> {
    let mut keys = vec![KEY_LEFTSHIFT, KEY_LEFTCTRL];
    keys.extend(KEY_F1..=KEY_F12);
    keys.extend(30..=44);
    keys
}

/// The events that press and release `code`, with a modifier held while it is sent.
/// `modifier`: 0 none, 1 left shift, 2 left control.
pub fn press_steps(code: i32, modifier: i32) -> Vec<Step> {
    let (hold, delay) = match modifier {
        1 => (Some(KEY_LEFTSHIFT), 100_000),
        2 => (Some(KEY_LEFTCTRL), 100_000),
        _ => (None, 0),
    };
    let mut steps = Vec::new();
    if let Some(hold) = hold {
        steps.push(Step {
            code: hold,
            value: 1,
            delay_us: delay,
        });
    }
    steps.push(Step {
        code,
        value: 1,
        delay_us: 30_000,
    });
    steps.push(Step {
        code,
        value: 0,
        delay_us: 0,
    });
    if let Some(hold) = hold {
        steps.push(Step {
            code: hold,
            value: 0,
            delay_us: 0,
        });
    }
    steps
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn declared_keys() {
        let bits = key_bits();
        assert_eq!(bits.len(), 2 + 30 + 15);
        assert_eq!(&bits[..2], &[KEY_LEFTSHIFT, KEY_LEFTCTRL]);
        assert!(bits.contains(&59) && bits.contains(&88));
        assert!(bits.contains(&30) && bits.contains(&44));
    }

    #[test]
    fn press_sequences() {
        assert_eq!(
            press_steps(67, 0),
            [
                Step {
                    code: 67,
                    value: 1,
                    delay_us: 30_000
                },
                Step {
                    code: 67,
                    value: 0,
                    delay_us: 0
                }
            ]
        );
        assert_eq!(
            press_steps(67, 1),
            [
                Step {
                    code: KEY_LEFTSHIFT,
                    value: 1,
                    delay_us: 100_000
                },
                Step {
                    code: 67,
                    value: 1,
                    delay_us: 30_000
                },
                Step {
                    code: 67,
                    value: 0,
                    delay_us: 0
                },
                Step {
                    code: KEY_LEFTSHIFT,
                    value: 0,
                    delay_us: 0
                }
            ]
        );
        assert_eq!(press_steps(67, 2)[0].code, KEY_LEFTCTRL);
        assert_eq!(press_steps(67, 2).len(), 4);
    }
}
