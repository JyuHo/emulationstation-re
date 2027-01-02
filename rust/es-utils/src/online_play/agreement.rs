//! Before a match on the internet: both ES meet on the server, check that they have the same files, and start the game
//! together.

use super::tunnel::Tunnel;
use super::{is_flycast, player_name, read_prints, say, say_all};
use super::{Files, Game, Host, Progress, Reason};
use crate::disk::to_path;
use crate::host::Level;
use crate::os::path_bytes;
use crate::settings_page::tr;
use crate::versus::Versus;
use crate::versus_app::{self, JoinHost, JoinKind, HOST_ROOM_ADDRESS};
use crate::versus_bridge::Bridge;
use crate::versus_room::{Code, Prints};
use crate::versus_tunnel::Hello;
use std::fs;
use std::time::{Duration, Instant};

/// The server gives up before it
pub const PATIENCE: Duration = Duration::from_secs(60);

/// What the launch of a match needs
pub struct Match {
    pub nickname: Vec<u8>,
    pub password: Vec<u8>,
    /// Where the game goes on this computer, or where the `RetroArch` of the host listens
    pub port: u16,
    pub tunnel: Tunnel,
    /// For who joins: the port of the tunnel, and what gives the password for `RetroArch`
    pub guest: Option<(u16, Option<Bridge>)>,
    /// What tells the host to start
    ready: Vec<u8>,
}

impl Match {
    /// None when this computer has no port for the game
    fn new(host: &dyn Host, versus: &Versus, code: &Code, tunnel: Tunnel) -> Option<Self> {
        let port = tunnel.open_game(is_flycast(versus)).ok()?;
        Some(Match {
            nickname: player_name(host),
            password: code.password().to_vec(),
            port,
            tunnel,
            guest: None,
            ready: Vec::new(),
        })
    }

    /// The game of the host is reached on this computer
    fn go_to_host(&mut self, versus: &Versus) -> Option<()> {
        let port = self.port;
        // RetroArch does not know how to give the password: the bridge does it
        let bridge = if is_flycast(versus) {
            None
        } else {
            let bridge = Bridge::open(HOST_ROOM_ADDRESS, port, &self.password).ok()?;
            self.port = bridge.port();
            Some(bridge)
        };
        self.guest = Some((port, bridge));
        Some(())
    }

    /// Tells the host that both games can start
    pub fn accept(&self) {
        if !self.ready.is_empty() {
            self.tunnel.send(self.ready.clone());
        }
    }
}

/// The files of the player, for the rules
struct Player<'a> {
    host: &'a dyn Host,
    versus: &'a Versus,
    game: Option<&'a Game>,
    files: Files,
}

impl<'a> Player<'a> {
    fn new(host: &'a dyn Host, versus: &'a Versus, game: Option<&'a Game>) -> Self {
        Player {
            host,
            versus,
            game,
            files: host.files(versus, game),
        }
    }

    /// Why the host cannot play, or the sums of their files
    fn check(&self) -> Result<Prints, Reason> {
        let Versus { name, core, .. } = self.versus;
        let (right, different) = (self.files.are_right, self.files.are_different);
        let mut prints = Prints::default();
        let flycast = is_flycast(self.versus);
        let refusal = versus_app::refusal(self, flycast, name, core, right, different, &mut prints);
        match refusal {
            Some(pieces) => Err(say_all(self.host, &pieces)),
            None => Ok(prints),
        }
    }

    /// What is wrong, for who joins a host with these sums
    fn compare(&self, theirs: Prints) -> (JoinKind, Vec<u8>) {
        let Versus { name, core, .. } = self.versus;
        let (right, different) = (self.files.are_right, self.files.are_different);
        let flycast = is_flycast(self.versus);
        let (kind, pieces) =
            versus_app::join_check(self, flycast, name, core, right, different, theirs);
        (kind, say_all(self.host, &pieces))
    }
}

impl JoinHost for Player<'_> {
    fn advice(&self) -> Vec<u8> {
        self.files.advice.clone()
    }

    fn read_prints(&self) -> Option<Prints> {
        read_prints(self.host, self.versus, self.game?)
    }
}

/// What the other player says. The reason is empty when nobody speaks
fn listen(
    tunnel: &Tunnel,
    is_ready: bool,
    patience: Duration,
    progress: &dyn Progress,
) -> Result<Vec<u8>, Reason> {
    let end = Instant::now() + patience;
    let mut reason = Reason::new();
    while Instant::now() < end {
        let heard = match tunnel.take_hello() {
            Ok(heard) => heard,
            Err(why) => {
                reason = why;
                break;
            }
        };
        let is_right = |message: &Vec<u8>| {
            Hello::read(message).is_some_and(|hello| hello.is_ready == is_ready)
        };
        if let Some(message) = heard.filter(is_right) {
            return Ok(message);
        }
        if !progress.pause(Duration::from_millis(50)) {
            break;
        }
    }
    Err(if progress.is_cancelled() {
        Reason::new()
    } else {
        reason
    })
}

/// Waits for the other player. The reason is empty when the player gave up.
pub fn host(
    host: &'static dyn Host,
    versus: &Versus,
    game: &Game,
    code: &Code,
    patience: Duration,
    progress: &dyn Progress,
) -> Result<Match, Reason> {
    let prints = Player::new(host, versus, Some(game)).check()?;
    // before the other player comes: both games start together
    let tunnel = Tunnel::open(host, code, true).ok();
    let found = tunnel.and_then(|tunnel| Match::new(host, versus, code, tunnel));
    let found = found.ok_or_else(|| say_all(host, &versus_app::cannot_start()))?;
    let hello = Hello {
        is_ready: false,
        prints,
        game: &versus.id,
    };
    found.tunnel.offer(hello.write());
    match listen(&found.tunnel, true, patience, progress) {
        Ok(_) => Ok(found),
        Err(reason) => {
            let pieces = versus_app::host_timeout(reason.is_empty(), progress.is_cancelled());
            Err(pieces.map_or(reason, |pieces| say_all(host, &pieces)))
        }
    }
}

/// What the player who types a code finds: a match, or what is wrong. It is said here, rather than by the emulator once
/// the game runs.
#[derive(Default)]
pub struct Joined {
    pub found: Option<(Match, Versus)>,
    pub game: Option<Game>,
    pub error: Reason,
    /// When the files are not the same
    pub question: Vec<u8>,
}

impl Joined {
    fn failed(error: Reason) -> Self {
        Joined {
            error,
            ..Self::default()
        }
    }
}

/// No match and no error, too, when there is no host. The host waits until `Match::accept`.
pub fn join(
    host: &'static dyn Host,
    code: &Code,
    patience: Duration,
    progress: &dyn Progress,
) -> Joined {
    let Ok(tunnel) = Tunnel::open(host, code, false) else {
        return Joined::default();
    };
    let message = match listen(&tunnel, false, patience, progress) {
        Ok(message) => message,
        Err(reason) => return Joined::failed(reason),
    };
    let Some(hello) = Hello::read(&message) else {
        return Joined::default();
    };
    // the host says what the game is
    let mut games = load(host).into_iter();
    let Some(versus) = games.find(|versus| versus.id == hello.game) else {
        return Joined::failed(say_all(host, &versus_app::unknown_game(hello.game)));
    };

    let game = host.find_game(&versus);
    let player = Player::new(host, &versus, game.as_ref());
    let (kind, text) = player.compare(hello.prints);
    let mut joined = Joined {
        game,
        ..Joined::default()
    };
    match kind {
        JoinKind::Ok => {}
        JoinKind::Question => joined.question = text,
        JoinKind::Error => {
            joined.error = text;
            return joined;
        }
    }
    let prints = joined.game.as_ref();
    let Some(prints) = prints.and_then(|game| read_prints(host, &versus, game)) else {
        return joined;
    };
    let found = Match::new(host, &versus, code, tunnel)
        .and_then(|mut found| found.go_to_host(&versus).map(|()| found));
    let Some(mut found) = found else {
        return Joined {
            error: say_all(host, &versus_app::cannot_start()),
            ..joined
        };
    };
    let ready = Hello {
        is_ready: true,
        prints,
        game: &versus.id,
    };
    found.ready = ready.write();
    joined.found = Some((found, versus));
    joined
}

/// Once the server has found an opponent. The definition is the one of the host, for who joins
pub fn meet(
    host: &'static dyn Host,
    versus: &Versus,
    game: &Game,
    code: &Code,
    is_host: bool,
    progress: &dyn Progress,
) -> Result<(Match, Option<Versus>), Reason> {
    progress.tell(&say(host, tr("CONNECTING THE PLAYERS")));
    let met = if is_host {
        self::host(host, versus, game, code, PATIENCE, progress).map(|found| (found, None))
    } else {
        let joined = join(host, code, PATIENCE, progress);
        let found = joined.found.ok_or(joined.error);
        found.map(|(found, versus)| {
            found.accept();
            (found, Some(versus))
        })
    };
    met.map_err(|reason| {
        if reason.is_empty() && !progress.is_cancelled() {
            say(
                host,
                tr("The other player did not start the match. Search again."),
            )
        } else {
            reason
        }
    })
}

/// The games that ES can play between two players, by their names
pub fn load(host: &dyn Host) -> Vec<Versus> {
    let Ok(folder) = fs::read_dir(host.definitions()) else {
        return Vec::new();
    };
    let files = folder
        .flatten()
        .map(|entry| path_bytes(&entry.path()).into_owned());
    let mut files: Vec<Vec<u8>> = files.collect();
    files.sort_unstable();
    let mut games = Vec::new();
    for file in versus_app::definition_files(&files) {
        match Versus::read(&fs::read(to_path(&file)).unwrap_or_default()) {
            Ok(versus) => games.push(versus),
            Err(why) => {
                let line = [b"Versus: ", &file[..], b": ", why.as_bytes()].concat();
                host.log(Level::Warning, &line);
            }
        }
    }
    games.sort_by(|left, right| left.name.cmp(&right.name));
    games
}
