//! The stars of the games.

use crate::component_tree::Node;
use es_utils::rating::{self, Rating};

/// Makes stars of a component.
#[no_mangle]
pub extern "C" fn es_rating_init(node: &mut Node) {
    node.widget = Some(Box::<Rating>::default());
}

/// Gives the side that is 0.
#[no_mangle]
pub extern "C" fn es_rating_fit(node: &mut Node) {
    let place = &mut node.state.place;
    place.size = rating::size(place.size, place.padding);
}

/// From 0 to 1.
#[no_mangle]
pub extern "C" fn es_rating_value(node: &mut Node) -> f32 {
    node.widget::<Rating>().0.value()
}

#[no_mangle]
pub extern "C" fn es_rating_set_value(node: &mut Node, value: f32) {
    node.widget::<Rating>().0.set_value(value);
}

/// A star more, or none after the last one.
#[no_mangle]
pub extern "C" fn es_rating_press(node: &mut Node) {
    node.widget::<Rating>().0.press();
}

/// For the stars that are not filled too.
#[no_mangle]
pub extern "C" fn es_rating_use_one_color(node: &mut Node) {
    node.widget::<Rating>().0.use_one_color();
}
