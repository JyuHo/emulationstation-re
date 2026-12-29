//! The boxes of the notifications: the progress of a download and the volume.

use crate::component_tree::Node;
use crate::fonts::Font;
use crate::text::Text;
use crate::texture_store::Store;
use es_utils::async_notification_widget::{AsyncNotificationWidget, Look as AsyncLook};
use es_utils::component::Pair;
use es_utils::volume_info_widget::{Look as VolumeLook, VolumeInfoWidget};
use std::rc::Rc;

/// `EsAsyncNotificationLook` of `es_rust_notification_widgets.h`.
#[repr(C)]
pub struct AsyncNotificationLook {
    background_path: Text,
    edge_color: u32,
    center_color: u32,
    corner: Pair,
    title_color: u32,
    text_color: u32,
}

/// `EsVolumeInfoLook` of `es_rust_notification_widgets.h`.
#[repr(C)]
pub struct VolumeInfoLook {
    background_path: Text,
    edge_color: u32,
    center_color: u32,
    corner: Pair,
    text_color: u32,
    small_color: u32,
    is_small_screen: bool,
}

/// Makes the box of a download or a scrape. Writes its size.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_async_notification_init(
    node: &mut Node,
    textures: &Store,
    font: &Font,
    look: &AsyncNotificationLook,
    has_action: bool,
    size: &mut Pair,
) {
    // SAFETY: guaranteed by the caller
    let path = unsafe { look.background_path.get() };
    let look = AsyncLook {
        background_path: path.to_vec(),
        edge_color: look.edge_color,
        center_color: look.center_color,
        corner: look.corner,
        title_color: look.title_color,
        text_color: look.text_color,
    };
    let widget =
        AsyncNotificationWidget::new(Rc::new(textures.clone()), font.pen(), &look, has_action);
    *size = widget.size();
    node.widget = Some(Box::new(widget));
}

/// Changes the title, the text and the action.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_async_notification_set_texts(
    node: &mut Node,
    title: Text,
    text: Text,
    action: Text,
) {
    // SAFETY: guaranteed by the caller
    let (title, text, action) = unsafe { (title.get(), text.get(), action.get()) };
    let (widget, _) = node.widget::<AsyncNotificationWidget>();
    widget.set_texts(title, text, action);
}

/// -1: no progress bar.
#[no_mangle]
pub extern "C" fn es_async_notification_set_percent(node: &mut Node, percent: i32) {
    let (widget, _) = node.widget::<AsyncNotificationWidget>();
    widget.set_percent(percent);
}

/// Makes the volume box. Writes its size.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_volume_info_init(
    node: &mut Node,
    textures: &Store,
    font: &Font,
    look: &VolumeInfoLook,
    size: &mut Pair,
) {
    // SAFETY: guaranteed by the caller
    let path = unsafe { look.background_path.get() };
    let look = VolumeLook {
        background_path: path.to_vec(),
        edge_color: look.edge_color,
        center_color: look.center_color,
        corner: look.corner,
        text_color: look.text_color,
        small_color: look.small_color,
        is_small_screen: look.is_small_screen,
    };
    let widget = VolumeInfoWidget::new(Rc::new(textures.clone()), font.pen(), &look);
    *size = widget.size();
    node.widget = Some(Box::new(widget));
}

/// Changes the level shown: `X` at 0, then the percentage.
#[no_mangle]
pub extern "C" fn es_volume_info_set_level(node: &mut Node, level: i32) {
    node.widget::<VolumeInfoWidget>().0.set_level(level);
}
