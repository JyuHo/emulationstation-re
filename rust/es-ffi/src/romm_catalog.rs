//! The parts and the medias of a game of the library.

use crate::text::Text;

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
