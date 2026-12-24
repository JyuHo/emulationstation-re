//! What the commands of the system answer about the Wi-Fi, the Bluetooth, the time zone, the sound and the keyboard.

use crate::case;
use crate::json::Json;
use crate::json_view::View;
use crate::text::trim;

/// The lines that are not empty
pub fn lines(text: &[u8]) -> impl Iterator<Item = &[u8]> {
    let lines = text.split(|byte| *byte == b'\n');
    let lines = lines.map(|line| line.strip_suffix(b"\r").unwrap_or(line));
    lines.filter(|line| !line.is_empty())
}

pub fn first_line(text: &[u8]) -> &[u8] {
    lines(text).next().map(trim).unwrap_or_default()
}

fn position(text: &[u8], byte: u8) -> Option<usize> {
    text.iter().position(|other| *other == byte)
}

/// The fields of a line of `nmcli --terse`, that writes `\` before a `:` or a `\` of a field.
fn wifi_fields(line: &[u8]) -> Vec<Vec<u8>> {
    let mut fields = vec![Vec::new()];
    let mut bytes = line.iter();
    while let Some(&byte) = bytes.next() {
        let byte = match byte {
            b':' => {
                fields.push(Vec::new());
                continue;
            }
            b'\\' => *bytes.next().unwrap_or(&byte),
            _ => byte,
        };
        if let Some(field) = fields.last_mut() {
            field.push(byte);
        }
    }
    fields
}

/// The names of the networks, each one once. Several access points can have the same.
pub fn wifi_networks(text: &[u8]) -> Vec<Vec<u8>> {
    let mut networks = Vec::new();
    for line in lines(text) {
        let name = wifi_fields(line).swap_remove(0);
        if !name.is_empty() && !networks.contains(&name) {
            networks.push(name);
        }
    }
    networks
}

/// The network in use, from lines with `yes` or `no` and the name
pub fn wifi_connected(text: &[u8]) -> Vec<u8> {
    let mut fields = lines(text).map(wifi_fields);
    let found = fields.find(|fields| fields.len() >= 2 && fields[0] == b"yes");
    found.map_or(Vec::new(), |mut fields| fields.swap_remove(1))
}

/// The addresses and the names, from lines like `Device AA:BB:CC:DD:EE:FF Name with spaces`
pub fn bluetooth_devices(text: &[u8]) -> impl Iterator<Item = (&[u8], &[u8])> {
    let devices = lines(text).filter_map(|line| line.strip_prefix(b"Device "));
    devices.map(|device| match position(device, b' ') {
        Some(space) => (&device[..space], &device[space + 1..]),
        None => (device, device),
    })
}

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Device<'a> {
    pub address: &'a [u8],
    pub name: &'a [u8],
    pub icon: &'a [u8],
    pub is_paired: bool,
    pub is_connected: bool,
}

impl<'a> Device<'a> {
    /// Reads what `bluetoothctl info` says about a device.
    pub fn read(text: &'a [u8], address: &'a [u8], name: &'a [u8]) -> Self {
        let mut device = Device {
            address,
            name,
            ..Device::default()
        };
        for line in lines(text).map(trim) {
            let Some(colon) = line.windows(2).position(|part| part == b": ") else {
                continue;
            };
            let value = &line[colon + 2..];
            match &line[..colon] {
                b"Alias" => device.name = value,
                b"Name" if device.name == address => device.name = value,
                b"Icon" => device.icon = value,
                b"Paired" => device.is_paired = value == b"yes",
                b"Connected" => device.is_connected = value == b"yes",
                _ => {}
            }
        }
        device
    }

    /// As the menus read it
    pub fn xml(&self, status: &[u8]) -> Vec<u8> {
        let mut xml = Vec::new();
        let connected: &[u8] = if self.is_connected { b"yes" } else { b"no" };
        let mut add = |name: &str, value: &[u8]| {
            xml.extend([name.as_bytes(), b"=\"", value, b"\""].concat());
        };
        add("<device id", &escaped(self.address));
        add(" name", &escaped(self.name));
        add(" type", &escaped(self.icon));
        add(" connected", connected);
        if !status.is_empty() {
            add(" status", status);
        }
        xml.extend(b" />");
        xml
    }
}

/// A text that can be in an attribute
fn escaped(text: &[u8]) -> Vec<u8> {
    let mut result = Vec::with_capacity(text.len());
    for byte in text {
        match byte {
            b'"' => result.extend(b"&quot;"),
            b'<' => result.extend(b"&lt;"),
            b'>' => result.extend(b"&gt;"),
            b'&' => result.extend(b"&amp;"),
            _ => result.push(*byte),
        }
    }
    result
}

fn first_filled<'a>(first: &'a [u8], second: &'a [u8]) -> &'a [u8] {
    if first.is_empty() {
        second
    } else {
        first
    }
}

/// An answer in JSON, without a list in it if it is something else
fn json(text: &[u8]) -> Json {
    Json::parse(text).unwrap_or_default()
}

/// What the menu of the sound shows: `id<tab>name`, from the list of the sinks
pub fn sound_outputs(sinks: &[u8]) -> Vec<Vec<u8>> {
    let output = |sink: View| {
        let name = sink.get("name").text();
        let label = first_filled(sink.get("description").text(), name);
        (!name.is_empty()).then(|| [name, b"\t", label].concat())
    };
    let sinks = json(sinks);
    View::root(&sinks).items().filter_map(output).collect()
}

/// The card of a sink, from the list of the sinks
pub fn sound_card(sinks: &[u8], name: &[u8]) -> Vec<u8> {
    let sinks = json(sinks);
    for sink in View::root(&sinks).items() {
        let properties = sink.get("properties");
        if sink.get("name").text() == name && properties.exists() {
            return properties.get("device.name").text().to_vec();
        }
    }
    Vec::new()
}

fn card_profiles(card: View) -> Vec<Vec<u8>> {
    let name = card.get("name").text();
    if name.is_empty() {
        return Vec::new();
    }
    let label = card.get("properties").get("device.description").text();
    let label = first_filled(label, name);
    let profiles = card.get("profiles").fields();
    // what the hardware cannot use now is hidden
    let profiles = profiles.filter(|profile| !profile.get("available").is_false());
    let entry = |profile: View| {
        let id = profile.name();
        let description = first_filled(profile.get("description").text(), id);
        [name, b"|", id, b"\t", label, b" - ", description].concat()
    };
    profiles.map(entry).collect()
}

/// What the menu of the sound shows: `card|profile<tab>name`, from the list of the cards
pub fn sound_profiles(cards: &[u8]) -> Vec<Vec<u8>> {
    let cards = json(cards);
    View::root(&cards).items().flat_map(card_profiles).collect()
}

/// The `card|profile` in use of this card, or of the first one that has a profile if the name is empty
pub fn sound_profile(cards: &[u8], card: &[u8]) -> Vec<u8> {
    let cards = json(cards);
    for other in View::root(&cards).items() {
        let name = other.get("name").text();
        let profile = other.get("active_profile").text();
        if (card.is_empty() || name == card) && !profile.is_empty() {
            return [name, b"|", profile].concat();
        }
    }
    Vec::new()
}

/// The `code<tab>name` of a part (`layout` or `variant`) of `evdev.lst`, the list of xkeyboard-config.
/// The variants are for one layout: `  azerty          fr: French (AZERTY)`.
fn keyboard_names(text: &[u8], part: &[u8], layout: &[u8]) -> Vec<Vec<u8>> {
    let is_space = |byte: &u8| byte.is_ascii_whitespace() || *byte == b'\x0b';
    let mut names = Vec::new();
    let mut is_in_part = false;
    for line in text.split(|byte| *byte == b'\n') {
        if let Some(name) = line.strip_prefix(b"! ") {
            is_in_part = trim(name) == part;
            continue;
        }
        let Some(start) = line.iter().position(|byte| !is_space(byte)) else {
            continue;
        };
        let line = &line[start..];
        let end = line.iter().position(is_space).unwrap_or(line.len());
        let (code, mut label) = (&line[..end], trim(&line[end..]));
        if !layout.is_empty() {
            let rest = label.strip_prefix(layout);
            let Some(rest) = rest.and_then(|rest| rest.strip_prefix(b":")) else {
                continue;
            };
            label = trim(rest);
        }
        if is_in_part {
            names.push([code, b"\t", first_filled(label, code)].concat());
        }
    }
    names
}

/// The same when only the codes are known
pub fn keyboard_codes(text: &[u8]) -> Vec<Vec<u8>> {
    lines(text)
        .map(|code| [code, b"\t", code].concat())
        .collect()
}

/// In the order of the names, whatever the case
fn sorted(mut entries: Vec<Vec<u8>>) -> Vec<Vec<u8>> {
    entries.sort_by_cached_key(|entry| {
        let label = position(entry, b'\t').map_or(0, |tab| tab + 1);
        let mut label = entry[label..].to_vec();
        let length = case::make_lower(&mut label);
        label.truncate(length);
        label
    });
    entries
}

/// The layouts of the keyboard: from `evdev.lst`, or from a list of codes if there is nothing in it
pub fn keyboard_layouts(names: &[u8]) -> Vec<Vec<u8>> {
    sorted(keyboard_names(names, b"layout", b""))
}

pub fn keyboard_layout_codes(codes: &[u8]) -> Vec<Vec<u8>> {
    sorted(keyboard_codes(codes))
}

pub fn keyboard_variants(names: &[u8], layout: &[u8]) -> Vec<Vec<u8>> {
    keyboard_names(names, b"variant", layout)
}

/// A setting of `localectl status`. Of several (`fr,us`), the first one: the menu has only one.
pub fn keyboard_setting<'a>(text: &'a [u8], name: &[u8]) -> &'a [u8] {
    let setting = |line: &'a [u8]| {
        let colon = position(line, b':')?;
        (trim(&line[..colon]) == name).then(|| trim(&line[colon + 1..]))
    };
    let value = lines(text).find_map(setting).unwrap_or_default();
    &value[..position(value, b',').unwrap_or(value.len())]
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn wifi() {
        assert_eq!(
            wifi_networks(b"Home\\:Net\nCafe\n\nHome\\:Net\r\n"),
            [&b"Home:Net"[..], b"Cafe"]
        );
        assert_eq!(wifi_connected(b"no:Cafe\nyes:Home\\:Net\n"), b"Home:Net");
        assert_eq!(wifi_connected(b"yes"), b"");
        assert_eq!(first_line(b"\n enabled \n"), b"enabled");
    }

    #[test]
    fn bluetooth() {
        let mut devices = bluetooth_devices(b"Device A1 My pad\nother\nDevice A2");
        assert_eq!(devices.next(), Some((&b"A1"[..], &b"My pad"[..])));
        assert_eq!(devices.next(), Some((&b"A2"[..], &b"A2"[..])));
        let text = b"\tName: Pad\n\tAlias: \"My\" pad\n\tIcon: input-gaming\n\tPaired: yes\n\tConnected: no";
        let device = Device::read(text, b"A1", b"A1");
        assert!(device.is_paired);
        let xml = br#"<device id="A1" name="&quot;My&quot; pad" type="input-gaming" connected="no" status="added" />"#;
        assert_eq!(device.xml(b"added"), xml);
    }

    #[test]
    fn sound() {
        let sinks = br#"[{"name":"a","properties":{"device.name":"card"}},{"name":"b","description":"HDMI"},{}]"#;
        assert_eq!(sound_outputs(sinks), [&b"a\ta"[..], b"b\tHDMI"]);
        assert_eq!(sound_card(sinks, b"a"), b"card");
        assert_eq!(sound_card(sinks, b"b"), b"");
        let cards = br#"[{"name":"x"},{"name":"card","active_profile":"off","profiles":{"off":{"description":"Off"},"on":{"available":false}}}]"#;
        assert_eq!(sound_profiles(cards), [b"card|off\tcard - Off"]);
        assert_eq!(sound_profile(cards, b""), b"card|off");
        assert_eq!(sound_profile(cards, b"x"), b"");
        assert!(sound_profiles(b"{").is_empty());
    }

    #[test]
    fn keyboard() {
        let names = b"! layout\n  us   English\n  de   Deutsch\n  xx\n! variant\n  azerty  ara: Arabic\n  azerty  fr: French";
        assert_eq!(
            keyboard_layouts(names),
            [&b"de\tDeutsch"[..], b"us\tEnglish", b"xx\txx"]
        );
        assert_eq!(keyboard_variants(names, b"fr"), [b"azerty\tFrench"]);
        assert_eq!(keyboard_layout_codes(b"us\nfr\n"), [b"fr\tfr", b"us\tus"]);
        assert_eq!(
            keyboard_setting(b"  X11 Layout: fr,us\n", b"X11 Layout"),
            b"fr"
        );
    }
}
