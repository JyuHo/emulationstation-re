//! What the actions of a game decide before they open their page or start it.

use crate::case::lower;
use crate::path::extension;

/// Whether a map is an image that the picture viewer shows as one, or a document that it shows page by page.
pub fn map_is_image(path: &[u8]) -> bool {
    lower(extension(path, true)) != b".pdf"
}

/// Whether a NetPlay host can start a game: an address is known.
pub fn netplay_connected(ip_address: &[u8]) -> bool {
    crate::ui_layout::connected(ip_address)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_pdf_map_is_a_document() {
        assert!(map_is_image(b"/maps/a.png"));
        assert!(map_is_image(b"/maps/a"));
        assert!(!map_is_image(b"/maps/a.pdf"));
        assert!(!map_is_image(b"/maps/a.PDF"));
        // The extension is the part after the last dot of the whole path, as ES has always read it
        assert!(map_is_image(b"/maps/dir.pdf/a.jpeg"));
    }

    #[test]
    fn a_host_needs_a_network() {
        assert!(!netplay_connected(b"NOT CONNECTED"));
        assert!(netplay_connected(b"192.168.1.2"));
        assert!(netplay_connected(b""));
    }
}
