//! XML documents that C++ can change. A node is a number, and 0 is the document itself, or no node as a result.
//! The texts that a document gives are valid until it is changed.

use crate::disk;
use crate::text::{sink, Append, Text};
use es_utils::replace::{replace, Kind};
use es_utils::xml;
use es_utils::xml_tree::Tree;
use std::ffi::{c_void, OsStr};
use std::os::unix::ffi::OsStrExt;
use std::path::Path;

#[no_mangle]
pub extern "C" fn es_xml_new() -> *mut Tree {
    Box::into_raw(Box::default())
}

/// # Safety
/// `tree` comes from `es_xml_new` and is not used afterwards, or is null.
#[no_mangle]
pub unsafe extern "C" fn es_xml_close(tree: *mut Tree) {
    if !tree.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(tree) });
    }
}

/// Replaces the document by the one of a file. If the file is damaged, `append` receives why, and the document
/// has what comes before the error.
///
/// # Safety
/// The path is valid, and `append` accepts `error`.
#[no_mangle]
pub unsafe extern "C" fn es_xml_read(
    tree: &mut Tree,
    file: Text,
    keeps_comments: bool,
    error: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (path, mut give_error) = unsafe { (file.get(), sink(error, append)) };
    let Ok(data) = std::fs::read(Path::new(OsStr::from_bytes(path))) else {
        *tree = Tree::default();
        give_error(xml::Error::Read.to_string().as_bytes());
        return false;
    };
    let text = match xml::to_utf8(&data) {
        std::borrow::Cow::Owned(text) => text,
        std::borrow::Cow::Borrowed(_) => data,
    };
    parse(tree, text, keeps_comments, give_error)
}

/// As `es_xml_read`, with a text in UTF-8.
///
/// # Safety
/// The text is valid, and `append` accepts `error`.
#[no_mangle]
pub unsafe extern "C" fn es_xml_parse(
    tree: &mut Tree,
    text: Text,
    keeps_comments: bool,
    error: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (text, give_error) = unsafe { (text.get().to_vec(), sink(error, append)) };
    parse(tree, text, keeps_comments, give_error)
}

fn parse(
    tree: &mut Tree,
    text: Vec<u8>,
    keeps_comments: bool,
    mut give_error: impl FnMut(&[u8]),
) -> bool {
    let (new_tree, error) = Tree::parse(text, keeps_comments);
    *tree = new_tree;
    if let Some(error) = error {
        give_error(error.to_string().as_bytes());
    }
    error.is_none()
}

/// Replaces a file, whose old content stays whole until the new one is complete.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_xml_save(
    tree: &Tree,
    file: Text,
    is_temporary: bool,
    indentation: Text,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (path, indentation) = unsafe { (file.get(), indentation.get()) };
    let file = Path::new(OsStr::from_bytes(path));
    let kind = if is_temporary {
        Kind::Temporary
    } else {
        Kind::Usual
    };
    let is_saved = replace(file, &tree.to_xml(indentation), kind).is_ok();
    disk::forget(path);
    is_saved
}

#[no_mangle]
pub extern "C" fn es_xml_first_child(tree: &Tree, parent: u32) -> u32 {
    tree.first_child(parent)
}

#[no_mangle]
pub extern "C" fn es_xml_next(tree: &Tree, node: u32) -> u32 {
    tree.next(node)
}

#[no_mangle]
pub extern "C" fn es_xml_parent(tree: &Tree, node: u32) -> u32 {
    tree.parent(node)
}

#[no_mangle]
pub extern "C" fn es_xml_starts_with_element(tree: &Tree, node: u32) -> bool {
    tree.starts_with_element(node)
}

/// # Safety
/// The name is valid.
#[no_mangle]
pub unsafe extern "C" fn es_xml_child(tree: &Tree, parent: u32, name: Text) -> u32 {
    // SAFETY: guaranteed by the caller
    tree.child(parent, unsafe { name.get() })
}

#[no_mangle]
pub extern "C" fn es_xml_name(tree: &Tree, node: u32) -> Text {
    tree.name(node).into()
}

#[no_mangle]
pub extern "C" fn es_xml_text(tree: &Tree, node: u32) -> Text {
    tree.text(node).into()
}

/// # Safety
/// The text is valid, and is not in the document.
#[no_mangle]
pub unsafe extern "C" fn es_xml_set_text(tree: &mut Tree, node: u32, text: Text) {
    // SAFETY: guaranteed by the caller
    tree.set_text(node, unsafe { text.get() });
}

/// Gives the attribute number `index`. False after the last one.
#[no_mangle]
pub extern "C" fn es_xml_attribute_at(
    tree: &Tree,
    node: u32,
    index: usize,
    name: &mut Text,
    value: &mut Text,
) -> bool {
    let attribute = tree.attributes(node).nth(index);
    if let Some(attribute) = attribute {
        (*name, *value) = (attribute.0.into(), attribute.1.into());
    }
    attribute.is_some()
}

/// False if the element does not have it.
///
/// # Safety
/// The name is valid.
#[no_mangle]
pub unsafe extern "C" fn es_xml_attribute(
    tree: &Tree,
    node: u32,
    name: Text,
    value: &mut Text,
) -> bool {
    // SAFETY: guaranteed by the caller
    let found = tree.attribute(node, unsafe { name.get() });
    if let Some(found) = found {
        *value = found.into();
    }
    found.is_some()
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_xml_to_unsigned(text: Text) -> u32 {
    // SAFETY: guaranteed by the caller
    es_utils::numbers::integer(unsafe { text.get() }, 0, u32::MAX.into()) as u32
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_xml_to_integer(text: Text) -> i32 {
    // SAFETY: guaranteed by the caller
    es_utils::numbers::integer(unsafe { text.get() }, i32::MIN.into(), i32::MAX.into()) as i32
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_xml_to_long(text: Text) -> i64 {
    // SAFETY: guaranteed by the caller
    es_utils::numbers::integer(unsafe { text.get() }, i64::MIN, i64::MAX)
}

/// # Safety
/// The texts are valid, and are not in the document.
#[no_mangle]
pub unsafe extern "C" fn es_xml_add_attribute(tree: &mut Tree, node: u32, name: Text, value: Text) {
    // SAFETY: guaranteed by the caller
    unsafe { tree.add_attribute(node, name.get(), value.get()) }
}

/// # Safety
/// The texts are valid, and are not in the document.
#[no_mangle]
pub unsafe extern "C" fn es_xml_set_attribute(tree: &mut Tree, node: u32, name: Text, value: Text) {
    // SAFETY: guaranteed by the caller
    unsafe { tree.set_attribute(node, name.get(), value.get()) }
}

/// # Safety
/// The text is valid, and is not in the document.
#[no_mangle]
pub unsafe extern "C" fn es_xml_prepend_comment(tree: &mut Tree, parent: u32, text: Text) {
    // SAFETY: guaranteed by the caller
    tree.prepend_comment(parent, unsafe { text.get() });
}

/// # Safety
/// The name is valid, and is not in the document.
#[no_mangle]
pub unsafe extern "C" fn es_xml_append(tree: &mut Tree, parent: u32, name: Text) -> u32 {
    // SAFETY: guaranteed by the caller
    tree.append(parent, unsafe { name.get() })
}

/// # Safety
/// The name is valid, and is not in the document.
#[no_mangle]
pub unsafe extern "C" fn es_xml_prepend(tree: &mut Tree, parent: u32, name: Text) -> u32 {
    // SAFETY: guaranteed by the caller
    tree.prepend(parent, unsafe { name.get() })
}

/// Adds a copy of an element of another document at the end of `parent`.
#[no_mangle]
pub extern "C" fn es_xml_append_copy(tree: &mut Tree, parent: u32, other: &Tree, node: u32) -> u32 {
    tree.append_copy(parent, other, node)
}

/// The node must not be used any more.
#[no_mangle]
pub extern "C" fn es_xml_remove(tree: &mut Tree, node: u32) {
    tree.remove(node);
}
