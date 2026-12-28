//! The rectangles of the themes.

use crate::component_tree::Node;
use crate::texture_store::Store;
use es_utils::rectangle::Rectangle;
use std::rc::Rc;

/// Makes a rectangle of a component.
#[no_mangle]
pub extern "C" fn es_rectangle_init(node: &mut Node, textures: &Store) {
    node.widget = Some(Box::new(Rectangle::new(Rc::new(textures.clone()))));
}
