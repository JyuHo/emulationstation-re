//! What is sent to the graphics card: the pictures and the letters are rectangles, sent together as long as they are drawn
//! the same way, in a memory that is written from one end to the other.

use crate::frame_probe::Vertex;

/// A corner, as the graphics card reads it.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct Corner {
    /// On the screen, then in the texture
    pub place: [f32; 4],
    pub color: u32,
}

impl From<&Vertex> for Corner {
    fn from(vertex: &Vertex) -> Self {
        Self {
            place: vertex.place,
            color: vertex.color,
        }
    }
}

/// The two triangles of a rectangle, among its four corners.
pub const TRIANGLES: [u16; 6] = [0, 1, 2, 2, 1, 3];

/// The corners of the triangles of the rectangles, for the cards that cannot use the indices.
pub fn write_triangles(corners: &[Corner], out: &mut [Corner]) {
    let triangles = corners
        .chunks_exact(4)
        .flat_map(|quad| TRIANGLES.map(|corner| quad[usize::from(corner)]));
    for (corner, out) in triangles.zip(out) {
        *out = corner;
    }
}

/// What the rectangles are filled with.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Texture {
    None,
    /// It is not known any more
    Missing,
    /// Only how opaque it is: the letters
    Alpha,
    Color,
}

/// How the rectangles are given: how many, and the number of corners from one to the next.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct Quads {
    pub count: usize,
    pub step: usize,
    /// The first corner of a rectangle
    pub offset: usize,
}

/// The rectangles of a strip of triangles, when they can wait to be sent with others: nothing but the shaders of ES
/// is needed to draw them.
pub fn waiting(vertices: &[Vertex], texture: Texture) -> Option<Quads> {
    let first = vertices.first()?;
    let is_simple = match texture {
        Texture::None => true,
        Texture::Missing => false,
        Texture::Alpha => first.shader.is_null(),
        Texture::Color => {
            first.shader.is_null() && first.saturation == 1.0 && first.corner_radius == 0.0
        }
    };
    if !is_simple {
        None
    } else if vertices.len() == 4 {
        Some(Quads {
            count: 1,
            step: 4,
            offset: 0,
        })
    } else {
        is_joined(vertices).then_some(Quads {
            count: vertices.len() / 6,
            step: 6,
            offset: 1,
        })
    }
}

/// The texts and the frames give their rectangles in one strip: the first and the last corner of each one are there twice.
fn is_joined(vertices: &[Vertex]) -> bool {
    let is_twice = |one: &Vertex, other: &Vertex| one.place[..2] == other.place[..2];
    vertices.len() % 6 == 0
        && vertices
            .chunks_exact(6)
            .all(|quad| is_twice(&quad[0], &quad[1]) && is_twice(&quad[4], &quad[5]))
}

/// Puts the rectangles at their place on the screen. The matrix is the one of OpenGL, for what is flat.
pub fn put(matrix: &[f32; 16], vertices: &[Vertex], quads: Quads, out: &mut [Corner]) {
    let corners = vertices
        .chunks(quads.step.max(1))
        .take(quads.count)
        .flat_map(|quad| quad.iter().skip(quads.offset).take(4));
    for (corner, out) in corners.zip(out) {
        let [x, y, u, v] = corner.place;
        *out = Corner {
            place: [
                matrix[0] * x + matrix[4] * y + matrix[12],
                matrix[1] * x + matrix[5] * y + matrix[13],
                u,
                v,
            ],
            color: corner.color,
        };
    }
}

/// The size that is drawn, for the shaders. It is negative for what is drawn upside down.
pub fn drawn_size(vertices: &[Vertex]) -> (f32, f32) {
    let (Some(first), Some(last)) = (vertices.first(), vertices.last()) else {
        return (0.0, 0.0);
    };
    let [mut width, mut height, _, bottom] = last.place;
    if vertices.len() == 4 {
        width -= first.place[0];
        height -= first.place[1];
    }
    if bottom == 1.0 && first.place[3] == 0.0 {
        height = -height;
    }
    (width, height)
}

/// The memory of the graphics card for the corners. What is written stays there until it is full: the card can still read
/// it, so a new memory is asked for instead of writing over it.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(C)]
pub struct Stream {
    pub capacity: usize,
    pub used: usize,
}

impl Stream {
    /// In corners. The indices of the triangles have 16 bits.
    pub const CAPACITY: usize = 65536;

    /// The place for these corners, and whether a new memory of `capacity` corners is needed for them.
    pub fn reserve(&mut self, count: usize) -> (usize, bool) {
        // The rectangles start where the indices expect them
        let mut first = self.used.next_multiple_of(4);
        let is_new = count > Self::CAPACITY
            || self.capacity < Self::CAPACITY
            || first + count > self.capacity;
        if is_new {
            // For too many corners, only this time: it is then full
            self.capacity = count.max(Self::CAPACITY);
            first = 0;
        }
        self.used = first + count;
        (first, is_new)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn vertex(x: f32, y: f32) -> Vertex {
        Vertex {
            place: [x, y, x / 10.0, y / 10.0],
            color: 7,
            saturation: 1.0,
            corner_radius: 0.0,
            shader: std::ptr::null(),
        }
    }

    fn quad() -> Vec<Vertex> {
        [(0.0, 0.0), (0.0, 10.0), (10.0, 0.0), (10.0, 10.0)]
            .map(|(x, y)| vertex(x, y))
            .to_vec()
    }

    fn joined() -> Vec<Vertex> {
        let quad = quad();
        [0, 0, 1, 2, 3, 3].map(|index| quad[index]).to_vec()
    }

    #[test]
    fn what_waits() {
        let mut quad = quad();
        let one = Quads {
            count: 1,
            step: 4,
            offset: 0,
        };
        assert_eq!(waiting(&quad, Texture::Color), Some(one));
        assert_eq!(waiting(&quad, Texture::Missing), None);
        assert_eq!(waiting(&[], Texture::None), None);
        assert_eq!(waiting(&quad[..3], Texture::None), None);
        quad[0].saturation = 0.5;
        assert_eq!(waiting(&quad, Texture::Color), None);
        assert_eq!(waiting(&quad, Texture::Alpha), Some(one));

        let two = [joined(), joined()].concat();
        assert_eq!(
            waiting(&two, Texture::None).map(|quads| quads.count),
            Some(2)
        );
        assert_eq!(waiting(&two[1..7], Texture::None), None);
    }

    #[test]
    fn places() {
        let mut matrix = [0.0; 16];
        (matrix[0], matrix[5], matrix[12], matrix[13]) = (2.0, 3.0, 5.0, 7.0);
        let vertices = joined();
        let quads = waiting(&vertices, Texture::None).expect("a rectangle");
        let mut out = [Corner::default(); 4];
        put(&matrix, &vertices, quads, &mut out);
        assert_eq!(out[0].place, [5.0, 7.0, 0.0, 0.0]);
        assert_eq!(out[3].place, [25.0, 37.0, 1.0, 1.0]);
    }

    #[test]
    fn sizes() {
        assert_eq!(drawn_size(&quad()), (10.0, -10.0));
        assert_eq!(drawn_size(&quad()[..3]), (10.0, 0.0));
        assert_eq!(drawn_size(&[]), (0.0, 0.0));
    }

    #[test]
    fn memory() {
        let mut stream = Stream::default();
        assert_eq!(stream.reserve(5), (0, true));
        assert_eq!(stream.reserve(4), (8, false));
        assert_eq!(stream.reserve(Stream::CAPACITY - 12), (12, false));
        assert_eq!(stream.reserve(1), (0, true));
        assert_eq!(stream.reserve(Stream::CAPACITY + 1), (0, true));
        assert_eq!(stream.capacity, Stream::CAPACITY + 1);
        assert_eq!(stream.reserve(1), (0, true));
        assert_eq!(stream.capacity, Stream::CAPACITY);
    }
}
