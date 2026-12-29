//! A QR code of a short text, typically the address that pairs a phone.

use crate::component_state::State;
use crate::geometry::Transform;
use crate::qr_code::{self, Ecc};
use crate::widget::{Canvas, Widget};
use std::any::Any;

/// The light border around the code, in modules.
const QUIET_ZONE: usize = 4;

pub struct QrCodeWidget {
    modules: Vec<bool>,
    count: usize,
}

impl QrCodeWidget {
    pub fn new() -> Self {
        Self {
            modules: Vec::new(),
            count: 0,
        }
    }

    /// Encodes the text. False, and no code, when it is empty or does not fit. Only the part before the first zero
    /// byte is read, as C++ read the text of a C string.
    pub fn set_text(&mut self, text: &[u8]) -> bool {
        self.modules.clear();
        self.count = 0;
        if text.is_empty() {
            return false;
        }
        let end = text
            .iter()
            .position(|byte| *byte == 0)
            .unwrap_or(text.len());
        match qr_code::encode_text(&text[..end], Ecc::Medium) {
            Ok(code) => {
                self.count = code.size();
                self.modules = code.modules().to_vec();
                true
            }
            Err(_) => false,
        }
    }

    /// Its width and height in modules, without the quiet zone, or 0 without a code.
    pub fn count(&self) -> usize {
        self.count
    }

    /// Whether a module of the code is dark.
    pub fn module(&self, x: usize, y: usize) -> Option<bool> {
        (x < self.count && y < self.count).then(|| self.modules[y * self.count + x])
    }
}

impl Default for QrCodeWidget {
    fn default() -> Self {
        Self::new()
    }
}

impl Widget for QrCodeWidget {
    fn render(&mut self, state: &State, place: &mut Transform, canvas: &mut dyn Canvas) -> bool {
        if self.count == 0 {
            return false;
        }
        canvas.set_matrix(place);
        let total = (self.count + QUIET_ZONE * 2) as f32;
        let side = state.place.size[0].min(state.place.size[1]);
        let mut cell = (side / total).floor();
        if cell < 1.0 {
            cell = side / total;
        }
        let code_side = cell * total;
        let x0 = ((state.place.size[0] - code_side) / 2.0).round();
        let y0 = ((state.place.size[1] - code_side) / 2.0).round();

        canvas.rect([x0, y0, code_side, code_side], 0xFFFF_FFFF);
        for y in 0..self.count {
            let mut x = 0;
            while x < self.count {
                if !self.modules[y * self.count + x] {
                    x += 1;
                    continue;
                }
                let start = x;
                while x < self.count && self.modules[y * self.count + x] {
                    x += 1;
                }
                canvas.rect(
                    [
                        x0 + (start + QUIET_ZONE) as f32 * cell,
                        y0 + (y + QUIET_ZONE) as f32 * cell,
                        (x - start) as f32 * cell,
                        cell,
                    ],
                    0x0000_00FF,
                );
            }
        }
        true
    }

    fn as_any(&mut self) -> &mut dyn Any {
        self
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn keeps_no_code_without_text_or_when_it_does_not_fit() {
        let mut code = QrCodeWidget::new();
        assert!(!code.set_text(b""));
        assert_eq!(code.count(), 0);
        assert!(code.set_text(b"HELLO"));
        assert_eq!(code.count(), 21);
        assert!(!code.set_text(&b"x".repeat(4000)));
        assert_eq!(code.count(), 0);
        // The part before the first zero byte is what is read
        assert!(code.set_text(b"HELLO\0WORLD"));
        assert_eq!(code.count(), 21);
        assert!(code.set_text(b"123"));
        assert_eq!(code.count(), 21);
        assert!(code.module(0, 0).unwrap());
        assert_eq!(code.module(21, 0), None);
    }
}
