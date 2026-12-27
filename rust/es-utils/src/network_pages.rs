//! The pages of the Wi-Fi and Bluetooth: where the networks are kept in the settings, and what a device offers.

use crate::settings_page::{tr, Label};

const PRIMARY: &[u8] = b"wifi";
const NAME: &[u8] = b".ssid";

/// The networks are in `wifi`, `wifi2`, `wifi3`…
pub fn wifi_slot(place: usize) -> Vec<u8> {
    match place {
        0 => PRIMARY.to_vec(),
        _ => format!("wifi{}", place + 1).into_bytes(),
    }
}

/// The slots of these settings (`wifi2.ssid`), the first network then the others in the order of their numbers.
pub fn wifi_slots<'a>(settings: impl Iterator<Item = &'a [u8]>) -> Vec<&'a [u8]> {
    let slots = settings.filter_map(|setting| setting.strip_suffix(NAME));
    let is_slot = |slot: &&[u8]| {
        let number = slot.strip_prefix(PRIMARY);
        number.is_some_and(|number| number.iter().all(u8::is_ascii_digit))
    };
    let mut slots: Vec<_> = slots.filter(is_slot).collect();
    slots.sort_by_key(|slot| (slot.len(), *slot));
    slots
}

/// The first slot that has no network
pub fn free_wifi_slot(used: &[&[u8]]) -> Vec<u8> {
    let slots = (0..=used.len()).map(wifi_slot);
    let mut free = slots.filter(|slot| !used.contains(&slot.as_slice()));
    free.next().unwrap_or_default()
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum DeviceAction {
    Connect,
    Disconnect,
    Forget,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct DeviceChoice {
    pub action: DeviceAction,
    pub button: Label,
    /// With `%s` for the name of the device
    pub question: Label,
}

/// The buttons of a Bluetooth device
pub fn device_choices(is_connected: bool) -> [DeviceChoice; 2] {
    let connection = if is_connected {
        DeviceChoice {
            action: DeviceAction::Disconnect,
            button: tr("DISCONNECT"),
            question: tr("ARE YOU SURE YOU WANT TO DISCONNECT '%s' ?"),
        }
    } else {
        DeviceChoice {
            action: DeviceAction::Connect,
            button: tr("CONNECT"),
            question: tr("ARE YOU SURE YOU WANT TO CONNECT TO '%s' ?"),
        }
    };
    let forget = DeviceChoice {
        action: DeviceAction::Forget,
        button: tr("FORGET"),
        question: tr("ARE YOU SURE YOU WANT TO FORGET '%s' ?"),
    };
    [connection, forget]
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn the_networks_are_in_the_order_of_their_numbers() {
        let settings = [
            "wifi10.ssid",
            "wifi.country",
            "wifi2.ssid",
            "wifi.ssid",
            "wifi2.key",
            "wifix.ssid",
        ];
        let slots = wifi_slots(settings.iter().map(|setting| setting.as_bytes()));
        assert_eq!(slots, [&b"wifi"[..], b"wifi2", b"wifi10"]);
    }

    #[test]
    fn a_new_network_takes_the_first_free_slot() {
        assert_eq!(free_wifi_slot(&[]), b"wifi");
        assert_eq!(free_wifi_slot(&[b"wifi2"]), b"wifi");
        assert_eq!(free_wifi_slot(&[b"wifi", b"wifi3"]), b"wifi2");
        assert_eq!(free_wifi_slot(&[b"wifi", b"wifi2"]), b"wifi3");
    }

    #[test]
    fn a_device_is_connected_or_disconnected() {
        let actions = |is_connected| device_choices(is_connected).map(|choice| choice.action);
        assert_eq!(
            actions(true),
            [DeviceAction::Disconnect, DeviceAction::Forget]
        );
        assert_eq!(
            actions(false),
            [DeviceAction::Connect, DeviceAction::Forget]
        );
    }
}
