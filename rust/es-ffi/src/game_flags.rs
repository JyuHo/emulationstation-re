//! The flags of a game, kept as texts in its metadata.

use crate::text::Text;
use es_utils::game_flags;

/// Whether the value of the favorite field is true.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_game_is_favorite(value: Text) -> bool {
    // SAFETY: guaranteed by the caller
    game_flags::is_favorite(unsafe { value.get() })
}

/// Whether the value of the hidden field is true.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_game_is_hidden(value: Text) -> bool {
    // SAFETY: guaranteed by the caller
    game_flags::is_hidden(unsafe { value.get() })
}

/// Whether the value of the kid game field is true.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_game_is_kid_game(value: Text) -> bool {
    // SAFETY: guaranteed by the caller
    game_flags::is_kid_game(unsafe { value.get() })
}

/// Whether the value of the cheevos identifier has cheevos.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_game_has_cheevos(id: Text) -> bool {
    // SAFETY: guaranteed by the caller
    game_flags::has_cheevos(unsafe { id.get() })
}
