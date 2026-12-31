//! Pure rules of the system API: the screen backlight and the name of the application.

/// The percentage of a screen backlight that goes from 0 to `max`.
pub fn screen_percent(value: i32, max: i32) -> i32 {
    ((value as f32 / max as f32) * 100.0 + 0.5) as u32 as i32
}

/// What to write in the backlight file for a percentage between 1 and 100. None when `max` is 0.
pub fn screen_value(percent: i32, max: i32) -> Option<Vec<u8>> {
    if max == 0 {
        return None;
    }
    let percent = percent.clamp(1, 100);
    let value = ((percent as f32 / 100.0) * max as f32 + 0.5) as u32;
    Some(format!("{value}\n").into_bytes())
}

/// The name of the application, from `about.info`: what is before the version.
pub fn application_name(about_info: &[u8], version: &[u8]) -> Vec<u8> {
    let info: Vec<u8> = about_info
        .iter()
        .copied()
        .filter(|byte| *byte != b'\r' && *byte != b'\n')
        .collect();
    for needle in [
        [b" V".as_slice(), version].concat(),
        [b" ".as_slice(), version].concat(),
        version.to_vec(),
    ] {
        if needle.is_empty() {
            return Vec::new();
        }
        if let Some(cut) = info.windows(needle.len()).position(|part| part == needle) {
            return info[..cut].to_vec();
        }
    }
    info
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn backlight() {
        assert_eq!(screen_percent(128, 255), 50);
        assert_eq!(screen_percent(255, 255), 100);
        assert_eq!(screen_percent(0, 255), 0);
        assert_eq!(screen_value(50, 255), Some(b"128\n".to_vec()));
        assert_eq!(screen_value(100, 255), Some(b"255\n".to_vec()));
        assert_eq!(screen_value(0, 255), Some(b"3\n".to_vec()));
        assert_eq!(screen_value(150, 255), Some(b"255\n".to_vec()));
        assert_eq!(screen_value(50, 0), None);
    }

    #[test]
    fn name_of_the_application() {
        assert_eq!(
            application_name(b"EmulationStation V4.0.2\r\n", b"4.0.2"),
            b"EmulationStation"
        );
        assert_eq!(application_name(b"Batocera 40", b"40"), b"Batocera");
        assert_eq!(
            application_name(b"EmulationStation", b"4.0.2"),
            b"EmulationStation"
        );
        assert_eq!(application_name(b"  V4", b"4"), b" ");
        assert_eq!(application_name(b"", b"4"), b"");
    }
}
