//! A picture that shows its frames one after the other, for a loading animation.

use crate::component::Pair;
use crate::component_state::State;
use crate::geometry::Transform;
use crate::parts::Image;
use crate::shown::Library;
use crate::widget::{Canvas, Widget};
use std::any::Any;
use std::rc::Rc;

/// How big the frames can be. 0 follows the other side.
pub struct AnimatedImage {
    library: Rc<dyn Library>,
    frames: Vec<(Image, i32)>,
    is_looping: bool,
    is_enabled: bool,
    accumulator: i32,
    current: usize,
    /// The size last given to the frames.
    target: Option<Pair>,
}

impl AnimatedImage {
    pub fn new(library: Rc<dyn Library>) -> Self {
        Self {
            library,
            frames: Vec::new(),
            is_looping: true,
            is_enabled: false,
            accumulator: 0,
            current: 0,
            target: None,
        }
    }

    /// Loads the frames of the animation, each with the time it is shown.
    pub fn load<'a>(&mut self, frames: impl Iterator<Item = (&'a [u8], i32)>, is_looping: bool) {
        let target = self.target.unwrap_or([0.0; 2]);
        self.frames.clear();
        for (path, time) in frames {
            let mut image = Image::new(Rc::clone(&self.library));
            image.set_max_size(target);
            image.show(path);
            self.frames.push((image, time));
        }
        self.is_looping = is_looping;
        self.current = 0;
        self.accumulator = 0;
        self.is_enabled = true;
    }

    pub fn reset(&mut self) {
        self.current = 0;
        self.accumulator = 0;
    }

    /// The largest size the frames can take.
    pub fn set_max_size(&mut self, size: Pair) {
        self.target = Some(size);
        for (image, _) in &mut self.frames {
            image.set_max_size(size);
        }
    }

    /// Time goes by: the frame changes when its time has elapsed.
    pub fn advance(&mut self, elapsed: i32) {
        if !self.is_enabled || self.frames.is_empty() {
            return;
        }
        self.accumulator += elapsed;
        while self.frames[self.current].1 <= self.accumulator {
            self.current += 1;
            if self.current == self.frames.len() {
                if self.is_looping {
                    self.current = 0;
                } else {
                    self.current -= 1;
                    self.is_enabled = false;
                    break;
                }
            }
            self.accumulator -= self.frames[self.current].1;
        }
    }

    pub fn is_enabled(&self) -> bool {
        self.is_enabled
    }

    pub fn current(&self) -> usize {
        self.current
    }

    /// Draws the current frame at `parent`.
    pub fn render_at(&mut self, parent: &Transform, opacity: u8, canvas: &mut dyn Canvas) {
        if let Some((image, _)) = self.frames.get_mut(self.current) {
            image.render(parent, opacity, canvas);
        }
    }
}

impl Widget for AnimatedImage {
    fn update(&mut self, _state: &mut State, elapsed: i32) {
        self.advance(elapsed);
    }

    fn render(&mut self, state: &State, place: &mut Transform, canvas: &mut dyn Canvas) -> bool {
        self.set_max_size(state.place.size);
        if self.frames.is_empty() {
            return false;
        }
        // The frames of the animation do not take the opacity of the component, as before.
        self.render_at(place, 255, canvas);
        true
    }

    fn as_any(&mut self) -> &mut dyn Any {
        self
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::shown::fake::library;

    #[test]
    fn changes_frame() {
        let mut animation = AnimatedImage::new(library());
        animation.load(
            [
                (b":/a".as_slice(), 100),
                (b":/b".as_slice(), 200),
                (b":/c".as_slice(), 300),
            ]
            .into_iter(),
            true,
        );
        animation.advance(99);
        assert_eq!(animation.current(), 0);
        animation.advance(1);
        assert_eq!(animation.current(), 1);
        // The time of the new frame is taken away, as the old code did
        animation.advance(299);
        assert_eq!(animation.current(), 1);
        animation.advance(1);
        assert_eq!(animation.current(), 2);
        animation.advance(400);
        assert_eq!(animation.current(), 1);
        animation.reset();
        assert_eq!(animation.current(), 0);
        animation.advance(100);
        assert_eq!(animation.current(), 1);
    }

    #[test]
    fn stops_at_the_last_frame() {
        let mut animation = AnimatedImage::new(library());
        animation.load(
            [(b":/a".as_slice(), 100), (b":/b".as_slice(), 100)].into_iter(),
            false,
        );
        animation.advance(500);
        assert_eq!(animation.current(), 1);
        assert!(!animation.is_enabled());
        animation.advance(500);
        assert_eq!(animation.current(), 1);
    }
}
