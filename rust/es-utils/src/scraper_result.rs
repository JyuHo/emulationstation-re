//! Pieces shared by the results of the scrapers.

use crate::metadata::Id;

/// What depends on the local time zone: how `MetaDataList` stores a date.
pub trait DateHost {
    /// The date as `DateTime(stringToTime(text, format))` writes it, and whether it is valid (not 0).
    fn date(&self, text: &[u8], format: &[u8]) -> (Vec<u8>, bool);
}

/// A field of a result, in the order the old code set them.
pub type Field = (Id, Vec<u8>);
