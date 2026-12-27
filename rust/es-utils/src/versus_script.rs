//! Reads the memory of the game that Flycast runs. Flycast has no commands for that, but it runs a script,
//! `es-launch/src/flycast.lua`. The script and ES speak through the files of a folder:
//!
//! * `cells`, from ES: the address and the length of each number to read;
//! * `sample`, from the script: the bytes of these numbers, written again when one changes;
//! * `say`, from ES: a message for the player.

use crate::challenge_memory::Cell;
use crate::versus::{Duel, Sample};
use std::fs;
use std::io;
use std::path::{Path, PathBuf};

pub struct Script {
    folder: PathBuf,
}

fn cells(duel: &Duel) -> Vec<&Cell> {
    let ([left, right], [first, second]) = (&duel.humans, &duel.wins);
    let playing = duel.playing.iter().map(|playing| &playing.cell);
    let cells = [&left.cell, &right.cell, &first.cell, &second.cell].into_iter();
    cells
        .chain(playing)
        .chain(duel.starts.iter().map(|condition| &condition.cell))
        .collect()
}

/// The bytes of `01 0a0b`
fn bytes(word: &str) -> Option<Vec<u8>> {
    let digits = word.as_bytes().chunks(2);
    digits
        .map(|two| u8::from_str_radix(std::str::from_utf8(two).ok()?, 16).ok())
        .collect()
}

impl Script {
    /// Before Flycast starts
    pub fn open(folder: &Path, duel: &Duel) -> io::Result<Self> {
        fs::create_dir_all(folder)?;
        for name in ["sample", "say"] {
            // of the last match
            match fs::remove_file(folder.join(name)) {
                Err(error) if error.kind() != io::ErrorKind::NotFound => return Err(error),
                _ => {}
            }
        }
        let script = Script {
            folder: folder.into(),
        };
        let cells = cells(duel).into_iter();
        let lines = cells.map(|cell| format!("{:x} {}\n", cell.address, cell.length));
        let lines: Vec<String> = lines.collect();
        script.write("cells", lines.concat().as_bytes())?;
        Ok(script)
    }

    /// The script never sees a file that is only written in part.
    fn write(&self, name: &str, text: &[u8]) -> io::Result<()> {
        let new = self.folder.join(format!("{name}.new"));
        fs::write(&new, text)?;
        fs::rename(new, self.folder.join(name))
    }

    /// Nothing when the game has not started, or changes the numbers
    pub fn versus(&self, duel: &Duel) -> Option<Sample> {
        let text = fs::read_to_string(self.folder.join("sample")).ok()?;
        let mut words = text.split_ascii_whitespace();
        let cells = cells(duel).into_iter();
        let numbers: Option<Vec<i64>> = cells
            .map(|cell| cell.decode(&bytes(words.next()?)?))
            .collect();
        let numbers = numbers?;
        let (&[left, right, first, second], others) = numbers.split_first_chunk()?;
        let (playing, starts) = others.split_at_checked(usize::from(duel.playing.is_some()))?;
        let mut fight = duel.playing.iter().zip(playing);
        let mut starts = duel.starts.iter().zip(starts);
        Some(Sample {
            humans: duel.humans[0].holds(left)
                && duel.humans[1].holds(right)
                && fight.all(|(condition, number)| condition.holds(*number)),
            starts: starts.all(|(condition, number)| condition.holds(*number)),
            wins: [duel.wins[0].of(first), duel.wins[1].of(second)],
        })
    }

    pub fn say(&self, message: &[u8]) {
        if !message.is_empty() {
            // the match does not stop for a message
            drop(self.write("say", message));
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::versus::tests::DEFINITION;
    use crate::versus::Versus;

    #[test]
    fn a_game() {
        let folder = std::env::temp_dir().join(format!("es-versus-script-{}", std::process::id()));
        let duel = Versus::read(DEFINITION.as_bytes()).unwrap().duel.unwrap();
        let script = Script::open(&folder, &duel).unwrap();
        let cells = fs::read(folder.join("cells")).unwrap();
        assert_eq!(cells, b"fdb7 1\nfdb6 1\na868 1\na869 1\n");
        assert_eq!(script.versus(&duel), None);

        for (text, humans, wins) in [
            ("01 01 02 0a\n", true, [2, 10]),
            ("01 00 00 00", false, [0, 0]),
        ] {
            fs::write(folder.join("sample"), text).unwrap();
            let starts = true;
            assert_eq!(
                script.versus(&duel),
                Some(Sample {
                    humans,
                    starts,
                    wins
                })
            );
        }
        for wrong in ["", "01 01 02", "01 01 02 zz", "01 01 02 "] {
            fs::write(folder.join("sample"), wrong).unwrap();
            assert_eq!(script.versus(&duel), None, "{wrong}");
        }
        script.say(b"You win");
        assert_eq!(fs::read(folder.join("say")).unwrap(), b"You win");

        // nothing stays for the next match
        Script::open(&folder, &duel).unwrap();
        assert!(!folder.join("say").exists() && !folder.join("sample").exists());
        fs::remove_dir_all(folder).unwrap();
    }
}
