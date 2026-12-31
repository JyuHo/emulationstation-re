//! The progress that the notifications of the content installer show.

use crate::text::{sink, Append, Text};
use es_utils::content_installer;
use std::ffi::c_void;

/// Reads the text before `>>>` and gives the percentage. False when there is no `>>>`.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_content_installer_progress(
    info: Text,
    percent: &mut i32,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let info = unsafe { info.get() };
    match content_installer::progress(info) {
        Some((text, value)) => {
            *percent = value;
            // SAFETY: guaranteed by the caller
            unsafe { sink(out, append)(&text) };
            true
        }
        None => false,
    }
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_content_installer_counter(
    current: i32,
    size: i32,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&content_installer::counter(current, size)) }
}

/// The queue of the content installer.
pub struct ContentQueue(content_installer::Queue);

/// # Safety
/// The queue can be used by the caller.
#[no_mangle]
pub extern "C" fn es_content_queue_new() -> Box<ContentQueue> {
    Box::new(ContentQueue(content_installer::Queue::default()))
}

/// # Safety
/// `queue` comes from `es_content_queue_new` and is not used afterwards.
#[no_mangle]
pub unsafe extern "C" fn es_content_queue_free(queue: Option<Box<ContentQueue>>) {
    drop(queue);
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_content_queue_enqueue(
    queue: &mut ContentQueue,
    kind: i32,
    name: Text,
) -> bool {
    // SAFETY: guaranteed by the caller
    queue.0.enqueue(kind, unsafe { name.get() })
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_content_queue_is_queued(
    queue: &ContentQueue,
    kind: i32,
    name: Text,
) -> bool {
    // SAFETY: guaranteed by the caller
    queue.0.is_queued(kind, unsafe { name.get() })
}

/// Takes the next item. Gives its kind and its name, false if none waits.
///
/// # Safety
/// The text and `append` are valid.
#[no_mangle]
pub unsafe extern "C" fn es_content_queue_next(
    queue: &mut ContentQueue,
    kind: &mut i32,
    out: *mut c_void,
    append: Append,
) -> bool {
    match queue.0.take_next() {
        Some(item) => {
            *kind = item.kind;
            // SAFETY: guaranteed by the caller
            unsafe { sink(out, append)(&item.name) };
            true
        }
        None => false,
    }
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_content_queue_finish(queue: &mut ContentQueue, kind: i32, name: Text) {
    // SAFETY: guaranteed by the caller
    queue.0.finish(kind, unsafe { name.get() })
}
