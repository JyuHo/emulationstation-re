//! XML, only for the parity test: C++ still reads its files with pugixml.

use crate::text::{sink, Append, Text};
use es_utils::xml::{to_utf8, Document, Node};
use std::ffi::c_void;

fn describe(node: Node, out: &mut impl FnMut(&[u8])) {
    for child in node.children() {
        if child.is_element() {
            out(b"<");
            out(child.name());
            for (name, value) in child.attributes() {
                out(&[b" ", name, b"=", value, b"\x01"].concat());
            }
            describe(child, out);
            out(b">");
        } else {
            out(&[b"'", child.text(), b"\x01"].concat());
        }
    }
}

/// Writes all that a document contains. False if it is not right.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_xml_describe(text: Text, out: *mut c_void, append: Append) -> bool {
    // SAFETY: guaranteed by the caller
    let (text, mut out) = unsafe { (to_utf8(text.get()), sink(out, append)) };
    Document::parse(&text)
        .map(|document| describe(document.root(), &mut out))
        .is_ok()
}
