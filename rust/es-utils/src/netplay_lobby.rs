//! The page of the NetPlay games: those of the lobby of RetroArch, and those of the local network.

use crate::json::Json;
use crate::json_view::View;
use crate::settings_page::{tr, Label};
use crate::text::until_zero;

/// A game that waits for players. The texts are those of its host.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Game {
    pub name: Vec<u8>,
    pub user: Vec<u8>,
    pub country: Vec<u8>,
    pub frontend: Vec<u8>,
    pub core: Vec<u8>,
    /// Of RetroArch.
    pub version: Vec<u8>,
    /// In capital letters, or empty if the host does not know it.
    pub crc: Vec<u8>,
    /// Where to connect: the relay of RetroArch if the game uses one.
    pub ip: Vec<u8>,
    pub port: i32,
    pub session: Vec<u8>,
    pub has_password: bool,
    /// Also to watch.
    pub has_watch_password: bool,
}

/// `NETPLAY_HOST_METHOD_MITM`.
const RELAY: i32 = 3;

fn crc(text: &[u8]) -> Vec<u8> {
    if text == b"00000000" {
        Vec::new()
    } else {
        text.to_ascii_uppercase()
    }
}

/// The games of the lobby. None if it is not a list.
pub fn read(json: &[u8], only_relay: bool) -> Option<Vec<Game>> {
    let json = Json::parse(json).ok()?;
    let root = View::root(&json);
    let games = root.items().map(|item| item.get("fields"));
    let games = games.filter(|game| game.is_object()).filter_map(|game| {
        let text = |name| game.field(name).to_vec();
        let number = |name| game.get(name).integer().unwrap_or(0);
        let is_relayed = number("host_method") == RELAY;
        if only_relay && !is_relayed {
            return None;
        }
        let (ip, port, session) = if is_relayed {
            (text("mitm_ip"), number("mitm_port"), text("mitm_session"))
        } else {
            (text("ip"), number("port"), Vec::new())
        };
        Some(Game {
            name: text("game_name"),
            user: text("username"),
            country: text("country"),
            frontend: text("frontend"),
            core: text("core_name"),
            version: text("retroarch_version"),
            crc: crc(game.field("game_crc")),
            ip,
            port,
            session,
            has_password: game.get("has_password").is_true(),
            has_watch_password: game.get("has_spectate_password").is_true(),
        })
    });
    root.is_array().then(|| games.collect())
}

/// `struct ad_packet` of RetroArch: four numbers, then texts that have these sizes.
const NUMBERS: usize = 4;
const TEXTS: [usize; 7] = [32, 32, 32, 32, 32, 256, 256];
pub const ANSWER_SIZE: usize = NUMBERS * 4 + 5 * 32 + 2 * 256;
const ANSWER: u32 = u32::from_be_bytes(*b"RANS");

/// The game of a computer of the local network, that answered from `ip`.
pub fn answer(packet: &[u8], ip: &[u8]) -> Option<Game> {
    if packet.len() != ANSWER_SIZE {
        return None;
    }
    let (numbers, mut texts) = packet.split_at(NUMBERS * 4);
    let number = |at: usize| {
        let bytes = numbers[at * 4..][..4].try_into().unwrap_or_default();
        u32::from_be_bytes(bytes)
    };
    if number(0) != ANSWER {
        return None;
    }
    let [user, frontend, core, _, version, name, _] = TEXTS.map(|size| {
        let (text, rest) = texts.split_at(size);
        texts = rest;
        until_zero(text).to_vec()
    });
    let passwords = number(3);
    Some(Game {
        name,
        user,
        country: b"lan".to_vec(),
        frontend,
        core,
        version,
        crc: crc(format!("{:08X}", number(1)).as_bytes()),
        ip: ip.to_vec(),
        port: number(2).try_into().unwrap_or(0),
        session: Vec::new(),
        has_password: passwords & 1 != 0,
        has_watch_password: passwords & 2 != 0,
    })
}

/// What this computer has for a game.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(C)]
pub struct Found {
    pub is_lan: bool,
    pub is_here: bool,
    pub is_same_file: bool,
    pub has_core: bool,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Row {
    Group(Label),
    /// Its place among the games.
    Game(usize),
}

/// The rows of the page: the games of the network, those that can be played, and those that are not here if the user
/// wants to see them. The same file comes first, then what has its core.
pub fn rows(games: &[Found], shows_missing: bool) -> Vec<Row> {
    let online = if shows_missing {
        tr("AVAILABLE GAMES")
    } else {
        tr("ONLINE GAMES")
    };
    let is_online = |game: &Found| !game.is_lan && game.is_here;
    let is_shown = |game: &Found| is_online(game) && (shows_missing || game.has_core);
    let is_missing = |game: &Found| shows_missing && !game.is_lan && !game.is_here;

    let mut order: Vec<usize> = (0..games.len()).collect();
    order.sort_by_key(|place| {
        let game = &games[*place];
        (!game.is_lan).then_some((!game.is_same_file, !game.has_core))
    });

    let mut rows = Vec::new();
    let mut add = |name: Label, is_in: &dyn Fn(&Found) -> bool| {
        let places = order.iter().filter(|place| is_in(&games[**place]));
        let mut places = places.map(|place| Row::Game(*place)).peekable();
        if places.peek().is_some() {
            rows.push(Row::Group(name));
            rows.extend(places);
        }
    };
    add(tr("LAN GAMES"), &|game| game.is_lan && game.is_here);
    add(online, &is_shown);
    add(tr("UNAVAILABLE GAMES"), &is_missing);
    rows
}

/// What the page says of the file of a game that is here: a sign, and a text.
pub fn file_status(found: Found, crc: &[u8]) -> (&'static str, Label) {
    if found.is_same_file {
        ("\u{F058}", tr("SAME ROM"))
    } else if crc.is_empty() {
        ("\u{F059}", tr("UNKNOWN ROM VERSION"))
    } else {
        ("\u{F05E}", tr("DIFFERENT ROM"))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const JSON: &[u8] = br#"[
        {"id": 1, "fields": {"username": "Ann", "country": "fr", "game_name": "Tetris", "game_crc": "ab12cd34", "core_name": "Gambatte",
         "ip": "192.0.2.1", "port": 55435, "mitm_ip": "", "mitm_port": 0, "host_method": 0, "has_password": true, "has_spectate_password": false,
         "retroarch_version": "1.19.1", "frontend": "linux x86_64"}},
        {"id": 2, "fields": {"username": "Bob", "game_name": "Pong", "game_crc": "00000000", "ip": "192.0.2.2", "port": 1,
         "mitm_ip": "192.0.2.9", "mitm_port": 55436, "mitm_session": "abc", "host_method": 3}},
        {"id": 3}, 4]"#;

    #[test]
    fn a_relayed_game_has_the_address_of_the_relay() {
        let games = read(JSON, false).unwrap();
        assert_eq!(games.len(), 2);
        assert_eq!(
            (&games[0].ip[..], games[0].port),
            (&b"192.0.2.1"[..], 55435)
        );
        assert_eq!(games[0].crc, b"AB12CD34");
        assert!(games[0].has_password && !games[0].has_watch_password);
        assert_eq!(
            (&games[1].ip[..], games[1].port),
            (&b"192.0.2.9"[..], 55436)
        );
        assert_eq!(games[1].session, b"abc");
        assert!(games[1].crc.is_empty());
        assert_eq!(read(JSON, true).unwrap(), [games[1].clone()]);
        assert_eq!(read(b"[]", false), Some(vec![]));
        assert_eq!(read(b"{}", false), None);
        assert_eq!(read(b"<html>", false), None);
    }

    fn packet() -> Vec<u8> {
        let mut packet = b"RANS".to_vec();
        packet.extend([0x0A, 0xB1, 0x2C, 0xD3, 0, 0, 0xD8, 0x8B, 0, 0, 0, 1]);
        for (size, text) in
            TEXTS
                .iter()
                .zip(["Ann", "linux", "Snes9x", "1.6", "1.19", "Game (USA)", "N/A"])
        {
            let mut bytes = text.as_bytes().to_vec();
            bytes.resize(*size, 0);
            packet.extend(bytes);
        }
        packet
    }

    #[test]
    fn a_computer_of_the_network_answers() {
        let game = answer(&packet(), b"192.168.1.2").unwrap();
        assert_eq!(
            (&game.name[..], &game.user[..]),
            (&b"Game (USA)"[..], &b"Ann"[..])
        );
        assert_eq!(
            (&game.core[..], &game.version[..]),
            (&b"Snes9x"[..], &b"1.19"[..])
        );
        assert_eq!((&game.crc[..], game.port), (&b"0AB12CD3"[..], 55435));
        assert!(game.has_password && !game.has_watch_password);
        assert_eq!(answer(&packet()[1..], b""), None);
        let mut other = packet();
        other[3] = b'Q'; // the question, that also comes back
        assert_eq!(answer(&other, b""), None);
        let mut full = packet();
        full[16..].fill(b'a'); // without a zero at the end
        assert_eq!(answer(&full, b"").unwrap().user, [b'a'; 32]);
    }

    #[test]
    fn the_best_games_come_first() {
        let online = Found {
            is_here: true,
            ..Found::default()
        };
        let games = [
            Found::default(),
            online,
            Found {
                has_core: true,
                ..online
            },
            Found {
                is_lan: true,
                ..online
            },
            Found {
                has_core: true,
                is_same_file: true,
                ..online
            },
            Found {
                is_lan: true,
                ..Found::default()
            },
        ];
        let lan = [Row::Group(tr("LAN GAMES")), Row::Game(3)];
        let less = [Row::Group(tr("ONLINE GAMES")), Row::Game(4), Row::Game(2)];
        assert_eq!(rows(&games, false), [&lan[..], &less[..]].concat());
        let all = [
            Row::Group(tr("AVAILABLE GAMES")),
            Row::Game(4),
            Row::Game(2),
            Row::Game(1),
            Row::Group(tr("UNAVAILABLE GAMES")),
            Row::Game(0),
        ];
        assert_eq!(rows(&games, true), [&lan[..], &all[..]].concat());
        assert!(rows(&[], true).is_empty());
    }

    #[test]
    fn a_file_can_be_another_version() {
        let same = Found {
            is_same_file: true,
            ..Found::default()
        };
        assert_eq!(file_status(same, b"1").1, tr("SAME ROM"));
        assert_eq!(file_status(Found::default(), b"1").1, tr("DIFFERENT ROM"));
        assert_eq!(
            file_status(Found::default(), b"").1,
            tr("UNKNOWN ROM VERSION")
        );
    }
}
