//! The pictures that the components show, on the graphics card. Several components can show the same one.

use crate::component::Pair;
use crate::component_state::State;
use crate::pictures;
use crate::shared::Resource;
use crate::texture_store::api::Pixels;
use crate::widget::Canvas;
use std::sync::Arc;

pub trait Texture: Resource {
    /// It is shown soon: it is read if it is not in memory.
    fn ask(&self);
    /// The next drawing uses it, or nothing if it is not read yet. Returns whether it is there.
    fn bind(&self) -> bool;
    /// It is not read if it still waits.
    fn cancel(&self);
    /// It is also shown in this size.
    fn show_in(&self, limit: pictures::Limit);
    /// It is drawn in this size: it is read again if it is too small.
    fn grow(&self, asked: pictures::Pair<f32>);
    /// Shows the content of a file.
    fn replace(&self, file: &[u8]);
    /// Shows the pixels of a video.
    fn show(&self, pixels: Pixels, size: pictures::Pair<i32>);
    /// The size it is kept in, then the one of its file, or 0 if it is not read yet.
    fn sizes(&self) -> (pictures::Pair<i32>, pictures::Pair<f32>);
    fn is_loaded(&self) -> bool;
    fn is_repeated(&self) -> bool;
    /// It is made of lines.
    fn is_drawing(&self) -> bool;
    /// It does not leave the memory.
    fn set_required(&self, is_required: bool);
}

pub type Shown = Arc<dyn Texture>;

/// What opens the pictures.
pub trait Library {
    /// One of the pictures of ES, that starts with `:/`.
    fn resource(&self, path: &[u8], is_repeated: bool, is_smooth: bool) -> Shown;
    /// Any other one. A thread reads it, if the settings ask it. `limit`: the size it is shown in, if it is known.
    fn picture(&self, path: &[u8], is_smooth: bool, limit: Option<pictures::Limit>) -> Shown;
    /// Any other one, read before this returns.
    fn picture_now(&self, path: &[u8], is_smooth: bool, limit: Option<pictures::Limit>) -> Shown {
        self.picture(path, is_smooth, limit)
    }
    /// The size of the screen, in pixels.
    fn screen(&self) -> Pair;
}

/// A size of a component in whole pixels, for a drawing. The themes can give negative ones, that are mirrored.
fn raster(size: f32) -> f32 {
    // Larger than what any graphics card has
    let size = size.abs().min(65536.0);
    if size >= 0.5 {
        size.round()
    } else {
        0.0
    }
}

/// `texture` is drawn in the size of a component.
pub fn grow(texture: &Shown, size: Pair) {
    let [width, height] = size.map(|side| if side.is_nan() { 0.0 } else { raster(side) });
    texture.grow((width, height));
}

fn cancel(texture: Option<&Shown>) {
    // Another component can wait for it
    if let Some(texture) = texture.filter(|texture| Arc::strong_count(texture) == 1) {
        if !texture.is_loaded() {
            texture.cancel();
        }
    }
}

/// The picture of a component, and the next one if it waits for it.
#[derive(Default)]
pub struct Held {
    texture: Option<Shown>,
    /// The component knows its size.
    is_known: bool,
    /// It replaces the other one once it is loaded.
    next: Option<Shown>,
}

impl Held {
    pub fn texture(&self) -> Option<&Shown> {
        self.texture.as_ref()
    }

    /// False until `arrive` says that it is loaded.
    pub fn is_known(&self) -> bool {
        self.is_known
    }

    pub fn is_waiting(&self) -> bool {
        self.next.is_some()
    }

    pub fn set_required(&self, is_required: bool) {
        if let Some(texture) = &self.texture {
            texture.set_required(is_required);
        }
    }

    fn know(&mut self) {
        self.is_known = self.texture.as_ref().is_some_and(|t| t.is_loaded());
    }

    /// Before another picture is asked: the ones that are not read yet are not needed any more.
    pub fn leave(&mut self) {
        self.set_required(false);
        cancel(self.next.as_ref());
        cancel(self.texture.as_ref());
        self.next = None;
    }

    /// After `leave`. `waits`: the old picture stays there until this one is loaded. True if that is already done.
    pub fn show(&mut self, state: &State, texture: Option<Shown>, waits: bool) -> bool {
        match texture {
            Some(texture) if waits && state.is_showing && !texture.is_loaded() => {
                texture.ask();
                self.next = Some(texture);
            }
            texture => self.texture = texture,
        }
        if state.is_showing {
            self.appear();
        }
        // A thread can be faster than this
        let is_loaded = self.next.as_ref().is_some_and(|next| next.is_loaded());
        let has_arrived = is_loaded && self.arrive(state);
        self.know();
        has_arrived
    }

    /// Shows it now, even if another one was waited for.
    pub fn replace(&mut self, state: &State, texture: Option<Shown>) {
        self.set_required(false);
        cancel(self.next.as_ref());
        self.next = None;
        self.texture = texture;
        self.know();
        if state.is_showing {
            self.set_required(true);
        }
    }

    /// To call at each frame. True once the picture is loaded: the size of the component can change.
    pub fn arrive(&mut self, state: &State) -> bool {
        if self.next.as_ref().is_some_and(|next| next.is_loaded()) {
            self.set_required(false);
            self.texture = self.next.take();
        } else if self.is_known || !self.texture.as_ref().is_some_and(|t| t.is_loaded()) {
            return false;
        }
        self.set_required(state.is_showing);
        self.is_known = true;
        true
    }

    /// The component is on the screen.
    pub fn appear(&self) {
        if let Some(texture) = &self.texture {
            texture.ask();
            texture.set_required(true);
        }
    }

    /// `was_showing`: the component was on the screen.
    pub fn disappear(&self, was_showing: bool) {
        self.set_required(false);
        if was_showing {
            cancel(self.next.as_ref());
            cancel(self.texture.as_ref());
        }
    }

    /// Whether it was never loaded. It is asked.
    pub fn is_unread(&self, canvas: &mut dyn Canvas) -> bool {
        let texture = self.texture.as_ref();
        let texture = texture.filter(|texture| !self.is_known && !texture.is_loaded());
        texture.map(|texture| canvas.bind(texture)).is_some()
    }

    pub fn bind(&self, canvas: &mut dyn Canvas) -> bool {
        let texture = self.texture.as_ref();
        texture.is_some_and(|texture| canvas.bind(texture))
    }
}

impl Drop for Held {
    fn drop(&mut self) {
        self.set_required(false);
    }
}

/// Pictures without a graphics card.
#[cfg(test)]
pub(crate) mod fake {
    use super::*;
    use std::rc::Rc;
    use std::sync::{Mutex, MutexGuard};

    #[derive(Default)]
    pub struct Seen {
        pub is_loaded: bool,
        /// A thread loads it just after the next time that this is asked.
        pub is_late: bool,
        pub is_required: bool,
        pub asked: usize,
        pub cancelled: usize,
        pub grown: (f32, f32),
    }

    #[derive(Default)]
    pub struct Fake(Mutex<Seen>);

    impl Fake {
        pub fn new(is_loaded: bool) -> Arc<Self> {
            let fake = Self::default();
            fake.seen().is_loaded = is_loaded;
            Arc::new(fake)
        }

        pub fn seen(&self) -> MutexGuard<'_, Seen> {
            self.0.lock().unwrap()
        }

        /// How many times, and whether it has to stay in memory.
        pub fn asked(&self) -> (usize, bool) {
            let seen = self.seen();
            (seen.asked, seen.is_required)
        }
    }

    impl Resource for Fake {
        fn unload(&self) -> bool {
            std::mem::take(&mut self.seen().is_loaded)
        }

        fn reload(&self) {
            self.seen().is_loaded = true;
        }
    }

    impl Texture for Fake {
        fn ask(&self) {
            self.seen().asked += 1;
        }

        fn bind(&self) -> bool {
            self.ask();
            self.is_loaded()
        }

        fn cancel(&self) {
            self.seen().cancelled += 1;
        }

        fn show_in(&self, _limit: pictures::Limit) {}

        fn grow(&self, asked: pictures::Pair<f32>) {
            self.seen().grown = asked;
        }

        fn replace(&self, _file: &[u8]) {}

        fn show(&self, _pixels: Pixels, _size: pictures::Pair<i32>) {}

        fn sizes(&self) -> (pictures::Pair<i32>, pictures::Pair<f32>) {
            if self.is_loaded() {
                ((40, 20), (40.0, 20.0))
            } else {
                ((0, 0), (0.0, 0.0))
            }
        }

        fn is_loaded(&self) -> bool {
            let mut seen = self.seen();
            let is_loaded = seen.is_loaded;
            seen.is_loaded |= std::mem::take(&mut seen.is_late);
            is_loaded
        }

        fn is_repeated(&self) -> bool {
            false
        }

        fn is_drawing(&self) -> bool {
            false
        }

        fn set_required(&self, is_required: bool) {
            self.seen().is_required = is_required;
        }
    }

    pub struct Files;

    impl Library for Files {
        fn resource(&self, _path: &[u8], _is_repeated: bool, _is_smooth: bool) -> Shown {
            Fake::new(true)
        }

        fn picture(
            &self,
            _path: &[u8],
            _is_smooth: bool,
            _limit: Option<pictures::Limit>,
        ) -> Shown {
            Fake::new(true)
        }

        fn screen(&self) -> Pair {
            [1280.0, 720.0]
        }
    }

    pub fn library() -> Rc<dyn Library> {
        Rc::new(Files)
    }
}

#[cfg(test)]
mod tests {
    use super::fake::Fake;
    use super::*;

    fn showing(is_showing: bool) -> State {
        State {
            is_showing,
            ..State::default()
        }
    }

    fn is_shown(held: &Held, texture: &Arc<Fake>) -> bool {
        let texture: Shown = Arc::<Fake>::clone(texture);
        held.texture().is_some_and(|t| Arc::ptr_eq(t, &texture))
    }

    #[test]
    fn next_picture() {
        let state = showing(true);
        let (old, new) = (Fake::new(true), Fake::new(false));
        let mut held = Held::default();
        assert!(!held.show(&state, Some(old.clone()), true) && is_shown(&held, &old));
        assert!(old.seen().is_required && !held.arrive(&state));

        held.leave();
        assert!(!old.seen().is_required);
        assert!(!held.show(&state, Some(new.clone()), true));
        assert!(held.is_waiting() && is_shown(&held, &old) && old.seen().is_required);
        assert_eq!(new.asked(), (1, false));
        assert!(!held.arrive(&state));
        new.reload();
        assert!(held.arrive(&state) && !held.is_waiting() && is_shown(&held, &new));
        assert!(new.seen().is_required && !old.seen().is_required);
        assert!(!held.arrive(&state));
        drop(held);
        assert!(!new.seen().is_required);
    }

    #[test]
    fn without_waiting() {
        let state = showing(false);
        let (old, new) = (Fake::new(true), Fake::new(false));
        let mut held = Held::default();
        held.show(&state, Some(old), true);
        // It is not on the screen: the old picture has nothing to hide
        held.show(&state, Some(new.clone()), true);
        assert!(!held.is_waiting() && is_shown(&held, &new));
        assert_eq!(new.asked(), (0, false));
        new.reload();
        assert!(held.arrive(&state) && !new.seen().is_required);
        held.replace(&showing(true), None);
        assert!(held.texture().is_none() && !held.arrive(&state));
    }

    #[test]
    fn not_needed_any_more() {
        let alone = |held: &mut Held, texture: Arc<Fake>| {
            let seen = Arc::downgrade(&texture);
            held.show(&showing(true), Some(texture), false);
            seen
        };
        let mut held = Held::default();
        let texture = alone(&mut held, Fake::new(false));
        held.disappear(false);
        assert_eq!(texture.upgrade().unwrap().seen().cancelled, 0);
        held.disappear(true);
        assert_eq!(texture.upgrade().unwrap().seen().cancelled, 1);
        held.leave();
        assert_eq!(texture.upgrade().unwrap().seen().cancelled, 2);

        let loaded = alone(&mut held, Fake::new(true));
        held.leave();
        assert_eq!(loaded.upgrade().unwrap().seen().cancelled, 0);
        // Another component waits for it
        let shared = Fake::new(false);
        held.show(&showing(true), Some(shared.clone()), false);
        held.leave();
        assert_eq!(shared.seen().cancelled, 0);
    }

    #[test]
    fn replaced_while_waiting() {
        let state = showing(true);
        let mut held = Held::default();
        held.show(&state, Some(Fake::new(true)), true);
        held.leave();
        let next = Fake::new(false);
        held.show(&state, Some(next.clone()), true);
        assert!(held.is_waiting());
        held.replace(&state, None);
        next.reload();
        assert!(!held.is_waiting() && !held.arrive(&state) && held.texture().is_none());
    }

    #[test]
    fn whole_pixels() {
        let texture = Fake::new(true);
        let shown: Shown = texture.clone();
        let grown = |size| {
            grow(&shown, size);
            texture.seen().grown
        };
        assert_eq!(grown([-10.5, 0.4]), (11.0, 0.0));
        assert_eq!(grown([f32::NAN, 1e9]), (0.0, 65536.0));
    }
}
