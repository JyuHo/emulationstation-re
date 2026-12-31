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

/// The slots of the networks that have a name in the settings. `keys` and `values` are parallel.
pub fn used_wifi_slots<'a>(keys: &[&'a [u8]], values: &[&[u8]]) -> Vec<&'a [u8]> {
    let filled = keys
        .iter()
        .zip(values)
        .filter(|(_, value)| !value.is_empty())
        .map(|(key, _)| *key);
    wifi_slots(filled)
}

/// The state of the saved networks: one line per slot.
pub fn wifi_state_text(entries: &[(&[u8], &[u8], &[u8])]) -> Vec<u8> {
    let mut text = Vec::new();
    for (slot, ssid, key) in entries {
        text.extend_from_slice(slot);
        text.push(b'=');
        text.extend_from_slice(ssid);
        text.push(b'/');
        text.extend_from_slice(key);
        text.push(b'\n');
    }
    text
}

/// The key of a network by its name, if it is saved.
pub fn wifi_key_of<'a>(entries: &[(&[u8], &[u8], &'a [u8])], ssid: &[u8]) -> Option<&'a [u8]> {
    entries
        .iter()
        .find(|(_, name, _)| *name == ssid)
        .map(|(_, _, key)| *key)
}

/// The settings to write to number the networks again: first clear every used slot, then fill the first ones.
pub fn wifi_compact_writes(entries: &[(&[u8], &[u8], &[u8])]) -> Vec<(Vec<u8>, Vec<u8>, Vec<u8>)> {
    let mut writes: Vec<(Vec<u8>, Vec<u8>, Vec<u8>)> = entries
        .iter()
        .map(|(slot, _, _)| (slot.to_vec(), Vec::new(), Vec::new()))
        .collect();
    for (place, (_, ssid, key)) in entries.iter().enumerate() {
        writes.push((wifi_slot(place), ssid.to_vec(), key.to_vec()));
    }
    writes
}

/// What a network is called in the menus, with the connected mark when it is the one in use.
pub fn wifi_label(ssid: &[u8], connected: &[u8], connected_label: &[u8]) -> Vec<u8> {
    if !ssid.is_empty() && ssid == connected {
        [ssid, b" (", connected_label, b")"].concat()
    } else {
        ssid.to_vec()
    }
}

/// The place of the network to select in the list, with the entry that adds one after the last. It is clamped to that
/// last place.
pub fn wifi_selected_index(cursor: i32, slot_count: usize) -> usize {
    usize::try_from(cursor).unwrap_or(0).min(slot_count)
}

/// Whether the network that is chosen is the one in use: nothing to save then.
pub fn wifi_already_connected(ssid: &[u8], connected: &[u8]) -> bool {
    !ssid.is_empty() && ssid == connected
}

/// What the list of the networks says when there are none.
pub fn wifi_empty() -> Label {
    tr("NO WI-FI NETWORKS FOUND")
}

/// What the name of a paired device shows, with its state when it is connected.
pub fn bluetooth_device_name(name: &[u8], connected: bool, connected_suffix: &[u8]) -> Vec<u8> {
    if connected {
        [name, connected_suffix].concat()
    } else {
        name.to_vec()
    }
}

/// The icon of a device, or the usual one when it has none.
pub fn bluetooth_icon(icon: &[u8]) -> &[u8] {
    if icon.is_empty() {
        b"unknown"
    } else {
        icon
    }
}

/// What the list of the paired devices says when there are none.
pub fn bluetooth_empty() -> Label {
    tr("NO BLUETOOTH DEVICES FOUND")
}

/// What the window says after all the devices were forgotten.
pub fn bluetooth_removed(is_done: bool) -> Label {
    if is_done {
        tr("BLUETOOTH DEVICES HAVE BEEN DELETED.")
    } else {
        tr("AN ERROR OCCURRED")
    }
}

/// The question of a choice of a device, with the name of the device in the `%s` of its template.
pub fn device_question(template: &[u8], name: &[u8]) -> Vec<u8> {
    let mut out = Vec::with_capacity(template.len() + name.len());
    let mut at = 0;
    while at < template.len() {
        let rest = &template[at..];
        if rest.starts_with(b"%s") {
            out.extend_from_slice(name);
            at += 2;
        } else if rest.starts_with(b"%%") {
            out.push(b'%');
            at += 2;
        } else {
            out.push(rest[0]);
            at += 1;
        }
    }
    out
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_wifi_cursor_is_kept_inside_the_list_and_its_add_entry() {
        assert_eq!(wifi_selected_index(-3, 2), 0);
        assert_eq!(wifi_selected_index(1, 2), 1);
        assert_eq!(wifi_selected_index(2, 2), 2);
        assert_eq!(wifi_selected_index(9, 2), 2);
        assert_eq!(wifi_selected_index(4, 0), 0);
    }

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
    #[test]
    fn saved_networks() {
        let keys: [&[u8]; 5] = [
            b"wifi.ssid",
            b"wifi.key",
            b"wifi2.ssid",
            b"wifi2.key",
            b"wifi3.ssid",
        ];
        let values: [&[u8]; 5] = [b"Home", b"secret", b"", b"", b"Other"];
        assert_eq!(used_wifi_slots(&keys, &values), [&b"wifi"[..], b"wifi3"]);
        let entries: [(&[u8], &[u8], &[u8]); 2] =
            [(b"wifi", b"Home", b"secret"), (b"wifi2", b"Work", b"pw")];
        assert_eq!(
            wifi_state_text(&entries),
            b"wifi=Home/secret\nwifi2=Work/pw\n"
        );
        assert_eq!(wifi_key_of(&entries, b"Work"), Some(&b"pw"[..]));
        assert_eq!(wifi_key_of(&entries, b"None"), None);
        assert_eq!(
            wifi_compact_writes(&entries),
            [
                (b"wifi".to_vec(), Vec::new(), Vec::new()),
                (b"wifi2".to_vec(), Vec::new(), Vec::new()),
                (b"wifi".to_vec(), b"Home".to_vec(), b"secret".to_vec()),
                (b"wifi2".to_vec(), b"Work".to_vec(), b"pw".to_vec()),
            ]
        );
        assert_eq!(
            wifi_label(b"Home", b"Home", b"CONNECTED"),
            b"Home (CONNECTED)"
        );
        assert_eq!(wifi_label(b"Work", b"Home", b"CONNECTED"), b"Work");
        assert_eq!(wifi_label(b"", b"", b"CONNECTED"), b"");
    }
    #[test]
    fn wifi_page_rules() {
        assert!(wifi_already_connected(b"Home", b"Home"));
        assert!(!wifi_already_connected(b"", b""));
        assert!(!wifi_already_connected(b"Work", b"Home"));
        assert_eq!(wifi_empty().text, "NO WI-FI NETWORKS FOUND");
        assert!(wifi_empty().is_translated);
    }

    #[test]
    fn bluetooth_page_rules() {
        assert_eq!(
            bluetooth_device_name(b"Pad", true, b" (Connected)"),
            b"Pad (Connected)"
        );
        assert_eq!(
            bluetooth_device_name(b"Pad", false, b" (Connected)"),
            b"Pad"
        );
        assert_eq!(bluetooth_icon(b""), b"unknown");
        assert_eq!(bluetooth_icon(b"joystick"), b"joystick");
        assert_eq!(bluetooth_empty().text, "NO BLUETOOTH DEVICES FOUND");
        assert_eq!(
            bluetooth_removed(true).text,
            "BLUETOOTH DEVICES HAVE BEEN DELETED."
        );
        assert_eq!(bluetooth_removed(false).text, "AN ERROR OCCURRED");
        assert_eq!(
            device_question(b"FORGET '%s' ?", b"Pad 1"),
            b"FORGET 'Pad 1' ?"
        );
        assert_eq!(device_question(b"100%% %s", b"Pad"), b"100% Pad");
        assert_eq!(device_question(b"%d %s", b"Pad"), b"%d Pad");
    }
}
