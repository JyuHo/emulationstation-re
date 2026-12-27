//! The bezels of The Bezel Project.

use crate::disk::changer;
use crate::downloads::{Requests, WebData};
use crate::settings_page::Label;
use crate::text::{Text, Texts};
use es_utils::bezel_project::{Failure, Folders, Games, Project};
use std::ffi::c_void;

#[repr(C)]
pub struct BezelFolders {
    own: Text,
    cache: Text,
    set: Text,
    use_cache: bool,
}

/// Receives a text to translate, then one that is not. They are only valid during the call.
#[repr(C)]
pub struct Tell {
    out: *mut c_void,
    say: unsafe extern "C" fn(out: *mut c_void, label: Label, text: Text),
}

/// # Safety
/// The texts of `folders` and the functions of `web` are valid during `'a`.
unsafe fn project<'a>(requests: &'a mut Requests, folders: &BezelFolders) -> Project<'a> {
    // SAFETY: guaranteed by the caller
    let (own, cache, set) = unsafe { (folders.own.get(), folders.cache.get(), folders.set.get()) };
    Project {
        web: requests,
        disk: changer(folders.use_cache),
        folders: Folders { own, cache, set },
    }
}

/// # Safety
/// The function of `error` accepts its `out`, and copies the texts.
unsafe fn explain(failure: &Failure, error: &Tell) {
    // SAFETY: guaranteed by the caller
    unsafe {
        (error.say)(
            error.out,
            failure.label.into(),
            failure.detail.as_slice().into(),
        );
    }
}

#[repr(C)]
pub struct BezelSystem {
    name: Text,
    repository: Text,
    is_installed: bool,
}

/// Gives the systems that have bezels, among those that ES has. If there is no list, `error` tells why.
///
/// # Safety
/// The texts and the functions of `web` are valid, `add` accepts `out` and `error` is right.
#[no_mangle]
pub unsafe extern "C" fn es_bezels_list(
    web: &WebData,
    folders: &BezelFolders,
    known: Texts,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, system: &BezelSystem),
    error: &Tell,
) {
    let mut requests = Requests(web);
    // SAFETY: guaranteed by the caller
    let (mut project, known) = unsafe { (project(&mut requests, folders), known.get()) };
    let result = project.list(&known, |system, is_installed| {
        let system = BezelSystem {
            name: system.name.into(),
            repository: system.repository.into(),
            is_installed,
        };
        // SAFETY: guaranteed by the caller; it copies the texts
        unsafe { add(out, &system) }
    });
    if let Err(failure) = result {
        // SAFETY: guaranteed by the caller
        unsafe { explain(&failure, error) }
    }
}

#[repr(C)]
pub struct BezelGames {
    folder: Text,
    extensions: Texts,
}

/// Installs the bezels of a system, and gives how many games have their own, or -1 when `error` tells why it failed.
/// `games`: null if ES does not have the system. `report` receives what to show.
///
/// # Safety
/// The texts and the functions of `web` are valid, and so are `report` and `error`.
#[no_mangle]
pub unsafe extern "C" fn es_bezels_install(
    web: &WebData,
    folders: &BezelFolders,
    name: Text,
    games: Option<&BezelGames>,
    report: &Tell,
    error: &Tell,
) -> i32 {
    let mut requests = Requests(web);
    // SAFETY: guaranteed by the caller
    let (mut project, name) = unsafe { (project(&mut requests, folders), name.get()) };
    // SAFETY: guaranteed by the caller
    let games = games.map(|games| unsafe {
        Games {
            folder: games.folder.get(),
            extensions: games.extensions.get(),
        }
    });
    let result = project.install(name, games.as_ref(), &mut |label, text| {
        // SAFETY: guaranteed by the caller; it copies the texts
        unsafe { (report.say)(report.out, label.into(), text.into()) }
    });
    match result {
        Ok(count) => count.try_into().unwrap_or(i32::MAX),
        Err(failure) => {
            // SAFETY: guaranteed by the caller
            unsafe { explain(&failure, error) }
            -1
        }
    }
}

/// Removes the bezels of a system. False if some are left, or if `error` tells why it cannot.
///
/// # Safety
/// The texts and the functions of `web` are valid, and `error` is right.
#[no_mangle]
pub unsafe extern "C" fn es_bezels_remove(
    web: &WebData,
    folders: &BezelFolders,
    name: Text,
    error: &Tell,
) -> bool {
    let mut requests = Requests(web);
    // SAFETY: guaranteed by the caller
    let (project, name) = unsafe { (project(&mut requests, folders), name.get()) };
    project.remove(name).unwrap_or_else(|failure| {
        // SAFETY: guaranteed by the caller
        unsafe { explain(&failure, error) }
        false
    })
}
