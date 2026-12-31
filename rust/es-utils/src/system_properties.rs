//! The texts that a system shows for its play time and its number of games (`SystemData::getProperty`).

/// The play time of a system, as `d:hh:mm:ss`, `hh:mm:ss` or `mm:ss`.
pub fn game_time_text(seconds: i64) -> Vec<u8> {
    let d = (seconds / 86_400) as i32;
    let h = ((seconds / 3_600) % 24) as i32;
    let m = ((seconds / 60) % 60) as i32;
    let s = (seconds % 60) as i32;
    let text = if d > 0 {
        format!("{d:02}:{h:02}:{m:02}:{s:02}")
    } else if h > 0 {
        format!("{h:02}:{m:02}:{s:02}")
    } else {
        format!("{m:02}:{s:02}")
    };
    text.into_bytes()
}

/// The number of games, with the visible ones before the total when a filter hides some. `None` when they are equal,
/// so that the caller keeps giving a number.
pub fn total_text(total: i32, visible: i32) -> Option<Vec<u8>> {
    (total != visible).then(|| format!("{visible} / {total}").into_bytes())
}

#[cfg(test)]
mod tests {
    use super::*;

    fn text(seconds: i64) -> String {
        String::from_utf8(game_time_text(seconds)).unwrap()
    }

    #[test]
    fn play_times() {
        assert_eq!(text(0), "00:00");
        assert_eq!(text(1), "00:01");
        assert_eq!(text(59), "00:59");
        assert_eq!(text(60), "01:00");
        assert_eq!(text(3_599), "59:59");
        assert_eq!(text(3_600), "01:00:00");
        assert_eq!(text(86_399), "23:59:59");
        assert_eq!(text(86_400), "01:00:00:00");
        assert_eq!(text(90_061), "01:01:01:01");
    }

    #[test]
    fn totals() {
        assert_eq!(total_text(10, 10), None);
        assert_eq!(
            String::from_utf8(total_text(10, 4).unwrap()).unwrap(),
            "4 / 10"
        );
        assert_eq!(
            String::from_utf8(total_text(0, 3).unwrap()).unwrap(),
            "3 / 0"
        );
    }
}
