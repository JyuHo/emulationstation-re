//! What several parts ask of the rest of ES: its log and its web requests.

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Level {
    Error,
    Warning,
    Info,
    Debug,
}

/// A request, as the web code sends it.
pub struct Request<'a> {
    pub address: &'a [u8],
    /// Where to write the answer, or nothing to keep it in memory
    pub file: &'a [u8],
    pub headers: Vec<Vec<u8>>,
    /// Sent with POST, unless it is empty
    pub content: &'a [u8],
    pub is_verified: bool,
    pub is_compressed: bool,
    pub is_quiet: bool,
}

/// A request that was sent. It is stopped when it is dropped.
pub trait Sent: Send {
    /// Moves the request. `http::IN_PROGRESS` until it ends.
    fn status(&self) -> i32;
    fn percent(&self) -> i32;
    fn position(&self) -> i64;
    fn content(&self) -> Vec<u8>;
    fn error(&self) -> Vec<u8>;
    /// A header of the answer, or nothing
    fn header(&self, name: &[u8]) -> Vec<u8>;
}
