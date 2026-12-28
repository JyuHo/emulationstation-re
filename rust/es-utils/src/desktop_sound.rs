//! The sound of the desktop while a game runs: it has the device, so the volume is the one of PipeWire, of PulseAudio or
//! of ALSA.

use crate::numbers::to_integer;
use crate::program;
use std::ffi::OsStr;
use std::path::Path;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Mixer {
    None,
    PipeWire,
    PulseAudio,
    Alsa,
}

fn run(arguments: &[&str]) -> Vec<u8> {
    let mut output = Vec::new();
    if let Some((program, arguments)) = arguments.split_first() {
        let arguments: Vec<_> = arguments.iter().map(OsStr::new).collect();
        program::read(Path::new(program), &arguments, |piece| output.extend(piece));
    }
    output
}

fn after<'a>(text: &'a [u8], word: &[u8]) -> Option<&'a [u8]> {
    let place = text.windows(word.len()).position(|part| part == word)?;
    Some(&text[place + word.len()..])
}

/// The number before the first `%`
fn percent(text: &[u8]) -> Option<i32> {
    let before = text.split(|byte| *byte == b'%').next()?;
    if before.len() == text.len() {
        return None;
    }
    let digits = before.iter().rev().take_while(|byte| byte.is_ascii_digit());
    Some(to_integer(&before[before.len() - digits.count()..]))
}

/// `Volume: 0.45 [MUTED]`
fn part(text: &[u8]) -> Option<i32> {
    let number = after(text, b"Volume:")?.trim_ascii_start();
    let is_number = |byte: &u8| byte.is_ascii_digit() || *byte == b'.';
    let length = number.iter().take_while(|byte| is_number(byte)).count();
    let part = std::str::from_utf8(&number[..length]).ok()?.parse::<f32>();
    #[allow(clippy::cast_possible_truncation)] // it stops at the greatest one
    Some((part.unwrap_or_default() * 100.0).round() as i32)
}

impl Mixer {
    /// The first one that answers. `run` gives what a command prints.
    fn first(run: impl Fn(&[&str]) -> Vec<u8>) -> Self {
        let mixers = [Mixer::PipeWire, Mixer::PulseAudio, Mixer::Alsa];
        let mut mixers = mixers.into_iter();
        let found = mixers.find(|mixer| mixer.read(&run(mixer.question())).is_some());
        found.unwrap_or(Mixer::None)
    }

    pub fn find() -> Self {
        Self::first(run)
    }

    fn question(self) -> &'static [&'static str] {
        match self {
            Mixer::None => &[],
            Mixer::PipeWire => &["wpctl", "get-volume", "@DEFAULT_AUDIO_SINK@"],
            Mixer::PulseAudio => &["pactl", "get-sink-volume", "@DEFAULT_SINK@"],
            Mixer::Alsa => &["amixer", "get", "Master"],
        }
    }

    fn read(self, answer: &[u8]) -> Option<i32> {
        match self {
            Mixer::None => None,
            Mixer::PipeWire => part(answer),
            Mixer::PulseAudio | Mixer::Alsa => percent(answer),
        }
    }

    /// In percents
    pub fn volume(self) -> i32 {
        self.read(&run(self.question())).unwrap_or_default()
    }

    pub fn set_volume(self, volume: i32) {
        let volume = format!("{}%", volume.clamp(0, 100));
        match self {
            Mixer::None => return,
            Mixer::PipeWire => run(&["wpctl", "set-volume", "@DEFAULT_AUDIO_SINK@", &volume]),
            Mixer::PulseAudio => run(&["pactl", "set-sink-volume", "@DEFAULT_SINK@", &volume]),
            Mixer::Alsa => run(&["amixer", "sset", "Master", &volume]),
        };
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn volumes() {
        let wpctl = |text: &str| Mixer::PipeWire.read(text.as_bytes());
        assert_eq!(wpctl("Volume: 0.45\n"), Some(45));
        assert_eq!(wpctl("Volume: 1.25 [MUTED]\n"), Some(125));
        assert_eq!(wpctl("Volume: ?"), Some(0));
        assert_eq!(wpctl("Could not connect"), None);
        let pactl = "Volume: front-left: 42598 /  65% / -11,23 dB,   front-right: 1 / 2%";
        assert_eq!(Mixer::PulseAudio.read(pactl.as_bytes()), Some(65));
        let amixer = b"  Front Left: Playback 48497 [74%] [on]";
        assert_eq!(Mixer::Alsa.read(amixer), Some(74));
        assert_eq!(Mixer::Alsa.read(b"x%"), Some(0));
        assert_eq!(Mixer::Alsa.read(b"74"), None);
    }

    #[test]
    fn first_that_answers() {
        let only = |name: &'static str| {
            Mixer::first(move |command| match command[0] == name {
                true => b"Volume: 0.5 50%".to_vec(),
                false => Vec::new(),
            })
        };
        assert_eq!(only("wpctl"), Mixer::PipeWire);
        assert_eq!(only("pactl"), Mixer::PulseAudio);
        assert_eq!(only("amixer"), Mixer::Alsa);
        assert_eq!(only("none"), Mixer::None);
    }
}
