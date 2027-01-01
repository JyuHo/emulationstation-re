//! The search screen of the scraper: the engines, their results and the texts they show.

use crate::settings_page::Label;
use crate::text::{append_to_vec, Append, Text, Texts};
use es_utils::metadata::{from_number, Id};
use es_utils::scraper_search::{
    self as search, Cell, Event, Extract, FixedEntries, GridLayout, Host, InputAction, Message,
    MetadataLayout, PairCells, SearchResult, Size, StartKind, Status,
};
use es_utils::theme_page::Shown;
use std::ffi::c_void;

/// `EsScraperSearchStart` of `es_rust_scraper_search.h`.
#[repr(C)]
pub struct EngineStart {
    name: Text,
    kind: StartKind,
    query_is_manual_scrape: bool,
}

/// `EsScraperSearchSources` of `es_rust_scraper_search.h`.
#[repr(C)]
pub struct Sources {
    registry: Texts,
    supported: *const u8,
    excluded: Text,
    configured: Text,
    configured_exists: bool,
    configured_supported: bool,
    name_override: Text,
    is_manual_scrape: bool,
}

#[repr(C)]
pub struct ResultUrl {
    id: u8,
    url: Text,
}

/// `EsScraperSearchResult` of `es_rust_scraper_search.h`.
#[repr(C)]
pub struct ResultView {
    name: Text,
    desc: Text,
    rating: Text,
    release_date: Text,
    developer: Text,
    publisher: Text,
    genre: Text,
    players: Text,
    urls: *const ResultUrl,
    url_count: usize,
}

/// # Safety
/// The fields of the result are valid during the call.
unsafe fn result_from_ffi(result: &ResultView) -> SearchResult {
    // SAFETY: guaranteed by the caller
    let urls = if result.url_count == 0 {
        &[][..]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(result.urls, result.url_count) }
    };
    // SAFETY: guaranteed by the caller
    let (name, desc, rating, release_date, developer, publisher, genre, players) = unsafe {
        (
            result.name.get().to_vec(),
            result.desc.get().to_vec(),
            result.rating.get().to_vec(),
            result.release_date.get().to_vec(),
            result.developer.get().to_vec(),
            result.publisher.get().to_vec(),
            result.genre.get().to_vec(),
            result.players.get().to_vec(),
        )
    };
    SearchResult {
        name,
        desc,
        rating,
        release_date,
        developer,
        publisher,
        genre,
        players,
        urls: urls
            .iter()
            .map(|url| {
                let id = from_number(usize::from(url.id)).map_or(Id::Image, |field| field.id);
                // SAFETY: guaranteed by the caller
                (id, unsafe { url.url.get() }.to_vec())
            })
            .collect(),
    }
}

unsafe extern "C" fn add_result(out: *mut c_void, result: &ResultView) {
    // SAFETY: `out` is the Vec of the caller, and the result is valid during the call
    unsafe {
        (*out.cast::<Vec<SearchResult>>()).push(result_from_ffi(result));
    }
}

#[repr(C)]
pub struct InfoPane {
    has_result: bool,
    name: Text,
    desc: Text,
    thumbnail: Text,
    rating: Text,
    rating_visible: bool,
    release_date: Text,
    developer: Text,
    publisher: Text,
    genre: Text,
    players: Text,
}

#[repr(u8)]
pub enum DoneKind {
    InvalidConfigured,
    SkipRow,
    Group,
    Row,
}

/// `EsScraperSearchDoneItem` of `es_rust_scraper_search.h`.
#[repr(C)]
pub struct DoneItem {
    kind: DoneKind,
    text: Label,
    user_data: Text,
    engine: usize,
    result: usize,
}

#[repr(C)]
pub struct HostFunctions {
    context: *mut c_void,
    resolve_status: unsafe extern "C" fn(*mut c_void) -> Status,
    resolve_current_item: unsafe extern "C" fn(*mut c_void, *mut c_void, Append),
    resolve_status_string: unsafe extern "C" fn(*mut c_void, *mut c_void, Append),
    engine_status: unsafe extern "C" fn(*mut c_void, usize) -> Status,
    engine_read_results: unsafe extern "C" fn(
        *mut c_void,
        usize,
        *mut c_void,
        unsafe extern "C" fn(*mut c_void, &ResultView),
    ),
    engine_status_string: unsafe extern "C" fn(*mut c_void, usize, *mut c_void, Append),
    engine_extract: unsafe extern "C" fn(*mut c_void, usize) -> Extract,
    engine_search_again: unsafe extern "C" fn(*mut c_void, usize) -> bool,
    engine_override_and_search: unsafe extern "C" fn(*mut c_void, usize, Text) -> bool,
    engine_game_name: unsafe extern "C" fn(*mut c_void, usize, *mut c_void, Append),
    engine_reset_handle: unsafe extern "C" fn(*mut c_void, usize),
    engine_store_results: unsafe extern "C" fn(*mut c_void, usize),
    engine_set_error: unsafe extern "C" fn(*mut c_void, usize, Text),
}

struct Callbacks<'a> {
    functions: &'a HostFunctions,
}

impl Callbacks<'_> {
    fn text(&self, get: impl FnOnce(*mut c_void, *mut c_void, Append)) -> Vec<u8> {
        let mut out = Vec::new();
        // SAFETY: `out` is a Vec for `append_to_vec`, and the function is valid for the call
        get(
            self.functions.context,
            (&mut out as *mut Vec<u8>).cast::<c_void>(),
            append_to_vec,
        );
        out
    }
}

impl Host for Callbacks<'_> {
    fn resolve_status(&mut self) -> Status {
        // SAFETY: guaranteed by the caller of the update
        unsafe { (self.functions.resolve_status)(self.functions.context) }
    }

    fn resolve_current_item(&mut self) -> Vec<u8> {
        let function = self.functions.resolve_current_item;
        self.text(|context, out, append| {
            // SAFETY: guaranteed by the caller of the update
            unsafe { function(context, out, append) };
        })
    }

    fn resolve_status_string(&mut self) -> Vec<u8> {
        let function = self.functions.resolve_status_string;
        self.text(|context, out, append| {
            // SAFETY: guaranteed by the caller of the update
            unsafe { function(context, out, append) };
        })
    }

    fn engine_status(&mut self, engine: usize) -> Status {
        // SAFETY: guaranteed by the caller of the update
        unsafe { (self.functions.engine_status)(self.functions.context, engine) }
    }

    fn engine_results(&mut self, engine: usize) -> Vec<SearchResult> {
        let mut results = Vec::new();
        // SAFETY: `results` is a Vec for `add_result`, and the functions are valid for the call
        unsafe {
            (self.functions.engine_read_results)(
                self.functions.context,
                engine,
                (&mut results as *mut Vec<SearchResult>).cast::<c_void>(),
                add_result,
            );
        }
        results
    }

    fn engine_status_string(&mut self, engine: usize) -> Vec<u8> {
        let function = self.functions.engine_status_string;
        self.text(|context, out, append| {
            // SAFETY: guaranteed by the caller of the update
            unsafe { function(context, engine, out, append) };
        })
    }

    fn engine_try_extract(&mut self, engine: usize) -> Extract {
        // SAFETY: guaranteed by the caller of the update
        unsafe { (self.functions.engine_extract)(self.functions.context, engine) }
    }

    fn engine_search_again(&mut self, engine: usize) -> bool {
        // SAFETY: guaranteed by the caller of the update
        unsafe { (self.functions.engine_search_again)(self.functions.context, engine) }
    }

    fn engine_override_and_search(&mut self, engine: usize, name_override: &[u8]) -> bool {
        // SAFETY: the text is valid during the call
        unsafe {
            (self.functions.engine_override_and_search)(
                self.functions.context,
                engine,
                name_override.into(),
            )
        }
    }

    fn engine_game_name(&mut self, engine: usize) -> Vec<u8> {
        let function = self.functions.engine_game_name;
        self.text(|context, out, append| {
            // SAFETY: guaranteed by the caller of the update
            unsafe { function(context, engine, out, append) };
        })
    }

    fn engine_reset_handle(&mut self, engine: usize) {
        // SAFETY: guaranteed by the caller of the update
        unsafe { (self.functions.engine_reset_handle)(self.functions.context, engine) };
    }

    fn engine_store_results(&mut self, engine: usize) {
        // SAFETY: guaranteed by the caller of the update
        unsafe { (self.functions.engine_store_results)(self.functions.context, engine) };
    }

    fn engine_set_error(&mut self, engine: usize, error: &[u8]) {
        // SAFETY: the text is valid during the call
        unsafe {
            (self.functions.engine_set_error)(self.functions.context, engine, error.into());
        }
    }
}

pub type Say = unsafe extern "C" fn(context: *mut c_void, piece: Label);

unsafe fn pieces(context: *mut c_void, say: Say) -> impl FnMut(Shown) {
    // SAFETY: guaranteed by the caller
    move |piece: Shown| unsafe { say(context, piece.into()) }
}

#[repr(u8)]
pub enum EventKind {
    SearchError,
    SearchDone,
    UpdateBusyAnim,
    ResolveDone,
    ResolveError,
}

#[repr(C)]
pub struct UpdateInfo {
    update_busy_anim: bool,
    has_message: bool,
}

/// The columns, rows and scale of the box art of the search screen.
#[no_mangle]
pub extern "C" fn es_scraper_search_grid() -> GridLayout {
    search::grid_layout()
}

/// Where the picture of the result goes, according to the direction of the texts.
#[no_mangle]
pub extern "C" fn es_scraper_search_thumbnail_cell(is_rtl: bool) -> Cell {
    search::thumbnail_cell(is_rtl)
}

/// Where the metadata grid goes, according to the direction of the texts.
#[no_mangle]
pub extern "C" fn es_scraper_search_metadata_cell(is_rtl: bool) -> Cell {
    search::metadata_cell(is_rtl)
}

/// Where the label and the value of a metadata pair go.
#[no_mangle]
pub extern "C" fn es_scraper_search_metadata_pair_cells(is_rtl: bool, row: i32) -> PairCells {
    search::metadata_pair_cells(is_rtl, row)
}

/// The largest size of the box art in its column.
#[no_mangle]
pub extern "C" fn es_scraper_search_thumbnail_max_size(col_width: f32, row_height: f32) -> Size {
    search::thumbnail_max_size(col_width, row_height)
}

/// Whether the metadata grid is tall enough for its pairs.
#[no_mangle]
pub extern "C" fn es_scraper_search_metadata_needed(grid_height: f32, pair_count: usize) -> bool {
    search::metadata_resize_needed(grid_height, pair_count)
}

/// The heights and widths of the metadata grid once its labels are measured.
#[no_mangle]
pub extern "C" fn es_scraper_search_metadata_layout(
    grid_width: f32,
    grid_height: f32,
    max_label_width: f32,
    letter_height: f32,
    font_height: f32,
) -> MetadataLayout {
    search::metadata_layout(
        grid_width,
        grid_height,
        max_label_width,
        letter_height,
        font_height,
    )
}

/// The entries of the grid that do not depend on the results.
#[no_mangle]
pub extern "C" fn es_scraper_search_fixed_entries() -> FixedEntries {
    search::fixed_entries()
}

#[no_mangle]
pub extern "C" fn es_scraper_search_new() -> *mut search::ScraperSearch {
    Box::into_raw(Box::new(search::ScraperSearch::new()))
}

/// # Safety
/// `state` comes from `es_scraper_search_new`, and is not used after this.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_search_free(state: *mut search::ScraperSearch) {
    if !state.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(state) });
    }
}

#[no_mangle]
pub extern "C" fn es_scraper_search_begin(state: &mut search::ScraperSearch) {
    state.begin_search();
}

/// Chooses the engines. `start` creates the handle and says whether it could.
///
/// # Safety
/// The sources are valid, and `start` accepts its context.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_search_choose(
    state: &mut search::ScraperSearch,
    sources: &Sources,
    context: *mut c_void,
    start: unsafe extern "C" fn(*mut c_void, &EngineStart) -> bool,
) {
    // SAFETY: guaranteed by the caller
    let registry = unsafe { sources.registry.get() };
    let supported: Vec<bool> = if registry.is_empty() {
        Vec::new()
    } else {
        // SAFETY: guaranteed by the caller: one byte for each name
        unsafe { std::slice::from_raw_parts(sources.supported, registry.len()) }
            .iter()
            .map(|supported| *supported != 0)
            .collect()
    };
    // SAFETY: guaranteed by the caller
    let (excluded, configured, name_override) = unsafe {
        (
            sources.excluded.get(),
            sources.configured.get(),
            sources.name_override.get(),
        )
    };
    let sources = search::Sources {
        registry: &registry,
        supported: &supported,
        excluded,
        configured,
        configured_exists: sources.configured_exists,
        configured_supported: sources.configured_supported,
        name_override,
        is_manual_scrape: sources.is_manual_scrape,
    };
    state.choose_engines(&sources, |started| {
        let engine = EngineStart {
            name: started.name.as_slice().into(),
            kind: started.kind,
            query_is_manual_scrape: started.query_is_manual_scrape,
        };
        // SAFETY: guaranteed by the caller
        unsafe { start(context, &engine) }
    });
}

/// Gives the text of the busy box with the state of each engine.
///
/// # Safety
/// `say` accepts its context.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_search_busy_text(
    state: &search::ScraperSearch,
    context: *mut c_void,
    say: Say,
) {
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { pieces(context, say) };
    state.busy_anim_text(&mut out);
}

/// Gives the pieces of the window that shows a search error.
///
/// # Safety
/// The text is valid, and `say` accepts its context.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_search_error_text(error: Text, context: *mut c_void, say: Say) {
    // SAFETY: guaranteed by the caller
    let (error, mut out) = unsafe { (error.get(), pieces(context, say)) };
    search::error_message(error, &mut out);
}

/// # Safety
/// `state` is valid, the text is valid, and `say` accepts its context.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_search_stop(state: &mut search::ScraperSearch) {
    state.stop();
}

#[no_mangle]
pub extern "C" fn es_scraper_search_finish_done(state: &mut search::ScraperSearch) {
    state.finish_done();
}

#[no_mangle]
pub extern "C" fn es_scraper_search_is_blocked(state: &search::ScraperSearch) -> bool {
    state.is_blocked()
}

/// The index of the chosen result, or -1.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_search_selected_index(
    state: &search::ScraperSearch,
    is_list_selected: bool,
    user_data: Text,
) -> i32 {
    // SAFETY: guaranteed by the caller
    state.selected_index(is_list_selected, unsafe { user_data.get() })
}

/// Gives the new values of the information pane, or returns false when the cursor did not move.
///
/// # Safety
/// The text, `fill` and its context are valid.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_search_update_info_pane(
    state: &mut search::ScraperSearch,
    cursor_index: i32,
    is_list_selected: bool,
    user_data: Text,
    context: *mut c_void,
    fill: unsafe extern "C" fn(*mut c_void, &InfoPane),
) -> bool {
    // SAFETY: guaranteed by the caller
    let Some(info) = state.update_info_pane(
        cursor_index,
        is_list_selected,
        // SAFETY: guaranteed by the caller
        unsafe { user_data.get() },
    ) else {
        return false;
    };
    let pane = InfoPane {
        has_result: info.has_result,
        name: info.name.as_slice().into(),
        desc: info.desc.as_slice().into(),
        thumbnail: info.thumbnail.as_slice().into(),
        rating: info.rating.as_slice().into(),
        rating_visible: info.rating_visible,
        release_date: info.release_date.as_slice().into(),
        developer: info.developer.as_slice().into(),
        publisher: info.publisher.as_slice().into(),
        genre: info.genre.as_slice().into(),
        players: info.players.as_slice().into(),
    };
    // SAFETY: guaranteed by the caller
    unsafe { fill(context, &pane) };
    true
}

#[no_mangle]
pub extern "C" fn es_scraper_search_input(
    state: &search::ScraperSearch,
    is_back_down: bool,
    is_ok_down: bool,
) -> InputAction {
    state.input_action(is_back_down, is_ok_down)
}

/// The result is accepted: says whether C++ starts resolving its medias, and gives the text that
/// the busy box shows while it does.
///
/// # Safety
/// The result is valid, and `say` accepts its context.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_search_return_result(
    state: &mut search::ScraperSearch,
    result: &ResultView,
    context: *mut c_void,
    say: Say,
) -> bool {
    // SAFETY: guaranteed by the caller
    let result = unsafe { result_from_ffi(result) };
    let has_media = state.return_result(&result);
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { pieces(context, say) };
    Message::Downloading.write(&mut out);
    has_media
}

/// Gives the groups and rows of the result list. Returns whether C++ resets its cursor.
///
/// # Safety
/// The registry and `add` are valid for the call.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_search_plan_done(
    state: &search::ScraperSearch,
    is_really_finished: bool,
    valid_configured_scraper: bool,
    registry: Texts,
    context: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, &DoneItem),
) -> bool {
    // SAFETY: guaranteed by the caller
    let registry = unsafe { registry.get() };
    let plan = state.plan_done(is_really_finished, valid_configured_scraper, &registry);
    for item in &plan.items {
        let (kind, text, user_data, engine, result) = match item {
            search::DoneItem::InvalidConfigured(message) => (
                DoneKind::InvalidConfigured,
                Shown {
                    text: message,
                    is_translated: false,
                }
                .into(),
                b"".as_slice().into(),
                0,
                0,
            ),
            search::DoneItem::SkipRow(label) => (
                DoneKind::SkipRow,
                (*label).into(),
                b"".as_slice().into(),
                0,
                0,
            ),
            search::DoneItem::Group(name) => (
                DoneKind::Group,
                Shown {
                    text: name,
                    is_translated: false,
                }
                .into(),
                b"".as_slice().into(),
                0,
                0,
            ),
            search::DoneItem::Row {
                text,
                user_data,
                engine,
                result,
            } => (
                DoneKind::Row,
                Shown {
                    text,
                    is_translated: false,
                }
                .into(),
                user_data.as_slice().into(),
                *engine,
                *result,
            ),
        };
        let item = DoneItem {
            kind,
            text,
            user_data,
            engine,
            result,
        };
        // SAFETY: guaranteed by the caller
        unsafe { add(context, &item) };
    }
    plan.reset_cursor
}

/// Polls the handles and gives what C++ must show.
///
/// # Safety
/// The host functions, the callbacks and their contexts are valid for the call.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_search_update(
    state: &mut search::ScraperSearch,
    functions: &HostFunctions,
    message_context: *mut c_void,
    say: Say,
    event_context: *mut c_void,
    event: unsafe extern "C" fn(*mut c_void, EventKind, Text, bool),
    out: &mut UpdateInfo,
) {
    let mut host = Callbacks { functions };
    let update = state.update(&mut host);
    out.update_busy_anim = update.update_busy_anim;
    out.has_message = update.message.is_some();
    if let Some(message) = update.message {
        // SAFETY: guaranteed by the caller
        let mut emit = unsafe { pieces(message_context, say) };
        message.write(&mut emit);
    }
    for event_item in update.events {
        let (kind, text, flag) = match event_item {
            Event::SearchError(error) => (EventKind::SearchError, error, false),
            Event::SearchDone(is_really_finished) => {
                (EventKind::SearchDone, Vec::new(), is_really_finished)
            }
            Event::UpdateBusyAnim => (EventKind::UpdateBusyAnim, Vec::new(), false),
            Event::ResolveDone => (EventKind::ResolveDone, Vec::new(), false),
            Event::ResolveError(error) => (EventKind::ResolveError, error, false),
        };
        // SAFETY: guaranteed by the caller
        unsafe { event(event_context, kind, text.as_slice().into(), flag) };
    }
}
