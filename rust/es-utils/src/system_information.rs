//! The page of the information on the computer.

/// The padding of a row of the list of a menu, from `ComponentList.h`.
pub const LIST_ROW_PADDING: f32 = 20.0;

/// The name and the value of a line `name: value` of `batocera-info`. The value can have a `:` too, but the addresses of
/// the network are apart.
pub fn row(line: &[u8]) -> Option<(&[u8], Vec<u8>)> {
    let mut parts = line.split(|byte| *byte == b':');
    let name = parts.next()?;
    let values: Vec<_> = parts.collect();
    let separator: &[u8] = if name.starts_with(b"NETWORK IP ADDRESS") {
        b" "
    } else {
        b":"
    };
    (!values.is_empty()).then(|| (name, values.join(separator)))
}

/// Whether a value is too long to share its line with its name, and gets its own lines.
pub fn own_lines(width: f32, menu_width: f32) -> bool {
    width > menu_width - LIST_ROW_PADDING
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn rows() {
        assert_eq!(row(b"nothing"), None);
        assert_eq!(
            row(b"CPU: x: 2"),
            Some((b"CPU".as_slice(), b" x: 2".to_vec()))
        );
        let (name, value) = row(b"NETWORK IP ADDRESS: 1.2.3.4:5.6.7.8").unwrap();
        assert_eq!(name, b"NETWORK IP ADDRESS");
        assert_eq!(value, b" 1.2.3.4 5.6.7.8");
    }

    #[test]
    fn a_long_value_goes_on_its_own_lines() {
        assert!(!own_lines(500.0, 520.0));
        assert!(own_lines(500.1, 520.0));
        assert!(!own_lines(500.0, 520.1));
        assert!(!own_lines(0.0, 20.0));
        assert!(own_lines(1.0, 20.0));
    }
}
