//! The status strip at the bottom of the screen.

use crate::component_tree::Node;
use crate::fonts::Font;
use crate::list::List;
use crate::text::Text;
use crate::texture_store::{shown, Texture};
use es_utils::activity_widget::{ActivityWidget, Item, Setup, Shape};
use es_utils::status_bars::Side;

/// `EsActivitySetup` of `es_rust_activity.h`.
#[repr(C)]
pub struct ActivitySetup {
    spacing: f32,
    color_shift: u32,
    side: u8,
    debug_image: bool,
}

/// `EsActivityItem` of `es_rust_activity.h`.
#[repr(C)]
pub struct ActivityItem {
    picture: *const Texture,
    color: u32,
    shape: u8,
    text: Text,
}

/// Makes the status strip of a component.
#[no_mangle]
pub extern "C" fn es_activity_init(node: &mut Node) {
    node.widget = Some(Box::new(ActivityWidget::new()));
}

/// Gives the items, the font and what the theme asks.
///
/// # Safety
/// The items and their texts are valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_activity_set(
    node: &mut Node,
    font: Option<&Font>,
    setup: &ActivitySetup,
    items: List<ActivityItem>,
) {
    let setup = Setup {
        side: match setup.side {
            1 => Side::Center,
            2 => Side::Right,
            _ => Side::Left,
        },
        spacing: setup.spacing,
        debug_image: setup.debug_image,
        color_shift: setup.color_shift,
    };
    let font = font.map(Font::pen);
    // SAFETY: guaranteed by the caller
    let list = unsafe { items.get() };
    let items = list
        .iter()
        .map(|item| {
            let picture = if item.picture.is_null() {
                None
            } else {
                // SAFETY: the pointer comes from `TextureResource`, and is valid during the call
                shown(Some(unsafe { &*item.picture }))
            };
            Item {
                picture,
                color: item.color,
                shape: match item.shape {
                    1 => Shape::Square,
                    2 => Shape::Round,
                    _ => Shape::None,
                },
                // SAFETY: the text is valid during the call
                text: unsafe { item.text.get() }.to_vec(),
            }
        })
        .collect();
    let (widget, _) = node.widget::<ActivityWidget>();
    widget.set(font, setup, items);
}
