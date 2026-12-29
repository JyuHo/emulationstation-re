//! The files `es_input.cfg`, that say what the buttons of the pads are for.

use crate::disk::forget;
use crate::list::List;
use crate::settings::to_path;
use crate::text::{sink, Append, Text};
use es_utils::inputs::Input;
use es_utils::os::path_bytes;
use es_utils::pad_config::Search;
use es_utils::pad_files::{self, Device, Found, Pad};
use es_utils::replace::{replace, Kind};
use std::ffi::c_void;
use std::io::ErrorKind;
use std::path::Path;

#[repr(C)]
pub struct NamedInput {
    name: Text,
    input: Input,
}

/// A pad, and what its inputs are for.
#[repr(C)]
pub struct PadInputs {
    kind: Text,
    guid: Text,
    name: Text,
    inputs: List<NamedInput>,
}

impl PadInputs {
    /// # Safety
    /// The list and the texts are valid during `'a`.
    unsafe fn get<'a>(&self) -> Pad<'a> {
        // SAFETY: guaranteed by the caller
        let (kind, guid, name) = unsafe { (self.kind.get(), self.guid.get(), self.name.get()) };
        // SAFETY: guaranteed by the caller
        let inputs = unsafe { self.inputs.get() }.iter();
        // SAFETY: guaranteed by the caller
        let named = |input: &NamedInput| (unsafe { input.name.get() }, input.input);
        Pad {
            kind,
            guid,
            name,
            inputs: inputs.map(named).collect(),
        }
    }
}

/// Receives what was found for a pad.
#[repr(C)]
pub struct PadReader {
    out: *mut c_void,
    /// Called first: the GUID and the name of the pad in the file
    found: unsafe extern "C" fn(out: *mut c_void, guid: Text, name: Text),
    add: unsafe extern "C" fn(out: *mut c_void, name: Text, input: Input),
    warn: unsafe extern "C" fn(out: *mut c_void, is_damaged: bool, text: Text),
    /// Only for the file of Batocera: changes the numbers of an input. False to leave it out
    convert: Option<unsafe extern "C" fn(out: *mut c_void, input: &mut Input) -> bool>,
}

impl PadReader {
    /// # Safety
    /// The functions accept `out`.
    unsafe fn give(&self, found: &Found) {
        // SAFETY: guaranteed by the caller
        unsafe { (self.found)(self.out, found.guid[..].into(), found.name[..].into()) };
        for warning in &found.warnings {
            // SAFETY: guaranteed by the caller
            unsafe { (self.warn)(self.out, false, warning.as_bytes().into()) };
        }
        for (name, input) in &found.inputs {
            // SAFETY: guaranteed by the caller
            unsafe { (self.add)(self.out, name[..].into(), *input) };
        }
    }
}

/// Looks for the configuration of a pad in a file. False if there is none.
///
/// # Safety
/// The texts are valid, and the functions of `reader` accept its `out`.
#[no_mangle]
pub unsafe extern "C" fn es_pad_file_read(
    file: Text,
    guid: Text,
    name: Text,
    search: Search,
    reader: &PadReader,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (file, guid, name) = unsafe { (to_path(file.get()), guid.get(), name.get()) };
    let warn = |error: &str| {
        // SAFETY: guaranteed by the caller
        unsafe { (reader.warn)(reader.out, true, error.as_bytes().into()) }
    };
    let text = match std::fs::read(file) {
        Ok(text) => text,
        Err(error) => {
            if error.kind() != ErrorKind::NotFound {
                warn(&error.to_string());
            }
            return false;
        }
    };
    let found = match (search, reader.convert) {
        (Search::Batocera, Some(convert)) => {
            let convert = |mut input| {
                // SAFETY: guaranteed by the caller
                unsafe { convert(reader.out, &mut input) }.then_some(input)
            };
            pad_files::read_batocera(&text, guid, name, convert)
        }
        _ => pad_files::read(&text, guid, name, search),
    };
    match found {
        Ok(Some(found)) => {
            // SAFETY: guaranteed by the caller
            unsafe { reader.give(&found) };
            true
        }
        Ok(None) => false,
        Err(error) => {
            warn(&error.to_string());
            false
        }
    }
}

/// Puts a pad in a file. False if it cannot be written. `append` receives what is wrong: the file, whose copy was made,
/// or why it cannot be written.
///
/// # Safety
/// The texts and the list are valid, and `append` accepts `error`.
#[no_mangle]
pub unsafe extern "C" fn es_pad_file_save(
    file: Text,
    pad: &PadInputs,
    error: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (path, pad, mut give_error) = unsafe { (file.get(), pad.get(), sink(error, append)) };
    let file: &Path = to_path(path);
    let saved = pad_files::save(file, &pad);
    forget(path);
    forget(&path_bytes(Path::new(&pad_files::damaged(file))));
    match &saved {
        Ok(None) => {}
        Ok(Some(error)) => give_error(error.to_string().as_bytes()),
        Err(error) => give_error(error.to_string().as_bytes()),
    }
    saved.is_ok()
}

/// Writes a file with these pads only. False if it cannot be written.
///
/// # Safety
/// The text and the list are valid.
#[no_mangle]
pub unsafe extern "C" fn es_pad_file_write(file: Text, pads: List<PadInputs>) -> bool {
    // SAFETY: guaranteed by the caller
    let (path, pads) = unsafe { (file.get(), pads.get()) };
    // SAFETY: guaranteed by the caller
    let pads: Vec<Pad> = pads.iter().map(|pad| unsafe { pad.get() }).collect();
    let is_written = replace(to_path(path), &pad_files::list(&pads), Kind::Temporary).is_ok();
    forget(path);
    is_written
}

/// Gives the arguments that describe the pad of a player (from 1) to the launcher.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_pad_arguments(
    player: i32,
    guid: Text,
    name: Text,
    device: Device,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (guid, name, mut give) = unsafe { (guid.get(), name.get(), sink(out, append)) };
    give(&pad_files::arguments(player, guid, name, device));
}
