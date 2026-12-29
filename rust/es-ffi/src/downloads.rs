//! The downloads of the updates, the themes and the emulators.

use crate::catalog::{give_release, ReleaseReader};
use crate::text::{append_to_vec, sink, Append, Text};
use es_utils::downloads::{self, Download, Level, Moved, Web};
use std::ffi::c_void;

/// Follows a download. `follower` is what C++ received with it.
type Follow = unsafe extern "C" fn(follower: *mut c_void, moved: Moved);

/// The requests of ES. When one fails, `out` receives what is wrong in place of the answer.
#[repr(C)]
pub struct WebData {
    context: *mut c_void,
    read: unsafe extern "C" fn(*mut c_void, address: Text, out: *mut c_void, Append) -> bool,
    save: unsafe extern "C" fn(
        *mut c_void,
        address: Text,
        file: Text,
        follower: *mut c_void,
        Follow,
        error: *mut c_void,
        Append,
    ) -> bool,
    log: unsafe extern "C" fn(*mut c_void, Level, Text),
}

/// Only made by functions whose caller guarantees that the functions accept `context`, and copy the texts.
pub(crate) struct Requests<'a>(pub &'a WebData);

/// # Safety
/// `follower` is a `&mut dyn FnMut(Moved)` that nothing else uses.
unsafe extern "C" fn follow(follower: *mut c_void, moved: Moved) {
    // SAFETY: guaranteed by the caller
    let follower = unsafe { &mut *follower.cast::<&mut dyn FnMut(Moved)>() };
    follower(moved);
}

impl Web for Requests<'_> {
    fn read(&mut self, address: &[u8]) -> Result<Vec<u8>, Vec<u8>> {
        let mut answer = Vec::new();
        let out = std::ptr::from_mut(&mut answer).cast();
        // SAFETY: see `Requests`; `out` is a `Vec<u8>`
        let is_ok = unsafe { (self.0.read)(self.0.context, address.into(), out, append_to_vec) };
        if is_ok {
            Ok(answer)
        } else {
            Err(answer)
        }
    }

    fn save(
        &mut self,
        address: &[u8],
        file: &[u8],
        mut moved: &mut dyn FnMut(Moved),
    ) -> Result<(), Vec<u8>> {
        let mut error = Vec::new();
        let is_ok = {
            let follower = std::ptr::from_mut(&mut moved).cast();
            let error = std::ptr::from_mut(&mut error).cast();
            let (address, file, web) = (address.into(), file.into(), self.0);
            // SAFETY: see `Requests`; `error` is a `Vec<u8>`, and `follower` is what `follow` expects
            unsafe {
                (web.save)(
                    web.context,
                    address,
                    file,
                    follower,
                    follow,
                    error,
                    append_to_vec,
                )
            }
        };
        if is_ok {
            Ok(())
        } else {
            Err(error)
        }
    }

    fn log(&mut self, level: Level, text: &[u8]) {
        // SAFETY: see `Requests`
        unsafe { (self.0.log)(self.0.context, level, text.into()) }
    }
}

#[repr(C)]
pub struct DownloadData {
    address: Text,
    file: Text,
    label: Text,
    size: i64,
}

impl DownloadData {
    /// # Safety
    /// The texts are valid during `'a`.
    unsafe fn get<'a>(&self) -> Download<'a> {
        // SAFETY: guaranteed by the caller
        unsafe {
            Download {
                address: self.address.get(),
                file: self.file.get(),
                label: self.label.get(),
                size: self.size,
            }
        }
    }
}

/// Downloads a file. `report` receives what to show, each time it changes, and `error` what is wrong.
///
/// # Safety
/// The texts and the functions of `web` are valid, and `report` accepts `out`, and `append` accepts `error`.
#[no_mangle]
pub unsafe extern "C" fn es_download(
    web: &WebData,
    what: &DownloadData,
    out: *mut c_void,
    report: Append,
    error: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (what, mut report, mut tell) =
        unsafe { (what.get(), sink(out, report), sink(error, append)) };
    let result = what.save(&mut Requests(web), &mut report);
    result.inspect_err(|error| tell(error)).is_ok()
}

/// Downloads a branch of a repository of GitHub.
///
/// # Safety
/// The texts and the functions of `web` are valid, and `report` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_download_repository(
    web: &WebData,
    branch: Text,
    what: &DownloadData,
    out: *mut c_void,
    report: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (branch, what, mut report) = unsafe { (branch.get(), what.get(), sink(out, report)) };
    downloads::save_repository(&mut Requests(web), branch, what, &mut report)
}

/// Gives the branch that GitHub shows first.
///
/// # Safety
/// The text and the functions of `web` are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_repository_branch(
    web: &WebData,
    address: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (address, mut out) = unsafe { (address.get(), sink(out, append)) };
    out(&downloads::default_branch(&mut Requests(web), address));
}

/// Gives the latest release of a channel, or what is wrong.
///
/// # Safety
/// The text, the functions of `web` and those of `reader` are valid.
#[no_mangle]
pub unsafe extern "C" fn es_release_find(
    web: &WebData,
    releases: Text,
    is_beta: bool,
    reader: &ReleaseReader,
) -> bool {
    // SAFETY: guaranteed by the caller
    let releases = unsafe { releases.get() };
    let release = downloads::latest_release(&mut Requests(web), releases, is_beta);
    // SAFETY: guaranteed by the caller
    unsafe { give_release(&release, reader) }
}

/// The texts are only valid during the call that gives them.
#[repr(C)]
pub struct ThemeData {
    name: Text,
    address: Text,
    author: Text,
    date: Text,
    image: Text,
    up_to_date: i32,
    size: i32,
}

/// Gives the themes of a list. `address`: where it comes from.
///
/// # Safety
/// The texts are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_theme_list(
    json: Text,
    address: Text,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, theme: &ThemeData),
) {
    // SAFETY: guaranteed by the caller
    let (json, address) = unsafe { (json.get(), address.get()) };
    for theme in downloads::themes(json, address) {
        let data = ThemeData {
            name: theme.name.as_slice().into(),
            address: theme.address.as_slice().into(),
            author: theme.author.as_slice().into(),
            date: theme.date.as_slice().into(),
            image: theme.image.as_slice().into(),
            up_to_date: theme.up_to_date,
            size: theme.size,
        };
        // SAFETY: guaranteed by the caller; it copies the texts
        unsafe { add(out, &data) }
    }
}
