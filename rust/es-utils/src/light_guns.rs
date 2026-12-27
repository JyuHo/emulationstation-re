//! What the window draws for the light guns: their aims, and the borders that the camera of a Sinden gun looks for.

use crate::animation::mix_colors;

/// The color of each gun, when there are several.
const COLORS: [u32; 6] = [
    0xFFFF_FF00,
    0xFFFF_00FF,
    0xFF00_FFFF,
    0xFF00_00FF,
    0xFFFF_0000,
    0xFF00_FF00,
];

/// The color of the aim of a gun, in the format of the renderer. It changes when a button is pressed.
pub fn aim_color(gun: usize, count: usize, is_pressed: bool) -> u32 {
    let color = |place: usize| COLORS[place % COLORS.len()];
    let own = if count == 1 { 0xFFFF_FFFF } else { color(gun) };
    if is_pressed {
        mix_colors(own, color(gun % COLORS.len() + 3), 0.5)
    } else {
        own
    }
}

/// The settings of the borders.
#[derive(Clone, Copy, Debug)]
pub struct Style<'a> {
    pub mode: &'a [u8],
    pub size: &'a [u8],
    pub color: &'a [u8],
    pub ratio: &'a [u8],
}

pub type Bar = [i32; 4];

#[derive(Clone, Debug, PartialEq)]
pub struct Borders {
    /// Around the screen, in black, then inside them: `x`, `y`, width and height
    pub outer: [Bar; 4],
    pub inner: [Bar; 4],
    /// `RRGGBBAA`
    pub color: u32,
    /// What is left of the screen on each side
    pub margin: [i32; 2],
}

/// `is_needed`: one of the guns has a camera.
pub fn borders(style: &Style, is_needed: bool, [width, height]: [i32; 2]) -> Option<Borders> {
    let is_shown = match style.mode {
        b"force" => true,
        b"hidden" | b"gameonly" => false,
        _ => is_needed,
    };
    if !is_shown {
        return None;
    }

    let part = |part: f32| (width as f32 * part).ceil() as i32;
    let (outer, inner) = match style.size {
        b"thin" => (0, part(0.01)),
        b"big" => (part(0.01), part(0.02)),
        _ => (0, part(0.02)),
    };
    let color = match style.color {
        b"red" => 0xFF00_00FF,
        b"green" => 0x00FF_00FF,
        b"blue" => 0x0000_FFFF,
        _ => 0xFFFF_FFFF,
    };
    let screen = if style.ratio == b"4:3" {
        height / 3 * 4
    } else {
        width
    };
    let start = (width - screen) / 2;

    let inside = [start + outer, outer, screen - outer * 2, height - outer * 2];
    Some(Borders {
        outer: frame([start, 0, screen, height], outer),
        inner: frame(inside, inner),
        color,
        margin: [start + outer + inner, outer + inner],
    })
}

/// The top, the right, the bottom and the left.
fn frame([x, y, width, height]: Bar, line: i32) -> [Bar; 4] {
    [
        [x, y, width, line],
        [x + width - line, y, line, height],
        [x, y + height - line, width, line],
        [x, y, line, height],
    ]
}

#[cfg(test)]
mod tests {
    use super::*;

    const STYLE: Style = Style {
        mode: b"",
        size: b"",
        color: b"",
        ratio: b"",
    };

    #[test]
    fn when_the_borders_are_shown() {
        let is_shown = |mode, is_needed| {
            let style = Style { mode, ..STYLE };
            borders(&style, is_needed, [640, 480]).is_some()
        };
        assert!(is_shown(b"", true) && !is_shown(b"", false));
        assert!(is_shown(b"force", false) && !is_shown(b"gameonly", true));
    }

    #[test]
    fn places_of_the_borders() {
        let style = Style {
            size: b"big",
            ratio: b"4:3",
            color: b"blue",
            ..STYLE
        };
        let borders = borders(&style, true, [1000, 600]).unwrap();
        assert_eq!(borders.outer[0], [100, 0, 800, 10]);
        assert_eq!(borders.inner[1], [870, 10, 20, 580]);
        assert_eq!(borders.margin, [130, 30]);
        assert_eq!(borders.color, 0xFFFF);
    }

    #[test]
    fn aims() {
        assert_eq!(aim_color(2, 1, false), 0xFFFF_FFFF);
        assert_eq!(aim_color(7, 8, false), COLORS[1]);
        assert_ne!(aim_color(1, 2, true), COLORS[1]);
    }
}
