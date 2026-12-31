//! The pages that install themes, bezels, emulators and cores.

use crate::settings_page::Label;
use crate::text::{sink, Append, Text};
use es_utils::installer_rows::{
    self as rows, BuildKind, Choice, Columns, Kind, Lines, Sizes, State,
};
use es_utils::theme_page::Shown;
use std::ffi::c_void;

type Say = unsafe extern "C" fn(context: *mut c_void, piece: Label);

/// Gives the pieces of a text to `say`.
///
/// # Safety
/// `say` accepts `context`, and only uses what it gets before it returns.
unsafe fn pieces(context: *mut c_void, say: Say) -> impl FnMut(Shown) {
    // SAFETY: guaranteed by the caller
    move |piece: Shown| unsafe { say(context, piece.into()) }
}

/// The icon at the left of a row: a constant.
#[no_mangle]
pub extern "C" fn es_installer_sign(state: State, is_pending: bool, is_current: bool) -> Text {
    rows::sign(state, is_pending, is_current).as_bytes().into()
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_is_current_theme(setting: Text, name: Text, address: Text) -> bool {
    // SAFETY: guaranteed by the caller
    let (setting, name, address) = unsafe { (setting.get(), name.get(), address.get()) };
    rows::is_current_theme(setting, name, address)
}

#[repr(C)]
pub struct Theme {
    author: Text,
    date: Text,
    address: Text,
    size: i32,
    stars: i32,
    is_current: bool,
    is_pending: bool,
}

/// # Safety
/// The texts are valid. See `pieces`.
#[no_mangle]
pub unsafe extern "C" fn es_theme_details(theme: &Theme, context: *mut c_void, say: Say) {
    // SAFETY: guaranteed by the caller
    let (author, date, address, mut out) = unsafe {
        let (author, date) = (theme.author.get(), theme.date.get());
        (author, date, theme.address.get(), pieces(context, say))
    };
    let theme = rows::Theme {
        author,
        date,
        address,
        size: theme.size,
        stars: theme.stars,
        is_current: theme.is_current,
        is_pending: theme.is_pending,
    };
    rows::theme_details(&theme, &mut out);
}

/// # Safety
/// The text is valid. See `pieces`.
#[no_mangle]
pub unsafe extern "C" fn es_bezel_details(
    repository: Text,
    is_pending: bool,
    context: *mut c_void,
    say: Say,
) {
    // SAFETY: guaranteed by the caller
    let (repository, mut out) = unsafe { (repository.get(), pieces(context, say)) };
    rows::bezel_details(repository, is_pending, &mut out);
}

#[repr(C)]
pub struct Build {
    kind: BuildKind,
    version: Text,
    size: Text,
}

impl Build {
    /// # Safety
    /// The texts are valid.
    unsafe fn get(&self) -> rows::Build<'_> {
        // SAFETY: guaranteed by the caller
        let (version, size) = unsafe { (self.version.get(), self.size.get()) };
        rows::Build {
            kind: self.kind,
            version,
            size,
        }
    }
}

/// # Safety
/// The texts are valid. See `pieces`.
#[no_mangle]
pub unsafe extern "C" fn es_build_text(build: &Build, context: *mut c_void, say: Say) {
    // SAFETY: guaranteed by the caller
    let (build, mut out) = unsafe { (build.get(), pieces(context, say)) };
    rows::build_text(&build, &mut out);
}

#[repr(C)]
pub struct Program<'a> {
    state: State,
    is_pending: bool,
    description: Text,
    build: Option<&'a Build>,
    version: Text,
    systems: Text,
}

/// # Safety
/// The texts are valid. See `pieces`.
#[no_mangle]
pub unsafe extern "C" fn es_program_details(program: &Program, context: *mut c_void, say: Say) {
    // SAFETY: guaranteed by the caller
    let (build, mut out) = unsafe {
        let build = program.build.map(|build| build.get());
        (build, pieces(context, say))
    };
    // SAFETY: guaranteed by the caller
    let (description, version, systems) = unsafe {
        let description = program.description.get();
        (description, program.version.get(), program.systems.get())
    };
    let program = rows::Program {
        state: program.state,
        is_pending: program.is_pending,
        description,
        build,
        version,
        systems,
    };
    rows::program_details(&program, &mut out);
}

/// Gives what the window of a row offers.
///
/// # Safety
/// `add` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_installer_choices(
    state: State,
    is_used: bool,
    context: *mut c_void,
    add: unsafe extern "C" fn(context: *mut c_void, choice: Choice),
) {
    for choice in rows::choices(state, is_used) {
        // SAFETY: guaranteed by the caller
        unsafe { add(context, *choice) };
    }
}

/// Gives the bezels of a system after The Bezel Project is installed or removed. False if they stay.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_bezels_after(
    current: Text,
    is_installed: bool,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (current, mut out) = unsafe { (current.get(), sink(out, append)) };
    let bezels = rows::bezels_after(current, is_installed);
    if let Some(bezels) = bezels {
        out(bezels.as_bytes());
    }
    bezels.is_some()
}

#[no_mangle]
pub extern "C" fn es_installer_columns(kind: Kind, sizes: &Sizes) -> Columns {
    rows::columns(kind, sizes)
}

#[no_mangle]
pub extern "C" fn es_installer_lines(kind: Kind, sizes: &Sizes, title: f32, details: f32) -> Lines {
    rows::lines(kind, sizes, title, details)
}

/// Whether a theme is in the tab of the page: 0 all, 1 installed, 2 available.
#[no_mangle]
pub extern "C" fn es_theme_tab_shows(tab: u8, is_installed: bool) -> bool {
    rows::theme_tab_shows(tab, is_installed)
}

/// The state of opening a theme: installed ones can be updated.
#[no_mangle]
pub extern "C" fn es_theme_open_state(is_installed: bool) -> State {
    rows::theme_open_state(is_installed)
}

/// The title of a theme, with spaces instead of underscores.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_installer_title(name: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (name, mut out) = unsafe { (name.get(), sink(out, append)) };
    out(&rows::theme_title(name));
}
