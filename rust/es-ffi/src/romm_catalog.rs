//! The snapshot of a RomM library: one XML file per system.

use crate::list::List;
use crate::text::{Text, Texts};
use es_utils::os::OsStrExt;
use es_utils::romm_catalog;
use es_utils::romm_medias;
use std::ffi::{c_void, OsStr};
use std::path::Path;

#[repr(C)]
pub struct CatalogPart {
    pub(crate) id: i32,
    pub(crate) path: Text,
    pub(crate) size: i64,
    pub(crate) rom_id: i32,
}

#[repr(C)]
pub struct CatalogMedia {
    pub(crate) url: Text,
    pub(crate) file: Text,
    pub(crate) size: i64,
}

#[repr(C)]
pub struct CatalogRecord {
    rom_id: i32,
    platform_id: i32,
    file_id: i32,
    size: i64,
    system: Text,
    file_name: Text,
    updated_at: Text,
    in_playlist: i32,
    kind: Text,
    folder_name: Text,
    parts: List<CatalogPart>,
    discs: Texts,
    medias: List<CatalogMedia>,
    cheevos_id: i32,
    cheevos_hash: Text,
    name: Text,
    description: Text,
    release_date: Text,
    developer: Text,
    publisher: Text,
    genre: Text,
    players: Text,
    rating: Text,
}

/// Writes the snapshot of a system.
///
/// # Safety
/// The path and the texts are valid, and each record has its `parts` and `medias` lists.
#[no_mangle]
pub unsafe extern "C" fn es_romm_catalog_write(
    file: Text,
    system: Text,
    records: *const CatalogRecord,
    count: usize,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (path, system) = unsafe { (file.get(), system.get()) };
    let records = if count == 0 {
        &[]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(records, count) }
    };
    let records: Vec<romm_catalog::Record> = records
        .iter()
        .map(|record| {
            // SAFETY: guaranteed by the caller
            let parts = unsafe { record.parts.get() };
            // SAFETY: guaranteed by the caller
            let medias = unsafe { record.medias.get() };
            // SAFETY: guaranteed by the caller
            let discs = unsafe { record.discs.get() };
            let mut media_url = std::array::from_fn(|_| Vec::new());
            let mut media_file = std::array::from_fn(|_| Vec::new());
            let mut media_size = [0i64; romm_medias::COUNT];
            for (index, media) in medias.iter().take(romm_medias::COUNT).enumerate() {
                // SAFETY: guaranteed by the caller
                let (url, file) = unsafe { (media.url.get(), media.file.get()) };
                media_url[index] = url.to_vec();
                media_file[index] = file.to_vec();
                media_size[index] = media.size;
            }
            // SAFETY: guaranteed by the caller
            let text = |text: Text| unsafe { text.get() }.to_vec();
            romm_catalog::Record {
                rom_id: record.rom_id,
                platform_id: record.platform_id,
                file_id: record.file_id,
                size: record.size,
                system: Vec::new(),
                file_name: text(record.file_name),
                updated_at: text(record.updated_at),
                in_playlist: record.in_playlist,
                kind: text(record.kind),
                folder_name: text(record.folder_name),
                parts: parts
                    .iter()
                    .map(|part| romm_catalog::Part {
                        id: part.id,
                        // SAFETY: guaranteed by the caller
                        path: unsafe { part.path.get() }.to_vec(),
                        size: part.size,
                        rom_id: part.rom_id,
                    })
                    .collect(),
                discs: discs.iter().map(|disc| disc.to_vec()).collect(),
                media_url,
                media_file,
                media_size,
                cheevos_id: record.cheevos_id,
                cheevos_hash: text(record.cheevos_hash),
                name: text(record.name),
                desc: text(record.description),
                release_date: text(record.release_date),
                developer: text(record.developer),
                publisher: text(record.publisher),
                genre: text(record.genre),
                players: text(record.players),
                rating: text(record.rating),
            }
        })
        .collect();
    let is_saved =
        romm_catalog::write_snapshot(Path::new(OsStr::from_bytes(path)), system, &records);
    if is_saved {
        crate::disk::forget(path);
    }
    is_saved
}

/// Reads a library snapshot and gives each record to `add`.
///
/// # Safety
/// The path is valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_catalog_read(
    file: Text,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, record: &CatalogRecord),
) -> bool {
    // SAFETY: guaranteed by the caller
    let path = unsafe { file.get() };
    let Some(records) = romm_catalog::read_snapshot_file(Path::new(OsStr::from_bytes(path))) else {
        return false;
    };
    for record in records {
        let parts: Vec<CatalogPart> = record
            .parts
            .iter()
            .map(|part| CatalogPart {
                id: part.id,
                path: part.path.as_slice().into(),
                size: part.size,
                rom_id: part.rom_id,
            })
            .collect();
        let medias: Vec<CatalogMedia> = (0..romm_medias::COUNT)
            .map(|index| CatalogMedia {
                url: record.media_url[index].as_slice().into(),
                file: record.media_file[index].as_slice().into(),
                size: record.media_size[index],
            })
            .collect();
        let discs: Vec<Text> = record
            .discs
            .iter()
            .map(|disc| disc.as_slice().into())
            .collect();
        let data = CatalogRecord {
            rom_id: record.rom_id,
            platform_id: record.platform_id,
            file_id: record.file_id,
            size: record.size,
            system: record.system.as_slice().into(),
            file_name: record.file_name.as_slice().into(),
            updated_at: record.updated_at.as_slice().into(),
            in_playlist: record.in_playlist,
            kind: record.kind.as_slice().into(),
            folder_name: record.folder_name.as_slice().into(),
            parts: parts.as_slice().into(),
            discs: discs.as_slice().into(),
            medias: medias.as_slice().into(),
            cheevos_id: record.cheevos_id,
            cheevos_hash: record.cheevos_hash.as_slice().into(),
            name: record.name.as_slice().into(),
            description: record.desc.as_slice().into(),
            release_date: record.release_date.as_slice().into(),
            developer: record.developer.as_slice().into(),
            publisher: record.publisher.as_slice().into(),
            genre: record.genre.as_slice().into(),
            players: record.players.as_slice().into(),
            rating: record.rating.as_slice().into(),
        };
        // SAFETY: guaranteed by the caller; `add` copies the texts
        unsafe { add(out, &data) }
    }
    true
}
