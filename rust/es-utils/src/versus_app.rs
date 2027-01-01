//! The remaining rules of the matches: the address of the server and its messages, the decision
//! to join a friend's match, the cartridges known by their content, and the games that ES has.

use crate::case;
use crate::path;
use crate::platforms::{self, Platform};
use crate::settings_page::{tr, Label};
use crate::text;
use crate::versus::Versus;
use crate::versus_room::Prints;

/// A piece of a message for the player. A translated piece is a text of the translations of ES,
/// to pass to `_()`; a raw piece is already what must be written, bytes included.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Piece {
    pub text: Vec<u8>,
    pub translated: bool,
}

impl Piece {
    fn raw(text: &[u8]) -> Self {
        Piece {
            text: text.to_vec(),
            translated: false,
        }
    }

    fn label(label: Label) -> Self {
        Piece {
            text: label.text.as_bytes().to_vec(),
            translated: label.is_translated,
        }
    }
}

/// The address of the site of matches, or nothing when `chosen` is empty.
pub fn server_page(chosen: &[u8]) -> Vec<u8> {
    if chosen.is_empty() {
        b"https://online.emulationstation-re.org".to_vec()
    } else {
        chosen.to_vec()
    }
}

/// The same address for the WebSocket of the server. `http` is also the start of `https`.
pub fn server_socket(address: &[u8]) -> Vec<u8> {
    if address.starts_with(b"http") {
        [b"ws".as_slice(), &address[4..]].concat()
    } else {
        address.to_vec()
    }
}

/// Why the server refused a request, or did not answer.
pub fn explain_status(status: i64) -> Label {
    match status {
        403 => tr("The server refuses this address for 24 hours: it received too many requests."),
        429 => tr("Too many searches. Wait a minute, then try again."),
        503 => tr("The server cannot carry more matches today. Try again tomorrow."),
        _ => tr("The server does not answer"),
    }
}

/// Why the server closed a match. The two first bytes of `reason` are the number that `relay`
/// gives; a shorter message has no number.
pub fn explain_socket(reason: &[u8]) -> Label {
    let code = if reason.len() < 2 {
        0
    } else {
        u16::from(reason[0]) * 256 + u16::from(reason[1])
    };
    match code {
        4001 => explain_status(503),
        4000 | 4002 => tr("This match already has two players."),
        4003 => tr("Nobody came. Start the match again."),
        _ => tr("The connection with the server was lost."),
    }
}

/// Why the game cannot be played here: its emulator or core is not installed.
pub fn not_installed(flycast: bool, core: &[u8]) -> Vec<Piece> {
    if flycast {
        vec![
            Piece::label(tr("THIS EMULATOR IS NOT INSTALLED:")),
            Piece::raw(b" Flycast"),
        ]
    } else {
        vec![
            Piece::label(tr("THIS CORE IS NOT INSTALLED:")),
            Piece::raw(b" "),
            Piece::raw(core),
        ]
    }
}

/// What `VersusJoin::check` and `VersusAgreement::refusal` need from C++: the advice of the
/// files of the player, and the prints of the game and of the core when both can be read. Each
/// one is only called when the decision needs it, as before.
pub trait JoinHost {
    fn advice(&self) -> Vec<u8>;
    fn read_prints(&self) -> Option<Prints>;
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum JoinKind {
    Ok,
    Error,
    Question,
}

/// The decision of `VersusJoin::check`: no message, an error, or a question before joining.
///
/// `files_right` and `files_different` are `VersusFiles::isRight` and `isDifferent`. The prints
/// are read only once the files allow it, and the advice is asked only when it is shown.
pub fn join_check<H: JoinHost>(
    host: &H,
    flycast: bool,
    name: &[u8],
    core: &[u8],
    files_right: bool,
    files_different: bool,
    theirs: Prints,
) -> (JoinKind, Vec<Piece>) {
    if !files_right && (flycast || !files_different) {
        let pieces = vec![
            Piece::raw(name),
            Piece::raw(b"\n"),
            Piece::raw(&host.advice()),
        ];
        return (JoinKind::Error, pieces);
    }
    let Some(prints) = host.read_prints() else {
        return (JoinKind::Error, not_installed(flycast, core));
    };
    if prints.core != theirs.core {
        let pieces = if flycast {
            vec![Piece::label(tr(
                "You do not have the same version of Flycast as the other player. Update it on both computers.",
            ))]
        } else {
            vec![
                Piece::label(tr(
                    "You do not have the same version of the core as your friend. Update it on both computers:",
                )),
                Piece::raw(b" "),
                Piece::raw(core),
            ]
        };
        return (JoinKind::Error, pieces);
    }
    // the files of an arcade game can be put together in several ways: it may work
    if prints.game != theirs.game && !flycast {
        let mut pieces = if files_right {
            vec![Piece::label(tr(
                "Your friend's file of this game is not the same as yours, which is right.",
            ))]
        } else {
            vec![Piece::raw(&host.advice())]
        };
        pieces.push(Piece::raw(b"\n"));
        pieces.push(Piece::label(tr("The match may stop working. Join anyway?")));
        return (JoinKind::Question, pieces);
    }
    (JoinKind::Ok, Vec::new())
}

/// Why the host cannot play, or nothing. `prints` keeps what it had when the files cannot be
/// read; otherwise it receives the prints of the game and of the core.
pub fn refusal<H: JoinHost>(
    host: &H,
    flycast: bool,
    name: &[u8],
    core: &[u8],
    files_right: bool,
    files_different: bool,
    prints: &mut Prints,
) -> Option<Vec<Piece>> {
    if !files_right && (flycast || !files_different) {
        return Some(vec![
            Piece::raw(name),
            Piece::raw(b"\n"),
            Piece::raw(&host.advice()),
        ]);
    }
    match host.read_prints() {
        Some(read) => {
            *prints = read;
            None
        }
        None => Some(not_installed(flycast, core)),
    }
}

pub fn cannot_start() -> Vec<Piece> {
    vec![Piece::label(tr("THE MATCH CANNOT START."))]
}

pub fn nobody_came() -> Vec<Piece> {
    vec![Piece::label(tr("Nobody came. Start the match again."))]
}

pub fn unknown_game(id: &[u8]) -> Vec<Piece> {
    vec![
        Piece::label(tr(
            "This version of ES does not know the game of this match:",
        )),
        Piece::raw(b" "),
        Piece::raw(id),
    ]
}

/// Why the host cannot start when no tunnel or no port was made: only when it had no error yet.
pub fn host_cannot_start(error_empty: bool) -> Option<Vec<Piece>> {
    error_empty.then(cannot_start)
}

/// Why the host stopped waiting for the other player: only when there was no error and the
/// player did not give up.
pub fn host_timeout(error_empty: bool, cancelled: bool) -> Option<Vec<Piece>> {
    (error_empty && !cancelled).then(nobody_came)
}

pub const HOST_ROOM_ADDRESS: &[u8] = b"127.0.0.1";

/// The index of the first definition with this id, or none.
pub fn find_by_id(id: &[u8], versus: &[&Versus]) -> Option<usize> {
    versus.iter().position(|versus| versus.id.as_slice() == id)
}

/// What the rules of the games need from C++: the systems of ES, their files, and whether the
/// file of a game is right.
pub trait GamesHost {
    type System: Copy;
    type File: Copy;

    fn system_count(&self) -> usize;
    fn system_at(&self, index: usize) -> Option<Self::System>;
    fn is_game_system(&self, system: Self::System) -> bool;
    fn is_collection(&self, system: Self::System) -> bool;
    fn has_root(&self, system: Self::System) -> bool;
    fn has_platform_id(&self, system: Self::System, platform: u32) -> bool;
    fn files(&self, system: Self::System) -> Vec<Self::File>;
    fn is_remote(&self, file: Self::File) -> bool;
    fn file_path(&self, file: Self::File) -> Vec<u8>;
    fn file_is_right(&self, versus: &Versus, file: Self::File) -> bool;
}

/// The same console has two names. `PlatformIds::getPlatformId` reads a C string, so a zero byte
/// ends the name it looks up; `console == "megadrive"` compares the whole text, as before.
pub fn is_of<H: GamesHost>(host: &H, system: H::System, console: &[u8]) -> bool {
    if !host.is_game_system(system) || host.is_collection(system) || !host.has_root(system) {
        return false;
    }
    let has = |name: &[u8]| {
        let platform = platforms::from_name(text::until_zero(name));
        host.has_platform_id(system, platform)
    };
    has(console) || (console == b"megadrive" && has(b"genesis"))
}

/// The systems in which the games of an arcade machine can be.
pub fn is_arcade<H: GamesHost>(host: &H, system: H::System) -> bool {
    host.is_game_system(system)
        && !host.is_collection(system)
        && host.has_root(system)
        && (host.has_platform_id(system, Platform::Arcade as u32)
            || host.has_platform_id(system, Platform::Neogeo as u32)
            || host.has_platform_id(system, Platform::Naomi as u32))
}

/// "Streets of Rage 2" for "Streets of Rage 2 (USA).zip". The stem is cut at the first `(` or
/// `[`, trimmed, then put in lowercase.
pub fn title(path: &[u8]) -> Vec<u8> {
    let stem = path::stem(path);
    let end = stem
        .iter()
        .position(|byte| *byte == b'(' || *byte == b'[')
        .unwrap_or(stem.len());
    case::lower(text::trim(&stem[..end]))
}

/// The right file of the game of a console, or the first other version that has its title.
pub fn find_cartridge<H: GamesHost>(versus: &Versus, host: &H) -> Option<H::File> {
    let names: Vec<Vec<u8>> = versus.games.iter().map(|game| case::lower(game)).collect();
    let mut near = None;
    for index in 0..host.system_count() {
        let Some(system) = host.system_at(index) else {
            continue;
        };
        if !is_of(host, system, &versus.system) {
            continue;
        }
        for file in host.files(system) {
            if host.is_remote(file) {
                continue;
            }
            if host.file_is_right(versus, file) {
                return Some(file);
            }
            if near.is_none()
                && names
                    .iter()
                    .any(|name| name.as_slice() == title(&host.file_path(file)).as_slice())
            {
                near = Some(file);
            }
        }
    }
    near
}

/// The game of an arcade machine: the players do not all put it in the same system. The stem of
/// the file must be one of the names of the game, exactly.
pub fn find_arcade<H: GamesHost>(versus: &Versus, host: &H) -> Option<H::File> {
    for index in 0..host.system_count() {
        let Some(system) = host.system_at(index) else {
            continue;
        };
        if !is_arcade(host, system) {
            continue;
        }
        for file in host.files(system) {
            if host.is_remote(file) {
                continue;
            }
            let path = host.file_path(file);
            let stem = path::stem(&path);
            if versus.games.iter().any(|name| name.as_slice() == stem) {
                return Some(file);
            }
        }
    }
    None
}

/// The file of the game of a definition: `VersusCartridges::find` for a cartridge, otherwise
/// `findArcadeGame`.
pub fn find_game<H: GamesHost>(versus: &Versus, host: &H) -> Option<H::File> {
    match versus.cartridge {
        None => find_arcade(versus, host),
        Some(_) => find_cartridge(versus, host),
    }
}

/// The first definition of a room: one of its names is the game of the room, or the host has
/// the cartridge that matches its prints. Gives its index and the game found on this computer,
/// which can be none.
pub fn find_in_list<H: GamesHost>(
    room_game: &[u8],
    room_prints: Prints,
    versus: &[&Versus],
    host: &H,
) -> Option<(usize, Option<H::File>)> {
    for (index, versus) in versus.iter().enumerate() {
        let by_name = versus.games.iter().any(|game| game.as_slice() == room_game);
        let by_cartridge = versus
            .cartridge
            .as_ref()
            .is_some_and(|cartridge| cartridge.has_print(room_prints.game));
        if !by_name && !by_cartridge {
            continue;
        }
        return Some((index, find_game(versus, host)));
    }
    None
}

/// The `.json` files among the files of a folder, in their order.
pub fn definition_files(files: &[Vec<u8>]) -> Vec<Vec<u8>> {
    files
        .iter()
        .filter(|file| case::lower(path::extension(file, true)) == b".json")
        .cloned()
        .collect()
}

/// The places of the definitions once they are sorted by name, as `std::ranges::sort` does.
pub fn sort_by_name(names: &[Vec<u8>]) -> Vec<usize> {
    let mut places: Vec<usize> = (0..names.len()).collect();
    places.sort_unstable_by(|&left, &right| names[left].cmp(&names[right]));
    places
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::versus::Versus;
    use std::cell::Cell;

    fn labels(pieces: &[Piece]) -> Vec<(&[u8], bool)> {
        pieces
            .iter()
            .map(|piece| (piece.text.as_slice(), piece.translated))
            .collect()
    }

    fn prints(game: u16, core: u16) -> Prints {
        Prints { game, core }
    }

    #[test]
    fn addresses_and_messages() {
        assert_eq!(server_page(b""), b"https://online.emulationstation-re.org");
        assert_eq!(server_page(b" "), b" ");
        assert_eq!(server_page(b"https://a"), b"https://a");
        assert_eq!(server_socket(b"https://a"), b"wss://a");
        assert_eq!(server_socket(b"http://a"), b"ws://a");
        assert_eq!(server_socket(b"http"), b"ws");
        assert_eq!(server_socket(b"HTTP://a"), b"HTTP://a");
        assert_eq!(server_socket(b"htt"), b"htt");
        assert_eq!(
            explain_status(403).text,
            "The server refuses this address for 24 hours: it received too many requests."
        );
        assert_eq!(
            explain_status(429).text,
            "Too many searches. Wait a minute, then try again."
        );
        assert_eq!(
            explain_status(503).text,
            "The server cannot carry more matches today. Try again tomorrow."
        );
        assert_eq!(explain_status(-1).text, "The server does not answer");
        assert_eq!(explain_socket(b"\x0f\xa1").text, explain_status(503).text);
        assert_eq!(
            explain_socket(b"\x0f\xa0").text,
            "This match already has two players."
        );
        assert_eq!(
            explain_socket(b"\x0f\xa2").text,
            "This match already has two players."
        );
        assert_eq!(
            explain_socket(b"\x0f\xa3").text,
            "Nobody came. Start the match again."
        );
        assert_eq!(
            explain_socket(b"\x0f").text,
            "The connection with the server was lost."
        );
        assert_eq!(
            explain_socket(b"").text,
            "The connection with the server was lost."
        );
        assert_eq!(
            labels(&not_installed(true, b"x")),
            [
                (&b"THIS EMULATOR IS NOT INSTALLED:"[..], true),
                (&b" Flycast"[..], false)
            ]
        );
        assert_eq!(
            labels(&not_installed(false, b"a\xff")),
            [
                (&b"THIS CORE IS NOT INSTALLED:"[..], true),
                (&b" "[..], false),
                (&b"a\xff"[..], false)
            ]
        );
        assert_eq!(
            labels(&unknown_game(b"a\x00b")),
            [
                (
                    &b"This version of ES does not know the game of this match:"[..],
                    true
                ),
                (&b" "[..], false),
                (&b"a\x00b"[..], false),
            ]
        );
    }

    #[derive(Default)]
    struct Host {
        advice: Vec<u8>,
        read: Option<Prints>,
        advice_calls: Cell<usize>,
        read_calls: Cell<usize>,
    }

    impl JoinHost for Host {
        fn advice(&self) -> Vec<u8> {
            self.advice_calls.set(self.advice_calls.get() + 1);
            self.advice.clone()
        }
        fn read_prints(&self) -> Option<Prints> {
            self.read_calls.set(self.read_calls.get() + 1);
            self.read
        }
    }

    #[test]
    fn joining_a_match() {
        let host = Host {
            advice: b"bad files".to_vec(),
            ..Host::default()
        };
        let (kind, pieces) = join_check(&host, false, b"KOF", b"fbneo", false, false, prints(1, 2));
        assert_eq!(kind, JoinKind::Error);
        assert_eq!(
            labels(&pieces),
            [
                (&b"KOF"[..], false),
                (&b"\n"[..], false),
                (&b"bad files"[..], false)
            ]
        );
        assert_eq!((host.advice_calls.get(), host.read_calls.get()), (1, 0));

        let host = Host::default();
        let (kind, pieces) = join_check(&host, false, b"KOF", b"fbneo", false, false, prints(1, 2));
        assert_eq!(kind, JoinKind::Error);
        assert_eq!(pieces[0].text, b"KOF");
        assert_eq!(host.read_calls.get(), 0);

        // another version of a game of RetroArch still asks for the prints
        let host = Host {
            advice: b"advice".to_vec(),
            read: Some(prints(1, 2)),
            ..Host::default()
        };
        let (kind, _) = join_check(&host, false, b"KOF", b"fbneo", false, true, prints(1, 2));
        assert_eq!(kind, JoinKind::Ok);
        assert_eq!((host.advice_calls.get(), host.read_calls.get()), (0, 1));

        // Flycast never accepts another version, and never asks a question
        let host = Host {
            advice: b"advice".to_vec(),
            read: Some(prints(1, 2)),
            ..Host::default()
        };
        let (kind, pieces) = join_check(&host, true, b"KOF", b"flycast", false, true, prints(1, 2));
        assert_eq!(kind, JoinKind::Error);
        assert_eq!(pieces[0].text, b"KOF");

        let host = Host::default();
        let (kind, pieces) = join_check(&host, false, b"KOF", b"fbneo", true, false, prints(1, 2));
        assert_eq!(kind, JoinKind::Error);
        assert_eq!(pieces[0].text, "THIS CORE IS NOT INSTALLED:".as_bytes());
        assert_eq!((host.advice_calls.get(), host.read_calls.get()), (0, 1));

        let host = Host {
            read: Some(prints(1, 2)),
            ..Host::default()
        };
        let (kind, pieces) = join_check(&host, false, b"KOF", b"fbneo", true, false, prints(1, 3));
        assert_eq!(kind, JoinKind::Error);
        assert_eq!(pieces.last().unwrap().text, b"fbneo");
        assert_eq!(pieces[0].text, "You do not have the same version of the core as your friend. Update it on both computers:".as_bytes());

        let (kind, pieces) = join_check(&host, true, b"KOF", b"flycast", true, false, prints(1, 3));
        assert_eq!(kind, JoinKind::Error);
        assert_eq!(pieces.len(), 1);
        assert!(pieces[0].text.ends_with(b"computers."));

        let host = Host {
            read: Some(prints(1, 2)),
            advice: b"advice".to_vec(),
            ..Host::default()
        };
        let (kind, pieces) = join_check(&host, false, b"KOF", b"fbneo", true, false, prints(2, 2));
        assert_eq!(kind, JoinKind::Question);
        assert_eq!(
            labels(&pieces),
            [
                (
                    &b"Your friend's file of this game is not the same as yours, which is right."[..],
                    true
                ),
                (&b"\n"[..], false),
                (&b"The match may stop working. Join anyway?"[..], true)
            ]
        );
        assert_eq!(host.advice_calls.get(), 0);

        let host = Host {
            read: Some(prints(1, 2)),
            advice: b"advice".to_vec(),
            ..Host::default()
        };
        let (kind, _pieces) =
            join_check(&host, true, b"KOF", b"flycast", true, false, prints(2, 2));
        assert_eq!(kind, JoinKind::Ok);
        assert_eq!(host.advice_calls.get(), 0);

        let (kind, pieces) = join_check(&host, false, b"KOF", b"fbneo", false, true, prints(2, 2));
        assert_eq!(kind, JoinKind::Question);
        assert_eq!(pieces[0].text, b"advice");
        assert_eq!(host.advice_calls.get(), 1);
    }

    #[test]
    fn refusing_the_host() {
        let mut got = prints(9, 9);
        let host = Host {
            advice: b"bad".to_vec(),
            read: Some(prints(3, 4)),
            ..Host::default()
        };
        let error = refusal(&host, false, b"KOF", b"fbneo", false, false, &mut got);
        assert_eq!(error.unwrap()[2].text, b"bad");
        assert_eq!(got, prints(9, 9));
        assert_eq!(host.read_calls.get(), 0);

        let error = refusal(&host, false, b"KOF", b"fbneo", true, false, &mut got);
        assert_eq!(error, None);
        assert_eq!(got, prints(3, 4));
        assert_eq!(host.read_calls.get(), 1);

        let host = Host::default();
        let error = refusal(&host, true, b"KOF", b"flycast", true, false, &mut got);
        assert_eq!(
            error.unwrap()[0].text,
            "THIS EMULATOR IS NOT INSTALLED:".as_bytes()
        );
        assert_eq!(got, prints(3, 4));

        assert!(host_cannot_start(true).is_some());
        assert!(host_cannot_start(false).is_none());
        assert!(host_timeout(true, false).is_some());
        assert!(host_timeout(true, true).is_none());
        assert!(host_timeout(false, false).is_none());
        assert_eq!(HOST_ROOM_ADDRESS, b"127.0.0.1");
    }

    fn versus(json: &str) -> Versus {
        Versus::read(json.as_bytes()).unwrap()
    }

    const ARCADE: &str = r#"{"format":1,"mode":"coop","id":"a","name":"A","system":"arcade","core":"fbneo","games":["a"]}"#;
    const CARTRIDGE: &str = r#"{"format":1,"mode":"coop","id":"c","name":"C","system":"megadrive","core":"genesis_plus_gx","games":["Game"],
        "cartridge":{"name":"Game.md","size":9,"crc":"cbf43926"}}"#;

    #[derive(Clone, Copy, Debug, PartialEq, Eq)]
    struct Sys(usize);
    #[derive(Clone, Copy, Debug, PartialEq, Eq)]
    struct File(usize);

    struct Model {
        systems: Vec<System>,
        files: Vec<ModelFile>,
    }

    struct System {
        game: bool,
        collection: bool,
        root: bool,
        platforms: Vec<u32>,
        files: Vec<usize>,
    }

    struct ModelFile {
        path: Vec<u8>,
        remote: bool,
        right: bool,
    }

    impl GamesHost for Model {
        type System = Sys;
        type File = File;
        fn system_count(&self) -> usize {
            self.systems.len()
        }
        fn system_at(&self, index: usize) -> Option<Sys> {
            (index < self.systems.len()).then_some(Sys(index))
        }
        fn is_game_system(&self, system: Sys) -> bool {
            self.systems[system.0].game
        }
        fn is_collection(&self, system: Sys) -> bool {
            self.systems[system.0].collection
        }
        fn has_root(&self, system: Sys) -> bool {
            self.systems[system.0].root
        }
        fn has_platform_id(&self, system: Sys, platform: u32) -> bool {
            self.systems[system.0].platforms.contains(&platform)
        }
        fn files(&self, system: Sys) -> Vec<File> {
            self.systems[system.0]
                .files
                .iter()
                .map(|&index| File(index))
                .collect()
        }
        fn is_remote(&self, file: File) -> bool {
            self.files[file.0].remote
        }
        fn file_path(&self, file: File) -> Vec<u8> {
            self.files[file.0].path.clone()
        }
        fn file_is_right(&self, _versus: &Versus, file: File) -> bool {
            self.files[file.0].right
        }
    }

    #[test]
    fn cartridges_and_arcades() {
        assert_eq!(
            title(b"/games/Streets of Rage 2 (USA).zip"),
            b"streets of rage 2"
        );
        assert_eq!(title(b"/games/ Game [EU] (x).zip"), b"game");
        assert_eq!(title(b"a.b (c)"), b"a");
        assert_eq!(title(b"\xff(\xC3\x89).zip"), b"\xff");

        let console = b"megadrive";
        assert!(platforms::from_name(b"genesis") == Platform::SegaGenesis as u32);
        let model = Model {
            systems: vec![
                System {
                    game: true,
                    collection: false,
                    root: true,
                    platforms: vec![Platform::SegaGenesis as u32],
                    files: vec![0],
                },
                System {
                    game: true,
                    collection: false,
                    root: true,
                    platforms: vec![Platform::SegaMegaDrive as u32],
                    files: vec![1, 2],
                },
                System {
                    game: true,
                    collection: true,
                    root: true,
                    platforms: vec![Platform::SegaMegaDrive as u32],
                    files: vec![3],
                },
            ],
            files: vec![
                ModelFile {
                    path: b"/g/other.zip".to_vec(),
                    remote: false,
                    right: false,
                },
                ModelFile {
                    path: b"/g/Game (USA).zip".to_vec(),
                    remote: true,
                    right: true,
                },
                ModelFile {
                    path: b"/g/Game (USA).zip".to_vec(),
                    remote: false,
                    right: true,
                },
                ModelFile {
                    path: b"/g/Game (USA).zip".to_vec(),
                    remote: false,
                    right: true,
                },
            ],
        };
        let game = versus(CARTRIDGE);
        assert!(is_of(&model, Sys(0), console));
        assert!(!is_of(&model, Sys(2), console));
        assert_eq!(find_cartridge(&game, &model), Some(File(2)));

        let mut near = Model {
            systems: vec![System {
                game: true,
                collection: false,
                root: true,
                platforms: vec![Platform::SegaMegaDrive as u32],
                files: vec![0, 1],
            }],
            files: vec![
                ModelFile {
                    path: b"/g/Game (USA).zip".to_vec(),
                    remote: false,
                    right: false,
                },
                ModelFile {
                    path: b"/g/Game [!].zip".to_vec(),
                    remote: false,
                    right: false,
                },
            ],
        };
        assert_eq!(find_cartridge(&game, &near), Some(File(0)));
        near.files[1].right = true;
        assert_eq!(find_cartridge(&game, &near), Some(File(1)));
        near.files[1].remote = true;
        assert_eq!(find_cartridge(&game, &near), Some(File(0)));

        // arcade: exact stem, no case folding; only arcade systems
        let arcade = versus(ARCADE);
        let model = Model {
            systems: vec![
                System {
                    game: true,
                    collection: false,
                    root: true,
                    platforms: vec![Platform::SuperNintendo as u32],
                    files: vec![0],
                },
                System {
                    game: true,
                    collection: false,
                    root: true,
                    platforms: vec![Platform::Neogeo as u32],
                    files: vec![1, 2],
                },
            ],
            files: vec![
                ModelFile {
                    path: b"/a/a.zip".to_vec(),
                    remote: false,
                    right: true,
                },
                ModelFile {
                    path: b"/a/A.zip".to_vec(),
                    remote: false,
                    right: false,
                },
                ModelFile {
                    path: b"/a/a.zip".to_vec(),
                    remote: false,
                    right: false,
                },
            ],
        };
        assert_eq!(find_arcade(&arcade, &model), Some(File(2)));
        assert_eq!(find_game(&arcade, &model), Some(File(2)));
        assert_eq!(find_game(&game, &model), None);
    }

    #[test]
    fn finding_in_a_list() {
        let a = versus(ARCADE);
        let c = versus(CARTRIDGE);
        let model = Model {
            systems: vec![System {
                game: true,
                collection: false,
                root: true,
                platforms: vec![Platform::Arcade as u32],
                files: vec![0],
            }],
            files: vec![ModelFile {
                path: b"/a/a.zip".to_vec(),
                remote: false,
                right: false,
            }],
        };
        let list = [&c, &a];
        assert_eq!(find_by_id(b"a", &list), Some(1));
        assert_eq!(find_by_id(b"x", &list), None);
        assert_eq!(
            find_in_list(b"a", prints(0, 0), &list, &model),
            Some((1, Some(File(0))))
        );
        assert_eq!(find_in_list(b"missing", prints(0, 0), &list, &model), None);
        // the print of the cartridge: cbf43926 and 9, as content_sum in versus_room
        let mut sum = crate::md5::Md5::new();
        sum.update(&0xcbf43926_u32.to_be_bytes());
        sum.update(&9_u64.to_be_bytes());
        let digest = sum.digest();
        let game_print = u16::from_be_bytes([digest[0], digest[1]]);
        assert_eq!(
            find_in_list(b"other", prints(game_print, 0), &list, &model),
            Some((0, None))
        );
        assert_eq!(
            find_in_list(b"other", prints(!game_print, 0), &list, &model),
            None
        );
    }

    #[test]
    fn files_and_names() {
        assert_eq!(
            definition_files(&[
                b"a.json".to_vec(),
                b"b.JSON".to_vec(),
                b"c.txt".to_vec(),
                b"d.Json\x00".to_vec(),
                b"\xff.json".to_vec(),
            ]),
            [
                b"a.json".to_vec(),
                b"b.JSON".to_vec(),
                b"\xff.json".to_vec()
            ]
        );
        assert_eq!(
            definition_files(&[b"a.json/".to_vec(), b"x.json.bak".to_vec()]),
            Vec::<Vec<u8>>::new()
        );
        let names = [
            b"b".to_vec(),
            b"a\x00".to_vec(),
            b"a".to_vec(),
            b"\xff".to_vec(),
        ];
        assert_eq!(
            sort_by_name(&names)
                .into_iter()
                .map(|index| names[index].clone())
                .collect::<Vec<_>>(),
            [
                b"a".to_vec(),
                b"a\x00".to_vec(),
                b"b".to_vec(),
                b"\xff".to_vec()
            ]
        );
    }
}
