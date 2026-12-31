//! The view mode and grid size of a system.

use crate::text::replace;

/// Normalizes a view mode: `automatic` is the empty mode.
pub fn view_mode(mode: &[u8]) -> &[u8] {
    if mode == b"automatic" {
        b""
    } else {
        mode
    }
}

/// The setting that keeps a grid size, as `setSystemViewMode` writes it: no trailing zeros and `0 0` stays empty.
pub fn grid_size_setting(text: &[u8]) -> Vec<u8> {
    let mut without_decimals = Vec::new();
    replace(text, b".000000", b"", |part| {
        without_decimals.extend_from_slice(part)
    });
    let mut result = Vec::new();
    replace(&without_decimals, b"0 0", b"", |part| {
        result.extend_from_slice(part)
    });
    result
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn view_modes() {
        assert_eq!(view_mode(b"automatic"), b"");
        assert_eq!(view_mode(b""), b"");
        assert_eq!(view_mode(b"detailed"), b"detailed");
    }

    #[test]
    fn grid_sizes() {
        assert_eq!(grid_size_setting(b"0.000000 0.000000"), b"");
        assert_eq!(grid_size_setting(b"640.000000 480.000000"), b"640 480");
        assert_eq!(grid_size_setting(b"320 200"), b"320 200");
        assert_eq!(grid_size_setting(b"0 0"), b"");
        assert_eq!(grid_size_setting(b"1280.000000 0.000000"), b"128");
    }
}
