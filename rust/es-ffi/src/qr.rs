//! The QR code of the pairing page.

use crate::component_tree::Node;
use crate::text::Text;
use es_utils::qr_code_widget::QrCodeWidget;

/// Makes a QR code of a component.
#[no_mangle]
pub extern "C" fn es_qr_init(node: &mut Node) {
    node.widget = Some(Box::new(QrCodeWidget::new()));
}

/// Encodes the text. False, and no code, when it is empty or does not fit.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_qr_set_text(node: &mut Node, text: Text) -> bool {
    // SAFETY: guaranteed by the caller
    let text = unsafe { text.get() };
    node.widget::<QrCodeWidget>().0.set_text(text)
}
