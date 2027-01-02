//! Looks for an opponent with the matchmaking server: the ping of the player to each relay, what is asked, and
//! what the server answers. The match itself is then the one of two friends, with the code that the server gives.

use crate::json::Json;
use crate::json_view::View;
use crate::json_write::Writer;
use crate::online::Key;
use crate::versus_room::{file_sums, player_name, Code};
use std::io;
use std::net::{SocketAddr, TcpStream, ToSocketAddrs};
use std::path::Path;
use std::thread;
use std::time::{Duration, Instant};

const TRIES: usize = 10;
/// Further than any match could be played
const TOO_LONG: Duration = Duration::from_millis(400);
const PAUSE: Duration = Duration::from_millis(100);
const LONGEST_NAME: usize = 16;

/// A relay of `RetroArch` and how far it is
pub struct Relay<'a> {
    pub name: &'a [u8],
    /// `address|port`
    pub place: &'a [u8],
    /// Milliseconds; none when it does not answer well enough
    pub ping: Option<u16>,
}

fn address(place: &[u8]) -> Option<SocketAddr> {
    let (host, port) = std::str::from_utf8(place).ok()?.split_once('|')?;
    let port: u16 = port.parse().ok()?;
    (host, port).to_socket_addrs().ok()?.next()
}

/// The time to open a connection, several times, and the worst one but one: an unstable connection is judged on its bad
/// moments, and a single accident does not count.
fn ping(place: &[u8]) -> Option<u16> {
    let address = address(place)?;
    let mut times = Vec::with_capacity(TRIES);
    for _ in 0..TRIES {
        let start = Instant::now();
        let time = TcpStream::connect_timeout(&address, TOO_LONG).map(|_| start.elapsed());
        times.push(time.unwrap_or(TOO_LONG));
        // it does not answer at all
        if times.len() == 3 && times.iter().all(|time| *time >= TOO_LONG) {
            return None;
        }
        thread::sleep(PAUSE);
    }
    times.sort_unstable();
    let time = times[TRIES - 2];
    let rounded = u16::try_from(time.as_micros().div_ceil(1000)).ok();
    rounded.filter(|_| time < TOO_LONG)
}

/// All at the same time: takes one to two seconds
pub fn measure(relays: &mut [Relay]) {
    thread::scope(|scope| {
        for relay in relays {
            scope.spawn(|| relay.ping = ping(relay.place));
        }
    });
}

/// Who looks for an opponent
pub struct Player<'a> {
    pub name: &'a [u8],
    /// None for somebody without a profile: the server then knows nothing but the name
    pub key: Option<Key>,
    /// The file of the picture, without its extension, and the number of the colour behind it
    pub avatar: &'a [u8],
    pub color: u8,
}

/// What to send to look for an opponent. Reads both files.
pub fn request(
    id: &[u8],
    player: &Player,
    game: &Path,
    core: &Path,
    relays: &[Relay],
    through_server: bool,
) -> io::Result<Vec<u8>> {
    let (game, core) = file_sums(game, core)?;
    let (game, core) = (crate::hex(&game), crate::hex(&core));
    let mut json = Writer::new(None);
    json.open(b'{');
    let texts = [
        ("game", id),
        ("game_sum", game.as_bytes()),
        ("core_sum", core.as_bytes()),
        ("name", &player_name(player.name, LONGEST_NAME)),
    ];
    for (name, text) in texts {
        json.key(name.as_bytes());
        json.text(text);
    }
    if let Some(key) = &player.key {
        json.key(b"player");
        json.open(b'{');
        json.key(b"token");
        json.text(&key.token());
        json.key(b"avatar");
        json.text(player.avatar);
        json.key(b"color");
        json.plain(player.color);
        json.close(b'}');
    }
    if through_server {
        // the versions of ES before it look for the match elsewhere: the server does not mix them
        json.key(b"tunnel");
        json.plain(true);
    }
    json.key(b"pings");
    json.open(b'{');
    for relay in relays {
        if let Some(ping) = relay.ping {
            json.key(relay.name);
            json.plain(ping);
        }
    }
    json.close(b'}');
    json.close(b'}');
    Ok(json.as_text().to_vec())
}

/// Asks the server to remove the player with this key
pub fn forget(key: &Key) -> Vec<u8> {
    let mut json = Writer::new(None);
    json.open(b'{');
    json.key(b"token");
    json.text(&key.token());
    json.close(b'}');
    json.as_text().to_vec()
}

/// Asks the server to put a player on another key
pub fn replace(old: &Key, new: &Key) -> Vec<u8> {
    let mut json = Writer::new(None);
    json.open(b'{');
    json.key(b"token");
    json.text(&old.token());
    json.key(b"new");
    json.text(&new.token());
    json.close(b'}');
    json.as_text().to_vec()
}

/// The proof of who asks next. It goes back in a request as it is, so it is checked.
pub fn ticket(answer: &[u8]) -> Option<Vec<u8>> {
    let json = Json::parse(answer).ok()?;
    let ticket = View::root(&json).field("ticket");
    let right = ticket.len() == 32 && ticket.iter().all(u8::is_ascii_hexdigit);
    right.then(|| ticket.to_vec())
}

/// How many players wait for a game. None when it is not an answer of the server.
pub fn waiting(answer: &[u8], id: &[u8]) -> Option<u32> {
    let json = Json::parse(answer).ok()?;
    let games = View::root(&json);
    let mut games = games.is_object().then(|| games.fields())?;
    let game = games.find(|game| game.name() == id);
    Some(game.and_then(View::integer).unwrap_or(0))
}

#[derive(Debug, PartialEq, Eq)]
pub enum State {
    Waiting,
    Matched(Opponent),
    /// Both players accepted the match
    Ready,
    /// The opponent did not accept it
    Refused,
    /// The server forgot this player, who must ask again
    Unknown,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Opponent {
    pub name: Vec<u8>,
    pub code: Code,
    pub is_host: bool,
    /// The name of the best relay for both, and the ping to expect
    pub relay: Vec<u8>,
    pub ping: u16,
    /// As in `Player`. Empty when they have no profile
    pub avatar: Vec<u8>,
    pub color: u8,
}

/// None when it is not an answer of the server
pub fn state(answer: &[u8]) -> Option<State> {
    let json = Json::parse(answer).ok()?;
    let answer = View::root(&json);
    match answer.field("state") {
        b"waiting" => Some(State::Waiting),
        b"ready" => Some(State::Ready),
        b"refused" => Some(State::Refused),
        b"unknown" => Some(State::Unknown),
        b"matched" => Some(State::Matched(Opponent {
            name: player_name(answer.field("opponent"), LONGEST_NAME),
            code: Code::read(answer.field("code"))?,
            is_host: match answer.field("role") {
                b"host" => true,
                b"join" => false,
                _ => return None,
            },
            relay: answer.field("relay").to_vec(),
            ping: answer.get("ping").integer()?,
            avatar: answer.field("avatar").to_vec(),
            color: answer.get("color").integer().unwrap_or(0),
        })),
        _ => None,
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::fs;
    use std::net::TcpListener;

    #[test]
    fn another_key() {
        let old = Key::read(b"0123-4567-89ab-cdef-ghjk").unwrap();
        let new = Key::random().unwrap();
        let text = replace(&old, &new);
        let json = Json::parse(&text).unwrap();
        let of = |name| View::root(&json).field(name).to_vec();
        assert_eq!((of("token"), of("new")), (old.token(), new.token()));
    }

    #[test]
    fn pings() {
        let listener = TcpListener::bind("127.0.0.1:0").unwrap();
        let near = format!("127.0.0.1|{}", listener.local_addr().unwrap().port());
        let places = [
            near.as_bytes(),
            b"127.0.0.1",
            b"127.0.0.1|x",
            b"not a name|1",
        ];
        let mut relays = places.map(|place| Relay {
            name: b"r",
            place,
            ping: None,
        });
        measure(&mut relays);
        let pings = relays.map(|relay| relay.ping);
        assert!(pings[0].is_some_and(|ping| (1..100).contains(&ping)));
        assert_eq!(pings[1..], [None, None, None]);
    }

    #[test]
    fn what_is_asked() {
        let folder = std::env::temp_dir().join(format!("versus-search-{}", std::process::id()));
        fs::create_dir_all(&folder).unwrap();
        let (game, core) = (folder.join("game"), folder.join("core"));
        fs::write(&game, b"a").unwrap();
        fs::write(&core, b"").unwrap();
        let relay = |name, ping| Relay {
            name,
            place: b"",
            ping,
        };
        let relays = [relay(b"madrid", Some(23)), relay(b"nyc", None)];
        let mut player = Player {
            name: b"Ken \"K\"\n",
            key: None,
            avatar: b"ninja",
            color: 3,
        };
        let text = request(b"kof98", &player, &game, &core, &relays, false);
        player.key = Key::read(b"0123-4567-89ab-cdef-ghjk");
        let known = request(b"kof98", &player, &game, &core, &relays, true).unwrap();
        fs::remove_dir_all(&folder).unwrap();
        assert_eq!(
            String::from_utf8(text.unwrap()).unwrap(),
            concat!(
                r#"{"game":"kof98","game_sum":"bb1bf225fb35d1cfc0a050ea7b828bb9","#,
                r#""core_sum":"d41d8cd98f00b204e9800998ecf8427e","name":"Ken K","pings":{"madrid":23}}"#
            )
        );
        assert!(request(b"kof98", &player, &game, &core, &relays, true).is_err());

        let token = String::from_utf8(player.key.unwrap().token()).unwrap();
        let player = format!(r#""player":{{"token":"{token}","avatar":"ninja","color":3}}"#);
        assert!(String::from_utf8(known).unwrap().contains(&player));
    }

    #[test]
    fn answers() {
        let right = "0123456789abcdef0123456789abcdef";
        let answer = format!(r#"{{"ticket":"{right}"}}"#);
        assert_eq!(ticket(answer.as_bytes()).unwrap(), right.as_bytes());
        assert_eq!(ticket(br#"{"ticket":"\"}"}"#), None);
        assert_eq!(ticket(b"<html>"), None);

        let players = br#"{"kof98":3,"sfiii3":-1}"#;
        assert_eq!(waiting(players, b"kof98"), Some(3));
        assert_eq!(waiting(players, b"sfiii3"), Some(0));
        assert_eq!(waiting(b"{}", b"kof98"), Some(0));
        assert_eq!(waiting(b"<html>", b"kof98"), None);

        assert_eq!(state(br#"{"state":"waiting"}"#), Some(State::Waiting));
        assert_eq!(state(br#"{"state":"unknown"}"#), Some(State::Unknown));
        assert_eq!(state(br#"{"state":"ready"}"#), Some(State::Ready));
        assert_eq!(state(br#"{"state":"refused"}"#), Some(State::Refused));
        assert_eq!(state(br#"{"error":"x"}"#), None);
        let matched = r#"{"state":"matched","role":"host","code":"7K3F-9QMT","opponent":"Ryu","relay":"madrid","ping":55}"#;
        let opponent = Opponent {
            name: b"Ryu".to_vec(),
            code: Code::read(b"7K3F-9QMT").unwrap(),
            is_host: true,
            relay: b"madrid".to_vec(),
            ping: 55,
            avatar: Vec::new(),
            color: 0,
        };
        let face = matched.replace('}', r#","avatar":"cat","color":2}"#);
        assert!(matches!(
            state(face.as_bytes()),
            Some(State::Matched(Opponent { avatar, color: 2, .. })) if avatar == b"cat"
        ));
        assert_eq!(state(matched.as_bytes()), Some(State::Matched(opponent)));
        for (part, wrong) in [("host", "x"), ("7K3F-", ""), ("55", "-1")] {
            assert_eq!(state(matched.replace(part, wrong).as_bytes()), None);
        }
    }
}
