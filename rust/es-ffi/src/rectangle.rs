//! The rectangles of the themes.

use crate::component_tree::Node;
use es_utils::rectangle::Rectangle;

/// Makes a rectangle of a component.
#[no_mangle]
pub extern "C" fn es_rectangle_init(node: &mut Node) {
    node.widget = Some(Box::<Rectangle>::default());
}
