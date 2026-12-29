//! The moves of the Windows portable layout.

use crate::text::Text;

#[repr(C)]
pub struct MoveCounts {
    moved: u64,
    kept: u64,
    failed: u64,
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_windows_layout_merge(source: Text, destination: Text) -> MoveCounts {
    // SAFETY: guaranteed by the caller
    let source = unsafe { source.get() };
    // SAFETY: guaranteed by the caller
    let destination = unsafe { destination.get() };
    let counts = es_utils::windows_layout::merge(source, destination);
    MoveCounts {
        moved: counts.moved,
        kept: counts.kept,
        failed: counts.failed,
    }
}
