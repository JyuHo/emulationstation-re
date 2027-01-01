//! The notifications of the window: the queue of messages, the popups, the song titles and the downloads.
//!
//! C++ keeps the components, the power saver, the audio and the drawing. Here are the rules and the state that
//! decide what to create, update, remove or lay out.

use crate::notifications::{self, Look};
use crate::text::find;

/// The icon of a song title: U+F028, in UTF-8.
const SONG_ICON: &[u8] = b"\xEF\x80\xA8";

/// What a change of the notifications asks C++ to do.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum ActionKind {
    PausePower,
    ResumePower,
    CreatePopup,
    RemovePopup,
    LayoutPopups,
    RemoveAsync,
    ResetSongTitleChanged,
}

/// One thing for C++ to do. `text` is only valid during the callback, and is the message of a new popup.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Action<'a> {
    pub kind: ActionKind,
    pub id: usize,
    pub text: &'a [u8],
    pub duration: i32,
    pub corner: bool,
}

impl Action<'_> {
    fn simple(kind: ActionKind) -> Self {
        Self {
            kind,
            id: 0,
            text: &[],
            duration: 0,
            corner: false,
        }
    }

    fn popup(kind: ActionKind, id: usize) -> Self {
        Self {
            kind,
            id,
            text: &[],
            duration: 0,
            corner: false,
        }
    }
}

struct Message {
    text: Vec<u8>,
    duration: i32,
    corner: bool,
}

struct Popup {
    id: usize,
    message: Vec<u8>,
}

/// What the window keeps of its notifications. The ids are those of the popups and downloads that C++ keeps.
pub struct WindowNotifications {
    messages: Vec<Message>,
    popups: Vec<Popup>,
    async_notifications: Vec<usize>,
    next_popup_id: usize,
    next_async_id: usize,
}

impl Default for WindowNotifications {
    fn default() -> Self {
        Self::new()
    }
}

impl WindowNotifications {
    pub fn new() -> Self {
        Self {
            messages: Vec::new(),
            popups: Vec::new(),
            async_notifications: Vec::new(),
            next_popup_id: 1,
            next_async_id: 1,
        }
    }

    /// Queues a message. A duration that is not positive falls back to the setting, as `notifications::duration`.
    pub fn queue(&mut self, text: &[u8], duration: i32, corner: bool, titles_seconds: i32) {
        self.messages.push(Message {
            text: text.to_vec(),
            duration: notifications::duration(duration, titles_seconds),
            corner,
        });
    }

    pub fn pending_messages(&self) -> usize {
        self.messages.len()
    }

    pub fn popup_count(&self) -> usize {
        self.popups.len()
    }

    pub fn async_count(&self) -> usize {
        self.async_notifications.len()
    }

    /// Takes the last message queued, if there is one, and tells C++ to make its popup and lay out the popups.
    pub fn process_messages(&mut self, emit: &mut impl FnMut(Action<'_>)) {
        let Some(message) = self.messages.pop() else {
            return;
        };
        if self.popups.is_empty() {
            emit(Action::simple(ActionKind::PausePower));
        }
        let id = self.next_popup_id;
        self.next_popup_id += 1;
        let Message {
            text,
            duration,
            corner,
        } = message;
        self.popups.push(Popup { id, message: text });
        let popup_text = &self.popups[self.popups.len() - 1].message;
        emit(Action {
            kind: ActionKind::CreatePopup,
            id,
            text: popup_text,
            duration,
            corner,
        });
        emit(Action::simple(ActionKind::LayoutPopups));
    }

    /// Removes every popup, if there are any. The popups are removed in their order.
    pub fn stop_popups(&mut self, emit: &mut impl FnMut(Action<'_>)) {
        if self.popups.is_empty() {
            return;
        }
        let popups = std::mem::take(&mut self.popups);
        for popup in &popups {
            emit(Action::popup(ActionKind::RemovePopup, popup.id));
        }
        emit(Action::simple(ActionKind::ResumePower));
    }

    /// Updates each popup, from the last to the first, through `update`. Removes the finished ones and tells
    /// C++ to resume the power saver or lay out the popups when anything changed.
    pub fn update_popups(
        &mut self,
        mut update: impl FnMut(usize) -> Look,
        emit: &mut impl FnMut(Action<'_>),
    ) {
        let mut changed = false;
        let mut index = self.popups.len();
        while index > 0 {
            index -= 1;
            let look = update(self.popups[index].id);
            if !look.is_running {
                let popup = self.popups.remove(index);
                emit(Action::popup(ActionKind::RemovePopup, popup.id));
                changed = true;
            } else if look.gone != 0.0 {
                changed = true;
            }
        }
        if changed {
            if self.popups.is_empty() {
                emit(Action::simple(ActionKind::ResumePower));
            } else {
                emit(Action::simple(ActionKind::LayoutPopups));
            }
        }
    }

    /// Replaces the song popups with the new song title, when titles are shown. The changed flag is always reset,
    /// after everything else.
    pub fn process_song_titles(
        &mut self,
        song_name_changed: bool,
        titles_enabled: bool,
        song_name: &[u8],
        titles_seconds: i32,
        emit: &mut impl FnMut(Action<'_>),
    ) {
        if !song_name_changed {
            return;
        }
        if titles_enabled && !song_name.is_empty() {
            let mut index = self.popups.len();
            while index > 0 {
                index -= 1;
                if find(&self.popups[index].message, SONG_ICON, 0).is_some() {
                    let popup = self.popups.remove(index);
                    emit(Action::popup(ActionKind::RemovePopup, popup.id));
                }
            }
            let mut message = Vec::with_capacity(SONG_ICON.len() + 2 + song_name.len());
            message.extend_from_slice(SONG_ICON);
            message.extend_from_slice(b"  ");
            message.extend_from_slice(song_name);
            self.queue(&message, -1, false, titles_seconds);
        }
        emit(Action::simple(ActionKind::ResetSongTitleChanged));
    }

    /// Adds an asynchronous notification. Returns its id. Pauses the power saver when it is the first one.
    pub fn add_async(&mut self, emit: &mut impl FnMut(Action<'_>)) -> usize {
        let id = self.next_async_id;
        self.next_async_id += 1;
        self.async_notifications.push(id);
        if self.async_notifications.len() == 1 {
            emit(Action::simple(ActionKind::PausePower));
        }
        id
    }

    /// Updates each asynchronous notification, from the last to the first, through `is_running`. Removes those
    /// that are finished; resumes the power saver when the last one is removed.
    pub fn update_async(
        &mut self,
        mut is_running: impl FnMut(usize) -> bool,
        emit: &mut impl FnMut(Action<'_>),
    ) {
        let mut changed = false;
        let mut index = self.async_notifications.len();
        while index > 0 {
            index -= 1;
            let id = self.async_notifications[index];
            if !is_running(id) {
                self.async_notifications.remove(index);
                emit(Action::popup(ActionKind::RemoveAsync, id));
                changed = true;
            }
        }
        if changed && self.async_notifications.is_empty() {
            emit(Action::simple(ActionKind::ResumePower));
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    type Recorded = (ActionKind, usize, Vec<u8>, i32, bool);

    fn record(actions: &mut Vec<Recorded>, action: Action<'_>) {
        actions.push((
            action.kind,
            action.id,
            action.text.to_vec(),
            action.duration,
            action.corner,
        ));
    }

    fn look(is_running: bool, gone: f32) -> Look {
        Look {
            is_running,
            opacity: if is_running { 255 } else { 0 },
            gone,
        }
    }

    fn make_popup(state: &mut WindowNotifications, text: &[u8], corner: bool) {
        state.queue(text, 1000, corner, 5);
        let mut ignored = Vec::new();
        state.process_messages(&mut |action| record(&mut ignored, action));
    }

    #[test]
    fn queue_pops_last_first_and_uses_duration_fallback() {
        let mut state = WindowNotifications::new();
        let mut actions = Vec::new();
        state.process_messages(&mut |action| record(&mut actions, action));
        assert!(actions.is_empty());
        assert_eq!(state.pending_messages(), 0);

        state.queue(b"a", -1, false, 5);
        state.queue(b"b", 1234, true, 5);
        state.queue(b"c", 0, false, 200);
        state.queue(b"d", 0, false, 7);
        assert_eq!(state.pending_messages(), 4);

        state.process_messages(&mut |action| record(&mut actions, action));
        assert_eq!(
            actions,
            vec![
                (ActionKind::PausePower, 0, Vec::new(), 0, false),
                (ActionKind::CreatePopup, 1, b"d".to_vec(), 7000, false),
                (ActionKind::LayoutPopups, 0, Vec::new(), 0, false),
            ]
        );
        assert_eq!(state.pending_messages(), 3);
        assert_eq!(state.popup_count(), 1);

        for (id, text, duration, corner) in [
            (2, b"c".as_slice(), 10_000, false),
            (3, b"b".as_slice(), 1234, true),
            (4, b"a".as_slice(), 5000, false),
        ] {
            actions.clear();
            state.process_messages(&mut |action| record(&mut actions, action));
            assert_eq!(
                actions,
                vec![
                    (ActionKind::CreatePopup, id, text.to_vec(), duration, corner),
                    (ActionKind::LayoutPopups, 0, Vec::new(), 0, false),
                ]
            );
        }
        assert_eq!(state.pending_messages(), 0);
        assert_eq!(state.popup_count(), 4);
    }

    #[test]
    fn popups_update_removes_and_relayouts() {
        let mut state = WindowNotifications::new();
        for _ in 0..3 {
            make_popup(&mut state, b"m", false);
        }
        assert_eq!(state.popup_count(), 3);

        let mut updated = Vec::new();
        let mut actions = Vec::new();
        state.update_popups(
            |id| {
                updated.push(id);
                match id {
                    2 => look(true, 0.5),
                    _ => look(true, 0.0),
                }
            },
            &mut |action| record(&mut actions, action),
        );
        assert_eq!(updated, vec![3, 2, 1]);
        assert_eq!(
            actions,
            vec![(ActionKind::LayoutPopups, 0, Vec::new(), 0, false)]
        );
        assert_eq!(state.popup_count(), 3);

        updated.clear();
        actions.clear();
        state.update_popups(
            |id| {
                updated.push(id);
                match id {
                    1 => look(false, 1.0),
                    2 => look(true, 0.5),
                    _ => look(true, 0.0),
                }
            },
            &mut |action| record(&mut actions, action),
        );
        assert_eq!(updated, vec![3, 2, 1]);
        assert_eq!(
            actions,
            vec![
                (ActionKind::RemovePopup, 1, Vec::new(), 0, false),
                (ActionKind::LayoutPopups, 0, Vec::new(), 0, false),
            ]
        );
        assert_eq!(state.popup_count(), 2);

        actions.clear();
        state.update_popups(|_| look(false, 1.0), &mut |action| {
            record(&mut actions, action)
        });
        assert_eq!(
            actions,
            vec![
                (ActionKind::RemovePopup, 3, Vec::new(), 0, false),
                (ActionKind::RemovePopup, 2, Vec::new(), 0, false),
                (ActionKind::ResumePower, 0, Vec::new(), 0, false),
            ]
        );
        assert_eq!(state.popup_count(), 0);

        actions.clear();
        state.update_popups(|_| panic!("no popup to update"), &mut |action| {
            record(&mut actions, action)
        });
        assert!(actions.is_empty());

        actions.clear();
        let mut made = Vec::new();
        state.queue(b"x", 1000, false, 5);
        state.process_messages(&mut |action| record(&mut made, action));
        assert_eq!(made[0].0, ActionKind::PausePower);
        state.update_popups(|_| look(true, 0.0), &mut |action| {
            record(&mut actions, action)
        });
        assert!(actions.is_empty());
        assert_eq!(state.popup_count(), 1);
    }

    #[test]
    fn stopping_popups_removes_them_in_order_and_resumes() {
        let mut state = WindowNotifications::new();
        let mut actions = Vec::new();
        state.stop_popups(&mut |action| record(&mut actions, action));
        assert!(actions.is_empty());

        make_popup(&mut state, b"a", false);
        make_popup(&mut state, b"b", true);
        actions.clear();
        state.stop_popups(&mut |action| record(&mut actions, action));
        assert_eq!(
            actions,
            vec![
                (ActionKind::RemovePopup, 1, Vec::new(), 0, false),
                (ActionKind::RemovePopup, 2, Vec::new(), 0, false),
                (ActionKind::ResumePower, 0, Vec::new(), 0, false),
            ]
        );
        assert_eq!(state.popup_count(), 0);

        actions.clear();
        state.stop_popups(&mut |action| record(&mut actions, action));
        assert!(actions.is_empty());
    }

    #[test]
    fn song_titles_replace_song_popups_and_reset_the_flag() {
        let mut state = WindowNotifications::new();
        // Queued in reverse so that they are made in this order: plain, song1, plain2, song2.
        state.queue(b"prefix \xEF\x80\xA8 song2", 1000, true, 5);
        state.queue(b"plain2", 1000, false, 5);
        state.queue(b"\xEF\x80\xA8  song1", 1000, false, 5);
        state.queue(b"plain", 1000, false, 5);
        for _ in 0..4 {
            let mut ignored = Vec::new();
            state.process_messages(&mut |action| record(&mut ignored, action));
        }
        assert_eq!(state.popup_count(), 4);

        let mut actions = Vec::new();
        state.process_song_titles(false, true, b"X", 5, &mut |action| {
            record(&mut actions, action)
        });
        assert!(actions.is_empty());

        state.process_song_titles(true, false, b"X", 5, &mut |action| {
            record(&mut actions, action)
        });
        assert_eq!(
            actions,
            vec![(ActionKind::ResetSongTitleChanged, 0, Vec::new(), 0, false)]
        );
        assert_eq!(state.popup_count(), 4);
        assert_eq!(state.pending_messages(), 0);

        actions.clear();
        state.process_song_titles(true, true, b"", 5, &mut |action| {
            record(&mut actions, action)
        });
        assert_eq!(
            actions,
            vec![(ActionKind::ResetSongTitleChanged, 0, Vec::new(), 0, false)]
        );
        assert_eq!(state.popup_count(), 4);
        assert_eq!(state.pending_messages(), 0);

        actions.clear();
        state.process_song_titles(true, true, b"Title", 6, &mut |action| {
            record(&mut actions, action)
        });
        assert_eq!(
            actions,
            vec![
                (ActionKind::RemovePopup, 4, Vec::new(), 0, false),
                (ActionKind::RemovePopup, 2, Vec::new(), 0, false),
                (ActionKind::ResetSongTitleChanged, 0, Vec::new(), 0, false),
            ]
        );
        assert_eq!(state.popup_count(), 2);
        assert_eq!(state.pending_messages(), 1);

        actions.clear();
        state.process_messages(&mut |action| record(&mut actions, action));
        assert_eq!(
            actions,
            vec![
                (
                    ActionKind::CreatePopup,
                    5,
                    b"\xEF\x80\xA8  Title".to_vec(),
                    6000,
                    false
                ),
                (ActionKind::LayoutPopups, 0, Vec::new(), 0, false),
            ]
        );
        assert_eq!(state.pending_messages(), 0);
        assert_eq!(state.popup_count(), 3);
    }

    #[test]
    fn song_title_duration_uses_the_fallback() {
        let mut state = WindowNotifications::new();
        let mut actions = Vec::new();
        state.process_song_titles(true, true, b"Song", 200, &mut |action| {
            record(&mut actions, action)
        });
        assert_eq!(
            actions,
            vec![(ActionKind::ResetSongTitleChanged, 0, Vec::new(), 0, false)]
        );
        let mut actions = Vec::new();
        state.process_messages(&mut |action| record(&mut actions, action));
        assert_eq!(
            actions,
            vec![
                (ActionKind::PausePower, 0, Vec::new(), 0, false),
                (
                    ActionKind::CreatePopup,
                    1,
                    b"\xEF\x80\xA8  Song".to_vec(),
                    10_000,
                    false
                ),
                (ActionKind::LayoutPopups, 0, Vec::new(), 0, false),
            ]
        );
    }

    #[test]
    fn async_notifications_pause_and_resume() {
        let mut state = WindowNotifications::new();
        let mut actions = Vec::new();

        let first = state.add_async(&mut |action| record(&mut actions, action));
        assert_eq!(first, 1);
        assert_eq!(
            actions,
            vec![(ActionKind::PausePower, 0, Vec::new(), 0, false)]
        );
        let second = state.add_async(&mut |action| record(&mut actions, action));
        assert_eq!(second, 2);
        assert_eq!(actions.len(), 1);
        assert_eq!(state.async_count(), 2);

        actions.clear();
        let mut updated = Vec::new();
        state.update_async(
            |id| {
                updated.push(id);
                true
            },
            &mut |action| record(&mut actions, action),
        );
        assert_eq!(updated, vec![2, 1]);
        assert!(actions.is_empty());

        updated.clear();
        actions.clear();
        state.update_async(
            |id| {
                updated.push(id);
                id != 1
            },
            &mut |action| record(&mut actions, action),
        );
        assert_eq!(updated, vec![2, 1]);
        assert_eq!(
            actions,
            vec![(ActionKind::RemoveAsync, 1, Vec::new(), 0, false)]
        );
        assert_eq!(state.async_count(), 1);

        actions.clear();
        state.update_async(|id| id != 2, &mut |action| record(&mut actions, action));
        assert_eq!(
            actions,
            vec![
                (ActionKind::RemoveAsync, 2, Vec::new(), 0, false),
                (ActionKind::ResumePower, 0, Vec::new(), 0, false),
            ]
        );
        assert_eq!(state.async_count(), 0);

        actions.clear();
        state.update_async(
            |_| panic!("no async notification to update"),
            &mut |action| record(&mut actions, action),
        );
        assert!(actions.is_empty());

        let third = state.add_async(&mut |action| record(&mut actions, action));
        assert_eq!(third, 3);
        assert_eq!(
            actions,
            vec![(ActionKind::PausePower, 0, Vec::new(), 0, false)]
        );

        actions.clear();
        state.update_async(|_| false, &mut |action| record(&mut actions, action));
        assert_eq!(
            actions,
            vec![
                (ActionKind::RemoveAsync, 3, Vec::new(), 0, false),
                (ActionKind::ResumePower, 0, Vec::new(), 0, false),
            ]
        );
    }

    #[test]
    fn removing_every_async_notification_in_one_pass_resumes_once() {
        let mut state = WindowNotifications::new();
        let mut actions = Vec::new();
        state.add_async(&mut |action| record(&mut actions, action));
        state.add_async(&mut |action| record(&mut actions, action));
        actions.clear();
        let mut updated = Vec::new();
        state.update_async(
            |id| {
                updated.push(id);
                false
            },
            &mut |action| record(&mut actions, action),
        );
        assert_eq!(updated, vec![2, 1]);
        assert_eq!(
            actions,
            vec![
                (ActionKind::RemoveAsync, 2, Vec::new(), 0, false),
                (ActionKind::RemoveAsync, 1, Vec::new(), 0, false),
                (ActionKind::ResumePower, 0, Vec::new(), 0, false),
            ]
        );
        assert_eq!(state.async_count(), 0);
    }
}
