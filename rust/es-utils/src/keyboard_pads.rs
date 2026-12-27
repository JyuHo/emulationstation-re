//! A keyboard that is seen as pads, as some arcade controllers are: which key is which button of which player.

use crate::settings_page::{tr, Label};
use crate::text::shell_quote;
use crate::xml_tree::{elements, Tree};

/// The players of the page.
pub const PLAYERS: usize = 4;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
enum Kind {
    Pad,
    Hotkeys,
}

#[derive(Clone, Debug, PartialEq, Eq)]
struct Key {
    /// The one of the keyboard.
    name: Vec<u8>,
    /// What it does: `btn:south`.
    value: Vec<u8>,
}

#[derive(Clone, Debug, PartialEq, Eq)]
struct Device {
    name: Vec<u8>,
    kind: Kind,
    keys: Vec<Key>,
}

impl Device {
    fn new(kind: Kind) -> Self {
        Self {
            name: Vec::new(),
            kind,
            keys: Vec::new(),
        }
    }
}

/// A row of a player: a button to translate with the context "joystick".
pub struct Button {
    pub value: &'static str,
    pub label: &'static str,
    pub picture: &'static str,
}

const fn button(value: &'static str, label: &'static str, picture: &'static str) -> Button {
    Button {
        value,
        label,
        picture,
    }
}

pub const BUTTONS: [Button; 17] = [
    button("btn:south", "SOUTH", ":/help/buttons_south.svg"),
    button("btn:east", "EAST", ":/help/buttons_east.svg"),
    button("btn:north", "NORTH", ":/help/buttons_north.svg"),
    button("btn:west", "WEST", ":/help/buttons_west.svg"),
    button("btn:start", "START", ":/help/button_start.svg"),
    button("btn:select", "SELECT", ":/help/button_select.svg"),
    button("abs:hat0y:-1", "D-PAD UP", ":/help/dpad_up.svg"),
    button("abs:hat0y:1", "D-PAD DOWN", ":/help/dpad_down.svg"),
    button("abs:hat0x:-1", "D-PAD LEFT", ":/help/dpad_left.svg"),
    button("abs:hat0x:1", "D-PAD RIGHT", ":/help/dpad_right.svg"),
    button("btn:tl", "LEFT SHOULDER", ":/help/button_l.svg"),
    button("btn:tr", "RIGHT SHOULDER", ":/help/button_r.svg"),
    button("btn:tl2", "LEFT TRIGGER", ":/help/button_lt.svg"),
    button("btn:tr2", "RIGHT TRIGGER", ":/help/button_rt.svg"),
    button("btn:thumbl", "LEFT STICK PRESS", ":/help/analog_thumb.svg"),
    button("btn:thumbr", "RIGHT STICK PRESS", ":/help/analog_thumb.svg"),
    button("btn:mode", "HOTKEY", ":/help/button_hotkey.svg"),
];

/// What the hotkeys do, by the names that `batocera-hotkeys` gives.
const HOTKEYS: [(&str, Label); 26] = [
    ("bezels", tr("OVERLAYS")),
    ("brightness-cycle", tr("BRIGHTNESS CYCLE")),
    ("controlcenter", tr("CONTROL CENTER")),
    ("exit", tr("EXIT")),
    ("pause", tr("PAUSE")),
    ("menu", tr("MENU")),
    ("files", tr("FILES")),
    ("coin", tr("COIN")),
    ("fastforward", tr("FAST FORWARD")),
    ("next_disk", tr("NEXT DISK")),
    ("next_slot", tr("NEXT SLOT")),
    ("previous_slot", tr("PREVIOUS SLOT")),
    ("reset", tr("RESET")),
    ("save_state", tr("SAVE STATE")),
    ("restore_state", tr("RESTORE STATE")),
    ("rewind", tr("REWIND")),
    ("screen_layout", tr("SCREEN LAYOUT")),
    ("screenshot", tr("SCREENSHOT")),
    ("swap_screen", tr("SWAP SCREEN")),
    ("translation", tr("TRANSLATION")),
    ("volumedown", tr("VOLUME DOWN")),
    ("volumeup", tr("VOLUME UP")),
    ("volumemute", tr("VOLUME MUTE")),
    ("recording-start", tr("START RECORDING")),
    ("recording-stop", tr("STOP RECORDING")),
    ("onscreen-keyboard", tr("KEYBOARD TOGGLE")),
];

/// The name of a hotkey, if ES knows it.
pub fn hotkey(name: &[u8]) -> Option<Label> {
    let found = HOTKEYS.iter().find(|hotkey| hotkey.0.as_bytes() == name);
    found.map(|hotkey| hotkey.1)
}

/// What a new key changes elsewhere.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(C)]
pub struct Assigned {
    /// The key was used by another player.
    pub is_taken: bool,
    /// The key was on another row of the same page.
    pub is_moved: bool,
}

/// What is missing in the pads of the players.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(C)]
pub struct Missing {
    pub names: usize,
    pub keys: usize,
}

/// The pads of a keyboard: at least one for each player of the page, and the hotkeys.
#[derive(Debug, PartialEq, Eq)]
pub struct Pads {
    devices: Vec<Device>,
}

impl Pads {
    /// Reads the answer of `keyboardToPads --get-config`.
    pub fn read(xml: &[u8]) -> Self {
        let (tree, _) = Tree::parse(xml.to_vec(), false);
        let root = tree.child(0, b"keyboardtopad");
        let text = |node, name: &[u8]| tree.attribute(node, name).unwrap_or_default().to_vec();
        let mut devices = Vec::new();
        for node in elements(&tree, root).filter(|node| tree.name(*node) == b"device") {
            let kind = match &text(node, b"type")[..] {
                b"joystick" => Kind::Pad,
                b"hotkeys" => Kind::Hotkeys,
                _ => continue,
            };
            let keys = elements(&tree, node).filter(|key| tree.name(*key) == b"key");
            devices.push(Device {
                name: text(node, b"name"),
                kind,
                keys: keys
                    .map(|key| Key {
                        name: text(key, b"name"),
                        value: text(key, b"value"),
                    })
                    .collect(),
            });
        }
        let count = |kind| devices.iter().filter(|device| device.kind == kind).count();
        let (pads, hotkeys) = (count(Kind::Pad), count(Kind::Hotkeys));
        devices.extend((pads..PLAYERS).map(|_| Device::new(Kind::Pad)));
        devices.extend((hotkeys..1).map(|_| Device::new(Kind::Hotkeys)));
        Self { devices }
    }

    /// The place of a tab: the players, then the hotkeys.
    fn place(&self, tab: usize) -> usize {
        let (kind, skipped) = if tab < PLAYERS {
            (Kind::Pad, tab)
        } else {
            (Kind::Hotkeys, 0)
        };
        let mut places = (0..self.devices.len()).filter(|at| self.devices[*at].kind == kind);
        // `read` made them all
        places.nth(skipped).unwrap_or_default()
    }

    pub fn name(&self, tab: usize) -> &[u8] {
        &self.devices[self.place(tab)].name
    }

    pub fn rename(&mut self, tab: usize, name: &[u8]) {
        let place = self.place(tab);
        self.devices[place].name = name.into();
    }

    /// The key that does this, or nothing.
    pub fn key(&self, tab: usize, value: &[u8]) -> &[u8] {
        let keys = &self.devices[self.place(tab)].keys;
        let found = keys.iter().find(|key| key.value == value);
        found.map_or(b"", |key| &key.name)
    }

    /// The keys of a player that do something else than the buttons of the page.
    pub fn others(&self, tab: usize) -> impl Iterator<Item = &[u8]> {
        let is_button = |value: &[u8]| BUTTONS.iter().any(|b| b.value.as_bytes() == value);
        let keys = self.devices[self.place(tab)].keys.iter();
        keys.map(|key| key.value.as_slice())
            .filter(move |value| !is_button(value))
    }

    /// Gives a key to a row, or takes it out without a name. A key only does one thing.
    pub fn assign(&mut self, tab: usize, value: &[u8], name: &[u8]) -> Assigned {
        let place = self.place(tab);
        let mut assigned = Assigned::default();
        if !name.is_empty() {
            for (at, device) in self.devices.iter_mut().enumerate() {
                let is_other = |key: &Key| at != place || key.value != value;
                let count = device.keys.len();
                device.keys.retain(|key| key.name != name || !is_other(key));
                if device.keys.len() < count {
                    assigned.is_taken |= at != place;
                    assigned.is_moved |= at == place;
                }
            }
        }
        let keys = &mut self.devices[place].keys;
        let row = keys.iter().position(|key| key.value == value);
        keys.retain(|key| key.value != value);
        if !name.is_empty() {
            let key = Key {
                name: name.into(),
                value: value.into(),
            };
            keys.insert(row.unwrap_or(keys.len()).min(keys.len()), key);
        }
        assigned
    }

    pub fn missing(&self) -> Missing {
        let pads = || self.devices.iter().filter(|d| d.kind == Kind::Pad);
        let count = |has_keys, has_name| {
            pads()
                .filter(|pad| pad.keys.is_empty() != has_keys && pad.name.is_empty() != has_name)
                .count()
        };
        Missing {
            names: count(true, false),
            keys: count(false, true),
        }
    }

    /// The commands that keep the pads in the file `config`. The first player without a name or a key is the last one:
    /// the script removes what follows.
    pub fn commands(&self, config: &[u8]) -> Vec<Vec<u8>> {
        let quote = |text: &[u8]| {
            let mut quoted = Vec::new();
            shell_quote(text, |part| quoted.extend_from_slice(part));
            quoted
        };
        let start = [b"keyboardToPads --set --config ", &quote(config)[..]].concat();
        let mut commands = Vec::new();
        let (mut pads, mut hotkeys, mut is_ended) = (0, 0, false);
        for (at, device) in self.devices.iter().enumerate() {
            let (kind, number, name) = match device.kind {
                Kind::Pad => ("joystick", &mut pads, &device.name[..]),
                Kind::Hotkeys if device.name.is_empty() => {
                    ("hotkeys", &mut hotkeys, b"ktp hotkeys".as_slice())
                }
                Kind::Hotkeys => ("hotkeys", &mut hotkeys, &device.name[..]),
            };
            let is_used = !name.is_empty() && !device.keys.is_empty();
            if device.kind == Kind::Pad && !is_used && !is_ended {
                is_ended = true;
                let end = format!(" --device-type {kind} --device-keep {at}");
                commands.push([&start, end.as_bytes()].concat());
            }
            if is_used && (device.kind == Kind::Hotkeys || !is_ended) {
                let keys = device.keys.iter();
                let values: Vec<Vec<u8>> = keys
                    .map(|key| [&key.value[..], b"=", &key.name].concat())
                    .collect();
                commands.push(
                    [
                        &start[..],
                        format!(" --device-number {number} --device-name ").as_bytes(),
                        &quote(name),
                        format!(" --device-type {kind} --set-values ").as_bytes(),
                        &quote(&values.join(&b',')),
                    ]
                    .concat(),
                );
            }
            *number += 1;
        }
        commands
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const XML: &[u8] = br#"<keyboardtopad>
        <device name="P1" type="joystick"><key name="KEY_A" value="btn:south"/><key name="KEY_Z" value="btn:odd"/></device>
        <device name="" type="hotkeys"><key name="KEY_F1" value="KEY_EXIT"/></device>
        <device name="P2" type="joystick"><key name="KEY_B" value="btn:south"/></device>
    </keyboardtopad>"#;

    #[test]
    fn each_player_has_a_pad() {
        let pads = Pads::read(XML);
        assert_eq!(pads.devices.len(), PLAYERS + 1);
        assert_eq!(pads.name(1), b"P2");
        assert_eq!(pads.key(0, b"btn:south"), b"KEY_A");
        assert_eq!(pads.key(2, b"btn:south"), b"");
        assert_eq!(pads.key(PLAYERS, b"KEY_EXIT"), b"KEY_F1");
        let others: Vec<&[u8]> = pads.others(0).collect();
        assert_eq!(others, [b"btn:odd"]);
        assert_eq!(Pads::read(b"").devices.len(), PLAYERS + 1);
    }

    #[test]
    fn a_key_only_does_one_thing() {
        let mut pads = Pads::read(XML);
        let moved = pads.assign(0, b"btn:east", b"KEY_A");
        assert!(moved.is_moved && !moved.is_taken);
        assert_eq!(pads.key(0, b"btn:south"), b"");
        let taken = pads.assign(0, b"btn:south", b"KEY_B");
        assert!(taken.is_taken && !taken.is_moved);
        assert_eq!(pads.key(1, b"btn:south"), b"");
        assert_eq!(pads.assign(0, b"btn:south", b"KEY_C"), Assigned::default());
        assert_eq!(pads.key(0, b"btn:south"), b"KEY_C");
        assert_eq!(pads.devices[0].keys.len(), 3);
        pads.assign(0, b"btn:south", b"");
        assert_eq!(pads.devices[0].keys.len(), 2);
    }

    #[test]
    fn a_name_and_keys_go_together() {
        let mut pads = Pads::read(XML);
        assert_eq!(pads.missing(), Missing::default());
        pads.rename(2, b"P3");
        pads.rename(0, b"");
        assert_eq!(pads.missing(), Missing { names: 1, keys: 1 });
    }

    #[test]
    fn the_pads_after_an_unused_one_are_not_kept() {
        let mut pads = Pads::read(XML);
        pads.rename(0, b"It's \"$(me)\"");
        let commands = pads.commands(b"/a b.json");
        let commands: Vec<&str> = commands
            .iter()
            .map(|c| std::str::from_utf8(c).unwrap())
            .collect();
        let start = "keyboardToPads --set --config '/a b.json'";
        assert_eq!(
            commands,
            [
                format!("{start} --device-number 0 --device-name 'It'\\''s \"$(me)\"' --device-type joystick --set-values 'btn:south=KEY_A,btn:odd=KEY_Z'"),
                format!("{start} --device-number 0 --device-name 'ktp hotkeys' --device-type hotkeys --set-values 'KEY_EXIT=KEY_F1'"),
                format!("{start} --device-number 1 --device-name 'P2' --device-type joystick --set-values 'btn:south=KEY_B'"),
                format!("{start} --device-type joystick --device-keep 3"),
            ]
        );
    }

    #[test]
    fn known_hotkeys_have_a_name() {
        assert_eq!(hotkey(b"exit"), Some(tr("EXIT")));
        assert_eq!(hotkey(b"other"), None);
    }
}
