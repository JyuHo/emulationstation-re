//! Installs the bezels of The Bezel Project: those of the games that the user has, and the one of their system.

use crate::bezels::{address, index, is_ignored, is_picture, key, systems, Bezel, System};
use crate::case;
use crate::change::Changer;
use crate::disk::{self, to_path};
use crate::downloads::{Level, Web};
use crate::files::read_text;
use crate::hex;
use crate::md5::Md5;
use crate::path::{extension, file_name, parent, stem};
use crate::settings_page::{raw, tr, Label};
use std::collections::{BTreeMap, BTreeSet};
use std::fs;

const LISTS: &[u8] = b"https://updates.batocera.org/";
const MOST_FAILURES: usize = 10;

pub struct Folders<'a> {
    /// The lists that the user wrote, that win over the ones of the site
    pub own: &'a [u8],
    /// The last lists that were received
    pub cache: &'a [u8],
    /// Where the bezels go
    pub set: &'a [u8],
}

/// The games of a system
pub struct Games<'a> {
    pub folder: &'a [u8],
    /// With their point
    pub extensions: Vec<&'a [u8]>,
}

impl Games<'_> {
    fn has(&self, path: &[u8]) -> bool {
        let name = file_name(path);
        if is_ignored(name) || !disk::state(path).is_file {
            return false;
        }
        let extension = extension(name, true);
        let is = |extension: &[u8]| self.extensions.contains(&extension);
        self.extensions.is_empty() || is(extension) || is(&case::lower(extension))
    }
}

/// What to tell the user: a text to translate, then one that is not.
#[derive(Debug, PartialEq, Eq)]
pub struct Failure {
    pub label: Label,
    pub detail: Vec<u8>,
}

impl From<Label> for Failure {
    fn from(label: Label) -> Self {
        Self {
            label,
            detail: Vec::new(),
        }
    }
}

const NO_BEZELS: Label = tr("The Bezel Project has no bezels for this system");
const UNKNOWN: Label = tr("Unknown system");

pub struct Project<'a> {
    pub web: &'a mut dyn Web,
    pub disk: Changer<'a>,
    pub folders: Folders<'a>,
}

/// Receives a text to translate, then one that is not.
pub type Report<'a> = &'a mut dyn FnMut(Label, &[u8]);

fn exists(path: &[u8]) -> bool {
    disk::state(path).exists
}

fn is_same(file: &[u8], bezel: &Bezel) -> bool {
    let digest = Md5::of_file(to_path(file));
    digest.is_ok_and(|digest| hex(&digest).as_bytes() == bezel.md5)
}

impl Project<'_> {
    fn games_folder(&self, system: &[u8]) -> Vec<u8> {
        [self.folders.set, b"/games/", system].concat()
    }

    fn system_bezel(&self, system: &[u8]) -> Vec<u8> {
        [self.folders.set, b"/systems/", system, b".png"].concat()
    }

    fn warn(&mut self, address: &[u8], error: &[u8]) {
        let text = [b"TheBezelProject: cannot download ", address, b": ", error].concat();
        self.web.log(Level::Warning, &text);
    }

    /// The list of the user, else the one of the site. The last one is kept for when the site does not answer.
    fn read_list(&mut self, name: &[u8], address: &[u8]) -> Result<Vec<u8>, Vec<u8>> {
        let own = [self.folders.own, b"/", name].concat();
        if exists(&own) {
            return Ok(read_text(to_path(&own)));
        }
        let kept = [self.folders.cache, b"/", name].concat();
        match self.web.read(address) {
            Ok(list) => {
                // without this copy, only the next time offline is lost
                let _ = self.disk.create_folder(parent(&kept));
                let _ = fs::write(to_path(&kept), &list);
                self.disk.forget(&kept);
                Ok(list)
            }
            Err(error) => {
                self.warn(address, &error);
                let is_kept = exists(&kept);
                is_kept.then(|| read_text(to_path(&kept))).ok_or(error)
            }
        }
    }

    /// The list of the systems, with one at least
    fn read_systems(&mut self) -> Result<Vec<u8>, Failure> {
        let address = [LISTS, b"tbp_systems.txt"].concat();
        let list = self.read_list(b"tbp_systems.txt", &address);
        let list = list.map_err(failure)?;
        if systems(&list).next().is_none() {
            return Err(tr("The Bezel Project's systems list is empty").into());
        }
        Ok(list)
    }

    /// Gives the systems of the list that ES has too, and whether their bezels are installed.
    pub fn list(
        &mut self,
        known: &[&[u8]],
        mut add: impl FnMut(&System, bool),
    ) -> Result<(), Failure> {
        let list = self.read_systems()?;
        let mut seen = BTreeSet::new();
        for system in systems(&list) {
            if seen.insert(system.name) && known.contains(&system.name) {
                add(&system, exists(&self.games_folder(system.name)));
            }
        }
        Ok(())
    }

    /// A file that is not whole never takes the place of another.
    fn download(&mut self, address: &[u8], file: &[u8]) -> bool {
        let part = [file, b".part"].concat();
        let _ = self.disk.remove(&part);
        let result = self.web.save(address, &part, &mut |_| ());
        if result.is_ok() && exists(&part) {
            return self.disk.rename(&part, file, true).is_ok();
        }
        self.warn(address, &result.err().unwrap_or_default());
        let _ = self.disk.remove(&part);
        false
    }

    /// The games that have a bezel, with the name of their file
    fn wanted<'b>(&self, games: &Games, list: &'b [u8]) -> Vec<(Vec<u8>, Bezel<'b>)> {
        let mut bezels = BTreeMap::new();
        for bezel in index(list) {
            bezels.entry(key(bezel.file)).or_insert(bezel);
        }
        let mut names = BTreeSet::new();
        let mut wanted = Vec::new();
        disk::walk(games.folder, false, self.disk.cache, &mut |item| {
            let Some(bezel) = bezels.get(&key(file_name(&item.path))) else {
                return;
            };
            let name = stem(&item.path).to_vec();
            if games.has(&item.path) && names.insert(name.clone()) {
                wanted.push((name, bezel.clone()));
            }
        });
        wanted
    }

    /// Gives the number of games that have their own bezel. `games`: None if ES does not have the system.
    pub fn install(
        &mut self,
        name: &[u8],
        games: Option<&Games>,
        report: Report,
    ) -> Result<usize, Failure> {
        let list = self.read_systems()?;
        let system = systems(&list).find(|system| system.name == name);
        let system = system.ok_or(NO_BEZELS)?;
        let games = games.ok_or_else(|| Failure {
            label: UNKNOWN,
            detail: [b" ", name].concat(),
        })?;

        report(tr("Downloading the list of bezels"), b"");
        let file = [b"tbp_", name, b".txt"].concat();
        let list = self.read_list(&file, &[LISTS, b"thebezelproject/", &file].concat());
        let list = list.map_err(failure)?;
        if index(&list).next().is_none() {
            return Err(NO_BEZELS.into());
        }

        // if they cannot be created, the downloads fail
        let _ = self.disk.create_folder(&self.games_folder(name));
        let bezel = self.system_bezel(name);
        let _ = self.disk.create_folder(parent(&bezel));
        let mut has_bezel = exists(&bezel);
        if !has_bezel && is_picture(system.bezel) {
            let address = address(system.repository, None, system.bezel);
            has_bezel = self.download(&address, &bezel);
        }

        let wanted = self.wanted(games, &list);
        let failures = self.install_games(&system, &wanted, report)?;
        let text = format!(
            "{} games with a bezel, {failures} failed, system bezel {}",
            wanted.len(),
            if has_bezel { "present" } else { "missing" }
        );
        let text = [b"TheBezelProject: ", name, b": ", text.as_bytes()].concat();
        self.web.log(Level::Info, &text);
        if wanted.is_empty() && !has_bezel {
            return Err(tr("None of your games has a bezel").into());
        }
        Ok(wanted.len() - failures)
    }

    /// Gives how many downloads failed.
    fn install_games(
        &mut self,
        system: &System,
        wanted: &[(Vec<u8>, Bezel)],
        report: Report,
    ) -> Result<usize, Failure> {
        let folder = self.games_folder(system.name);
        // several games can have the same bezel: where it already is
        let mut found: BTreeMap<&[u8], Vec<u8>> = BTreeMap::new();
        let mut failures = 0;
        for (place, (name, bezel)) in wanted.iter().enumerate() {
            let text = format!("{}/{}  ", place + 1, wanted.len());
            report(raw(""), &[text.as_bytes(), name].concat());
            let file = [&folder[..], b"/", name, b".png"].concat();
            let is_there = is_same(&file, bezel)
                || match found.get(bezel.file) {
                    Some(other) => self.disk.copy(other, &file).is_ok(),
                    None => {
                        let folder = Some(system.folder);
                        self.download(&address(system.repository, folder, bezel.file), &file)
                    }
                };
            if is_there {
                found.entry(bezel.file).or_insert(file);
            } else {
                failures += 1;
            }
            if failures > MOST_FAILURES {
                return Err(tr("Too many downloads failed").into());
            }
        }
        Ok(failures)
    }

    /// Removes the bezels of a system. False if some are left.
    pub fn remove(&self, name: &[u8]) -> Result<bool, Failure> {
        if matches!(name, b"" | b"." | b"..") || name.contains(&b'/') {
            return Err(UNKNOWN.into());
        }
        let games = self.games_folder(name);
        self.disk.remove_all(&games);
        let _ = self.disk.remove(&self.system_bezel(name));
        Ok(!exists(&games))
    }
}

/// What the site answered, that is not translated
fn failure(detail: Vec<u8>) -> Failure {
    Failure {
        label: raw(""),
        detail,
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::downloads::Moved;
    use crate::os::path_bytes;

    /// A site with the lists, that has the picture of one game
    struct Site;

    impl Web for Site {
        fn read(&mut self, address: &[u8]) -> Result<Vec<u8>, Vec<u8>> {
            match address {
                b"https://updates.batocera.org/tbp_systems.txt" => {
                    Ok(b"snes https://github.com/x SNES\nnes https://github.com/y NES".to_vec())
                }
                b"https://updates.batocera.org/thebezelproject/tbp_snes.txt" => {
                    // the MD5 of "one"
                    Ok(b"f97c5d29941bfb1b2fdab0874906ab82 Mario.png\n\
                        b8a9f715dbb64fd5c56e7783c6820a61 Zelda.png"
                        .to_vec())
                }
                _ => Err(b"404".to_vec()),
            }
        }

        fn save(
            &mut self,
            address: &[u8],
            file: &[u8],
            _moved: &mut dyn FnMut(Moved),
        ) -> Result<(), Vec<u8>> {
            if !address.ends_with(b"/GameBezels/SNES/Mario.png") {
                return Err(b"404".to_vec());
            }
            fs::write(to_path(file), "one").map_err(|error| error.to_string().into_bytes())
        }

        fn log(&mut self, _level: Level, _text: &[u8]) {}
    }

    #[test]
    fn installs_and_removes() {
        let base = std::env::temp_dir().join(format!("es-bezels-{}", std::process::id()));
        let _ = fs::remove_dir_all(&base);
        fs::create_dir_all(base.join("roms")).unwrap();
        for game in [
            "Mario (USA).sfc",
            "Mario (Japan).SFC",
            "Zelda.sfc",
            "Mario.txt",
        ] {
            fs::write(base.join("roms").join(game), "").unwrap();
        }
        let at = |name: &str| path_bytes(&base.join(name)).into_owned();
        let (own, cache, set, roms) = (at("own"), at("cache"), at("set"), at("roms"));
        let mut site = Site;
        let mut project = Project {
            web: &mut site,
            disk: Changer { cache: None },
            folders: Folders {
                own: &own,
                cache: &cache,
                set: &set,
            },
        };
        let games = Games {
            folder: &roms,
            extensions: vec![b".sfc"],
        };
        let mut count = 0;
        let mut report = |_: Label, _: &[u8]| count += 1;
        assert_eq!(project.install(b"snes", Some(&games), &mut report), Ok(2));
        assert_eq!(count, 4);
        for game in ["Mario (USA)", "Mario (Japan)"] {
            let file = base.join("set/games/snes").join(format!("{game}.png"));
            assert_eq!(fs::read(file).unwrap(), b"one");
        }
        assert!(base.join("cache/tbp_snes.txt").exists());

        let mut found = Vec::new();
        let mut add = |system: &System, is_there| found.push((system.name.to_vec(), is_there));
        project.list(&[b"snes", b"gb"], &mut add).unwrap();
        assert_eq!(found, [(b"snes".to_vec(), true)]);

        let mut install = |name: &[u8], games| {
            let failure = project.install(name, games, &mut |_, _| ()).unwrap_err();
            (failure.label.text, failure.detail)
        };
        assert_eq!(
            install(b"snes", None),
            ("Unknown system", b" snes".to_vec())
        );
        assert_eq!(install(b"nes", Some(&games)), ("", b"404".to_vec()));
        assert_eq!(install(b"gb", Some(&games)), (NO_BEZELS.text, Vec::new()));

        assert_eq!(project.remove(b"snes"), Ok(true));
        assert!(!base.join("set/games/snes").exists() && base.join("roms").exists());
        for name in ["", ".", "..", "../games"] {
            assert!(project.remove(name.as_bytes()).is_err());
        }
        fs::remove_dir_all(&base).unwrap();
    }
}
