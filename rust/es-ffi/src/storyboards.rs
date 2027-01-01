//! The storyboards of the elements of the themes, and the components that play them.

use crate::bindings::EsBinder;
use crate::text::Text;
use crate::theme::EsThemeValue;
use es_utils::story_player::{Actor, Player, Property};
use es_utils::theme::storyboard::Storyboard;
use std::collections::BTreeMap;
use std::ffi::c_void;
use std::rc::Rc;
use std::sync::{PoisonError, RwLock, RwLockReadGuard};

/// The storyboards of an element, by event. The components of this element share them, and several threads can copy
/// the theme.
pub struct EsStoryboards(RwLock<BTreeMap<Vec<u8>, Storyboard>>);

impl EsStoryboards {
    pub fn give(storyboards: &BTreeMap<Vec<u8>, Storyboard>) -> *mut Self {
        Box::into_raw(Box::new(EsStoryboards(RwLock::new(storyboards.clone()))))
    }

    fn have(&self, event: &[u8], property: &[u8]) -> bool {
        let storyboards = self.read();
        storyboards.get(event).is_some_and(|storyboard| {
            property.is_empty() || storyboard.animations.iter().any(|a| a.property == property)
        })
    }

    fn read(&self) -> RwLockReadGuard<'_, BTreeMap<Vec<u8>, Storyboard>> {
        self.0.read().unwrap_or_else(PoisonError::into_inner)
    }
}

/// # Safety
/// `storyboards` comes from Rust and is not used afterwards. Null does nothing.
#[no_mangle]
pub unsafe extern "C" fn es_storyboards_free(storyboards: *mut EsStoryboards) {
    if storyboards.is_null() {
        return;
    }
    // SAFETY: guaranteed by the caller
    drop(unsafe { Box::from_raw(storyboards) });
}

#[no_mangle]
pub extern "C" fn es_storyboards_copy(storyboards: Option<&EsStoryboards>) -> *mut EsStoryboards {
    storyboards.map_or(std::ptr::null_mut(), |s| EsStoryboards::give(&s.read()))
}

/// Whether there is a storyboard for this event, that moves this property if it is not empty.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_storyboards_have(
    storyboards: Option<&EsStoryboards>,
    event: Text,
    property: Text,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (event, property) = unsafe { (event.get(), property.get()) };
    storyboards.is_some_and(|storyboards| storyboards.have(event, property))
}

/// Turns on and off the animations that depend on what is shown, for the next time they are played.
///
/// # Safety
/// The objects of `binder` are valid.
#[no_mangle]
pub unsafe extern "C" fn es_storyboards_bind(
    storyboards: Option<&EsStoryboards>,
    binder: &EsBinder,
) {
    let Some(storyboards) = storyboards else {
        return;
    };
    // SAFETY: guaranteed by the caller
    let binder = unsafe { binder.get() };
    let mut storyboards = storyboards
        .0
        .write()
        .unwrap_or_else(PoisonError::into_inner);
    for storyboard in storyboards.values_mut() {
        for animation in &mut storyboard.animations {
            if !animation.enabled_if.is_empty() {
                animation.enabled = binder.is_enabled(&animation.enabled_if);
            }
        }
    }
}

type Take = unsafe extern "C" fn(*mut c_void, *const EsThemeValue);

/// `EsStoryActor` of `es_rust_storyboards.h`: a component of C++.
#[derive(Clone, Copy)]
#[repr(C)]
pub struct EsStoryActor {
    component: *mut c_void,
    read: unsafe extern "C" fn(*mut c_void, Text, *mut c_void, Take),
    write: unsafe extern "C" fn(*mut c_void, Text, *const EsThemeValue),
    keep_awake: unsafe extern "C" fn(bool),
}

/// # Safety
/// `out` is an `Option<Property>`, and the value is valid.
unsafe extern "C" fn take(out: *mut c_void, value: *const EsThemeValue) {
    // SAFETY: guaranteed by the caller
    unsafe { *out.cast::<Option<Property>>() = (*value).property() };
}

// SAFETY of the calls: the component closes its player before it goes, and C++ copies the texts
impl Actor for EsStoryActor {
    fn property(&self, name: &[u8]) -> Option<Property> {
        let mut value: Option<Property> = None;
        // SAFETY: see above
        unsafe { (self.read)(self.component, name.into(), (&raw mut value).cast(), take) };
        value
    }

    fn set_property(&self, name: &[u8], value: &Property) {
        // SAFETY: see above
        unsafe { (self.write)(self.component, name.into(), &value.into()) }
    }

    fn keep_awake(&self, is_playing: bool) {
        // SAFETY: see above
        unsafe { (self.keep_awake)(is_playing) }
    }
}

pub type EsStoryPlayer = Player<EsStoryActor>;

/// Null if there is no storyboard for this event.
///
/// # Safety
/// The text is valid. The component closes the player before it goes.
#[no_mangle]
pub unsafe extern "C" fn es_story_player_new(
    storyboards: Option<&EsStoryboards>,
    event: Text,
    actor: &EsStoryActor,
) -> *const EsStoryPlayer {
    // SAFETY: guaranteed by the caller
    let event = unsafe { event.get() };
    let storyboards = storyboards.map(EsStoryboards::read);
    let storyboard = storyboards.as_ref().and_then(|s| s.get(event));
    storyboard.map_or(std::ptr::null(), |storyboard| {
        Rc::into_raw(Rc::new(Player::new(storyboard, *actor)))
    })
}

/// # Safety
/// `player` comes from this file and is not used afterwards. Null does nothing.
#[no_mangle]
pub unsafe extern "C" fn es_story_player_free(player: *const EsStoryPlayer) {
    if player.is_null() {
        return;
    }
    // SAFETY: guaranteed by the caller
    let player = unsafe { Rc::from_raw(player) };
    // It may still be moving a property
    player.leave();
}

/// The player stays until the end of the call, even if the component lets it go meanwhile.
///
/// # Safety
/// `player` comes from this file, or is null.
unsafe fn held(player: *const EsStoryPlayer) -> Option<Rc<EsStoryPlayer>> {
    if player.is_null() {
        return None;
    }
    // SAFETY: guaranteed by the caller, and the count is the one of the new `Rc`
    Some(unsafe {
        Rc::increment_strong_count(player);
        Rc::from_raw(player)
    })
}

/// # Safety
/// `player` comes from this file, or is null.
#[no_mangle]
pub unsafe extern "C" fn es_story_player_start(player: *const EsStoryPlayer) {
    // SAFETY: guaranteed by the caller
    if let Some(player) = unsafe { held(player) } {
        player.start();
    }
}

/// # Safety
/// `player` comes from this file, or is null.
#[no_mangle]
pub unsafe extern "C" fn es_story_player_stop(player: *const EsStoryPlayer) {
    // SAFETY: guaranteed by the caller
    if let Some(player) = unsafe { held(player) } {
        player.stop();
    }
}

/// # Safety
/// `player` comes from this file, or is null.
#[no_mangle]
pub unsafe extern "C" fn es_story_player_update(
    player: *const EsStoryPlayer,
    elapsed: i32,
) -> bool {
    // SAFETY: guaranteed by the caller
    unsafe { held(player) }.is_some_and(|player| player.update(elapsed))
}

#[no_mangle]
pub extern "C" fn es_story_player_pause(player: Option<&EsStoryPlayer>) {
    if let Some(player) = player {
        player.pause();
    }
}

#[no_mangle]
pub extern "C" fn es_story_player_is_playing(player: Option<&EsStoryPlayer>) -> bool {
    player.is_some_and(|player| player.is_playing())
}

#[no_mangle]
pub extern "C" fn es_story_player_is_ending(player: Option<&EsStoryPlayer>) -> bool {
    player.is_some_and(|player| player.is_ending())
}

#[no_mangle]
pub extern "C" fn es_story_player_forget_initial(player: Option<&EsStoryPlayer>) {
    if let Some(player) = player {
        player.forget_initial();
    }
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_story_player_is_for(
    player: Option<&EsStoryPlayer>,
    event: Text,
) -> bool {
    // SAFETY: guaranteed by the caller
    let event = unsafe { event.get() };
    player.is_some_and(|player| player.event() == event)
}

/// Whether its storyboard moves this property, even if it is turned off.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_story_player_moves(
    player: Option<&EsStoryPlayer>,
    storyboards: Option<&EsStoryboards>,
    property: Text,
) -> bool {
    let Some(player) = player else {
        return false;
    };
    // SAFETY: guaranteed by the caller
    let property = unsafe { property.get() };
    storyboards.is_some_and(|storyboards| storyboards.have(player.event(), property))
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_story_player_enable(
    player: Option<&EsStoryPlayer>,
    property: Text,
    is_enabled: bool,
) {
    let Some(player) = player else {
        return;
    };
    // SAFETY: guaranteed by the caller
    player.enable_property(unsafe { property.get() }, is_enabled);
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn null_handles_are_ignored() {
        let empty = Text::from(&b""[..]);
        // SAFETY: null handles are accepted
        unsafe {
            es_storyboards_free(std::ptr::null_mut());
            es_story_player_free(std::ptr::null());
            es_story_player_start(std::ptr::null());
            es_story_player_stop(std::ptr::null());
            assert!(!es_story_player_update(std::ptr::null(), 16));
            assert!(!es_story_player_is_for(None, empty));
            assert!(!es_story_player_moves(None, None, empty));
            es_story_player_enable(None, empty, true);
        }
        es_story_player_pause(None);
        assert!(!es_story_player_is_playing(None));
        assert!(!es_story_player_is_ending(None));
        es_story_player_forget_initial(None);
    }
}
