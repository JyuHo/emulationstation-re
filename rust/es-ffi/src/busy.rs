//! The busy box and its animation.

use crate::component_tree::Node;
use crate::fonts::Font;
use crate::list::List;
use crate::text::Text;
use crate::texture_store::Store;
use es_utils::animated_image::AnimatedImage;
use es_utils::busy_widget::{BusyWidget, Look};
use es_utils::component::Pair;
use std::rc::Rc;

/// `EsBusyLook` of `es_rust_busy.h`.
#[repr(C)]
pub struct BusyLook {
    background_path: Text,
    edge_color: u32,
    center_color: u32,
    corner: Pair,
    text_color: u32,
}

/// `EsAnimationFrame` of `es_rust_busy.h`.
#[repr(C)]
pub struct AnimationFrame {
    path: Text,
    time: i32,
}

/// Makes a busy box of a component.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_busy_init(
    node: &mut Node,
    textures: &Store,
    font: &Font,
    text: Text,
    look: &BusyLook,
) {
    // SAFETY: guaranteed by the caller
    let (text, path) = unsafe { (text.get(), look.background_path.get()) };
    let look = Look {
        background_path: path.to_vec(),
        edge_color: look.edge_color,
        center_color: look.center_color,
        corner: look.corner,
        text_color: look.text_color,
    };
    let library = Rc::new(textures.clone());
    let widget = BusyWidget::new(library, font.pen(), text, look);
    node.widget = Some(Box::new(widget));
}

fn busy(node: &mut Node) -> &mut BusyWidget {
    node.widget::<BusyWidget>().0
}

/// Changes the text. The mode follows carriage returns, as `MultiLineType` did.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_busy_set_text(node: &mut Node, text: Text) {
    // SAFETY: guaranteed by the caller
    let text = unsafe { text.get() };
    let size = node.state.place.size;
    busy(node).set_text(text);
    busy(node).fit(size);
}

#[no_mangle]
pub extern "C" fn es_busy_set_fixed_width(node: &mut Node, width: f32) {
    let size = node.state.place.size;
    busy(node).set_fixed_width(width);
    busy(node).fit(size);
}

/// Lays the box out again in the current size of the component.
#[no_mangle]
pub extern "C" fn es_busy_fit(node: &mut Node) {
    let size = node.state.place.size;
    busy(node).fit(size);
}

#[no_mangle]
pub extern "C" fn es_busy_set_background(node: &mut Node, is_visible: bool) {
    busy(node).set_background_visible(is_visible);
}

/// Makes a picture that shows its frames one after the other.
#[no_mangle]
pub extern "C" fn es_animated_image_init(node: &mut Node, textures: &Store) {
    let widget = AnimatedImage::new(Rc::new(textures.clone()));
    node.widget = Some(Box::new(widget));
}

/// Loads its frames. `is_loop`: after the last one, it starts again.
///
/// # Safety
/// The paths are valid.
#[no_mangle]
pub unsafe extern "C" fn es_animated_image_load(
    node: &mut Node,
    frames: List<AnimationFrame>,
    is_loop: bool,
) {
    // SAFETY: guaranteed by the caller
    let frames = unsafe { frames.get() };
    let size = node.state.place.size;
    let (image, _) = node.widget::<AnimatedImage>();
    image.set_max_size(size);
    let paths: Vec<(Vec<u8>, i32)> = frames
        .iter()
        // SAFETY: guaranteed by the caller
        .map(|frame| (unsafe { frame.path.get() }.to_vec(), frame.time))
        .collect();
    image.load(
        paths.iter().map(|(path, time)| (path.as_slice(), *time)),
        is_loop,
    );
}

#[no_mangle]
pub extern "C" fn es_animated_image_reset(node: &mut Node) {
    node.widget::<AnimatedImage>().0.reset();
}
