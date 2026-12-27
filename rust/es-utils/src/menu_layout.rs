//! The size of a menu: its title, its rows and its buttons.

type Pair = [f32; 2];

#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct Screen {
    pub width: i32,
    pub height: i32,
}

/// The heights of what is around the rows of a menu.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct Around {
    pub title: f32,
    pub tabs: f32,
    pub buttons: f32,
    /// The most that the menu can take, or 0 for the usual part of the screen.
    pub most: f32,
}

/// The buttons in a grid.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct Buttons {
    pub size: Pair,
    /// The width of each button of a column.
    pub width: f32,
    /// The part of the height that is left for the shadow of a row.
    pub shadow: f32,
}

impl Screen {
    fn title_space(self, has_subtitle: bool) -> f32 {
        self.height as f32 * if has_subtitle { 0.05 } else { 0.0637 }
    }

    /// The space around the buttons, from left to right then from top to bottom.
    fn button_space(self) -> [f64; 2] {
        [
            f64::from(self.width) * 0.0052083333,
            f64::from(self.height) * 0.0296296,
        ]
    }

    /// `letters`: the height of the ones of the title.
    pub fn title(self, letters: f32, subtitle: Option<f32>) -> f32 {
        let below = subtitle.map_or(0.0, |height| height + self.height as f32 * 0.019);
        letters + self.title_space(subtitle.is_some()) + below
    }

    /// The part of the title that is above the subtitle.
    pub fn title_part(self, letters: f32, subtitle: f32) -> f32 {
        (letters + self.title_space(true)) / self.title(letters, Some(subtitle))
    }

    pub fn menu_width(self) -> f32 {
        self.height.min((self.width as f32 * 0.9) as i32) as f32
    }

    /// The room for the buttons of a menu that has none. `text`: the height of a line.
    pub fn no_buttons(self, text: f32) -> f32 {
        (f64::from(text) + self.button_space()[1]) as f32
    }

    /// The menu shows the rows that fit whole, from the first one.
    pub fn menu(self, around: Around, rows: &[f32]) -> Pair {
        let most = if around.most <= 0.0 {
            self.height as f32 * 0.75
        } else {
            around.most
        };
        let total = rows.iter().fold(0.0, |total, row| total + row);
        let mut height = around.title + total + around.buttons + 2.0 + around.tabs;
        if height > most {
            height = around.title + around.buttons;
            for row in rows {
                if height + row >= most {
                    break;
                }
                height += row;
            }
        }
        [self.menu_width(), height]
    }

    /// Buttons from left to right. `part_of` receives the part of the width of each one.
    pub fn button_row(self, widths: &[f32], height: f32, mut part_of: impl FnMut(f32)) -> Buttons {
        let [across, down] = self.button_space();
        let total = widths
            .iter()
            .fold(across as f32 * widths.len() as f32, |total, width| {
                total + width
            });
        for width in widths {
            part_of(((f64::from(*width) + across) / f64::from(total)) as f32);
        }
        let height = (f64::from(height) + down + 2.0) as f32;
        Buttons {
            size: [total, height],
            width: 0.0,
            shadow: 2.0 / height,
        }
    }

    /// Buttons from top to bottom, all as wide as the widest one.
    pub fn button_column(self, widths: &[f32], height: f32) -> Buttons {
        let [across, down] = self.button_space();
        let width = widths.iter().fold(0.0, |most: f32, width| most.max(*width));
        let row = (f64::from(height) + down / 2.0) as f32;
        let rows = f64::from(row * widths.len() as f32);
        let size = [
            (f64::from(width) + across) as f32,
            (rows + down / 2.0) as f32,
        ];
        Buttons {
            size,
            width,
            shadow: 0.0,
        }
    }
}

/// The picture of an icon that the theme does not have.
pub fn icon_file(name: &[u8]) -> Option<&'static str> {
    match name {
        b"iconCloud" => Some(":/cloud.svg"),
        b"iconOnline" => Some(":/online.svg"),
        _ => None,
    }
}

/// The letter to show for an icon that has no picture.
pub fn icon_letter(name: &[u8]) -> Option<&'static str> {
    match name {
        b"audio" => Some("\u{f028}"),
        b"keyboard" => Some("\u{f11c}"),
        b"joystick" => Some("\u{f11b}"),
        b"mouse" => Some("\u{f124}"),
        b"unknown" => Some("\u{f1de}"),
        _ => None,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const SCREEN: Screen = Screen {
        width: 1920,
        height: 1000,
    };

    #[test]
    fn menu() {
        let around = Around {
            title: 100.0,
            tabs: 0.0,
            buttons: 50.0,
            most: 0.0,
        };
        assert_eq!(SCREEN.menu(around, &[100.0; 3]), [1000.0, 452.0]);
        assert_eq!(SCREEN.menu(around, &[100.0; 9]), [1000.0, 650.0]);
        // The last row has to leave something
        assert_eq!(
            SCREEN.menu(
                Around {
                    most: 350.0,
                    ..around
                },
                &[100.0; 9]
            ),
            [1000.0, 250.0]
        );
        assert_eq!(
            SCREEN.menu(
                Around {
                    tabs: 40.0,
                    ..around
                },
                &[100.0]
            ),
            [1000.0, 292.0]
        );
        assert_eq!(
            Screen {
                width: 640,
                height: 640
            }
            .menu_width(),
            576.0
        );
    }

    #[test]
    fn title() {
        assert!((SCREEN.title(20.0, None) - 83.7).abs() < 0.001);
        assert!((SCREEN.title(20.0, Some(30.0)) - 119.0).abs() < 0.001);
        assert!((SCREEN.title_part(20.0, 30.0) - 70.0 / 119.0).abs() < 0.001);
    }

    #[test]
    fn buttons() {
        let mut parts = Vec::new();
        let row = SCREEN.button_row(&[90.0, 190.0], 40.0, |part| parts.push(part));
        assert!((row.size[0] - 300.0).abs() < 0.001 && (row.size[1] - 71.6296).abs() < 0.001);
        assert!((parts[0] - 1.0 / 3.0).abs() < 0.001 && (parts[1] - 2.0 / 3.0).abs() < 0.001);

        let column = SCREEN.button_column(&[90.0, 190.0], 40.0);
        assert_eq!(column.width, 190.0);
        assert!(
            (column.size[0] - 200.0).abs() < 0.001 && (column.size[1] - 124.4444).abs() < 0.001
        );
    }

    #[test]
    fn icons() {
        assert_eq!(
            (icon_file(b"iconCloud"), icon_file(b"audio")),
            (Some(":/cloud.svg"), None)
        );
        assert_eq!(
            (icon_letter(b"audio"), icon_letter(b"iconCloud")),
            (Some("\u{f028}"), None)
        );
    }
}
