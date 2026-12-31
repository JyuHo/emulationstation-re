//! The window that shows a picture, the comic books and the choice of a file.

use crate::list::List;
use crate::text::{sink, Append, Text, Texts};
use es_utils::file_browser::{self, File, Kind, StartChoice};
use es_utils::image_viewer::{self, Control, KeyInput, KeyResult, Zoom};
use es_utils::path;
use std::ffi::c_void;

#[no_mangle]
pub extern "C" fn es_zoom_filling(zoom: &Zoom, size: &[f32; 2], screen: &[f32; 2]) -> Zoom {
    zoom.filling(*size, *screen)
}

#[no_mangle]
pub extern "C" fn es_zoom_towards(from: &Zoom, to: &Zoom, time: f32) -> Zoom {
    from.towards(*to, time)
}

#[no_mangle]
pub extern "C" fn es_zoom_grow(zoom: &mut Zoom, difference: f32) {
    zoom.grow(difference);
}

#[no_mangle]
pub extern "C" fn es_zoom_drag(zoom: &mut Zoom, size: &[f32; 2], x: i32, y: i32) {
    zoom.drag(*size, [x, y]);
}

/// Gives the pages of a comic book in their order, by their place in the files.
///
/// # Safety
/// The texts are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_comic_pages(
    files: Texts,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, place: usize),
) {
    // SAFETY: guaranteed by the caller
    for page in image_viewer::pages(&unsafe { files.get() }) {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, page) };
    }
}

/// From the lines of `pdfinfo`.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_pdf_page_count(lines: Texts) -> usize {
    // SAFETY: guaranteed by the caller
    image_viewer::pdf_page_count(&unsafe { lines.get() })
}

/// Gives the arguments of `pdftoppm`, then the path of the picture that it makes.
///
/// # Safety
/// The texts are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_pdf_page(
    pdf: Text,
    folder: Text,
    page: usize,
    dpi: u32,
    out: *mut c_void,
    add: Append,
) {
    // SAFETY: guaranteed by the caller
    let (pdf, folder, mut out) = unsafe { (pdf.get(), folder.get(), sink(out, add)) };
    let (arguments, picture) = image_viewer::pdf_page(pdf, folder, page, dpi);
    for text in arguments.iter().chain([&picture]) {
        out(text);
    }
}

/// The name and the value of each line of `batocera-info`.
///
/// # Safety
/// The texts are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_system_information(
    lines: Texts,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, name: Text, value: Text),
) {
    // SAFETY: guaranteed by the caller
    let lines = unsafe { lines.get() };
    for (name, value) in lines
        .into_iter()
        .filter_map(es_utils::system_information::row)
    {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, Text::from(name), Text::from(value.as_slice())) };
    }
}

/// Whether a name of an archive does not lead out of the folder it is extracted to.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_path_stays_in_folder(name: Text) -> bool {
    // SAFETY: guaranteed by the caller
    path::stays_in_folder(unsafe { name.get() })
}

/// `EsBrowserFile` of `es_rust_views.h`.
#[repr(C)]
pub struct BrowserFile {
    path: Text,
    is_folder: bool,
    is_hidden: bool,
}

/// Gives the files to show, in their order.
///
/// # Safety
/// The lists and their texts are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_browser_entries(
    files: List<BrowserFile>,
    types: u8,
    extensions: Texts,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, place: usize, kind: Kind),
) {
    // SAFETY: guaranteed by the caller
    let (files, extensions) = unsafe { (files.get(), extensions.get()) };
    let file = |file: &BrowserFile| File {
        // SAFETY: guaranteed by the caller
        path: unsafe { file.path.get() },
        is_folder: file.is_folder,
        is_hidden: file.is_hidden,
    };
    let files: Vec<_> = files.iter().map(file).collect();
    for (place, kind) in file_browser::entries(&files, types, &extensions) {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, place, kind) };
    }
}

/// Whether a path is a document: a PDF or a comic book.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_image_viewer_is_document(path: Text) -> bool {
    // SAFETY: guaranteed by the caller
    image_viewer::is_document(unsafe { path.get() })
}

/// Whether a document is a comic book.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_image_viewer_is_comic_book(path: Text) -> bool {
    // SAFETY: guaranteed by the caller
    image_viewer::is_comic_book(unsafe { path.get() })
}

#[repr(C)]
pub struct ShownImages {
    has_selection: bool,
    selected: usize,
}

/// Gives the places of the pictures that exist, and the place of the first one that is opened, among them.
///
/// # Safety
/// The texts are valid, the callbacks accept their arguments, and `result` can be written.
#[no_mangle]
pub unsafe extern "C" fn es_image_viewer_shown_images(
    images: Texts,
    first: Text,
    context: *mut c_void,
    exists: unsafe extern "C" fn(context: *mut c_void, path: Text) -> bool,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, place: usize),
    result: &mut ShownImages,
) {
    // SAFETY: guaranteed by the caller
    let (images, first) = unsafe { (images.get(), first.get()) };
    let mut check = |path: &[u8]| {
        // SAFETY: guaranteed by the caller
        unsafe { exists(context, path.into()) }
    };
    let shown = image_viewer::shown_images(&images, first, &mut check);
    for place in shown.places {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, place) };
    }
    result.has_selection = shown.selected.is_some();
    if let Some(selected) = shown.selected {
        result.selected = selected;
    }
}

/// The zoom to add for this frame of a zoomable picture.
#[no_mangle]
pub extern "C" fn es_zoom_control_zoom_step(
    control: &Control,
    delta_ms: i32,
    out: &mut f32,
) -> bool {
    let Some(step) = control.zoom_step(delta_ms) else {
        return false;
    };
    *out = step;
    true
}

/// The move of the origin for this frame of a zoomable picture.
#[no_mangle]
pub extern "C" fn es_zoom_control_move_step(
    control: &Control,
    delta_ms: i32,
    out: &mut [f32; 2],
) -> bool {
    let Some(step) = control.move_step(delta_ms) else {
        return false;
    };
    *out = step;
    true
}

/// Applies a key to the state of a zoomable picture.
#[no_mangle]
pub extern "C" fn es_zoom_control_input(control: &mut Control, input: &KeyInput) -> KeyResult {
    image_viewer::key_input(control, input)
}

/// Whether the file browser can go up from this folder.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_browser_can_go_parent(path: Text) -> bool {
    // SAFETY: guaranteed by the caller
    file_browser::can_go_parent(unsafe { path.get() })
}

/// Whether a row of the file browser is the chosen file.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_browser_is_selected(
    selected: Text,
    path: Text,
    is_folder: bool,
    types: u8,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (selected, path) = unsafe { (selected.get(), path.get()) };
    file_browser::is_selected(selected, path, is_folder, types)
}

/// What the start button does with the selected row.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_browser_start_choice(
    selected: Text,
    types: u8,
    selected_is_folder: bool,
) -> StartChoice {
    // SAFETY: guaranteed by the caller
    file_browser::start_choice(unsafe { selected.get() }, types, selected_is_folder)
}

/// The icon of a kind of row of the file browser.
#[no_mangle]
pub extern "C" fn es_browser_icon(kind: Kind) -> Text {
    file_browser::icon(kind).as_bytes().into()
}
