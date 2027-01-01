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

/// What `SystemData::setSystemViewMode` keeps and writes.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct ViewModeChange {
    /// The normalized mode to keep (automatic is empty).
    pub mode: Vec<u8>,
    /// Whether the mode or the grid differs from the current values.
    pub changed: bool,
    /// The value written to `<system>.defaultView`.
    pub default_view: Vec<u8>,
    /// The value written to `<system>.gridSize`.
    pub grid_size: Vec<u8>,
}

/// Applies `setSystemViewMode`: normalizes the requested mode, compares it and the grid with the current ones, and
/// gives the settings to write. `grid_text` is `Vector2f::toString()` of the requested grid.
pub fn view_mode_change(
    current_mode: &[u8],
    requested_mode: &[u8],
    current_grid: [f32; 2],
    requested_grid: [f32; 2],
    grid_text: &[u8],
) -> ViewModeChange {
    let mode = view_mode(requested_mode).to_vec();
    let changed = current_mode != mode || current_grid != requested_grid;
    ViewModeChange {
        default_view: mode.clone(),
        grid_size: grid_size_setting(grid_text),
        mode,
        changed,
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

    #[test]
    fn changes_of_the_view_mode() {
        let same = view_mode_change(
            b"",
            b"automatic",
            [0.0, 0.0],
            [0.0, 0.0],
            b"0.000000 0.000000",
        );
        assert!(!same.changed);
        assert_eq!(same.mode, b"");
        assert_eq!(same.default_view, b"");
        assert_eq!(same.grid_size, b"");

        let mode = view_mode_change(
            b"",
            b"detailed",
            [0.0, 0.0],
            [0.0, 0.0],
            b"0.000000 0.000000",
        );
        assert!(mode.changed);
        assert_eq!(mode.mode, b"detailed");
        assert_eq!(mode.default_view, b"detailed");
        assert_eq!(mode.grid_size, b"");

        let grid = view_mode_change(
            b"detailed",
            b"detailed",
            [0.0, 0.0],
            [640.0, 480.0],
            b"640.000000 480.000000",
        );
        assert!(grid.changed);
        assert_eq!(grid.grid_size, b"640 480");

        let nan = view_mode_change(b"", b"", [f32::NAN, 0.0], [f32::NAN, 0.0], b"0 0");
        assert!(nan.changed);
    }
}
