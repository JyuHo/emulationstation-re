//! The page of the information on the computer.

use crate::text::trim;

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

/// The start of a number as C `atoi` reads it. Out-of-range values saturate where the old code had no defined value.
fn atoi(text: &[u8]) -> i64 {
    let is_space = |byte: &u8| matches!(byte, b' ' | b'\t' | b'\n' | 0x0b | 0x0c | b'\r');
    let start = text
        .iter()
        .position(|byte| !is_space(byte))
        .unwrap_or(text.len());
    let rest = &text[start..];
    let (is_negative, digits) = match rest {
        [b'-', rest @ ..] => (true, rest),
        [b'+', rest @ ..] => (false, rest),
        _ => (false, rest),
    };
    let end = digits
        .iter()
        .position(|byte| !byte.is_ascii_digit())
        .unwrap_or(digits.len());
    let value = digits[..end].iter().fold(0i64, |value, digit| {
        value
            .saturating_mul(10)
            .saturating_add(i64::from(digit - b'0'))
    });
    if is_negative {
        value.saturating_neg()
    } else {
        value
    }
}

/// The version of Windows that its registry describes. Windows 11 keeps "Windows 10" in its product name on
/// some builds, from build 22000 on.
pub fn windows_version_text(product: &[u8], version: &[u8], build: &[u8]) -> Vec<u8> {
    let mut product = product.to_vec();
    if !build.is_empty() && atoi(build) >= 22000 && product.starts_with(b"Windows 10") {
        product.splice(..10, b"Windows 11".iter().copied());
    }
    let mut text = if product.is_empty() {
        b"Windows".to_vec()
    } else {
        product
    };
    if !version.is_empty() {
        text.push(b' ');
        text.extend_from_slice(version);
    }
    if !build.is_empty() {
        text.extend_from_slice(b" (build ");
        text.extend_from_slice(build);
        text.push(b')');
    }
    text
}

/// The processor of Windows: its registry name, or the environment identifier, or the architecture, with the
/// number of logical processors when there are several.
pub fn windows_processor_text(
    name: &[u8],
    identifier: &[u8],
    architecture: &[u8],
    logical_processors: u32,
) -> Vec<u8> {
    let mut text = if !name.is_empty() {
        name.to_vec()
    } else if !identifier.is_empty() {
        identifier.to_vec()
    } else {
        architecture.to_vec()
    };
    if logical_processors > 1 {
        text.extend_from_slice(format!(" ({logical_processors} logical processors)").as_bytes());
    }
    text
}

/// The memory of Windows in GB, one decimal unless it is nearly a whole number.
pub fn windows_memory_text(total_physical_bytes: u64) -> Vec<u8> {
    let gigabytes = total_physical_bytes as f64 / (1024.0 * 1024.0 * 1024.0);
    if (gigabytes - gigabytes.round()).abs() < 0.1 {
        format!("{gigabytes:.0} GB").into_bytes()
    } else {
        format!("{gigabytes:.1} GB").into_bytes()
    }
}

/// The display adapters of Windows: their names trimmed and deduplicated, the first driver description if none.
/// `fallback` comes from the registry that already trims its values.
pub fn windows_graphics_text(devices: &[&[u8]], fallback: &[u8]) -> Vec<u8> {
    let mut names: Vec<Vec<u8>> = Vec::new();
    for device in devices {
        let name = trim(device);
        if !name.is_empty() && !names.iter().any(|known| known.as_slice() == name) {
            names.push(name.to_vec());
        }
    }
    if names.is_empty() && !fallback.is_empty() {
        names.push(fallback.to_vec());
    }
    let mut text = Vec::new();
    for (index, name) in names.iter().enumerate() {
        if index > 0 {
            text.extend_from_slice(b", ");
        }
        text.extend_from_slice(name);
    }
    text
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

    fn string(text: Vec<u8>) -> String {
        String::from_utf8(text).unwrap()
    }

    #[test]
    fn versions_of_windows() {
        assert_eq!(
            string(windows_version_text(b"Windows 10 Pro", b"22H2", b"19045")),
            "Windows 10 Pro 22H2 (build 19045)"
        );
        assert_eq!(
            string(windows_version_text(b"Windows 10 Pro", b"23H2", b"22631")),
            "Windows 11 Pro 23H2 (build 22631)"
        );
        assert_eq!(
            string(windows_version_text(b"Windows 10", b"", b"22000")),
            "Windows 11 (build 22000)"
        );
        assert_eq!(
            string(windows_version_text(b"Windows 10 Home", b"", b"21999")),
            "Windows 10 Home (build 21999)"
        );
        assert_eq!(
            string(windows_version_text(b"Windows 10", b"x", b"22000.1")),
            "Windows 11 x (build 22000.1)"
        );
        assert_eq!(
            string(windows_version_text(b"Windows 10", b"x", b"  +22000")),
            "Windows 11 x (build   +22000)"
        );
        assert_eq!(
            string(windows_version_text(b"Windows 11 Pro", b"24H2", b"26100")),
            "Windows 11 Pro 24H2 (build 26100)"
        );
        assert_eq!(string(windows_version_text(b"", b"", b"")), "Windows");
        assert_eq!(
            string(windows_version_text(b"Windows 10", b"", b"")),
            "Windows 10"
        );
        assert_eq!(
            string(windows_version_text(b"Windows 10", b"", b"-22000")),
            "Windows 10 (build -22000)"
        );
        assert_eq!(
            string(windows_version_text(
                b"Windows 10",
                b"",
                b"99999999999999999999999999"
            )),
            "Windows 11 (build 99999999999999999999999999)"
        );
        assert_eq!(
            string(windows_version_text(
                b"Windows 10",
                b"",
                b"-99999999999999999999999999"
            )),
            "Windows 10 (build -99999999999999999999999999)"
        );
        assert_eq!(
            string(windows_version_text(b"Windows 10 Else", b"", b"22621")),
            "Windows 11 Else (build 22621)"
        );
    }

    #[test]
    fn processors_and_memory() {
        assert_eq!(
            string(windows_processor_text(
                b"AMD Ryzen 7",
                b"AMD64",
                b"x86_64",
                16
            )),
            "AMD Ryzen 7 (16 logical processors)"
        );
        assert_eq!(
            string(windows_processor_text(b"", b"AMD64", b"x86_64", 1)),
            "AMD64"
        );
        assert_eq!(
            string(windows_processor_text(b"", b"", b"x86_64", 2)),
            "x86_64 (2 logical processors)"
        );
        assert_eq!(string(windows_processor_text(b"", b"", b"", 0)), "");
        assert_eq!(
            string(windows_processor_text(b"CPU", b"", b"", 4)),
            "CPU (4 logical processors)"
        );
        assert_eq!(string(windows_memory_text(0)), "0 GB");
        assert_eq!(string(windows_memory_text(4 * 1024 * 1024 * 1024)), "4 GB");
        assert_eq!(
            string(windows_memory_text(4_563 * 1024 * 1024 * 1024 / 1000)),
            "4.6 GB"
        );
        assert_eq!(
            string(windows_memory_text(8 * 1024 * 1024 * 1024 - 1)),
            "8 GB"
        );
        let g = 1024u64 * 1024 * 1024;
        assert_eq!(string(windows_memory_text(426 * g / 100)), "4.3 GB");
        assert_eq!(string(windows_memory_text(16u64 * g + g / 10)), "16 GB");
        assert_eq!(
            string(windows_memory_text(16u64 * g + g / 10 + g / 100)),
            "16.1 GB"
        );
        assert_eq!(string(windows_memory_text(u64::MAX)), "17179869184 GB");
    }

    #[test]
    fn graphics_devices() {
        assert_eq!(
            string(windows_graphics_text(
                &[b"  NVIDIA RTX  ", b"Intel UHD", b"NVIDIA RTX", b"   "],
                b"Driver"
            )),
            "NVIDIA RTX, Intel UHD"
        );
        assert_eq!(
            string(windows_graphics_text(&[b" ", b""], b"Driver Desc")),
            "Driver Desc"
        );
        assert_eq!(string(windows_graphics_text(&[], b" Driver ")), " Driver ");
        assert_eq!(string(windows_graphics_text(&[], b"")), "");
        assert_eq!(
            string(windows_graphics_text(
                &[b"A\tB", b"A\tB", b" C "],
                b"fallback"
            )),
            "A\tB, C"
        );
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
