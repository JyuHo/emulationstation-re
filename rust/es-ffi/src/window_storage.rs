//! External storage requests: parsing, prompts, queue state and the next host action.

use crate::text::{append_to_vec, Append, Text};
use es_utils::window_storage::{self, ButtonEffect, Message, Operation, Step, WindowStorage};
use std::ffi::c_void;

/// `EsStorageMessage` of `es_rust_window_storage.h`.
#[repr(u8)]
enum MessageKind {
    GameDriveDetected,
    Device,
    Model,
    Size,
    Mount,
    MergePrompt,
    MergeFutureBoots,
    NewDriveDetected,
    FormatPrompt,
    FormatErases,
    NotAvailable,
    NoIgnoreThisTime,
    NoIgnoreForever,
    YesMergeDrive,
    Yes,
    No,
    YesFormatMerge,
    NoIgnore,
    AreYouSure,
    MergeFailed,
    FormatFailed,
    CheckLogs,
    Ok,
    MergeRequested,
    StartingFormat,
    AddingIgnore,
    ReloadedGames,
}

/// `EsStorageSay` of `es_rust_window_storage.h`.
type Say = unsafe extern "C" fn(*mut c_void, MessageKind, *mut c_void, Append);

/// `EsStorageTexts` of `es_rust_window_storage.h`.
#[repr(C)]
pub struct Texts {
    context: *mut c_void,
    say: Option<Say>,
}

struct Sayer<'a> {
    texts: &'a Texts,
}

impl Sayer<'_> {
    fn say(&mut self, message: Message) -> Vec<u8> {
        let kind = match message {
            Message::GameDriveDetected => MessageKind::GameDriveDetected,
            Message::Device => MessageKind::Device,
            Message::Model => MessageKind::Model,
            Message::Size => MessageKind::Size,
            Message::Mount => MessageKind::Mount,
            Message::MergePrompt => MessageKind::MergePrompt,
            Message::MergeFutureBoots => MessageKind::MergeFutureBoots,
            Message::NewDriveDetected => MessageKind::NewDriveDetected,
            Message::FormatPrompt => MessageKind::FormatPrompt,
            Message::FormatErases => MessageKind::FormatErases,
            Message::NotAvailable => MessageKind::NotAvailable,
            Message::NoIgnoreThisTime => MessageKind::NoIgnoreThisTime,
            Message::NoIgnoreForever => MessageKind::NoIgnoreForever,
            Message::YesMergeDrive => MessageKind::YesMergeDrive,
            Message::Yes => MessageKind::Yes,
            Message::No => MessageKind::No,
            Message::YesFormatMerge => MessageKind::YesFormatMerge,
            Message::NoIgnore => MessageKind::NoIgnore,
            Message::AreYouSure => MessageKind::AreYouSure,
            Message::MergeFailed => MessageKind::MergeFailed,
            Message::FormatFailed => MessageKind::FormatFailed,
            Message::CheckLogs => MessageKind::CheckLogs,
            Message::Ok => MessageKind::Ok,
            Message::MergeRequested => MessageKind::MergeRequested,
            Message::StartingFormat => MessageKind::StartingFormat,
            Message::AddingIgnore => MessageKind::AddingIgnore,
            Message::ReloadedGames => MessageKind::ReloadedGames,
        };
        let mut out = Vec::new();
        if let Some(say) = self.texts.say {
            // SAFETY: the caller gives a valid callback and context, and `append_to_vec` accepts `out`
            unsafe {
                say(
                    self.texts.context,
                    kind,
                    (&mut out as *mut Vec<u8>).cast::<c_void>(),
                    append_to_vec,
                )
            };
        }
        out
    }
}

/// `EsStorageOperation` of `es_rust_window_storage.h`.
#[repr(u8)]
#[derive(Clone, Copy)]
enum FfiOperation {
    Merge,
    Format,
    Ignore,
}

/// `EsStorageButton` of `es_rust_window_storage.h`.
#[repr(u8)]
#[derive(Clone, Copy)]
enum FfiButton {
    Dismiss,
    IgnoreForever,
    Merge,
    ConfirmFormat,
    Format,
}

/// `EsStorageStep` of `es_rust_window_storage.h`.
#[repr(u8)]
#[derive(Clone, Copy)]
enum FfiStep {
    None,
    Prompt,
    Start,
    Reload,
}

/// `EsStorageField` of `es_rust_window_storage.h`.
#[repr(u8)]
#[derive(Clone, Copy)]
pub enum Field {
    Message,
    Notification,
    Button,
    MountPoint,
    DeviceName,
    UniqueId,
}

/// `EsStorageGive` of `es_rust_window_storage.h`.
pub type Give = unsafe extern "C" fn(*mut c_void, Field, usize, Text);

/// `EsStorageReply` of `es_rust_window_storage.h`.
#[repr(C)]
pub struct Reply {
    step: FfiStep,
    operation: FfiOperation,
    button_count: usize,
    buttons: [FfiButton; 3],
}

fn effect_of(effect: ButtonEffect) -> FfiButton {
    match effect {
        ButtonEffect::Dismiss => FfiButton::Dismiss,
        ButtonEffect::IgnoreForever => FfiButton::IgnoreForever,
        ButtonEffect::Merge => FfiButton::Merge,
        ButtonEffect::ConfirmFormat => FfiButton::ConfirmFormat,
        ButtonEffect::Format => FfiButton::Format,
    }
}

fn give(give: Option<Give>, out: *mut c_void, field: Field, index: usize, text: &[u8]) {
    if let Some(give) = give {
        let text: Text = text.into();
        // SAFETY: the caller gives a valid callback that accepts `out`
        unsafe { give(out, field, index, text) };
    }
}

fn reply(step: Step, out: *mut c_void, give_callback: Option<Give>) -> Reply {
    let mut reply = Reply {
        step: FfiStep::None,
        operation: FfiOperation::Merge,
        button_count: 0,
        buttons: [FfiButton::Dismiss; 3],
    };

    match step {
        Step::None => {}
        Step::Prompt(prompt) => {
            reply.step = FfiStep::Prompt;
            reply.button_count = prompt.buttons.len();
            give(give_callback, out, Field::Message, 0, &prompt.message);
            for (index, button) in prompt.buttons.iter().enumerate() {
                if let Some(slot) = reply.buttons.get_mut(index) {
                    *slot = effect_of(button.effect);
                }
                give(give_callback, out, Field::Button, index, &button.label);
            }
        }
        Step::Start {
            notification,
            operation,
        } => {
            reply.step = FfiStep::Start;
            let (ffi_operation, field, value) = match operation {
                Operation::Merge { mount_point } => {
                    (FfiOperation::Merge, Field::MountPoint, mount_point)
                }
                Operation::Format { device_name } => {
                    (FfiOperation::Format, Field::DeviceName, device_name)
                }
                Operation::Ignore { unique_id } => {
                    (FfiOperation::Ignore, Field::UniqueId, unique_id)
                }
            };
            reply.operation = ffi_operation;
            give(give_callback, out, Field::Notification, 0, &notification);
            give(give_callback, out, field, 0, &value);
        }
        Step::Reload { notification } => {
            reply.step = FfiStep::Reload;
            give(give_callback, out, Field::Notification, 0, &notification);
        }
    }

    reply
}

#[no_mangle]
pub extern "C" fn es_window_storage_new() -> *mut WindowStorage {
    Box::into_raw(Box::new(window_storage::WindowStorage::new()))
}

/// # Safety
/// `state` comes from `es_window_storage_new`, and nothing uses it any more.
#[no_mangle]
pub unsafe extern "C" fn es_window_storage_free(state: *mut WindowStorage) {
    if !state.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(state) });
    }
}

#[no_mangle]
pub extern "C" fn es_window_storage_set_reload_callback(
    state: &mut WindowStorage,
    has_callback: bool,
) {
    state.set_has_reload_callback(has_callback);
}

/// Feeds a request line. Returns what the host must do next.
///
/// # Safety
/// The texts are valid, and `give_callback` accepts `out` when it is not null.
#[no_mangle]
pub unsafe extern "C" fn es_window_storage_process(
    state: &mut WindowStorage,
    line: Text,
    texts: &Texts,
    out: *mut c_void,
    give_callback: Option<Give>,
) -> Reply {
    let mut sayer = Sayer { texts };
    let mut say = |message| sayer.say(message);
    // SAFETY: guaranteed by the caller
    let step = state.process(unsafe { line.get() }, &mut say);
    reply(step, out, give_callback)
}

/// Chooses a button of the current prompt. Returns what the host must do next.
///
/// # Safety
/// The texts are valid, and `give_callback` accepts `out` when it is not null.
#[no_mangle]
pub unsafe extern "C" fn es_window_storage_choose(
    state: &mut WindowStorage,
    button: usize,
    texts: &Texts,
    out: *mut c_void,
    give_callback: Option<Give>,
) -> Reply {
    let mut sayer = Sayer { texts };
    let mut say = |message| sayer.say(message);
    let step = state.choose(button, &mut say);
    reply(step, out, give_callback)
}

/// Reports the end of the background merge.
///
/// # Safety
/// The texts are valid, and `give_callback` accepts `out` when it is not null.
#[no_mangle]
pub unsafe extern "C" fn es_window_storage_merge_done(
    state: &mut WindowStorage,
    success: bool,
    texts: &Texts,
    out: *mut c_void,
    give_callback: Option<Give>,
) -> Reply {
    let mut sayer = Sayer { texts };
    let mut say = |message| sayer.say(message);
    let step = state.complete_merge(success, &mut say);
    reply(step, out, give_callback)
}

/// Reports the end of the background format.
///
/// # Safety
/// The texts are valid, and `give_callback` accepts `out` when it is not null.
#[no_mangle]
pub unsafe extern "C" fn es_window_storage_format_done(
    state: &mut WindowStorage,
    success: bool,
    texts: &Texts,
    out: *mut c_void,
    give_callback: Option<Give>,
) -> Reply {
    let mut sayer = Sayer { texts };
    let mut say = |message| sayer.say(message);
    let step = state.complete_format(success, &mut say);
    reply(step, out, give_callback)
}

/// Reports the end of the background ignore.
///
/// # Safety
/// The texts are valid, and `give_callback` accepts `out` when it is not null.
#[no_mangle]
pub unsafe extern "C" fn es_window_storage_ignore_done(
    state: &mut WindowStorage,
    texts: &Texts,
    out: *mut c_void,
    give_callback: Option<Give>,
) -> Reply {
    let mut sayer = Sayer { texts };
    let mut say = |message| sayer.say(message);
    let step = state.complete_ignore(&mut say);
    reply(step, out, give_callback)
}

#[no_mangle]
pub extern "C" fn es_window_storage_is_processing(state: &WindowStorage) -> bool {
    state.is_processing()
}

#[no_mangle]
pub extern "C" fn es_window_storage_queue_size(state: &WindowStorage) -> usize {
    state.queue_size()
}

#[no_mangle]
pub extern "C" fn es_window_storage_needs_reload(state: &WindowStorage) -> bool {
    state.needs_reload()
}
