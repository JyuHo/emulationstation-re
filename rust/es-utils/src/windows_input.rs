//! The keys and the mouse that ES gives to a game on Windows, with the codes of Linux: those of the `.keys` files.

/// The scan code of a key, and whether it is one of those added later to the first keyboards
pub fn scan_code(code: u16) -> Option<(u16, bool)> {
    Some(match code {
        // Linux took the numbers of the first keyboards
        1..=83 | 86..=88 => (code, false),
        96 => (0x1C, true),       // the second Enter
        97 => (0x1D, true),       // the right Ctrl
        98 => (0x35, true),       // the "/" of the numbers
        99 | 210 => (0x37, true), // the picture of the screen
        100 => (0x38, true),      // the right Alt
        102 => (0x47, true),      // Home
        103 => (0x48, true),      // Up
        104 => (0x49, true),      // Page Up
        105 => (0x4B, true),      // Left
        106 => (0x4D, true),      // Right
        107 => (0x4F, true),      // End
        108 => (0x50, true),      // Down
        109 => (0x51, true),      // Page Down
        110 => (0x52, true),      // Insert
        111 => (0x53, true),      // Delete
        125 => (0x5B, true),      // the two keys of Windows
        126 => (0x5C, true),
        127 | 139 => (0x5D, true), // the menu
        _ => return None,
    })
}

/// What `SendInput` calls a button of the mouse, pressed or released
pub fn button_flag(code: u16, is_pressed: bool) -> Option<u32> {
    let pressed = match code {
        0x110 => 0x02, // left
        0x111 => 0x08, // right
        0x112 => 0x20, // middle
        _ => return None,
    };
    Some(if is_pressed { pressed } else { pressed << 1 })
}

#[cfg(windows)]
pub use send::{button, key, move_mouse};

#[cfg(windows)]
#[allow(unsafe_code)]
mod send {
    use super::{button_flag, scan_code};

    #[repr(C)]
    #[derive(Clone, Copy, Default)]
    struct Mouse {
        x: i32,
        y: i32,
        data: u32,
        flags: u32,
        time: u32,
        extra: usize,
    }

    #[repr(C)]
    #[derive(Clone, Copy)]
    struct Key {
        virtual_key: u16,
        scan: u16,
        flags: u32,
        time: u32,
        extra: usize,
    }

    #[repr(C)]
    union Device {
        mouse: Mouse,
        key: Key,
    }

    #[repr(C)]
    struct Input {
        kind: u32,
        device: Device,
    }

    #[link(name = "user32")]
    extern "system" {
        fn SendInput(count: u32, inputs: *const Input, size: i32) -> u32;
    }

    /// Windows refuses it when the game has more rights than ES
    fn send(input: &Input) -> bool {
        let size = i32::try_from(size_of::<Input>()).unwrap_or(0);
        // SAFETY: there is one input, and it has this size
        unsafe { SendInput(1, input, size) == 1 }
    }

    pub fn key(code: u16, is_pressed: bool) -> bool {
        const PAUSE: u16 = 119;
        const VK_PAUSE: u16 = 0x13;
        const EXTENDED: u32 = 1;
        const RELEASED: u32 = 2;
        const SCAN_CODE: u32 = 8;

        let released = if is_pressed { 0 } else { RELEASED };
        let (virtual_key, scan, flags) = match scan_code(code) {
            Some((scan, is_added)) => (0, scan, SCAN_CODE | if is_added { EXTENDED } else { 0 }),
            None if code == PAUSE => (VK_PAUSE, 0, 0), // it has several scan codes
            None => return false,
        };
        let key = Key {
            virtual_key,
            scan,
            flags: flags | released,
            time: 0,
            extra: 0,
        };
        send(&Input {
            kind: 1,
            device: Device { key },
        })
    }

    fn mouse(mouse: Mouse) -> bool {
        send(&Input {
            kind: 0,
            device: Device { mouse },
        })
    }

    pub fn button(code: u16, is_pressed: bool) -> bool {
        button_flag(code, is_pressed).is_some_and(|flags| {
            mouse(Mouse {
                flags,
                ..Mouse::default()
            })
        })
    }

    pub fn move_mouse(x: i32, y: i32) -> bool {
        const MOVE: u32 = 1;
        mouse(Mouse {
            x,
            y,
            flags: MOVE,
            ..Mouse::default()
        })
    }

    #[cfg(test)]
    mod tests {
        use super::*;

        #[test]
        fn windows_knows_this_size() {
            let expected = if cfg!(target_pointer_width = "64") {
                40
            } else {
                28
            };
            assert_eq!(size_of::<Input>(), expected);
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn the_keys_have_their_scan_code() {
        for (code, expected) in [
            (1, Some((0x01, false))),  // Escape
            (28, Some((0x1C, false))), // Enter
            (30, Some((0x1E, false))), // A
            (88, Some((0x58, false))), // F12
            (97, Some((0x1D, true))),  // the right Ctrl
            (103, Some((0x48, true))), // Up
            (111, Some((0x53, true))), // Delete
            (0, None),
            (119, None), // Pause has several ones
            (0x110, None),
        ] {
            assert_eq!(scan_code(code), expected, "{code}");
        }
    }

    #[test]
    fn a_button_is_released_with_the_next_flag() {
        assert_eq!(button_flag(0x110, true), Some(0x02));
        assert_eq!(button_flag(0x110, false), Some(0x04));
        assert_eq!(button_flag(0x111, false), Some(0x10));
        assert_eq!(button_flag(0x112, true), Some(0x20));
        assert_eq!(button_flag(0x113, true), None);
    }
}
