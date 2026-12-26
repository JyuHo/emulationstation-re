//! What is sent to the graphics card.

use crate::list::List;
use es_utils::frame_probe::Vertex;
use es_utils::quads::{self, Corner, Quads, Stream, Texture};

/// The rectangles of a strip that can wait to be sent with others, none if it has to be drawn alone.
///
/// # Safety
/// The list is valid. Its items are those of `Renderer::Vertex`.
#[no_mangle]
pub unsafe extern "C" fn es_quads_waiting(vertices: List<Vertex>, texture: Texture) -> Quads {
    // SAFETY: guaranteed by the caller
    quads::waiting(unsafe { vertices.get() }, texture).unwrap_or(Quads {
        count: 0,
        step: 0,
        offset: 0,
    })
}

/// Puts the rectangles at their place on the screen.
///
/// # Safety
/// The list is valid, and `out` has room for four corners for each rectangle.
#[no_mangle]
pub unsafe extern "C" fn es_quads_put(
    matrix: &[f32; 16],
    vertices: List<Vertex>,
    quads: Quads,
    out: *mut Corner,
) {
    if quads.count == 0 {
        return;
    }
    // SAFETY: guaranteed by the caller
    let (vertices, out) = unsafe {
        (
            vertices.get(),
            std::slice::from_raw_parts_mut(out, quads.count * 4),
        )
    };
    quads::put(matrix, vertices, quads, out);
}

/// The indices of the triangles of `count` rectangles.
///
/// # Safety
/// `out` has room for six indices for each rectangle.
#[no_mangle]
pub unsafe extern "C" fn es_quads_indices(count: u16, out: *mut u16) {
    let indices = (0..count).flat_map(|quad| quads::TRIANGLES.map(|corner| quad * 4 + corner));
    for (place, index) in indices.enumerate() {
        // SAFETY: guaranteed by the caller
        unsafe { out.add(place).write(index) };
    }
}

/// The triangles of the rectangles, for the cards that cannot use the indices.
///
/// # Safety
/// The list is valid, with four corners for each rectangle. `out` has room for six.
#[no_mangle]
pub unsafe extern "C" fn es_quads_triangles(corners: List<Corner>, out: *mut Corner) {
    // SAFETY: guaranteed by the caller
    let quads = unsafe { corners.get() }.chunks_exact(4);
    let triangles = quads.flat_map(|quad| quads::TRIANGLES.map(|corner| quad[usize::from(corner)]));
    for (place, corner) in triangles.enumerate() {
        // SAFETY: guaranteed by the caller
        unsafe { out.add(place).write(corner) };
    }
}

/// What the graphics card needs of the corners.
///
/// # Safety
/// The list is valid, and `out` has room for as many corners.
#[no_mangle]
pub unsafe extern "C" fn es_corners_pack(vertices: List<Vertex>, out: *mut Corner) {
    // SAFETY: guaranteed by the caller
    for (place, vertex) in unsafe { vertices.get() }.iter().enumerate() {
        // SAFETY: guaranteed by the caller
        unsafe { out.add(place).write(vertex.into()) };
    }
}

/// The size that is drawn, for the shaders.
///
/// # Safety
/// The list is valid.
#[no_mangle]
pub unsafe extern "C" fn es_corners_size(vertices: List<Vertex>, size: &mut [f32; 2]) {
    // SAFETY: guaranteed by the caller
    *size = quads::drawn_size(unsafe { vertices.get() }).into();
}

/// The place for `count` corners in the memory of the card. `is_new`: it needs a new memory, of `capacity`.
#[no_mangle]
pub extern "C" fn es_stream_reserve(stream: &mut Stream, count: usize, is_new: &mut bool) -> usize {
    let (first, needs_new) = stream.reserve(count);
    *is_new = needs_new;
    first
}
