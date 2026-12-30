//! The voice of the screen reader for each language.

use crate::text::Text;
use es_utils::text_to_speech;

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_text_to_speech_voice(language: Text) -> Text {
    // SAFETY: guaranteed by the caller
    text_to_speech::voice(unsafe { language.get() })
        .as_bytes()
        .into()
}
