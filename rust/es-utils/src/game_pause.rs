//! When the game under the panel is stopped.
//!
//! A stopped game does not read its pads, and the kernel only keeps the last events of each: the sticks of a pad at rest
//! fill that in a second. A button held at that time would stay held for the emulator, and RetroArch refuses every other
//! button while it believes that the hotkey is held. So the game stops once it has seen all the buttons released.

/// The game reads its pads at each of its frames: this is more than two.
const SEEN: i32 = 50;
/// A switch of a wheel or of a stick can stay on: the game stops anyway.
const TOO_LONG: i32 = 2000;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Order {
    Nothing,
    Stop,
    Resume,
}

/// The times are in milliseconds.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(C)]
pub struct GamePause {
    pub is_stopped: bool,
    pub is_free: bool,
    pub released: i32,
    pub waited: i32,
}

impl GamePause {
    /// `is_held`: a button of a pad is held now. `elapsed`: since the last call.
    pub fn follow(&mut self, is_wanted: bool, is_held: bool, elapsed: i32) -> Order {
        if !is_wanted {
            let was_stopped = self.is_stopped;
            *self = Self::default();
            return if was_stopped {
                Order::Resume
            } else {
                Order::Nothing
            };
        }
        if self.is_stopped {
            return Order::Nothing;
        }

        self.waited += elapsed;
        self.released = if self.is_free && !is_held {
            self.released + elapsed
        } else {
            0
        };
        self.is_free = !is_held;
        if self.released < SEEN && self.waited < TOO_LONG {
            return Order::Nothing;
        }
        self.is_stopped = true;
        Order::Stop
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    /// How long the game still runs when the buttons are held for `held` milliseconds.
    fn runs(held: i32) -> i32 {
        let mut pause = GamePause::default();
        (0..)
            .map(|frame| frame * 16)
            .find(|now| pause.follow(true, *now < held, 16) == Order::Stop)
            .unwrap()
    }

    #[test]
    fn the_game_sees_the_buttons_released() {
        assert_eq!(runs(0), 64);
        assert_eq!(runs(160), 224);
        assert_eq!(runs(100_000), 1984);
    }

    #[test]
    fn a_long_frame_does_not_count_for_the_release() {
        let mut pause = GamePause::default();
        assert_eq!(pause.follow(true, true, 16), Order::Nothing);
        assert_eq!(pause.follow(true, false, 500), Order::Nothing);
        assert_eq!(pause.follow(true, true, 40), Order::Nothing);
        assert_eq!(pause.follow(true, false, 40), Order::Nothing);
        assert_eq!(pause.follow(true, false, 40), Order::Nothing);
        assert_eq!(pause.follow(true, false, 40), Order::Stop);
        assert_eq!(pause.follow(true, true, 40), Order::Nothing);
    }

    #[test]
    fn it_resumes_once() {
        let mut pause = GamePause::default();
        assert_eq!(pause.follow(false, false, 16), Order::Nothing);
        pause.follow(true, false, 16);
        pause.follow(true, false, 100);
        assert!(pause.is_stopped);
        assert_eq!(pause.follow(false, true, 16), Order::Resume);
        assert_eq!(pause.follow(false, true, 16), Order::Nothing);
        assert_eq!(pause.follow(true, true, 16), Order::Nothing);
    }
}
