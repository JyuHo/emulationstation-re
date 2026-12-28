//! What the pictures ask of the rest of ES: the graphics card, the libraries that read them, and the settings.

use crate::pictures::{Limit, Pair};

/// 4 bytes for each pixel, from the last row to the first one.
pub type Pixels = Box<dyn AsRef<[u8]> + Send>;

/// A picture that was read.
pub struct Decoded {
    pub pixels: Pixels,
    pub size: Pair<i32>,
    /// The size in its file
    pub own: Pair<i32>,
}

/// A picture to put on the card.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct New {
    pub size: Pair<i32>,
    pub is_smooth: bool,
    pub is_repeated: bool,
    /// See `needs_smaller_copies`
    pub has_smaller_copies: bool,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Level {
    Error,
    Debug,
}

/// Where the pictures of the videos are kept.
pub struct Folders {
    pub home: Vec<u8>,
    pub cache: Vec<u8>,
}

/// The functions of the card are only called in the thread that draws, the others in any thread.
pub trait Host: Send + Sync + 'static {
    /// Returns 0 if there is not enough memory.
    fn create(&self, new: New, pixels: &[u8]) -> u32;
    fn update(&self, id: u32, size: Pair<i32>, pixels: &[u8]);
    /// 0: no picture
    fn bind(&self, id: u32);
    fn destroy(&self, id: u32);

    /// Reads a picture in the size of `limit` at most. `index` is its place in a file that has several, or -1.
    fn decode(&self, file: &[u8], index: i32, limit: Limit) -> Option<Decoded>;
    /// Draws a SVG in the size that `choose` gives from the one of the file.
    fn draw(
        &self,
        file: &[u8],
        choose: &mut dyn FnMut(Pair<f32>) -> Option<Pair<i32>>,
    ) -> Option<Vec<u8>>;
    fn reads_documents(&self) -> bool;
    /// Makes a picture of a page, and gives its path, empty if it cannot.
    fn document_page(&self, document: &[u8], page: i32, dpi: i32) -> Vec<u8>;
    /// Saves a picture of a video. Returns false if it cannot be opened.
    fn video_picture(&self, video: &[u8], to: &[u8]) -> bool;

    fn screen(&self) -> Pair<i32>;
    /// `OptimizeVRAM`: the pictures are kept in the size they are shown in
    fn saves_memory(&self) -> bool;
    /// `MaxVRAM`, in bytes
    fn max_memory(&self) -> usize;
    fn folders(&self) -> Folders;
    /// The path of a file of ES (`:/`), or the same path.
    fn resource_path(&self, path: &[u8]) -> Vec<u8>;
    fn log(&self, level: Level, text: &str);
}
