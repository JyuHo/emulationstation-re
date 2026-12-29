//! The stars of the games.

use crate::component_tree::Node;
use crate::texture_store::{Store, Texture};
use es_utils::rating::Rating;
use std::rc::Rc;
use std::sync::Arc;

/// Makes stars of a component.
#[no_mangle]
pub extern "C" fn es_rating_init(node: &mut Node, textures: &Store) {
    node.widget = Some(Box::new(Rating::new(Rc::new(textures.clone()))));
}

/// `is_filled`: for the stars that are filled, or for the other ones. Without them, those of ES are shown.
#[no_mangle]
pub extern "C" fn es_rating_set_texture(node: &mut Node, is_filled: bool, texture: &Texture) {
    let rating = node.widget::<Rating>().0;
    rating.set_texture(is_filled, Arc::clone(&texture.0));
}

/// Gives the side that is 0.
#[no_mangle]
pub extern "C" fn es_rating_fit(node: &mut Node) {
    let (rating, state) = node.widget::<Rating>();
    rating.fit(&mut state.place);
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
