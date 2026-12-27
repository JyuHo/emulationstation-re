//! The frames that are not drawn, because the screen already shows them.

use crate::list::List;
use es_utils::frame_probe::{FrameProbe, Vertex};

/// Starts to go through a frame. Returns whether it is useful.
#[no_mangle]
pub extern "C" fn es_probe_begin(probe: &mut FrameProbe, has_changed: bool, frame: i32) -> bool {
    probe.begin(has_changed, frame)
}

/// Returns whether the frame has to be drawn.
#[no_mangle]
pub extern "C" fn es_probe_end(probe: &mut FrameProbe, has_changed: bool) -> bool {
    probe.end(has_changed)
}

#[no_mangle]
pub extern "C" fn es_probe_step(probe: &mut FrameProbe, step: u32, first: u64, second: u64) {
    probe.step(step, first, second);
}

/// # Safety
/// The list is valid.
#[no_mangle]
pub unsafe extern "C" fn es_probe_numbers(probe: &mut FrameProbe, numbers: List<f32>) {
    // SAFETY: guaranteed by the caller
    probe.numbers(unsafe { numbers.get() });
}

/// # Safety
/// The list is valid. Its items are those of `Renderer::Vertex`.
#[no_mangle]
pub unsafe extern "C" fn es_probe_vertices(probe: &mut FrameProbe, vertices: List<Vertex>) {
    // SAFETY: guaranteed by the caller
    probe.vertices(unsafe { vertices.get() });
}
