//! The pages that install themes, bezels, emulators and cores.

use crate::settings_page::Label;
use crate::text::{sink, Append, ByValue, Text};
use es_utils::installer_rows::{
    self as rows, BezelReload, BuildKind, Choice, Columns, Kind, Lines, ListKey, PageHeights,
    Placement, Reload, ReloadStep, Sizes, State,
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
pub extern "C" fn es_installer_sign(
    ByValue(state): ByValue<State>,
    is_pending: bool,
    is_current: bool,
) -> Text {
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
    ByValue(state): ByValue<State>,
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
pub extern "C" fn es_installer_columns(ByValue(kind): ByValue<Kind>, sizes: &Sizes) -> Columns {
    rows::columns(kind, sizes)
}

#[no_mangle]
pub extern "C" fn es_installer_lines(
    ByValue(kind): ByValue<Kind>,
    sizes: &Sizes,
    title: f32,
    details: f32,
) -> Lines {
    rows::lines(kind, sizes, title, details)
}

/// Where the shared page of the installers is.
#[no_mangle]
pub extern "C" fn es_installer_page_placement(
    screen_width: f32,
    screen_height: f32,
    full_screen: bool,
) -> Placement {
    rows::page_placement(screen_width, screen_height, full_screen)
}

/// The heights of the rows and of the header of the shared page.
#[no_mangle]
pub extern "C" fn es_installer_page_heights(
    size_height: f32,
    screen_height: f32,
    title: f32,
    subtitle: f32,
    buttons: f32,
) -> PageHeights {
    rows::page_heights(size_height, screen_height, title, subtitle, buttons)
}

/// What the shared page does when it comes back on screen.
#[no_mangle]
pub extern "C" fn es_installer_reload_step(ByValue(reload): ByValue<Reload>) -> ReloadStep {
    rows::reload_step(reload)
}

/// Whether the tab changed, and keeps the new one.
#[no_mangle]
pub extern "C" fn es_installer_tab_changed(shown: &mut usize, index: usize) -> bool {
    rows::tab_changed(shown, index)
}

/// What an unhandled direction key does on the shared page.
#[no_mangle]
pub extern "C" fn es_installer_list_key(down: bool, up: bool) -> ListKey {
    rows::list_key(down, up)
}

/// The state shown for the state of an item of the catalog. The value is `catalog::State`.
#[no_mangle]
pub extern "C" fn es_installer_state_of_catalog(state: u8) -> State {
    rows::state_of_catalog(state)
}

/// The name and the text of a message box, one under the other.
///
/// # Safety
/// The texts are valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_installer_named_message(
    name: Text,
    text: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (name, text) = unsafe { (name.get(), text.get()) };
    let message = rows::named_message(name, text);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&message) }
}

/// What the page of the bezels does when it comes back on screen.
#[no_mangle]
pub extern "C" fn es_bezel_reload_step(code: i32) -> BezelReload {
    rows::bezel_reload_step(code)
}

/// Whether a content type is the installation or the removal of the bezels.
#[no_mangle]
pub extern "C" fn es_bezel_is_content(content_type: i32) -> bool {
    rows::is_bezel_content(content_type)
}

/// Whether a content type is the installation of the bezels.
#[no_mangle]
pub extern "C" fn es_bezel_content_installs(content_type: i32) -> bool {
    rows::bezel_content_installs(content_type)
}

/// The state shown in the choices of a bezel set.
#[no_mangle]
pub extern "C" fn es_bezel_state(installed: bool) -> State {
    rows::bezel_state(installed)
}

/// What the list of the bezels says when it is empty.
///
/// # Safety
/// The texts are valid and `say` accepts `context`. See `pieces`.
#[no_mangle]
pub unsafe extern "C" fn es_bezel_list_error(error: Text, context: *mut c_void, say: Say) {
    // SAFETY: guaranteed by the caller
    let error = unsafe { error.get() };
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { pieces(context, say) };
    rows::bezel_list_error(error, &mut out);
}

/// What the removal of the bezels of a system says.
///
/// # Safety
/// The texts are valid and `say` accepts `context`. See `pieces`.
#[no_mangle]
pub unsafe extern "C" fn es_bezel_remove_text(
    system: Text,
    error: Text,
    code: i32,
    context: *mut c_void,
    say: Say,
) {
    // SAFETY: guaranteed by the caller
    let (system, error) = unsafe { (system.get(), error.get()) };
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { pieces(context, say) };
    rows::bezel_remove_text(system, error, code, &mut out);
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
