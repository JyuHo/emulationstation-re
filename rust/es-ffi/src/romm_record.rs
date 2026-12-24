//! The games of `RomM` as ES keeps them.

use crate::list::List;
use crate::text::{Text, Texts};
use es_utils::json::Json;
use es_utils::json_view::View;
use es_utils::romm_record::{self, Hidden, System};
use std::ffi::c_void;

#[repr(C)]
pub struct Part {
    path: Text,
    size: i64,
    id: i32,
}

#[repr(C)]
pub struct Media {
    url: Text,
    file: Text,
    size: i64,
}

#[repr(C)]
pub struct Record {
    game: i32,
    file: i32,
    size: i64,
    file_name: Text,
    kind: Text,
    folder_name: Text,
    achievements_hash: Text,
    name: Text,
    description: Text,
    release_date: Text,
    developer: Text,
    publisher: Text,
    genre: Text,
    players: Text,
    rating: Text,
    achievements: i32,
    parts: List<Part>,
    discs: Texts,
    medias: List<Media>,
}

#[repr(u8)]
pub enum Shown {
    No,
    Yes,
    /// The system cannot load its files.
    Unsupported,
}

/// The files that the server has. `find` gives false for the other ones.
#[repr(C)]
pub struct Stored {
    context: *const c_void,
    find: unsafe extern "C" fn(context: *const c_void, path: Text, size: *mut i64) -> bool,
}

fn give(record: &romm_record::Record, set: impl FnOnce(&Record)) {
    let parts = record.parts.iter().map(|part| Part {
        path: part.path[..].into(),
        size: part.size,
        id: part.id,
    });
    let medias = record.medias.iter().map(|media| Media {
        url: media.url[..].into(),
        file: media.file[..].into(),
        size: media.size,
    });
    let discs = record.discs.iter().map(|disc| disc[..].into());
    let (parts, medias) = (parts.collect::<Vec<_>>(), medias.collect::<Vec<_>>());
    let discs: Vec<Text> = discs.collect();
    set(&Record {
        game: record.game,
        file: record.file,
        size: record.size,
        file_name: record.file_name[..].into(),
        kind: record.kind.as_bytes().into(),
        folder_name: record.folder_name[..].into(),
        achievements_hash: record.achievements_hash[..].into(),
        name: record.name[..].into(),
        description: record.description[..].into(),
        release_date: record.release_date[..].into(),
        developer: record.developer[..].into(),
        publisher: record.publisher[..].into(),
        genre: record.genre[..].into(),
        players: record.players[..].into(),
        rating: record.rating[..].into(),
        achievements: record.achievements,
        parts: parts[..].into(),
        discs: discs[..].into(),
        medias: medias[..].into(),
    });
}

/// `set` receives the game if ES can show it. `stored` is null if the server does not say which files it has.
///
/// # Safety
/// The texts are valid, `node` is in the document, `set` accepts `out` and `stored` its context.
#[no_mangle]
pub unsafe extern "C" fn es_romm_record(
    json: &Json,
    node: usize,
    system: Text,
    extensions: Texts,
    has_packages: bool,
    stored: Option<&Stored>,
    out: *mut c_void,
    set: unsafe extern "C" fn(out: *mut c_void, record: &Record),
) -> Shown {
    // SAFETY: guaranteed by the caller
    let (name, extensions) = unsafe { (system.get(), extensions.get()) };
    let system = System {
        name,
        extensions: &extensions,
        has_packages,
    };
    let find = stored.map(|stored| {
        |path: &[u8]| {
            let mut size = 0;
            // SAFETY: guaranteed by the caller
            unsafe { (stored.find)(stored.context, path.into(), &mut size) }.then_some(size)
        }
    });
    let find = find.as_ref().map(|find| find as romm_record::Stored);
    match romm_record::read(View::at(json, node), &system, find) {
        Ok(record) => {
            // SAFETY: guaranteed by the caller; `set` copies the texts
            give(&record, |record| unsafe { set(out, record) });
            Shown::Yes
        }
        Err(Hidden::Missing) => Shown::No,
        Err(Hidden::Unsupported) => Shown::Unsupported,
    }
}
