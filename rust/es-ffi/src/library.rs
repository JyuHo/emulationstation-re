//! The library of ES, that its threads share: the systems, and the names of the games.

use crate::arcade;
use crate::metadata::Host as FieldsHost;
use crate::settings;
use crate::text::{append_to_vec, sink, Append, ByValue, Text, Texts};
use es_utils::arcade::Arcade;
use es_utils::game_tree::Id;
use es_utils::library::{Games, Library, Services, System, SystemId, Value};
use es_utils::metadata;
use es_utils::system_settings;
use std::ffi::c_void;
use std::sync::LazyLock;

static LIBRARY: LazyLock<Library> = LazyLock::new(Library::default);

pub(crate) fn library() -> &'static Library {
    &LIBRARY
}

/// `EsNewSystem`
#[repr(C)]
pub struct NewSystem {
    value: Value,
    name: Text,
    start_path: Text,
    extensions: Texts,
    is_arcade: bool,
    is_image_viewer: bool,
    is_collection: bool,
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_library_add_system(system: &NewSystem) -> SystemId {
    // SAFETY: guaranteed by the caller
    let extensions = unsafe { system.extensions.get() };
    library().add_system(System {
        value: system.value,
        // SAFETY: guaranteed by the caller
        name: unsafe { system.name.get() }.into(),
        // SAFETY: guaranteed by the caller
        start_path: unsafe { system.start_path.get() }.into(),
        extensions: extensions.into_iter().map(Into::into).collect(),
        is_arcade: system.is_arcade,
        is_image_viewer: system.is_image_viewer,
        is_collection: system.is_collection,
        root: None,
    })
}

/// Gives the folder of the games of a system.
#[no_mangle]
pub extern "C" fn es_library_set_root(system: SystemId, root: Id) {
    library().set_root(system, root);
}

#[no_mangle]
pub extern "C" fn es_library_remove_system(system: SystemId) {
    library().remove_system(system);
}

/// To call when a game has another parent
#[no_mangle]
pub extern "C" fn es_library_forget_versions() {
    library().forget_versions();
}

/// `EsLibraryHost`: what ES knows of its systems and of its games
#[repr(C)]
pub struct Host {
    fields: FieldsHost,
    /// Zero if it is in no group
    group: unsafe extern "C" fn(system: Value) -> SystemId,
    is_in_group: unsafe extern "C" fn(system: Value) -> bool,
    shows_file_names: unsafe extern "C" fn(system: Value) -> bool,
    collections_name: unsafe extern "C" fn(out: *mut c_void, append: Append),
    /// Reads the names of the arcade games, that are only read when they are needed
    load_arcade: unsafe extern "C" fn(),
    draws_books: bool,
    has_resource: unsafe extern "C" fn(name: Text) -> bool,
    detect_language: unsafe extern "C" fn(game: Value),
    language: unsafe extern "C" fn(out: *mut c_void, append: Append),
    has_states: unsafe extern "C" fn(game: Value) -> bool,
    has_achievements: unsafe extern "C" fn(system: Value) -> bool,
}

fn text_of(give: unsafe extern "C" fn(out: *mut c_void, append: Append)) -> Vec<u8> {
    let mut out: Vec<u8> = Vec::new();
    // SAFETY: the function only uses what it receives before it returns
    unsafe { give((&raw mut out).cast(), append_to_vec) };
    out
}

/// Asks C++ about something that is still in the library.
fn ask(value: Option<Value>, question: unsafe extern "C" fn(Value) -> bool) -> bool {
    // SAFETY: C++ removes from the library what it deletes, and asks from the thread that does it
    value.is_some_and(|value| unsafe { question(value) })
}

impl Host {
    fn arcade(&self, name: impl Fn(&Arcade) -> Vec<u8>) -> Option<Vec<u8>> {
        arcade::read(&name).or_else(|| {
            // SAFETY: it needs nothing
            unsafe { (self.load_arcade)() }
            arcade::read(name)
        })
    }
}

fn system_value(system: SystemId) -> Option<Value> {
    library().system(Some(system), |it| it.value)
}

impl metadata::Host for Host {
    fn home(&self) -> &[u8] {
        self.fields.home()
    }

    fn resolve(&self, path: &[u8], folder: &[u8]) -> Vec<u8> {
        self.fields.resolve(path, folder)
    }

    fn exists(&self, path: &[u8]) -> bool {
        self.fields.exists(path)
    }

    fn time(&self, text: &[u8]) -> i64 {
        self.fields.time(text)
    }

    fn date(&self, time: i64) -> Vec<u8> {
        self.fields.date(time)
    }
}

impl Services for Host {
    fn group(&self, system: SystemId) -> Option<SystemId> {
        // SAFETY: as in `ask`
        let group = unsafe { (self.group)(system_value(system)?) };
        (group != SystemId::default()).then_some(group)
    }

    fn is_in_group(&self, system: SystemId) -> bool {
        ask(system_value(system), self.is_in_group)
    }

    fn shows_file_names(&self, system: SystemId) -> bool {
        ask(system_value(system), self.shows_file_names)
    }

    fn collections_name(&self) -> Vec<u8> {
        text_of(self.collections_name)
    }

    fn arcade_name(&self, rom: &[u8]) -> Vec<u8> {
        let name = self.arcade(|arcade| arcade.name(rom).to_vec());
        name.unwrap_or_else(|| rom.to_vec())
    }

    fn clone_of(&self, rom: &[u8]) -> Vec<u8> {
        let parent = self.arcade(|arcade| arcade.clone_of(rom).to_vec());
        parent.unwrap_or_default()
    }

    fn uses_local_medias(&self) -> bool {
        settings::is_on(b"LocalArt")
    }

    fn draws_books(&self) -> bool {
        self.draws_books
    }

    fn has_resource(&self, name: &[u8]) -> bool {
        // SAFETY: the name is valid during the call
        unsafe { (self.has_resource)(name.into()) }
    }

    fn groups_versions(&self) -> bool {
        settings::is_on(b"GroupCloneGames")
    }

    fn asks_version(&self, system: &[u8]) -> bool {
        let name = b"ShowVersionSelectorOnLaunch";
        let own = settings::text(&system_settings::setting_key(system, name));
        system_settings::bool_setting(settings::is_on(name), &own)
    }

    fn detect_language(&self, game: Id) {
        if let Some(game) = library().value(game) {
            // SAFETY: as in `ask`
            unsafe { (self.detect_language)(game) }
        }
    }

    fn language(&self) -> Vec<u8> {
        text_of(self.language)
    }

    fn has_states(&self, game: Id) -> bool {
        ask(library().value(game), self.has_states)
    }

    fn has_achievements(&self, system: SystemId) -> bool {
        ask(system_value(system), self.has_achievements)
    }
}

pub(crate) fn games(host: &Host) -> Games<'_, Host> {
    Games {
        library: library(),
        services: host,
    }
}

/// `EsGameText`
#[allow(dead_code)] // C++ gives them
#[repr(u8)]
pub enum GameText {
    Path,
    DisplayName,
    Name,
    Configuration,
    Breadcrumb,
    VersionLabel,
    VersionBadges,
}

/// Gives a text that is made from what the library has.
///
/// # Safety
/// The functions of the host are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_text(
    host: &Host,
    game: Id,
    ByValue(what): ByValue<GameText>,
    out: *mut c_void,
    append: Append,
) {
    let games = games(host);
    let text = match what {
        GameText::Path => games.path(game),
        GameText::DisplayName => games.display_name(game),
        GameText::Name => games.name(game),
        GameText::Configuration => games.configuration_name(game),
        GameText::Breadcrumb => games.breadcrumb(game),
        GameText::VersionLabel => games.label(game),
        GameText::VersionBadges => games.badges(game),
    };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&text) }
}
