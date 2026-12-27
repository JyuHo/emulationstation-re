//! The mix of the music and of the sounds. The samples go by pairs, left and right, 48,000 times per second.

const CHANNELS: usize = 2;
const PAIRS_PER_MILLISECOND: f32 = 48.0;

/// How loud the music is while it starts or stops.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct Fade {
    /// From 0 to 1
    pub gain: f32,
    /// What each pair of samples adds to the gain. 0 when it does not change
    pub step: f32,
    /// Whether the music ends once it is silent
    pub is_last: bool,
}

impl Fade {
    /// A music that starts, at once if the time is not positive.
    pub fn start(milliseconds: i32) -> Self {
        let is_slow = milliseconds > 0;
        Self {
            gain: if is_slow { 0.0 } else { 1.0 },
            step: if is_slow {
                1.0 / (milliseconds as f32 * PAIRS_PER_MILLISECOND)
            } else {
                0.0
            },
            is_last: false,
        }
    }

    /// Stops the music, at once if the time is not positive or if it is silent.
    pub fn stop(&mut self, milliseconds: i32) {
        if milliseconds <= 0 || self.gain <= 0.0 {
            self.gain = 0.0;
            self.step = -1.0;
        } else {
            self.step = -self.gain / (milliseconds as f32 * PAIRS_PER_MILLISECOND);
        }
        self.is_last = true;
    }

    /// Goes to the next pair of samples. False once the music has ended.
    fn advance(&mut self) -> bool {
        if self.step == 0.0 {
            return true;
        }
        self.gain = (self.gain + self.step).clamp(0.0, 1.0);
        if self.gain >= 1.0 && self.step > 0.0 {
            self.step = 0.0;
        }
        self.gain > 0.0 || !self.is_last
    }
}

/// Adds the music to `out`. False once it has ended.
pub fn add_music(out: &mut [f32], music: &[f32], volume: f32, fade: &mut Fade) -> bool {
    let pairs = out
        .chunks_exact_mut(CHANNELS)
        .zip(music.chunks_exact(CHANNELS));
    for (out, music) in pairs {
        let gain = fade.gain * volume;
        for (out, music) in out.iter_mut().zip(music) {
            *out += music * gain;
        }
        if !fade.advance() {
            return false;
        }
    }
    true
}

/// Adds what follows `position` in a sound to `out`, and gives the new position.
pub fn add_sound(out: &mut [f32], sound: &[f32], position: usize) -> usize {
    let rest = sound.get(position..).unwrap_or_default();
    for (out, sample) in out.iter_mut().zip(rest) {
        *out += sample;
    }
    position + rest.len().min(out.len())
}

/// Several sounds at once can be louder than what a sound card accepts.
pub fn limit(out: &mut [f32]) {
    for sample in out {
        *sample = sample.clamp(-1.0, 1.0);
    }
}

/// The volume of the music, from 0 to 1. The one of the settings goes to 128.
pub fn volume(setting: i32) -> f32 {
    setting.clamp(0, 128) as f32 / 128.0
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn fades() {
        let mut fade = Fade::start(1);
        let mut out = [0.0; 200];
        assert!(add_music(&mut out, &[1.0; 200], 0.5, &mut fade));
        assert_eq!((out[0], out[1], out[198]), (0.0, 0.0, 0.5));
        assert!((out[48] - 0.25).abs() < 1e-4 && out[48] == out[49]);
        assert_eq!((fade.gain, fade.step), (1.0, 0.0));

        fade.stop(1);
        let mut out = [0.0; 200];
        assert!(!add_music(&mut out, &[1.0; 200], 1.0, &mut fade));
        assert_eq!((out[0], out[198]), (1.0, 0.0));
    }

    #[test]
    fn at_once() {
        let mut fade = Fade::start(0);
        assert_eq!(fade.gain, 1.0);
        fade.stop(0);
        let mut out = [0.0; 4];
        assert!(!add_music(&mut out, &[1.0; 4], 1.0, &mut fade));
        assert_eq!(out, [0.0; 4]);
    }

    #[test]
    fn sounds() {
        let mut out = [0.75; 4];
        assert_eq!(add_sound(&mut out, &[0.5; 6], 0), 4);
        assert_eq!(add_sound(&mut out, &[-3.0; 6], 4), 6);
        limit(&mut out);
        assert_eq!(out, [-1.0, -1.0, 1.0, 1.0]);
        assert_eq!(add_sound(&mut out, &[1.0; 6], 9), 9);
        assert_eq!((volume(-1), volume(64), volume(500)), (0.0, 0.5, 1.0));
    }
}
