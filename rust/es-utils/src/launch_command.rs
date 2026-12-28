//! The command that starts a game, from the one of its system in `es_systems.cfg`, and what is kept after the game.

use crate::numbers::to_integer;
use crate::text::shell_quote;

/// How the game is played online.
#[derive(Clone, Copy, Default)]
pub enum Online<'a> {
    #[default]
    No,
    Host,
    Join {
        is_spectator: bool,
        port: i32,
        address: &'a [u8],
        /// Of a relay, or empty
        session: &'a [u8],
        password: &'a [u8],
    },
}

/// What the command can contain. The paths are already escaped for the shell, except `rom_raw`.
#[derive(Clone, Copy, Default)]
pub struct Launch<'a> {
    pub command: &'a [u8],
    pub system: &'a [u8],
    pub system_name: &'a [u8],
    pub emulator: &'a [u8],
    pub core: &'a [u8],
    /// The core is the one of the host: the command must say it
    pub is_core_forced: bool,
    pub rom: &'a [u8],
    pub rom_raw: &'a [u8],
    pub basename: &'a [u8],
    pub game_name: &'a [u8],
    /// The file that describes the game, or empty
    pub game_info: &'a [u8],
    /// `None` leaves the word in the command
    pub controllers: Option<&'a [u8]>,
    /// The game can be played online, even if the command does not say it
    pub adds_online: bool,
    pub online: Online<'a>,
    /// Negative: the emulator chooses
    pub monitor: i32,
}

fn has(text: &[u8], word: &[u8]) -> bool {
    text.windows(word.len()).any(|part| part == word)
}

fn quoted(text: &[u8]) -> Vec<u8> {
    let mut quoted = Vec::new();
    shell_quote(text, |part| quoted.extend(part));
    quoted
}

impl Online<'_> {
    fn is_on(self) -> bool {
        !matches!(self, Online::No)
    }

    fn arguments(self) -> Vec<u8> {
        let Online::Join {
            is_spectator,
            port,
            address,
            session,
            password,
        } = self
        else {
            let host = matches!(self, Online::Host);
            return if host { b"-netplaymode host" } else { &b""[..] }.into();
        };
        let mode = if is_spectator { "spectator" } else { "client" };
        let start = format!("-netplaymode {mode} -netplayport {port} -netplayip ");
        let mut arguments = [start.as_bytes(), &quoted(address)].concat();
        for (name, value) in [(" -netplaysession ", session), (" -netplaypass ", password)] {
            if !value.is_empty() {
                arguments.extend(name.as_bytes());
                arguments.extend(quoted(value));
            }
        }
        arguments
    }
}

impl Launch<'_> {
    /// The command with the words that it needs
    fn whole(&self) -> Vec<u8> {
        let mut command = self.command.to_vec();
        let mut add = |option: &str, word: &str| {
            let option_name = option.trim_end().as_bytes();
            let has_option = !option.is_empty() && has(&command, option_name);
            if !has_option && !has(&command, word.as_bytes()) {
                command.extend(format!(" {option}{word}").as_bytes());
            }
        };
        if self.is_core_forced {
            add("-emulator ", "%EMULATOR%");
            add("-core ", "%CORE%");
        }
        if self.online.is_on() && (self.adds_online || self.is_core_forced) {
            add("", "%NETPLAY%");
        }
        command
    }

    fn value(&self, word: &[u8]) -> Option<Vec<u8>> {
        let value = match word {
            b"SYSTEM" => self.system,
            b"ROM" => self.rom,
            b"ROM_RAW" => self.rom_raw,
            b"BASENAME" => self.basename,
            b"EMULATOR" => self.emulator,
            b"CORE" => self.core,
            // The shell reads it itself: the path never becomes a part of the command
            b"HOME" => b"${ES_HOME}",
            // The names come from the sites: nothing in them is a command
            b"GAMENAME" => return Some(quoted(self.game_name)),
            b"SYSTEMNAME" => return Some(quoted(self.system_name)),
            b"GAMEINFOXML" => self.game_info,
            b"CONTROLLERSCONFIG" => self.controllers?,
            b"NETPLAY" => return Some(self.online.arguments()),
            _ => return None,
        };
        Some(value.to_vec())
    }

    /// Each word is replaced once: a name that contains `%ROM%` keeps it.
    pub fn command(&self) -> Vec<u8> {
        let whole = self.whole();
        let mut command = Vec::new();
        let mut rest = &whole[..];
        while let Some(start) = rest.iter().position(|byte| *byte == b'%') {
            let (before, word) = rest.split_at(start);
            command.extend(before);
            let end = word[1..].iter().position(|byte| *byte == b'%');
            match end.and_then(|end| Some((end, self.value(&word[1..=end])?))) {
                Some((end, value)) => {
                    command.extend(value);
                    rest = &word[end + 2..];
                }
                None => {
                    command.push(b'%');
                    rest = &word[1..];
                }
            }
        }
        command.extend(rest);
        if self.monitor >= 0 && has(&command, b" -system ") {
            command.extend(format!(" -monitor {}", self.monitor).as_bytes());
        }
        command
    }
}

/// What a game that ended well changes in its list.
#[derive(Debug, PartialEq, Eq)]
pub struct Played {
    pub times: i32,
    /// In seconds. `None` if it was too short: the game may not have started
    pub total: Option<i64>,
}

/// From what the list has, and the seconds that the game ran.
pub fn played(times: &[u8], total: &[u8], seconds: i64) -> Played {
    let total = i64::from(to_integer(total)) + seconds;
    Played {
        times: to_integer(times).wrapping_add(1),
        total: (seconds >= 10).then_some(total),
    }
}

/// A saved state that the player chose while the game was running.
#[derive(Clone, Copy)]
pub struct Chosen<'a> {
    pub file: &'a [u8],
    pub date: i64,
    pub slot: i32,
}

/// The place of the state among those that are there after the game: the emulator can have moved its file.
pub fn find_again(states: &[Chosen], chosen: Chosen) -> Option<usize> {
    let place = |is_it: &dyn Fn(&Chosen) -> bool| states.iter().position(is_it);
    place(&|state| state.date == chosen.date)
        .or_else(|| place(&|state| state.file == chosen.file))
        .or_else(|| place(&|state| state.slot == chosen.slot))
}

#[cfg(test)]
mod tests {
    use super::*;

    fn text(launch: &Launch) -> String {
        String::from_utf8(launch.command()).unwrap()
    }

    #[test]
    fn commands() {
        let launch = Launch {
            command: b"run %CONTROLLERSCONFIG% -system %SYSTEM% -rom %ROM% %GAMENAME% 100% %OTHER% %HOME%/%CORE%",
            system: b"snes",
            rom: b"/a\\ b.zip",
            core: b"snes9x",
            game_name: b"It's %ROM%",
            monitor: -1,
            ..Launch::default()
        };
        let start = "run %CONTROLLERSCONFIG% -system snes -rom /a\\ b.zip 'It'\\''s %ROM%'";
        let end = "100% %OTHER% ${ES_HOME}/snes9x";
        assert_eq!(text(&launch), format!("{start} {end}"));

        let online = Launch {
            command: b"run -system %SYSTEM% -emulator x",
            system: b"nes",
            core: b"fceumm",
            is_core_forced: true,
            online: Online::Join {
                is_spectator: true,
                port: 55435,
                address: b"host;x",
                session: b"",
                password: b"a b",
            },
            monitor: 1,
            ..Launch::default()
        };
        let joined =
            "-netplaymode spectator -netplayport 55435 -netplayip 'host;x' -netplaypass 'a b'";
        let whole = format!("run -system nes -emulator x -core fceumm {joined} -monitor 1");
        assert_eq!(text(&online), whole);
        let host = Launch {
            command: b"%NETPLAY%",
            online: Online::Host,
            ..Launch::default()
        };
        assert_eq!(text(&host), "-netplaymode host");
    }

    #[test]
    fn after_the_game() {
        let long = played(b"2", b"100", 10);
        assert_eq!((long.times, long.total), (3, Some(110)));
        let short = played(b"", b"100", 9);
        assert_eq!((short.times, short.total), (1, None));
        let state = |file, date, slot| Chosen { file, date, slot };
        let states = [state(b"a", 1, 0), state(b"b", 2, 1), state(b"c", 3, 2)];
        assert_eq!(find_again(&states, state(b"a", 2, 2)), Some(1));
        assert_eq!(find_again(&states, state(b"a", 9, 2)), Some(0));
        assert_eq!(find_again(&states, state(b"z", 9, 2)), Some(2));
        assert_eq!(find_again(&states, state(b"z", 9, 9)), None);
    }
}
