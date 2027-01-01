//! What the NetPlay page says and how its choices work: the rows of the lobby, the relay servers and the
//! cursor when the list is filled again.

use crate::case;
use crate::netplay_lobby::{file_status, Found};
use crate::settings_page::{tr, Label};
use crate::theme_page::Shown;
use crate::xml;

/// Takes the pieces of a text, one after the other: some are translated.
pub type Out<'a> = &'a mut dyn FnMut(Shown);

fn say(out: Out, label: Label) {
    out(label.into());
}

fn put(out: Out, text: &[u8]) {
    out(Shown {
        text,
        is_translated: false,
    });
}

/// What is written under the name of a game of the lobby: the core and its version, then what this
/// computer has of the file and whether it has the core.
pub fn entry_details(
    core: &[u8],
    version: &[u8],
    has_file: bool,
    found: Found,
    crc: &[u8],
    out: Out,
) {
    put(out, "\u{F11B}  ".as_bytes());
    put(out, core);
    put(out, b" (");
    put(out, version);
    put(out, b")");
    if !has_file {
        return;
    }

    put(out, if found.is_same_file { b"  " } else { b"   " });
    let (sign, status) = file_status(found, crc);
    put(out, sign.as_bytes());
    put(out, b"  ");
    say(out, status);
    if !found.has_core {
        put(out, b"   ");
        put(out, "\u{F071}  ".as_bytes());
        say(out, tr("UNAVAILABLE CORE"));
    }
}

/// The player, their country and the frontend of the host of a game.
pub fn entry_user(user: &[u8], country: &[u8], frontend: &[u8], out: Out) {
    put(out, "\u{F007}  ".as_bytes());
    put(out, user);
    put(out, "  \u{F0AC}  ".as_bytes());
    put(out, country);
    put(out, "  \u{F108}  ".as_bytes());
    put(out, frontend);
}

/// The sign of a game with a password: a lock for the one who watches, or an eye.
pub fn lock_sign(has_password: bool, has_watch_password: bool) -> &'static str {
    if has_watch_password {
        "\u{F023}"
    } else if has_password {
        "\u{F06E}"
    } else {
        ""
    }
}

/// A relay server of the community.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct RelayServer {
    pub id: Vec<u8>,
    pub address: Vec<u8>,
}

/// The relay servers listed in `community_relay_servers.xml`.
pub fn relay_servers(xml: &[u8]) -> Vec<RelayServer> {
    let Ok(document) = xml::Document::parse(xml) else {
        return Vec::new();
    };
    let Some(root) = document.root().element(b"community_relay_servers") else {
        return Vec::new();
    };
    let server = |node: xml::Node| {
        let id = node.attribute(b"id").filter(|id| !id.is_empty())?;
        let address = node
            .attribute(b"address")
            .filter(|address| !address.is_empty())?;
        Some(RelayServer {
            id: id.to_vec(),
            address: address.to_vec(),
        })
    };
    root.elements(b"server").filter_map(server).collect()
}

/// One choice of the relay server.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct RelayChoice {
    pub label: Vec<u8>,
    pub is_translated: bool,
    pub value: Vec<u8>,
    pub selected: bool,
}

fn named(label: Label, value: &[u8], selected: bool) -> RelayChoice {
    RelayChoice {
        label: label.text.as_bytes().to_vec(),
        is_translated: label.is_translated,
        value: value.to_vec(),
        selected,
    }
}

/// The choices of the relay server, and whether the custom address is shown under them. When none of
/// them is the setting, the first one is chosen.
pub fn relay_menu(
    selected: &[u8],
    servers: &[RelayServer],
    custom_address: &[u8],
) -> (Vec<RelayChoice>, bool) {
    let mut resolved = selected.to_vec();
    if selected == b"custom" {
        if let Some(server) = servers
            .iter()
            .find(|server| server.address == custom_address)
        {
            resolved = server.id.clone();
        }
    }

    let official = [
        (b"".as_slice(), tr("NONE"), b"".as_slice()),
        (b"nyc".as_slice(), tr("NEW YORK"), b"nyc".as_slice()),
        (b"madrid".as_slice(), tr("MADRID"), b"madrid".as_slice()),
        (
            b"montreal".as_slice(),
            tr("MONTREAL"),
            b"montreal".as_slice(),
        ),
        (
            b"saopaulo".as_slice(),
            tr("SAO PAULO"),
            b"saopaulo".as_slice(),
        ),
    ];
    let mut choices: Vec<RelayChoice> = official
        .iter()
        .map(|(label, name, value)| named(*name, label, resolved == *value))
        .collect();
    for server in servers {
        let mut label = server.id.clone();
        let length = case::make_upper(&mut label);
        label.truncate(length);
        choices.push(RelayChoice {
            label,
            is_translated: true,
            value: server.id.clone(),
            selected: resolved == server.id,
        });
    }
    choices.push(named(tr("CUSTOM"), b"custom", resolved == b"custom"));
    if !choices.iter().any(|choice| choice.selected) {
        choices[0].selected = true;
    }
    let is_community = servers
        .iter()
        .any(|server| server.address == custom_address);
    let shows_custom = resolved == b"custom" && !is_community;
    (choices, shows_custom)
}

/// A setting that the choice of a relay server changes.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct SettingChange {
    pub key: &'static str,
    pub value: Vec<u8>,
}

const RELAY: &str = "global.netplay.relay";
const CUSTOM_SERVER: &str = "global.netplay.customserver";
const CUSTOM_BACKUP: &str = "global.netplay.customserver.backup";

fn change(key: &'static str, value: &[u8]) -> SettingChange {
    SettingChange {
        key,
        value: value.to_vec(),
    }
}

/// The settings that change when the player chooses a relay server.
pub fn relay_change(
    new_relay: &[u8],
    original_custom: &[u8],
    backup_custom: &[u8],
    servers: &[RelayServer],
) -> Vec<SettingChange> {
    if let Some(server) = servers.iter().find(|server| server.id == new_relay) {
        let mut changes = vec![
            change(RELAY, b"custom"),
            change(CUSTOM_SERVER, &server.address),
        ];
        let known = servers
            .iter()
            .any(|server| server.address == original_custom);
        if !known {
            changes.push(change(CUSTOM_BACKUP, original_custom));
        }
        return changes;
    }
    if new_relay == b"custom" {
        let mut changes = vec![change(RELAY, b"custom")];
        if !backup_custom.is_empty() {
            changes.push(change(CUSTOM_SERVER, backup_custom));
        } else if servers
            .iter()
            .any(|server| server.address == original_custom)
        {
            changes.push(change(CUSTOM_SERVER, b""));
        }
        return changes;
    }
    vec![change(RELAY, new_relay)]
}

/// The row to select after the list is filled again. `selected` is the game that was selected, or
/// `usize::MAX` when a group was selected or none.
pub fn cursor_after(shown: &[usize], selected: usize) -> usize {
    if selected == usize::MAX {
        return 0;
    }
    shown
        .iter()
        .position(|place| *place == selected)
        .unwrap_or(0)
}

/// The default port of NetPlay, as the setting keeps it.
pub const DEFAULT_PORT: &[u8] = b"55435";

/// The port to write when the setting is empty, or nothing when it is already set.
pub fn default_port(setting: &[u8]) -> &'static [u8] {
    if setting.is_empty() {
        DEFAULT_PORT
    } else {
        b""
    }
}

/// The name of a game of the lobby: the name of its file and its system when it is here, else
/// the name that the host gave.
pub fn entry_name(
    lobby_name: &[u8],
    has_file: bool,
    file_name: &[u8],
    system_name: &[u8],
) -> Vec<u8> {
    if !has_file {
        return lobby_name.to_vec();
    }
    let mut name = file_name.to_vec();
    name.extend_from_slice(b" [");
    name.extend_from_slice(system_name);
    name.push(b']');
    name
}

/// The size of the parts of a row of the lobby.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct EntryLayout {
    pub row_height: f32,
    pub image_col_width: f32,
    pub image_origin: f32,
    pub image_padding: f32,
    pub col1_percent: f32,
    pub col3_percent: f32,
    pub row0: f32,
    pub row1: f32,
    pub row2: f32,
}

pub fn entry_layout(
    text_height: f32,
    substring_height: f32,
    details_height: f32,
    has_lock: bool,
) -> EntryLayout {
    let row_height = text_height * 1.1 + substring_height + details_height;
    let image_col_width = row_height * 1.15;
    EntryLayout {
        row_height,
        image_col_width,
        image_origin: 0.5,
        image_padding: 4.0,
        col1_percent: 0.015,
        col3_percent: if has_lock { 0.055 } else { 0.002 },
        row0: text_height,
        row1: substring_height,
        row2: details_height,
    }
}

/// Where the NetPlay page is on the screen.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct Placement {
    pub width: f32,
    pub height: f32,
    pub x: f32,
    pub y: f32,
}

pub fn placement(screen_width: f32, screen_height: f32, full_screen: bool) -> Placement {
    let place =
        crate::ui_layout::wide_dialog_placement(screen_width, screen_height, 0.90, full_screen);
    Placement {
        width: place.width,
        height: place.height,
        x: place.x,
        y: place.y,
    }
}

/// The heights of the rows and of the header of the NetPlay page.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct Rows {
    pub row0: f32,
    pub row2: f32,
    pub header_title: f32,
    pub header_space: f32,
    pub header_subtitle: f32,
}

pub fn rows(
    size_height: f32,
    screen_height: f32,
    title_height: f32,
    subtitle_height: f32,
    buttons_height: f32,
) -> Rows {
    let space = size_height * 0.03;
    Rows {
        row0: title_height + space + subtitle_height + screen_height * 0.0637,
        row2: buttons_height,
        header_title: title_height,
        header_space: space,
        header_subtitle: subtitle_height,
    }
}

/// A choice of how to start a game of the lobby: as a player or watching it.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct LaunchChoice {
    pub icon: &'static str,
    pub label: Label,
    pub is_watch: bool,
}

/// The choices offered when a game of the lobby is started.
pub fn launch_choices() -> [LaunchChoice; 2] {
    [
        LaunchChoice {
            icon: "\u{F144} ",
            label: tr("JOIN GAME"),
            is_watch: false,
        },
        LaunchChoice {
            icon: "\u{F06E} ",
            label: tr("WATCH GAME"),
            is_watch: true,
        },
    ]
}

#[cfg(test)]
mod tests {
    use super::*;

    fn text(out: impl FnOnce(Out)) -> Vec<u8> {
        let mut result = Vec::new();
        let mut append = |piece: Shown| result.extend_from_slice(piece.text);
        out(&mut append);
        result
    }

    #[test]
    fn the_details_of_a_game() {
        let not_here = Found::default();
        let missing = text(|out| entry_details(b"Snes9x", b"1.19", false, not_here, b"AB", out));
        assert_eq!(missing, "\u{F11B}  Snes9x (1.19)".as_bytes());

        let same = Found {
            is_here: true,
            is_same_file: true,
            has_core: true,
            ..Found::default()
        };
        let found = text(|out| entry_details(b"Snes9x", b"1.19", true, same, b"AB", out));
        assert_eq!(
            found,
            "\u{F11B}  Snes9x (1.19)  \u{F058}  SAME ROM".as_bytes()
        );

        let other = Found {
            is_here: true,
            is_same_file: false,
            has_core: false,
            ..Found::default()
        };
        let found = text(|out| entry_details(b"Snes9x", b"1.19", true, other, b"", out));
        assert_eq!(
            found,
            "\u{F11B}  Snes9x (1.19)   \u{F059}  UNKNOWN ROM VERSION   \u{F071}  UNAVAILABLE CORE"
                .as_bytes()
        );
        let found = text(|out| entry_details(b"Snes9x", b"1.19", true, other, b"AB", out));
        assert_eq!(
            found,
            "\u{F11B}  Snes9x (1.19)   \u{F05E}  DIFFERENT ROM   \u{F071}  UNAVAILABLE CORE"
                .as_bytes()
        );
    }

    #[test]
    fn the_player_and_the_sign_of_a_game() {
        assert_eq!(
            text(|out| entry_user(b"Ann", b"fr", b"linux", out)),
            "\u{F007}  Ann  \u{F0AC}  fr  \u{F108}  linux".as_bytes()
        );
        assert_eq!(lock_sign(false, false), "");
        assert_eq!(lock_sign(true, false), "\u{F06E}");
        assert_eq!(lock_sign(true, true), "\u{F023}");
        assert_eq!(lock_sign(false, true), "\u{F023}");
    }

    #[test]
    fn relay_servers_are_read() {
        let content = br#"<?xml version="1.0"?>
            <community_relay_servers>
              <server id="paris" address="158.178.213.50" />
              <server address="no id" />
              <server id="osaka" address="" />
              <server id="seoul" address="138.2.119.137" />
            </community_relay_servers>"#;
        assert_eq!(
            relay_servers(content),
            [
                RelayServer {
                    id: b"paris".to_vec(),
                    address: b"158.178.213.50".to_vec()
                },
                RelayServer {
                    id: b"seoul".to_vec(),
                    address: b"138.2.119.137".to_vec()
                }
            ]
        );
        assert!(relay_servers(b"<other/>").is_empty());
        assert!(relay_servers(b"not xml").is_empty());
    }

    fn community() -> Vec<RelayServer> {
        vec![
            RelayServer {
                id: b"paris".to_vec(),
                address: b"1.2.3.4".to_vec(),
            },
            RelayServer {
                id: b"tokyo".to_vec(),
                address: b"5.6.7.8".to_vec(),
            },
        ]
    }

    #[test]
    fn the_choices_of_the_relay_server() {
        let servers = community();
        let (choices, shows) = relay_menu(b"madrid", &servers, b"");
        assert_eq!(choices.len(), 8);
        assert_eq!(
            (
                &choices[0].label[..],
                &choices[0].value[..],
                choices[0].selected
            ),
            (&b"NONE"[..], &b""[..], false)
        );
        assert_eq!(
            (
                &choices[1].label[..],
                &choices[1].value[..],
                choices[1].selected
            ),
            (&b"NEW YORK"[..], &b"nyc"[..], false)
        );
        assert_eq!(
            (
                &choices[2].label[..],
                &choices[2].value[..],
                choices[2].selected
            ),
            (&b"MADRID"[..], &b"madrid"[..], true)
        );
        assert_eq!(
            (
                &choices[5].label[..],
                &choices[5].value[..],
                choices[5].selected
            ),
            (&b"PARIS"[..], &b"paris"[..], false)
        );
        assert!(choices[5].is_translated);
        assert_eq!(
            (
                &choices[7].label[..],
                &choices[7].value[..],
                choices[7].selected
            ),
            (&b"CUSTOM"[..], &b"custom"[..], false)
        );
        assert!(!shows);

        let (choices, shows) = relay_menu(b"", &servers, b"");
        assert!(choices[0].selected && !shows);
        let (choices, shows) = relay_menu(b"custom", &servers, b"1.2.3.4");
        assert!(choices[5].selected && !shows);
        let (choices, shows) = relay_menu(b"custom", &servers, b"9.9.9.9");
        assert!(choices[7].selected && shows);
        let (choices, shows) = relay_menu(b"unknown", &servers, b"9.9.9.9");
        assert!(choices[0].selected && !shows);
        let (choices, shows) = relay_menu(b"custom", &servers, b"1.2.3.4");
        assert!(choices[5].selected && !shows);
    }

    #[test]
    fn a_new_relay_server_changes_the_settings() {
        let servers = community();
        let changes = |new: &[u8], original: &[u8], backup: &[u8]| {
            relay_change(new, original, backup, &servers)
                .into_iter()
                .map(|change| (change.key, change.value))
                .collect::<Vec<_>>()
        };
        assert_eq!(
            changes(b"madrid", b"1.2.3.4", b""),
            [(RELAY, b"madrid".to_vec())]
        );
        assert_eq!(
            changes(b"paris", b"9.9.9.9", b""),
            [
                (RELAY, b"custom".to_vec()),
                (CUSTOM_SERVER, b"1.2.3.4".to_vec()),
                (CUSTOM_BACKUP, b"9.9.9.9".to_vec())
            ]
        );
        assert_eq!(
            changes(b"paris", b"5.6.7.8", b"0.0.0.0"),
            [
                (RELAY, b"custom".to_vec()),
                (CUSTOM_SERVER, b"1.2.3.4".to_vec())
            ]
        );
        assert_eq!(
            changes(b"custom", b"1.2.3.4", b""),
            [(RELAY, b"custom".to_vec()), (CUSTOM_SERVER, b"".to_vec())]
        );
        assert_eq!(
            changes(b"custom", b"9.9.9.9", b""),
            [(RELAY, b"custom".to_vec())]
        );
        assert_eq!(
            changes(b"custom", b"9.9.9.9", b"8.8.8.8"),
            [
                (RELAY, b"custom".to_vec()),
                (CUSTOM_SERVER, b"8.8.8.8".to_vec())
            ]
        );
    }

    #[test]
    fn the_cursor_follows_the_selected_game() {
        assert_eq!(cursor_after(&[usize::MAX, 4, 2, usize::MAX, 7], 2), 2);
        assert_eq!(cursor_after(&[usize::MAX, 4, usize::MAX], 2), 0);
        assert_eq!(cursor_after(&[4, 2], usize::MAX), 0);
        assert_eq!(cursor_after(&[], 4), 0);
    }
    #[test]
    fn netplay_page_layout() {
        let full = placement(1920.0, 1080.0, true);
        assert_eq!(
            full,
            Placement {
                width: 1920.0,
                height: 1080.0,
                x: 0.0,
                y: 0.0
            }
        );
        let window = placement(1920.0, 1080.0, false);
        assert_eq!((window.width, window.height), (1215.0, 972.0));
        assert_eq!((window.x, window.y), (352.5, 54.0));
        let narrow = placement(800.0, 1080.0, false);
        assert_eq!((narrow.width, narrow.height), (720.0, 972.0));
        let page = rows(900.0, 1080.0, 30.0, 20.0, 50.0);
        assert_eq!(page.row0, 30.0 + 27.0 + 20.0 + 1080.0 * 0.0637);
        assert_eq!(page.row2, 50.0);
        assert_eq!(page.header_title, 30.0);
        assert_eq!(page.header_space, 27.0);
        assert_eq!(page.header_subtitle, 20.0);
    }

    #[test]
    fn a_game_starts_as_a_player_or_is_watched() {
        let choices = launch_choices();
        assert_eq!(choices[0].icon, "\u{F144} ");
        assert_eq!(choices[0].label.text, "JOIN GAME");
        assert!(choices[0].label.is_translated);
        assert!(!choices[0].is_watch);
        assert_eq!(choices[1].icon, "\u{F06E} ");
        assert_eq!(choices[1].label.text, "WATCH GAME");
        assert!(choices[1].label.is_translated);
        assert!(choices[1].is_watch);
    }

    #[test]
    fn the_default_port_is_written_when_missing() {
        assert_eq!(default_port(b""), b"55435");
        assert_eq!(default_port(b"1234"), b"");
        assert_eq!(
            DEFAULT_PORT,
            crate::ui_finish::NETPLAY_PORT.to_string().as_bytes()
        );
    }

    #[test]
    fn the_name_of_a_game_and_its_row() {
        assert_eq!(
            entry_name(b"Lobby name", false, b"", b""),
            b"Lobby name".to_vec()
        );
        assert_eq!(
            entry_name(b"Lobby name", true, b"Super Mario", b"nes"),
            b"Super Mario [nes]".to_vec()
        );
        let layout = entry_layout(20.0, 10.0, 30.0, false);
        assert_eq!(layout.row_height, 62.0);
        assert_eq!(layout.image_col_width, 62.0 * 1.15);
        assert_eq!(layout.image_origin, 0.5);
        assert_eq!(layout.image_padding, 4.0);
        assert_eq!(layout.col1_percent, 0.015);
        assert_eq!(layout.col3_percent, 0.002);
        assert_eq!((layout.row0, layout.row1, layout.row2), (20.0, 10.0, 30.0));
        assert_eq!(entry_layout(20.0, 10.0, 30.0, true).col3_percent, 0.055);
    }
}
