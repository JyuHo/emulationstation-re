//! The two rows of a menu entry: their heights, its size, and the scrolling of its description.

/// The heights of the rows and the size of the entry.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Layout {
    /// The height of the label, then of the description.
    pub heights: [f32; 2],
    /// The width that was given, and the height of both rows.
    pub size: [f32; 2],
    /// The heights are parts of the height, not pixels.
    pub is_percent: bool,
}

/// Computes the rows and the size. The heights of the text and of the description are measured by their fonts.
pub fn layout(
    text_height: f32,
    substring_height: f32,
    has_description: bool,
    width: f32,
) -> Layout {
    if !has_description {
        Layout {
            heights: [text_height, 0.0],
            size: [width, text_height],
            is_percent: false,
        }
    } else {
        let height = text_height + substring_height;
        // The old C++ code multiplied the floats by double constants before dividing.
        Layout {
            heights: [
                (f64::from(text_height) * 0.9 / f64::from(height)) as f32,
                (f64::from(substring_height) * 1.1 / f64::from(height)) as f32,
            ],
            size: [width, height],
            is_percent: true,
        }
    }
}

/// What the description does with its focus.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum AutoScroll {
    None,
    Horizontal,
}

/// What a menu entry keeps between its size changes.
pub struct Entry {
    multi_line: bool,
    size_changing: bool,
    has_description: bool,
}

impl Entry {
    pub fn new(multi_line: bool, has_description: bool) -> Self {
        Self {
            multi_line,
            size_changing: false,
            has_description,
        }
    }

    pub fn set_description(&mut self, description: &[u8]) {
        self.has_description = !description.is_empty();
    }

    pub fn has_description(&self) -> bool {
        self.has_description
    }

    pub fn layout(&self, width: f32, text_height: f32, substring_height: f32) -> Layout {
        layout(text_height, substring_height, self.has_description, width)
    }

    /// Whether the rows have to be measured again. When they have, the guard stays set until `end_size_change`.
    pub fn begin_size_change(&mut self, has_substring: bool, width: f32) -> bool {
        if self.multi_line && has_substring && width > 0.0 && !self.size_changing {
            self.size_changing = true;
            true
        } else {
            false
        }
    }

    pub fn end_size_change(&mut self) {
        self.size_changing = false;
    }

    /// The scrolling of the description when the entry gets or loses the focus. None if it keeps what it has.
    pub fn focus_changed(&self, has_substring: bool, gained: bool) -> Option<AutoScroll> {
        if self.multi_line || !has_substring {
            return None;
        }
        Some(if gained {
            AutoScroll::Horizontal
        } else {
            AutoScroll::None
        })
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn lays_out_both_rows() {
        let full = layout(20.0, 20.0, true, 300.0);
        assert!(full.is_percent);
        assert_eq!(
            full.heights,
            [(18.0_f64 / 40.0) as f32, (22.0_f64 / 40.0) as f32]
        );
        assert_eq!(full.size, [300.0, 40.0]);

        let empty = layout(12.5, 40.0, false, 0.0);
        assert!(!empty.is_percent);
        assert_eq!(empty.heights, [12.5, 0.0]);
        assert_eq!(empty.size, [0.0, 12.5]);
    }

    #[test]
    fn keeps_the_nan_of_an_empty_height() {
        let broken = layout(0.0, 0.0, true, 100.0);
        assert!(broken.heights[0].is_nan() && broken.heights[1].is_nan());
        assert_eq!(broken.size, [100.0, 0.0]);
    }

    #[test]
    fn guards_a_size_change_from_reentering() {
        let mut entry = Entry::new(true, true);
        assert!(!entry.begin_size_change(false, 100.0));
        assert!(!entry.begin_size_change(true, 0.0));
        assert!(!entry.begin_size_change(true, -1.0));
        assert!(entry.begin_size_change(true, 100.0));
        // A setter called by the layout comes back here and has nothing to do.
        assert!(!entry.begin_size_change(true, 100.0));
        entry.end_size_change();
        assert!(entry.begin_size_change(true, 0.5));

        let mut single = Entry::new(false, true);
        assert!(!single.begin_size_change(true, 100.0));
    }

    #[test]
    fn follows_the_description() {
        let mut entry = Entry::new(false, true);
        assert!(entry.has_description());
        assert!(entry.layout(100.0, 10.0, 5.0).is_percent);
        entry.set_description(b"");
        assert!(!entry.has_description());
        let empty = entry.layout(100.0, 10.0, 5.0);
        assert!(!empty.is_percent);
        assert_eq!(empty.heights, [10.0, 0.0]);
        entry.set_description(b"a description");
        assert!(entry.has_description());
    }

    #[test]
    fn scrolls_the_description_with_the_focus() {
        let single = Entry::new(false, true);
        assert_eq!(
            single.focus_changed(true, true),
            Some(AutoScroll::Horizontal)
        );
        assert_eq!(single.focus_changed(true, false), Some(AutoScroll::None));
        assert_eq!(single.focus_changed(false, true), None);

        let multi = Entry::new(true, true);
        assert_eq!(multi.focus_changed(true, true), None);
        assert_eq!(multi.focus_changed(true, false), None);
    }
}
