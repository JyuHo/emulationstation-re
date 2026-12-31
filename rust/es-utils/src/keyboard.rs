//! The files that give keys of the keyboard to the buttons of a pad: `.keys`, in JSON, and `.p2k`, the older text files.

use crate::case;
use crate::json::{Json, Value};
use crate::json_view::View;
use crate::text::{split, trim};
use std::collections::BTreeSet;

pub const PLAYERS: usize = 4;

/// A key or a button, and its names in a `.p2k` file
type Name = (&'static str, &'static [&'static str]);

/// The keys, with the names of Linux
const KEYS: [Name; 107] = [
    ("KEY_ESC", &["esc"]),
    ("KEY_1", &["1"]),
    ("KEY_2", &["2"]),
    ("KEY_3", &["3"]),
    ("KEY_4", &["4"]),
    ("KEY_5", &["5"]),
    ("KEY_6", &["6"]),
    ("KEY_7", &["7"]),
    ("KEY_8", &["8"]),
    ("KEY_9", &["9"]),
    ("KEY_0", &["0"]),
    ("KEY_MINUS", &["s02", "-"]),
    ("KEY_EQUAL", &["s03", "="]),
    ("KEY_BACKSPACE", &["backspace"]),
    ("KEY_TAB", &["tab"]),
    ("KEY_Q", &["q"]),
    ("KEY_W", &["w"]),
    ("KEY_E", &["e"]),
    ("KEY_R", &["r"]),
    ("KEY_T", &["t"]),
    ("KEY_Y", &["y"]),
    ("KEY_U", &["u"]),
    ("KEY_I", &["i"]),
    ("KEY_O", &["o"]),
    ("KEY_P", &["p"]),
    ("KEY_LEFTBRACE", &["s04", "["]),
    ("KEY_RIGHTBRACE", &["s05", "]"]),
    ("KEY_ENTER", &["enter"]),
    ("KEY_LEFTCTRL", &["leftctrl"]),
    ("KEY_A", &["a"]),
    ("KEY_S", &["s"]),
    ("KEY_D", &["d"]),
    ("KEY_F", &["f"]),
    ("KEY_G", &["g"]),
    ("KEY_H", &["h"]),
    ("KEY_J", &["j"]),
    ("KEY_K", &["k"]),
    ("KEY_L", &["l"]),
    ("KEY_SEMICOLON", &["s06", ":"]),
    ("KEY_APOSTROPHE", &["s07", "\""]),
    ("KEY_GRAVE", &["s01", "~"]),
    ("KEY_LEFTSHIFT", &["leftshift"]),
    ("KEY_BACKSLASH", &["s08", "\\"]),
    ("KEY_Z", &["z"]),
    ("KEY_X", &["x"]),
    ("KEY_C", &["c"]),
    ("KEY_V", &["v"]),
    ("KEY_B", &["b"]),
    ("KEY_N", &["n"]),
    ("KEY_M", &["m"]),
    ("KEY_COMMA", &["s09", ","]),
    ("KEY_DOT", &["s10", "."]),
    ("KEY_SLASH", &["s11", "/"]),
    ("KEY_RIGHTSHIFT", &["rightshift"]),
    ("KEY_KPASTERISK", &["kpasterisk"]),
    ("KEY_LEFTALT", &["leftalt"]),
    ("KEY_SPACE", &["space"]),
    ("KEY_CAPSLOCK", &["capslock"]),
    ("KEY_F1", &["f1"]),
    ("KEY_F2", &["f2"]),
    ("KEY_F3", &["f3"]),
    ("KEY_F4", &["f4"]),
    ("KEY_F5", &["f5"]),
    ("KEY_F6", &["f6"]),
    ("KEY_F7", &["f7"]),
    ("KEY_F8", &["f8"]),
    ("KEY_F9", &["f9"]),
    ("KEY_F10", &["f10"]),
    ("KEY_NUMLOCK", &["numlock"]),
    ("KEY_SCROLLLOCK", &["scrolllock"]),
    ("KEY_KP7", &["kp7"]),
    ("KEY_KP8", &["kp8"]),
    ("KEY_KP9", &["kp9"]),
    ("KEY_KPMINUS", &["kpminus"]),
    ("KEY_KP4", &["kp4"]),
    ("KEY_KP5", &["kp5"]),
    ("KEY_KP6", &["kp6"]),
    ("KEY_KPPLUS", &["kpplus"]),
    ("KEY_KP1", &["kp1"]),
    ("KEY_KP2", &["kp2"]),
    ("KEY_KP3", &["kp3"]),
    ("KEY_KP0", &["kp0"]),
    ("KEY_KPDOT", &["kpdot"]),
    ("KEY_F11", &["f11"]),
    ("KEY_F12", &["f12"]),
    ("KEY_KPENTER", &["kpenter"]),
    ("KEY_RIGHTCTRL", &["rightctrl"]),
    ("KEY_KPSLASH", &["kpslash"]),
    ("KEY_RIGHTALT", &["rightalt"]),
    ("KEY_HOME", &["home"]),
    ("KEY_UP", &["up"]),
    ("KEY_PAGEUP", &["pageup"]),
    ("KEY_LEFT", &["left"]),
    ("KEY_RIGHT", &["right"]),
    ("KEY_END", &["end"]),
    ("KEY_DOWN", &["down"]),
    ("KEY_PAGEDOWN", &["pagedown"]),
    ("KEY_INSERT", &["insert"]),
    ("KEY_DELETE", &["delete"]),
    ("KEY_PAUSE", &["pause"]),
    ("KEY_PRINT", &["print"]),
    ("KEY_MENU", &["menu"]),
    ("KEY_LEFTMETA", &["leftmeta"]),
    ("KEY_RIGHTMETA", &["rightmeta"]),
    ("BTN_LEFT", &["left"]),
    ("BTN_RIGHT", &["right"]),
    ("BTN_MIDDLE", &["middle"]),
];

/// The buttons of a pad
const TRIGGERS: [Name; 25] = [
    ("up", &["up"]),
    ("down", &["down"]),
    ("left", &["left"]),
    ("right", &["right"]),
    ("start", &["start"]),
    ("select", &["select"]),
    ("a", &["a"]),
    ("b", &["b"]),
    ("x", &["x"]),
    ("y", &["y"]),
    ("joystick1up", &["j1up"]),
    ("joystick1left", &["j1left"]),
    ("joystick2up", &["j2up"]),
    ("joystick2left", &["j2left"]),
    ("pageup", &["l1"]),
    ("pagedown", &["r1"]),
    ("l2", &["l2"]),
    ("r2", &["r2"]),
    ("l3", &["l3"]),
    ("r3", &["r3"]),
    ("hotkey", &["hotkey"]),
    ("joystick1down", &["j1down"]),
    ("joystick1right", &["j1right"]),
    ("joystick2down", &["j2down"]),
    ("joystick2right", &["j2right"]),
];

/// They are written before the other keys, in this order.
const MODIFIERS: [&str; 8] = [
    "KEY_LEFTCTRL",
    "KEY_LEFTMETA",
    "KEY_LEFTSHIFT",
    "KEY_LEFTALT",
    "KEY_RIGHTCTRL",
    "KEY_RIGHTMETA",
    "KEY_RIGHTSHIFT",
    "KEY_RIGHTALT",
];

/// What some buttons do together
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Mapping {
    pub triggers: BTreeSet<Vec<u8>>,
    /// `key`, `mouse` or `exec`
    pub kind: Vec<u8>,
    pub mode: Vec<u8>,
    pub targets: BTreeSet<Vec<u8>>,
    pub description: Vec<u8>,
}

pub type Players = Vec<Vec<Mapping>>;

fn has(names: &[Name], name: &[u8]) -> bool {
    names.iter().any(|(key, _)| key.as_bytes() == name)
}

fn is_trigger(name: &[u8], kind: &[u8]) -> bool {
    match kind {
        b"mouse" => matches!(name, b"joystick1" | b"joystick2"),
        _ => has(&TRIGGERS, name),
    }
}

/// The texts of a list, or the text alone
fn texts(value: View<'_>) -> Vec<&[u8]> {
    if value.is_text() {
        return vec![value.text()];
    }
    let texts = value.items().filter(|item| item.is_text());
    texts.map(View::text).collect()
}

/// What does not have a known button and a known key is left out.
fn mapping(action: View) -> Option<Mapping> {
    let kind = action.field("type");
    let triggers = texts(action.get("trigger")).into_iter();
    let targets = texts(action.get("target")).into_iter();
    let mapping = Mapping {
        triggers: triggers
            .filter(|name| is_trigger(name, kind))
            .map(<[u8]>::to_vec)
            .collect(),
        kind: kind.to_vec(),
        mode: action.field("mode").to_vec(),
        targets: targets
            .filter(|name| kind != b"key" || has(&KEYS, name))
            .map(<[u8]>::to_vec)
            .collect(),
        description: action.field("description").to_vec(),
    };
    is_complete(&mapping).then_some(mapping)
}

fn is_complete(mapping: &Mapping) -> bool {
    !mapping.triggers.is_empty() && (!mapping.targets.is_empty() || mapping.kind == b"mouse")
}

/// Reads a `.keys` file. Nothing if it is not JSON.
pub fn read(text: &[u8]) -> Option<Players> {
    let json = Json::parse(text).ok()?;
    let root = View::root(&json);
    let player = |number| {
        let actions = root.get(&format!("actions_player{number}"));
        actions.items().filter_map(mapping).collect()
    };
    Some((1..=PLAYERS).map(player).collect())
}

fn key_of(names: &[Name], other: &[u8]) -> Option<Vec<u8>> {
    let other = case::lower(trim(other));
    let is_right = |(_, others): &&Name| others.iter().any(|name| name.as_bytes() == other);
    let found = names.iter().find(is_right);
    found.map(|(key, _)| key.as_bytes().to_vec())
}

/// Reads what follows the player in a line: `<button> = <key>;; <description>`.
fn old_mapping(line: &[u8]) -> Option<Mapping> {
    let comment = line.iter().position(|byte| *byte == b';');
    let (values, comment) = line.split_at(comment.unwrap_or(line.len()));
    let mut parts = Vec::new();
    split(trim(values), b'=', true, |part| parts.push(part.to_vec()));
    let [trigger, target] = &parts[..] else {
        return None;
    };
    Some(Mapping {
        triggers: [key_of(&TRIGGERS, trigger)?].into(),
        kind: b"key".to_vec(),
        targets: [key_of(&KEYS, target)?].into(),
        // one `;` is a comment, two are a description
        description: trim(comment.strip_prefix(b";;").unwrap_or_default()).to_vec(),
        ..Mapping::default()
    })
}

/// Reads a `.p2k` file. The players without a key are left out.
pub fn read_old(text: &[u8]) -> Players {
    let player = |number: usize| -> Vec<_> {
        let start = format!("{number}:");
        let lines = text.split(|byte| *byte == b'\n').map(trim);
        let lines = lines.filter_map(|line| line.strip_prefix(start.as_bytes()));
        lines.filter_map(old_mapping).collect()
    };
    let players = (0..PLAYERS).map(player);
    players.filter(|player| !player.is_empty()).collect()
}

/// The modifiers first
fn ordered(targets: &BTreeSet<Vec<u8>>) -> Vec<&[u8]> {
    let modifiers = MODIFIERS.iter().map(|name| name.as_bytes());
    let modifiers = modifiers.filter(|name| targets.contains(*name));
    let is_other = |name: &&[u8]| !MODIFIERS.iter().any(|other| other.as_bytes() == *name);
    let others = targets.iter().map(Vec::as_slice).filter(is_other);
    modifiers.chain(others).collect()
}

/// One text, or a list when there are several
fn write_texts(json: &mut Json, action: usize, name: &str, texts: &[&[u8]]) {
    for text in texts {
        let field = json.get_or_add(action, name.as_bytes());
        let node = match texts.len() {
            1 => field,
            _ => json.push(field),
        };
        json.set(node, Value::Text(text.to_vec()));
    }
}

/// Writes a `.keys` file.
pub fn write(players: &[Vec<Mapping>]) -> Vec<u8> {
    let mut json = Json::new();
    json.set(0, Value::Object(Vec::new()));
    let players = players.iter().zip(1..);
    for (player, number) in players.filter(|(player, _)| !player.is_empty()) {
        let actions = json.get_or_add(0, format!("actions_player{number}").as_bytes());
        json.set(actions, Value::Array(Vec::new()));
        for mapping in player.iter().filter(|mapping| is_complete(mapping)) {
            let action = json.push(actions);
            let triggers: Vec<_> = mapping.triggers.iter().map(Vec::as_slice).collect();
            write_texts(&mut json, action, "trigger", &triggers);
            for (name, text) in [("mode", &mapping.mode), ("type", &mapping.kind)] {
                if !text.is_empty() {
                    write_texts(&mut json, action, name, &[text]);
                }
            }
            write_texts(&mut json, action, "target", &ordered(&mapping.targets));
            if !mapping.description.is_empty() {
                write_texts(&mut json, action, "description", &[&mapping.description]);
            }
        }
    }
    json.to_text(0, Some(4))
}

/// What follows a text in a name
fn after<'a>(name: &'a [u8], start: &str) -> Option<&'a [u8]> {
    let mut parts = name.windows(start.len());
    let position = parts.position(|part| part == start.as_bytes())?;
    Some(&name[position + start.len()..])
}

/// The keys as the menus show them: `CTRL+ALT+A`
pub fn describe(kind: &[u8], targets: &BTreeSet<Vec<u8>>) -> Vec<u8> {
    let name = |target: &&[u8]| {
        let is_modifier = MODIFIERS.iter().any(|name| name.as_bytes() == *target);
        let left = after(target, "KEY_LEFT").filter(|_| is_modifier);
        if let Some(key) = left.or_else(|| after(target, "KEY_")) {
            return key.to_vec();
        }
        after(target, "BTN_").map_or(target.to_vec(), |button| [b"MOUSE ", button].concat())
    };
    let names: Vec<_> = ordered(targets).iter().map(name).collect();
    let names = names.join(&b'+');
    match kind {
        b"" | b"key" => names,
        _ => [b"(", kind, b") ", &names].concat(),
    }
}

/// Whether the file has at least one complete mapping.
pub fn is_valid(players: &[Vec<Mapping>]) -> bool {
    !players.is_empty()
        && players
            .iter()
            .flatten()
            .any(|mapping| !mapping.targets.is_empty() && !mapping.triggers.is_empty())
}

/// The stick that moves the mouse among the mappings of a player.
pub fn mouse_mapping(mappings: &[Mapping]) -> Option<&[u8]> {
    for mapping in mappings {
        if mapping.kind == b"mouse" && !mapping.triggers.is_empty() {
            return mapping.triggers.iter().next().map(Vec::as_slice);
        }
    }
    None
}

#[cfg(test)]
mod tests {
    use super::*;

    fn set(names: &[&str]) -> BTreeSet<Vec<u8>> {
        names.iter().map(|name| name.as_bytes().to_vec()).collect()
    }

    #[test]
    fn file_of_keys() {
        let text = br#"{"actions_player2":[
            {"trigger":["hotkey","start"],"type":"key","target":["KEY_F4","KEY_LEFTALT","KEY_WRONG"],"description":"Quit"},
            {"trigger":"joystick1","type":"mouse"},
            {"trigger":"wrong","type":"key","target":"KEY_A"},
            {"trigger":"a","type":"key","target":"KEY_WRONG"}]}"#;
        let players = read(text).unwrap();
        assert_eq!(players.len(), 4);
        assert_eq!(players[1].len(), 2);
        assert_eq!(players[1][0].targets, set(&["KEY_F4", "KEY_LEFTALT"]));
        assert_eq!(describe(b"key", &players[1][0].targets), b"ALT+F4");
        let written = String::from_utf8(write(&players)).unwrap();
        assert!(written.find("KEY_LEFTALT") < written.find("KEY_F4"));
        assert_eq!(read(written.as_bytes()).unwrap(), players);
        assert!(read(b"{").is_none());
    }

    #[test]
    fn older_file() {
        let text = b"0:Start = enter;; Start the game\r\n0: = esc\n0:a = s06= ; comment\n 1: j1up = [\n1:b=wrong\n4:a=a\n0:a";
        let players = read_old(text);
        assert_eq!(players.len(), 2);
        assert_eq!(players[0][0].triggers, set(&["start"]));
        assert_eq!(players[0][0].targets, set(&["KEY_ENTER"]));
        assert_eq!(players[0][0].description, b"Start the game");
        assert_eq!(players[0][1].targets, set(&["KEY_SEMICOLON"]));
        assert_eq!(players[0][1].description, b"");
        assert_eq!(players[1][0].triggers, set(&["joystick1up"]));
    }

    #[test]
    fn names_of_the_menus() {
        let targets = set(&["KEY_RIGHTCTRL", "KEY_A", "BTN_LEFT", "KEY_LEFT"]);
        assert_eq!(describe(b"key", &targets), b"RIGHTCTRL+MOUSE LEFT+A+LEFT");
        assert_eq!(describe(b"exec", &set(&["ls"])), b"(exec) ls");
    }
    #[test]
    fn validity_and_mouse() {
        let complete = Mapping {
            triggers: set(&["a"]),
            kind: b"key".to_vec(),
            targets: set(&["KEY_A"]),
            ..Mapping::default()
        };
        let mouse = Mapping {
            triggers: set(&["joystick1"]),
            kind: b"mouse".to_vec(),
            ..Mapping::default()
        };
        assert!(!is_valid(&[]));
        assert!(!is_valid(&[vec![mouse.clone()]]));
        assert!(is_valid(&[vec![complete.clone()]]));
        assert!(mouse_mapping(&[complete.clone()]).is_none());
        assert_eq!(mouse_mapping(&[complete, mouse]), Some(&b"joystick1"[..]));
    }
}
