//! The help bar at the bottom of the screen.

use crate::component_tree::Node;
use crate::fonts::Font;
use crate::list::List;
use crate::text::Text;
use crate::texture_store::Store;
use es_utils::component::Pair;
use es_utils::help_widget::{HelpWidget, Item, Setup, Size};
use std::rc::Rc;

/// `EsHelpItem` of `es_rust_help.h`.
#[repr(C)]
pub struct HelpItem {
    icon: Text,
    text: Text,
}

/// `EsHelpSetup` of `es_rust_help.h`.
#[repr(C)]
pub struct HelpSetup {
    screen: Pair,
    icon_color: u32,
    text_color: u32,
    glow_color: u32,
    glow_size: u32,
    glow_offset: Pair,
    is_rtl: bool,
    show_prompts: bool,
    draw_clock: bool,
    clock_12: bool,
}

/// Makes a help bar of a component.
#[no_mangle]
pub extern "C" fn es_help_init(node: &mut Node, textures: &Store) {
    let widget = HelpWidget::new(Rc::new(textures.clone()));
    node.widget = Some(Box::new(widget));
}

/// Gives the prompts, their pictures and their texts. Returns the size of the bar.
///
/// # Safety
/// The texts and the items are valid.
#[no_mangle]
pub unsafe extern "C" fn es_help_set(
    node: &mut Node,
    font: &Font,
    setup: &HelpSetup,
    items: List<HelpItem>,
) -> Size {
    let setup = Setup {
        screen: setup.screen,
        icon_color: setup.icon_color,
        text_color: setup.text_color,
        glow_color: setup.glow_color,
        glow_size: setup.glow_size,
        glow_offset: setup.glow_offset,
        is_rtl: setup.is_rtl,
        show_prompts: setup.show_prompts,
        draw_clock: setup.draw_clock,
        clock_12: setup.clock_12,
    };
    // SAFETY: guaranteed by the caller
    let items = unsafe { items.get() };
    let items: Vec<Item> = items
        .iter()
        .map(|item| Item {
            // SAFETY: guaranteed by the caller
            icon: unsafe { item.icon.get() },
            // SAFETY: guaranteed by the caller
            text: unsafe { item.text.get() },
        })
        .collect();
    let (help, _) = node.widget::<HelpWidget>();
    help.set(&font.pen(), &setup, &items)
}

/// The width of the four columns of one shown prompt.
#[no_mangle]
pub extern "C" fn es_help_item_width(node: &mut Node, place: usize) -> f32 {
    let (help, _) = node.widget::<HelpWidget>();
    help.item_width(place)
}

/// The width of one column of the bar.
#[no_mangle]
pub extern "C" fn es_help_column_width(node: &mut Node, column: usize) -> f32 {
    let (help, _) = node.widget::<HelpWidget>();
    help.column_width(column)
}
