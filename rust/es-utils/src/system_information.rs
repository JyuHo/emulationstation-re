//! The page of the information on the computer.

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
}
