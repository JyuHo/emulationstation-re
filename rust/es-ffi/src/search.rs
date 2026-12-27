//! The search of games by name.

use crate::text::Text;
use es_utils::search::{filter_score, relevance_score};

/// 0 when the name does not have the text, or one of the texts that `,` separates. `has_pinyin` is for the names in
/// Chinese.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_search_filter(name: Text, filter: Text, has_pinyin: bool) -> i32 {
    // SAFETY: guaranteed by the caller
    unsafe { filter_score(name.get(), filter.get(), has_pinyin) }
}

/// 0 when the name does not look like the text, else the smallest is the best one.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_search_relevance(name: Text, filter: Text) -> i32 {
    // SAFETY: guaranteed by the caller
    unsafe { relevance_score(name.get(), filter.get()) }
}
