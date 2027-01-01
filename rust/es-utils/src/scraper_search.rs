//! The search screen of the scraper: the engines that run, the results they give, the texts that
//! are shown and what the buttons do. C++ keeps the scrapers, their handles and the components.

use crate::case;
use crate::metadata::Id;
use crate::numbers::{to_float, to_integer};
use crate::settings_page::{tr, Label};
use crate::text::split;
use crate::theme_page::Shown;

const CHECKED: &str = "\u{F046} ";
const UNCHECKED: &str = "\u{F096} ";
const FAILED: &str = "\u{F071} ";

/// What a result of a scraper has, as the screen shows it.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct SearchResult {
    pub name: Vec<u8>,
    pub desc: Vec<u8>,
    pub rating: Vec<u8>,
    pub release_date: Vec<u8>,
    pub developer: Vec<u8>,
    pub publisher: Vec<u8>,
    pub genre: Vec<u8>,
    pub players: Vec<u8>,
    /// The media the result has, with their addresses.
    pub urls: Vec<(Id, Vec<u8>)>,
}

impl SearchResult {
    fn url(&self, id: Id) -> Option<&[u8]> {
        self.urls
            .iter()
            .find(|(other, _)| *other == id)
            .map(|(_, url)| url.as_slice())
    }

    fn has_url_key(&self, id: Id) -> bool {
        self.urls.iter().any(|(other, _)| *other == id)
    }

    /// Whether a media has an address to download.
    pub fn has_media(&self) -> bool {
        self.urls.iter().any(|(_, url)| !url.is_empty())
    }
}

/// How an engine is asked.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum StartKind {
    /// A thread builds the handle of the search.
    AsyncBuilder,
    /// The handle of the search is made at once.
    Sync,
}

/// What `search` asks C++ to create for one engine.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Start {
    pub name: Vec<u8>,
    pub kind: StartKind,
    /// Whether the first request uses the parameters of a manual scrape. A fallback on the
    /// configured scraper starts with the parameters that were given to `search`.
    pub query_is_manual_scrape: bool,
}

/// What C++ knows of the scrapers and the settings when a search starts.
pub struct Sources<'a> {
    /// The names of `Scraper::getScraperList`, in its order.
    pub registry: &'a [&'a [u8]],
    /// For each name, whether the scraper exists and supports the system.
    pub supported: &'a [bool],
    /// `DisabledManualScrapers`, separated by `;`.
    pub excluded: &'a [u8],
    /// The configured scraper, `Scraper` in the settings.
    pub configured: &'a [u8],
    pub configured_exists: bool,
    pub configured_supported: bool,
    pub name_override: &'a [u8],
    pub is_manual_scrape: bool,
}

/// The state of the handle of an engine.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Status {
    InProgress,
    Error,
    Done,
}

/// What extracting the handle of an asynchronous builder gave.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Extract {
    /// The handle is not an asynchronous builder.
    NotBuilder,
    /// The handle that the thread built was taken.
    Extracted,
    /// The builder had no handle: the search is asked again.
    NoHandle,
}

/// What the screen says while waiting.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Message {
    Searching,
    Downloading,
    DownloadingItem(Vec<u8>),
}

/// Takes the pieces of a text, one after the other: some are translated.
pub type Out<'a> = &'a mut dyn FnMut(Shown);

fn say(out: Out, label: Label) {
    out(label.into());
}

fn put(out: Out, text: &[u8]) {
    out(Shown {
        text,
        is_translated: false,
    });
}

fn upper(text: &[u8]) -> Vec<u8> {
    let mut text = text.to_vec();
    let length = case::make_upper(&mut text);
    text.truncate(length);
    text
}

impl Message {
    pub fn write(&self, out: Out) {
        match self {
            Self::Searching => say(out, tr("Searching")),
            Self::Downloading => say(out, tr("Downloading")),
            Self::DownloadingItem(item) => {
                say(out, tr("Downloading"));
                put(out, b" ");
                let item = upper(item);
                put(out, &item);
            }
        }
    }
}

/// The window of a search error, before the buttons.
pub fn error_message(error: &[u8], out: Out) {
    say(out, tr("AN ERROR OCCURRED"));
    put(out, b":\n");
    let error = upper(error);
    put(out, &error);
}

#[derive(Clone, Debug, PartialEq, Eq)]
struct Engine {
    name: Vec<u8>,
    name_override: Vec<u8>,
    error: Vec<u8>,
    results: Vec<SearchResult>,
    has_handle: bool,
}

impl Engine {
    fn new(name: Vec<u8>, name_override: Vec<u8>, has_handle: bool) -> Self {
        Self {
            name,
            name_override,
            error: Vec::new(),
            results: Vec::new(),
            has_handle,
        }
    }
}

/// What one group or row of the result list is.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum DoneItem {
    /// The configured scraper is not there anymore.
    InvalidConfigured(Vec<u8>),
    /// No game was found: the player can skip.
    SkipRow(Label),
    /// The name of an engine, above its results.
    Group(Vec<u8>),
    /// One result: its text, the number that identifies it, and where it is.
    Row {
        text: Vec<u8>,
        user_data: Vec<u8>,
        engine: usize,
        result: usize,
    },
}

#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct DonePlan {
    pub items: Vec<DoneItem>,
    pub reset_cursor: bool,
}

/// The texts of the information pane. `has_result` is false when no result is selected.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct InfoPane {
    pub has_result: bool,
    pub name: Vec<u8>,
    pub desc: Vec<u8>,
    pub thumbnail: Vec<u8>,
    pub rating: Vec<u8>,
    pub rating_visible: bool,
    pub release_date: Vec<u8>,
    pub developer: Vec<u8>,
    pub publisher: Vec<u8>,
    pub genre: Vec<u8>,
    pub players: Vec<u8>,
}

/// What a button of the search screen does.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum InputAction {
    /// Let the component below handle it.
    None,
    /// The button is used by the search screen, and does nothing more.
    Consume,
    /// Stop the search and show what was found until then.
    StopAndDone,
}

/// What a frame asks C++ to do after the handles were polled.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Event {
    /// A search failed and must show its error.
    SearchError(Vec<u8>),
    /// The list of results is built again, finished or not.
    SearchDone(bool),
    /// The busy text is built again from the engines.
    UpdateBusyAnim,
    /// The medias of the accepted result are ready.
    ResolveDone,
    /// Resolving the medias failed.
    ResolveError(Vec<u8>),
}

#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Update {
    /// Whether C++ calls `mBusyAnim.update`.
    pub update_busy_anim: bool,
    /// The text to give to `mBusyAnim`, when it changes.
    pub message: Option<Message>,
    pub events: Vec<Event>,
}

/// What C++ gives and does for `update`.
pub trait Host {
    fn resolve_status(&mut self) -> Status;
    fn resolve_current_item(&mut self) -> Vec<u8>;
    fn resolve_status_string(&mut self) -> Vec<u8>;

    fn engine_status(&mut self, engine: usize) -> Status;
    fn engine_results(&mut self, engine: usize) -> Vec<SearchResult>;
    fn engine_status_string(&mut self, engine: usize) -> Vec<u8>;
    fn engine_try_extract(&mut self, engine: usize) -> Extract;
    fn engine_search_again(&mut self, engine: usize) -> bool;
    fn engine_override_and_search(&mut self, engine: usize, name_override: &[u8]) -> bool;
    fn engine_game_name(&mut self, engine: usize) -> Vec<u8>;
    fn engine_reset_handle(&mut self, engine: usize);
    fn engine_store_results(&mut self, engine: usize);
    fn engine_set_error(&mut self, engine: usize, error: &[u8]);
}

/// The state of a search screen.
pub struct ScraperSearch {
    engines: Vec<Engine>,
    block_accept: bool,
    info_pane_cursor: i32,
    resolving: bool,
}

impl Default for ScraperSearch {
    fn default() -> Self {
        Self::new()
    }
}

impl ScraperSearch {
    pub fn new() -> Self {
        Self {
            engines: Vec::new(),
            block_accept: false,
            info_pane_cursor: -1,
            resolving: false,
        }
    }

    /// The beginning of `search`: the old engines and what was shown are forgotten.
    pub fn begin_search(&mut self) {
        self.engines.clear();
        self.block_accept = true;
        self.info_pane_cursor = -1;
        self.resolving = false;
    }

    /// Chooses the engines of a search and asks `create` to make their handles. It gives whether
    /// the handle was made.
    pub fn choose_engines(&mut self, sources: &Sources, mut create: impl FnMut(&Start) -> bool) {
        let mut excluded = Vec::new();
        split(sources.excluded, b';', false, |part| {
            excluded.push(part.to_vec())
        });
        let name_override = sources.name_override.to_vec();
        let is_override_empty = sources.name_override.is_empty();

        for (index, name) in sources.registry.iter().enumerate() {
            if !sources.supported.get(index).copied().unwrap_or(false) {
                continue;
            }
            if excluded.iter().any(|other| other.as_slice() == *name) {
                continue;
            }
            let start = Start {
                name: name.to_vec(),
                kind: if is_override_empty {
                    StartKind::AsyncBuilder
                } else {
                    StartKind::Sync
                },
                query_is_manual_scrape: true,
            };
            let has_handle = create(&start);
            self.engines.push(Engine::new(
                start.name.clone(),
                name_override.clone(),
                has_handle,
            ));
        }

        if self.engines.is_empty() {
            let async_search =
                is_override_empty && sources.configured_exists && sources.configured_supported;
            let start = Start {
                name: sources.configured.to_vec(),
                kind: if async_search {
                    StartKind::AsyncBuilder
                } else {
                    StartKind::Sync
                },
                query_is_manual_scrape: if async_search {
                    true
                } else {
                    sources.is_manual_scrape
                },
            };
            let has_handle = create(&start);
            self.engines
                .push(Engine::new(start.name.clone(), name_override, has_handle));
        }
    }

    /// The whole `search` of the screen, for a caller that creates handles at once.
    pub fn search(&mut self, sources: &Sources, mut create: impl FnMut(&Start) -> bool) {
        self.begin_search();
        self.choose_engines(sources, &mut create);
    }

    pub fn is_blocked(&self) -> bool {
        self.block_accept
    }

    /// The search is finished: the results can be accepted.
    pub fn finish_done(&mut self) {
        self.block_accept = false;
    }

    pub fn stop(&mut self) {
        for engine in &mut self.engines {
            engine.has_handle = false;
        }
        self.resolving = false;
        self.block_accept = false;
    }

    /// The text of the busy box: each engine with a mark.
    pub fn busy_anim_text(&self, out: Out) {
        say(out, tr("Searching"));
        put(out, b"\r\n");
        let mut first = true;
        for engine in &self.engines {
            if !first {
                put(out, b"\r\n");
            }
            first = false;
            if engine.has_handle {
                put(out, UNCHECKED.as_bytes());
                put(out, &engine.name);
            } else if engine.error.is_empty() {
                put(out, CHECKED.as_bytes());
                put(out, &engine.name);
            } else {
                put(out, FAILED.as_bytes());
                put(out, &engine.name);
                put(out, b" : ");
                put(out, &engine.error);
            }
        }
    }

    /// The index of the selected result in the flat list, or -1.
    pub fn selected_index(&self, is_list_selected: bool, user_data: &[u8]) -> i32 {
        if !self.engines.iter().any(|engine| !engine.results.is_empty()) {
            return -1;
        }
        if !is_list_selected {
            return -1;
        }
        to_integer(user_data)
    }

    /// The new values of the information pane, or None when the cursor did not move.
    pub fn update_info_pane(
        &mut self,
        cursor_index: i32,
        is_list_selected: bool,
        user_data: &[u8],
    ) -> Option<InfoPane> {
        if cursor_index == self.info_pane_cursor {
            return None;
        }
        self.info_pane_cursor = cursor_index;
        let index = self.selected_index(is_list_selected, user_data);
        let all: Vec<(&[u8], &SearchResult)> = self
            .engines
            .iter()
            .flat_map(|engine| {
                engine
                    .results
                    .iter()
                    .map(move |result| (engine.name.as_slice(), result))
            })
            .collect();
        let selected = usize::try_from(index)
            .ok()
            .and_then(|index| all.get(index).copied());
        let Some((engine_name, result)) = selected else {
            return Some(InfoPane::default());
        };

        let non_empty = |id: Id| result.url(id).filter(|url| !url.is_empty());
        let thumbnail = match non_empty(Id::Thumbnail) {
            Some(url) => url,
            None => non_empty(Id::Image).unwrap_or_default(),
        };
        let mut thumbnail = thumbnail.to_vec();
        if !thumbnail.is_empty() && engine_name == b"ScreenScraper" {
            thumbnail.extend_from_slice(b"&maxheight=250");
        }

        Some(InfoPane {
            has_result: true,
            name: result.name.clone(),
            desc: result.desc.clone(),
            thumbnail,
            rating: upper(&result.rating),
            rating_visible: to_float(&result.rating) >= 0.0,
            release_date: upper(&result.release_date),
            developer: result.developer.clone(),
            publisher: result.publisher.clone(),
            genre: result.genre.clone(),
            players: result.players.clone(),
        })
    }

    /// What BACK and OK do.
    pub fn input_action(&self, is_back_down: bool, is_ok_down: bool) -> InputAction {
        if is_back_down && self.block_accept && !self.resolving {
            return InputAction::StopAndDone;
        }
        if is_ok_down && self.block_accept {
            return InputAction::Consume;
        }
        InputAction::None
    }

    /// The result is accepted: its medias are resolved first if it has some. True when C++ starts
    /// resolving them.
    pub fn return_result(&mut self, result: &SearchResult) -> bool {
        self.block_accept = true;
        self.resolving = result.has_media();
        self.resolving
    }

    /// The groups and rows of the result list.
    pub fn plan_done(
        &self,
        is_really_finished: bool,
        valid_configured_scraper: bool,
        registry: &[&[u8]],
    ) -> DonePlan {
        let mut plan = DonePlan::default();
        let has_results = self.engines.iter().any(|engine| !engine.results.is_empty());

        if is_really_finished && !has_results {
            if !valid_configured_scraper {
                plan.items.push(DoneItem::InvalidConfigured(upper(
                    b"Configured scraper is no longer available.\nPlease change the scraping source in the settings.",
                )));
            } else {
                plan.items
                    .push(DoneItem::SkipRow(tr("NO GAMES FOUND - SKIP")));
                plan.reset_cursor = true;
            }
            return plan;
        }

        let mut index = 0usize;
        for scraper_name in registry {
            let Some(engine_index) = self
                .engines
                .iter()
                .position(|engine| engine.name.as_slice() == *scraper_name)
            else {
                continue;
            };
            let engine = &self.engines[engine_index];
            if engine.results.is_empty() {
                continue;
            }
            if !self.engines.is_empty() {
                plan.items.push(DoneItem::Group(upper(&engine.name)));
            }
            for (result_index, result) in engine.results.iter().enumerate() {
                let mut text = result.name.clone();
                text.push(b' ');
                text.extend_from_slice(&result_icons(result));
                plan.items.push(DoneItem::Row {
                    text,
                    user_data: index.to_string().into_bytes(),
                    engine: engine_index,
                    result: result_index,
                });
                index += 1;
            }
        }
        plan.reset_cursor = true;
        plan
    }

    /// One frame of the screen: polls the handles, retries the empty searches, and decides what
    /// C++ must show.
    pub fn update(&mut self, host: &mut impl Host) -> Update {
        let mut update = Update::default();
        if self.block_accept {
            update.update_busy_anim = true;
            if self.resolving && host.resolve_status() == Status::InProgress {
                let item = host.resolve_current_item();
                update.message = Some(Message::DownloadingItem(item));
            } else {
                for (index, engine) in self.engines.iter().enumerate() {
                    if engine.has_handle && host.engine_status(index) == Status::InProgress {
                        update.message = Some(Message::Searching);
                        break;
                    }
                }
            }
        }

        let mut check_done = false;
        for index in 0..self.engines.len() {
            if !self.engines[index].has_handle {
                continue;
            }
            if host.engine_status(index) == Status::InProgress {
                continue;
            }
            let status = host.engine_status(index);
            let results = host.engine_results(index);
            let status_string = host.engine_status_string(index);

            if status == Status::Done
                && results.is_empty()
                && self.engines[index].name_override.is_empty()
            {
                match host.engine_try_extract(index) {
                    Extract::Extracted => self.engines[index].has_handle = true,
                    Extract::NoHandle => {
                        self.engines[index].has_handle = host.engine_search_again(index);
                    }
                    Extract::NotBuilder => {
                        let game_name = host.engine_game_name(index);
                        self.engines[index].name_override = game_name.clone();
                        self.engines[index].has_handle =
                            host.engine_override_and_search(index, &game_name);
                    }
                }
            } else {
                host.engine_reset_handle(index);
                self.engines[index].has_handle = false;
                if status == Status::Done {
                    host.engine_store_results(index);
                    self.engines[index].results = results;
                    check_done = true;
                } else if status == Status::Error {
                    host.engine_set_error(index, &status_string);
                    self.engines[index].error = status_string.clone();
                    if self.engines.len() > 1 {
                        check_done = true;
                    } else {
                        update.events.push(Event::SearchError(status_string));
                    }
                }
            }
        }

        if check_done && self.engines.iter().all(|engine| !engine.has_handle) {
            update.events.push(Event::SearchDone(true));
        } else if self.block_accept && !self.resolving {
            if check_done {
                update.events.push(Event::SearchDone(false));
            }
            update.events.push(Event::UpdateBusyAnim);
        }

        if self.resolving && host.resolve_status() != Status::InProgress {
            if host.resolve_status() == Status::Done {
                self.resolving = false;
                update.events.push(Event::ResolveDone);
            } else if host.resolve_status() == Status::Error {
                let error = host.resolve_status_string();
                self.resolving = false;
                update.events.push(Event::ResolveError(error));
            }
        }

        update
    }
}

/// How much of a cell the box art takes.
const BOXART_CELL_SCALE: f32 = 0.9;

/// The borders of a cell of the grid, as `GridFlags::Border`.
pub const BORDER_TOP: u32 = 1;
pub const BORDER_BOTTOM: u32 = 2;
pub const BORDER_RIGHT: u32 = 8;

/// The parts of the grid of the search screen. A zero column or row shares what the others leave.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct GridLayout {
    pub columns: [f32; 5],
    pub rows: [f32; 5],
    pub boxart_cell_scale: f32,
}

pub fn grid_layout() -> GridLayout {
    GridLayout {
        columns: [0.0, 0.02, 0.24, 0.24, 0.02],
        rows: [0.05, 0.50, 0.05, 0.0, 0.05],
        boxart_cell_scale: BOXART_CELL_SCALE,
    }
}

/// A cell of a grid.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(C)]
pub struct Cell {
    pub x: i32,
    pub y: i32,
}

/// The cells of the label and of the value of one metadata pair.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(C)]
pub struct PairCells {
    pub label: Cell,
    pub value: Cell,
}

pub fn thumbnail_cell(is_rtl: bool) -> Cell {
    Cell {
        x: if is_rtl { 3 } else { 2 },
        y: 1,
    }
}

pub fn metadata_cell(is_rtl: bool) -> Cell {
    Cell {
        x: if is_rtl { 2 } else { 3 },
        y: 1,
    }
}

/// Where the label and the value of a pair go. `row` is the row of the pair: 0, 2, 4...
pub fn metadata_pair_cells(is_rtl: bool, row: i32) -> PairCells {
    if is_rtl {
        PairCells {
            label: Cell { x: 1, y: row },
            value: Cell { x: 0, y: row },
        }
    } else {
        PairCells {
            label: Cell { x: 0, y: row },
            value: Cell { x: 1, y: row },
        }
    }
}

/// What a picture or a grid takes in pixels.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct Size {
    pub width: f32,
    pub height: f32,
}

/// The largest size of the box art: 0.9 of its column, the whole row.
pub fn thumbnail_max_size(col_width: f32, row_height: f32) -> Size {
    Size {
        width: col_width * BOXART_CELL_SCALE,
        height: row_height,
    }
}

/// Whether the metadata grid is tall enough to lay out its rows.
pub fn metadata_resize_needed(grid_height: f32, pair_count: usize) -> bool {
    grid_height > pair_count as f32
}

/// The sizes that the metadata grid takes once its labels are measured.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct MetadataLayout {
    pub row_height_perc: f32,
    pub label_width_perc: f32,
    pub rating_height: f32,
}

pub fn metadata_layout(
    grid_width: f32,
    grid_height: f32,
    max_label_width: f32,
    letter_height: f32,
    font_height: f32,
) -> MetadataLayout {
    MetadataLayout {
        row_height_perc: (letter_height + 2.0) / grid_height,
        label_width_perc: (max_label_width * 1.2) / grid_width,
        rating_height: font_height * 0.65,
    }
}

/// One fixed entry of the grid.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(C)]
pub struct GridEntry {
    pub x: i32,
    pub y: i32,
    pub width: i32,
    pub height: i32,
    pub can_focus: bool,
    pub resize: bool,
    pub borders: u32,
}

/// The entries of the grid that do not depend on the results: the spacer of the construction,
/// then the entries of the description style.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(C)]
pub struct FixedEntries {
    pub left_spacer: GridEntry,
    pub top_space: GridEntry,
    pub result_list: GridEntry,
    pub result_desc: GridEntry,
    pub bottom_space: GridEntry,
}

pub fn fixed_entries() -> FixedEntries {
    FixedEntries {
        left_spacer: GridEntry {
            x: 1,
            y: 0,
            width: 1,
            height: 6,
            can_focus: false,
            resize: false,
            borders: BORDER_TOP,
        },
        top_space: GridEntry {
            x: 2,
            y: 0,
            width: 3,
            height: 1,
            can_focus: false,
            resize: true,
            borders: BORDER_TOP,
        },
        result_list: GridEntry {
            x: 0,
            y: 0,
            width: 1,
            height: 5,
            can_focus: true,
            resize: true,
            borders: BORDER_RIGHT | BORDER_TOP | BORDER_BOTTOM,
        },
        result_desc: GridEntry {
            x: 2,
            y: 3,
            width: 2,
            height: 1,
            can_focus: false,
            resize: true,
            borders: 0,
        },
        bottom_space: GridEntry {
            x: 1,
            y: 4,
            width: 4,
            height: 1,
            can_focus: false,
            resize: true,
            borders: BORDER_BOTTOM,
        },
    }
}

const ICONS: [(Id, &str); 6] = [
    (Id::Image, " \u{F03E}"),
    (Id::Video, " \u{F03D}"),
    (Id::Marquee, " \u{F031}"),
    (Id::Manual, " \u{F02D}"),
    (Id::Map, " \u{F0AC}"),
    (Id::Bezel, " \u{F07E}"),
];

fn result_icons(result: &SearchResult) -> Vec<u8> {
    let mut icons = Vec::new();
    for (id, icon) in ICONS {
        if result.has_url_key(id) {
            icons.extend_from_slice(icon.as_bytes());
        }
    }
    icons
}

#[cfg(test)]
mod tests {
    use super::*;

    fn pieces(out: impl FnOnce(Out)) -> String {
        let mut text = String::new();
        let mut add = |piece: Shown| {
            if piece.is_translated {
                text.push('[');
                text.push_str(&String::from_utf8_lossy(piece.text));
                text.push(']');
            } else {
                text.push_str(&String::from_utf8_lossy(piece.text));
            }
        };
        out(&mut add);
        text
    }

    fn result(name: &str, urls: &[(Id, &str)]) -> SearchResult {
        SearchResult {
            name: name.as_bytes().to_vec(),
            rating: b"0.75".to_vec(),
            release_date: b"1994-03-21".to_vec(),
            developer: b"Dev".to_vec(),
            urls: urls
                .iter()
                .map(|(id, url)| (*id, url.as_bytes().to_vec()))
                .collect(),
            ..SearchResult::default()
        }
    }

    #[test]
    fn search_chooses_supported_scrapers_in_order() {
        let mut state = ScraperSearch::new();
        let registry: [&[u8]; 4] = [b"A", b"B", b"C", b"D"];
        let sources = Sources {
            registry: &registry,
            supported: &[true, false, true, true],
            excluded: b"C;",
            configured: b"Z",
            configured_exists: false,
            configured_supported: false,
            name_override: b"",
            is_manual_scrape: false,
        };
        let mut starts = Vec::new();
        state.search(&sources, |start| {
            starts.push(start.clone());
            true
        });
        assert_eq!(
            starts,
            [
                Start {
                    name: b"A".to_vec(),
                    kind: StartKind::AsyncBuilder,
                    query_is_manual_scrape: true
                },
                Start {
                    name: b"D".to_vec(),
                    kind: StartKind::AsyncBuilder,
                    query_is_manual_scrape: true
                },
            ]
        );
        assert!(state.is_blocked());
    }

    #[test]
    fn an_empty_list_falls_back_on_the_configured_scraper() {
        let mut state = ScraperSearch::new();
        let registry: [&[u8]; 1] = [b"A"];
        let mut starts = Vec::new();
        state.search(
            &Sources {
                registry: &registry,
                supported: &[false],
                excluded: b"",
                configured: b"A",
                configured_exists: true,
                configured_supported: false,
                name_override: b"",
                is_manual_scrape: true,
            },
            |start| {
                starts.push(start.clone());
                true
            },
        );
        assert_eq!(
            starts,
            [Start {
                name: b"A".to_vec(),
                kind: StartKind::Sync,
                query_is_manual_scrape: true
            }]
        );

        starts.clear();
        state.search(
            &Sources {
                registry: &registry,
                supported: &[false],
                excluded: b"",
                configured: b"A",
                configured_exists: true,
                configured_supported: true,
                name_override: b"mario",
                is_manual_scrape: false,
            },
            |start| {
                starts.push(start.clone());
                true
            },
        );
        assert_eq!(
            starts,
            [Start {
                name: b"A".to_vec(),
                kind: StartKind::Sync,
                query_is_manual_scrape: false
            }]
        );
    }

    struct FakeHost {
        status: Status,
        results: Vec<SearchResult>,
        resolve_status: Status,
        extract: Extract,
        log: Vec<String>,
        game_name: Vec<u8>,
    }

    impl FakeHost {
        fn new(status: Status) -> Self {
            Self {
                status,
                results: Vec::new(),
                resolve_status: Status::Done,
                extract: Extract::NotBuilder,
                log: Vec::new(),
                game_name: b"Game".to_vec(),
            }
        }
    }

    impl Host for FakeHost {
        fn resolve_status(&mut self) -> Status {
            self.log.push("resolve_status".into());
            self.resolve_status
        }
        fn resolve_current_item(&mut self) -> Vec<u8> {
            b"image".to_vec()
        }
        fn resolve_status_string(&mut self) -> Vec<u8> {
            b"download failed".to_vec()
        }
        fn engine_status(&mut self, engine: usize) -> Status {
            self.log.push(format!("status {engine}"));
            self.status
        }
        fn engine_results(&mut self, engine: usize) -> Vec<SearchResult> {
            self.log.push(format!("results {engine}"));
            self.results.clone()
        }
        fn engine_status_string(&mut self, _engine: usize) -> Vec<u8> {
            b"boom".to_vec()
        }
        fn engine_try_extract(&mut self, engine: usize) -> Extract {
            self.log.push(format!("extract {engine}"));
            self.extract
        }
        fn engine_search_again(&mut self, engine: usize) -> bool {
            self.log.push(format!("again {engine}"));
            true
        }
        fn engine_override_and_search(&mut self, engine: usize, name: &[u8]) -> bool {
            self.log.push(format!(
                "override {engine} {}",
                String::from_utf8_lossy(name)
            ));
            true
        }
        fn engine_game_name(&mut self, engine: usize) -> Vec<u8> {
            self.log.push(format!("game {engine}"));
            self.game_name.clone()
        }
        fn engine_reset_handle(&mut self, engine: usize) {
            self.log.push(format!("reset {engine}"));
        }
        fn engine_store_results(&mut self, engine: usize) {
            self.log.push(format!("store {engine}"));
        }
        fn engine_set_error(&mut self, engine: usize, error: &[u8]) {
            self.log
                .push(format!("error {engine} {}", String::from_utf8_lossy(error)));
        }
    }

    fn one_engine(name_override: &[u8]) -> ScraperSearch {
        let mut state = ScraperSearch::new();
        let registry: [&[u8]; 1] = [b"S"];
        state.search(
            &Sources {
                registry: &registry,
                supported: &[true],
                excluded: b"",
                configured: b"S",
                configured_exists: true,
                configured_supported: true,
                name_override,
                is_manual_scrape: false,
            },
            |_| true,
        );
        state
    }

    #[test]
    fn busy_text_marks_each_engine() {
        let mut state = one_engine(b"");
        assert_eq!(
            pieces(|out| state.busy_anim_text(out)),
            "[Searching]\r\n\u{F096} S"
        );
        let mut host = FakeHost::new(Status::Done);
        host.results = vec![result("A", &[(Id::Image, "u")])];
        let update = state.update(&mut host);
        assert_eq!(update.events, [Event::SearchDone(true)]);
        assert_eq!(update.message, None);
        assert!(update.update_busy_anim);
        assert_eq!(
            pieces(|out| state.busy_anim_text(out)),
            "[Searching]\r\n\u{F046} S"
        );
    }

    #[test]
    fn an_empty_result_retries_then_asks_the_game_name() {
        let mut state = one_engine(b"");
        let mut host = FakeHost::new(Status::Done);
        host.extract = Extract::NotBuilder;
        let update = state.update(&mut host);
        assert_eq!(update.events, [Event::UpdateBusyAnim]);
        assert_eq!(
            host.log,
            [
                "status 0",
                "status 0",
                "status 0",
                "results 0",
                "extract 0",
                "game 0",
                "override 0 Game"
            ]
        );
        assert_eq!(host.game_name, b"Game");

        host.log.clear();
        let update = state.update(&mut host);
        assert_eq!(update.events, [Event::SearchDone(true)]);
        assert_eq!(
            host.log,
            [
                "status 0",
                "status 0",
                "status 0",
                "results 0",
                "reset 0",
                "store 0"
            ]
        );
        assert!(pieces(|out| state.busy_anim_text(out)).contains("\u{F046} S"));
    }

    #[test]
    fn errors_of_one_engine_are_shown() {
        let mut state = one_engine(b"");
        let mut host = FakeHost::new(Status::Error);
        let update = state.update(&mut host);
        assert_eq!(
            update.events,
            [Event::SearchError(b"boom".to_vec()), Event::UpdateBusyAnim]
        );
        assert_eq!(
            pieces(|out| state.busy_anim_text(out)),
            "[Searching]\r\n\u{F071} S : boom"
        );
    }

    #[test]
    fn rows_and_info_follow_the_results() {
        let mut state = one_engine(b"");
        let mut host = FakeHost::new(Status::Done);
        host.results = vec![
            result(
                "A",
                &[
                    (Id::Image, "http://i"),
                    (Id::Video, "http://v"),
                    (Id::Bezel, "http://b"),
                ],
            ),
            result("B", &[(Id::Thumbnail, "http://t")]),
        ];
        state.update(&mut host);
        assert_eq!(state.selected_index(true, b"1"), 1);
        assert_eq!(state.selected_index(false, b"1"), -1);
        let info = state.update_info_pane(1, true, b"0").unwrap();
        assert!(info.has_result);
        assert_eq!(info.name, b"A");
        assert_eq!(info.thumbnail, b"http://i");
        assert_eq!(info.rating, b"0.75");
        assert!(info.rating_visible);
        assert_eq!(state.update_info_pane(1, true, b"0"), None);
        let info = state.update_info_pane(2, true, b"1").unwrap();
        assert_eq!(info.name, b"B");
        assert_eq!(info.thumbnail, b"http://t");

        let plan = state.plan_done(true, true, &[b"S"]);
        assert!(plan.reset_cursor);
        assert_eq!(
            plan.items,
            [
                DoneItem::Group(b"S".to_vec()),
                DoneItem::Row {
                    text: "A  \u{F03E} \u{F03D} \u{F07E}".as_bytes().to_vec(),
                    user_data: b"0".to_vec(),
                    engine: 0,
                    result: 0
                },
                DoneItem::Row {
                    text: b"B ".to_vec(),
                    user_data: b"1".to_vec(),
                    engine: 0,
                    result: 1
                },
            ]
        );
    }

    #[test]
    fn the_configured_scraper_and_medias() {
        let mut state = one_engine(b"");
        let plan = state.plan_done(true, false, &[b"S"]);
        assert!(!plan.reset_cursor);
        assert_eq!(plan.items.len(), 1);
        match &plan.items[0] {
            DoneItem::InvalidConfigured(text) => {
                assert!(text.starts_with(b"CONFIGURED SCRAPER IS NO LONGER AVAILABLE.\n"));
            }
            other => panic!("unexpected item: {other:?}"),
        }
        let plan = state.plan_done(true, true, &[b"S"]);
        assert!(plan.reset_cursor);
        assert_eq!(
            plan.items,
            [DoneItem::SkipRow(Label {
                text: "NO GAMES FOUND - SKIP",
                is_translated: true
            })]
        );
        let partial = state.plan_done(false, true, &[b"S"]);
        assert!(partial.reset_cursor);
        assert!(partial.items.is_empty());

        let mut host = FakeHost::new(Status::Done);
        let mut found = result("A", &[(Id::Thumbnail, ""), (Id::Image, "http://i")]);
        found.rating = b"-0.5".to_vec();
        host.results = vec![found];
        state.update(&mut host);
        let info = state.update_info_pane(0, true, b"0").unwrap();
        assert_eq!(info.thumbnail, b"http://i");
        assert!(!info.rating_visible);
        assert_eq!(info.rating, b"-0.5");

        let mut state = one_engine(b"");
        let mut host = FakeHost::new(Status::Done);
        host.results = vec![result(
            "A",
            &[(Id::Thumbnail, "http://t"), (Id::Image, "http://i")],
        )];
        state.update(&mut host);
        // The engine is S here, not ScreenScraper: no suffix.
        assert_eq!(
            state.update_info_pane(0, true, b"0").unwrap().thumbnail,
            b"http://t"
        );

        let registry: [&[u8]; 1] = [b"ScreenScraper"];
        let mut state = ScraperSearch::new();
        state.search(
            &Sources {
                registry: &registry,
                supported: &[true],
                excluded: b"",
                configured: b"ScreenScraper",
                configured_exists: true,
                configured_supported: true,
                name_override: b"",
                is_manual_scrape: false,
            },
            |_| true,
        );
        let mut host = FakeHost::new(Status::Done);
        host.results = vec![result("A", &[(Id::Thumbnail, "http://t")])];
        state.update(&mut host);
        assert_eq!(
            state.update_info_pane(0, true, b"0").unwrap().thumbnail,
            b"http://t&maxheight=250"
        );
    }

    #[test]
    fn a_result_with_media_is_resolved_first() {
        let mut state = one_engine(b"");
        let result = result("A", &[(Id::Image, "http://i")]);
        assert!(state.return_result(&result));
        let mut host = FakeHost::new(Status::InProgress);
        host.resolve_status = Status::Done;
        let update = state.update(&mut host);
        assert!(update.update_busy_anim);
        assert_eq!(update.message, Some(Message::Searching));
        assert_eq!(update.events, [Event::ResolveDone]);
        assert_eq!(
            host.log
                .iter()
                .filter(|entry| *entry == "resolve_status")
                .count(),
            3
        );

        host.resolve_status = Status::Error;
        host.log.clear();
        assert!(state.return_result(&result));
        let update = state.update(&mut host);
        assert_eq!(
            update.events,
            [Event::ResolveError(b"download failed".to_vec())]
        );
        assert_eq!(
            host.log
                .iter()
                .filter(|entry| *entry == "resolve_status")
                .count(),
            4
        );
    }

    #[test]
    fn medias_and_buttons() {
        let mut state = one_engine(b"");
        assert_eq!(state.input_action(true, false), InputAction::StopAndDone);
        assert_eq!(state.input_action(true, true), InputAction::StopAndDone);
        assert_eq!(state.input_action(false, true), InputAction::Consume);
        state.stop();
        assert!(!state.is_blocked());
        assert_eq!(state.input_action(true, false), InputAction::None);
        assert_eq!(state.input_action(false, true), InputAction::None);
        let menu = result("A", &[(Id::Image, "u"), (Id::Video, "")]);
        assert!(state.return_result(&menu));
        assert_eq!(state.input_action(false, true), InputAction::Consume);
        assert_eq!(state.input_action(true, false), InputAction::None);
        assert!(!state.return_result(&result("B", &[(Id::Image, "")])));
        assert_eq!(state.input_action(true, false), InputAction::StopAndDone);
    }

    #[test]
    fn the_layout_of_the_results() {
        let grid = grid_layout();
        assert_eq!(grid.columns, [0.0, 0.02, 0.24, 0.24, 0.02]);
        assert_eq!(grid.rows, [0.05, 0.50, 0.05, 0.0, 0.05]);
        assert_eq!(grid.boxart_cell_scale, 0.9);
        assert_eq!(
            thumbnail_max_size(240.0, 500.0),
            Size {
                width: 216.0,
                height: 500.0
            }
        );

        assert_eq!(thumbnail_cell(false), Cell { x: 2, y: 1 });
        assert_eq!(thumbnail_cell(true), Cell { x: 3, y: 1 });
        assert_eq!(metadata_cell(false), Cell { x: 3, y: 1 });
        assert_eq!(metadata_cell(true), Cell { x: 2, y: 1 });
        assert_eq!(
            metadata_pair_cells(false, 4),
            PairCells {
                label: Cell { x: 0, y: 4 },
                value: Cell { x: 1, y: 4 }
            }
        );
        assert_eq!(
            metadata_pair_cells(true, 10),
            PairCells {
                label: Cell { x: 1, y: 10 },
                value: Cell { x: 0, y: 10 }
            }
        );

        assert!(metadata_resize_needed(6.5, 6));
        assert!(!metadata_resize_needed(6.0, 6));
        assert!(!metadata_resize_needed(5.9, 6));
        let layout = metadata_layout(200.0, 500.0, 100.0, 20.0, 30.0);
        assert_eq!(layout.row_height_perc, 0.044);
        assert_eq!(layout.label_width_perc, 0.6);
        assert_eq!(layout.rating_height, 19.5);

        let fixed = fixed_entries();
        assert_eq!(
            fixed.left_spacer,
            GridEntry {
                x: 1,
                y: 0,
                width: 1,
                height: 6,
                can_focus: false,
                resize: false,
                borders: BORDER_TOP
            }
        );
        assert_eq!(
            fixed.result_list,
            GridEntry {
                x: 0,
                y: 0,
                width: 1,
                height: 5,
                can_focus: true,
                resize: true,
                borders: BORDER_RIGHT | BORDER_TOP | BORDER_BOTTOM
            }
        );
        assert_eq!(fixed.result_desc.x, 2);
        assert_eq!(fixed.result_desc.y, 3);
        assert_eq!(fixed.bottom_space.borders, BORDER_BOTTOM);
    }
}
