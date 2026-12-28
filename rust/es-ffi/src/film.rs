//! The picture of the videos.

use crate::canvas::CppCanvas;
use crate::component_tree::Node;
use crate::texture_store::{shown, Texture};
use es_utils::component::Pair;
use es_utils::film::{Film, Options};
use es_utils::geometry::Transform;
use es_utils::widget::Widget;

/// Makes a video of a component. Its options do not move as long as the component is there.
#[no_mangle]
pub extern "C" fn es_film_init(node: &mut Node) -> *mut Options {
    node.widget = Some(Box::<Film>::default());
    &mut node.widget::<Film>().0.options
}

/// Null: it has no picture.
#[no_mangle]
pub extern "C" fn es_film_set_texture(node: &mut Node, texture: Option<&Texture>) {
    node.widget::<Film>().0.texture = shown(texture);
}

/// Finds its size for a video of this size.
#[no_mangle]
pub extern "C" fn es_film_resize(node: &mut Node, video: &Pair) {
    let (film, state) = node.widget::<Film>();
    film.resize(state, *video);
}

#[no_mangle]
pub extern "C" fn es_film_update_corners(node: &mut Node, texture: &Pair) {
    let (film, state) = node.widget::<Film>();
    film.update_corners(state, *texture);
}

/// After a change of its round corners. `is_in_shader`: its shader makes them.
#[no_mangle]
pub extern "C" fn es_film_update_cut(node: &mut Node, is_in_shader: bool) {
    let (film, state) = node.widget::<Film>();
    film.update_cut(state, is_in_shader);
}

/// The size for the other components.
#[no_mangle]
pub extern "C" fn es_film_shown_size(node: &mut Node, out: &mut Pair) {
    let (film, state) = node.widget::<Film>();
    *out = film.shown_size(state);
}

/// Whether its next picture is needed. `place`: where the component is on the screen.
#[no_mangle]
pub extern "C" fn es_film_is_seen(node: &mut Node, place: &Transform, canvas: &CppCanvas) -> bool {
    let (film, state) = node.widget::<Film>();
    film.is_seen(state, place, &canvas)
}

/// Its transform is up to date. `parent`: where the parent is on the screen. False if there is no picture.
#[no_mangle]
pub extern "C" fn es_film_draw(node: &mut Node, parent: &Transform, canvas: &CppCanvas) -> bool {
    let (film, state) = node.widget::<Film>();
    let mut place = parent.after(&film.transform(state));
    state.is_moved |= film.effect_scale().is_some();
    film.render(state, &mut place, &mut { canvas })
}
