//! The saves and the saved states of a game of `RomM` on this device: finds them, puts the ones of the server in their
//! place, and keeps a copy of what is replaced or removed.

use crate::disk::{is_hidden, list, state, to_path, walk};
use crate::files::{info, read_bytes};
use crate::path::{combine, file_name, parent, stem};
use crate::romm::utc;
use crate::romm_account::Config;
use crate::romm_download::save_content_request;
use crate::romm_saves::{
    bank_core, battery_file_name, is_archive, is_battery_slot, is_foreign_copy, md5_file, members,
    pack, replaced, rule, state_file, state_screenshot, state_slot, state_slot_name, zip_hash,
    Rule, Save, BATTERY_SLOT,
};
use crate::romm_server::{Cancel, Client, Host, Query};
use crate::settings_page::{tr, Label};
use crate::state_config::{directory, state_rom_name};
use crate::state_layouts::Layout;
use crate::states::{Patterns, State};
use crate::zip::Archive;
use std::collections::BTreeMap;
use std::fs;

const UNREADABLE: Label = tr("UNABLE TO READ THE SAVE");
const NOT_BACKED_UP: Label = tr("UNABLE TO BACK UP THE SAVE");
const UNKNOWN_SLOT: Label = tr("UNKNOWN SAVE SLOT");
const STATE_NOT_WRITTEN: Label = tr("UNABLE TO WRITE THE SAVE STATE");
const NO_LOCATION: Label = tr("NO SAVE LOCATION FOR THIS GAME");
const NOT_WRITTEN: Label = tr("UNABLE TO WRITE THE SAVE");

/// Nothing, or what to tell the player.
pub(crate) type Done = Result<(), Vec<u8>>;

/// A game of this device that is on the server too, as ES knows it
#[derive(Clone, Debug, Default)]
pub struct Game {
    /// On the server
    pub number: i32,
    pub path: Vec<u8>,
    pub name: Vec<u8>,
    pub system: Vec<u8>,
    pub emulator: Vec<u8>,
    pub core: Vec<u8>,
    /// What `es_savestates.cfg` tells of the emulators of the system
    pub layouts: Vec<Layout>,
}

/// A save, or a saved state, that this device has
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Slot {
    /// `battery`, `state-1`, `state-auto`...
    pub name: Vec<u8>,
    /// For the server
    pub file_name: Vec<u8>,
    pub emulator: Vec<u8>,
    pub hash: String,
    pub updated_at: String,
    pub size: i64,
    /// All the files of a save, or the state and its screenshot
    pub files: Vec<Vec<u8>>,
}

impl Slot {
    fn is_battery(&self) -> bool {
        is_battery_slot(&self.name)
    }

    /// The screenshot of a state
    pub fn screenshot(&self) -> Option<&Vec<u8>> {
        self.files.get(1).filter(|_| !self.is_battery())
    }
}

/// Where the emulator puts the save of a game
struct Battery {
    folder: Vec<u8>,
    /// The name of its files, or of its folder
    stem: Vec<u8>,
    rule: Rule,
}

/// Where it puts its states
struct States {
    folder: Vec<u8>,
    layout: Layout,
    /// The name of the game in their names
    game: Vec<u8>,
}

/// Where the saves of a game are. At least one of both is known.
pub struct Place {
    pub game: Game,
    battery: Option<Battery>,
    states: Option<States>,
}

/// In seconds since 1970
fn modified(path: &[u8]) -> i64 {
    info(to_path(path)).map_or(0, |file| file.modified)
}

fn size(path: &[u8]) -> u64 {
    info(to_path(path)).map_or(0, |file| file.size)
}

/// The states of this emulator and core or, if there are none, of this emulator.
fn layout_of(game: &mut Game) -> Option<Layout> {
    let layouts = std::mem::take(&mut game.layouts);
    let is_emulator = |layout: &Layout| layout.emulator == game.emulator;
    let is_exact = |layout: &Layout| is_emulator(layout) && layout.core == game.core;
    let found = layouts.iter().rposition(is_exact);
    let found = found.or_else(|| layouts.iter().position(is_emulator))?;
    let layout = layouts.into_iter().nth(found)?;
    (!layout.file.is_empty()).then_some(layout)
}

impl Place {
    /// Nothing if ES does not know where the emulator of this game puts its saves.
    pub fn of(host: &dyn Host, mut game: Game) -> Option<Self> {
        if game.emulator.is_empty() {
            return None;
        }
        let saves = host.saves_folder();
        let battery = rule(&game.emulator).map(|rule| {
            let folder = replaced(rule.folder.as_bytes(), "{{system}}", &game.system);
            Battery {
                folder: combine(&saves, &folder),
                stem: stem(&game.path).to_vec(),
                rule,
            }
        });
        let states = layout_of(&mut game).map(|layout| States {
            folder: directory(
                &layout.directory,
                &game.system,
                &layout.emulator,
                &layout.core,
                &saves,
            ),
            game: state_rom_name(layout.without_extension, &game.path).to_vec(),
            layout,
        });
        (battery.is_some() || states.is_some()).then_some(Place {
            game,
            battery,
            states,
        })
    }

    /// Whether the emulator can have a save in this slot.
    pub fn can_hold(&self, slot: &[u8]) -> bool {
        crate::romm_saves::can_place_slot(slot, self.battery.is_some(), self.states.is_some())
    }

    /// The name of the emulator on the server, for the states: they only work with the same core.
    pub fn bank(&self) -> &[u8] {
        bank_core(&self.game.emulator, &self.game.core)
    }

    /// What this device has.
    pub fn slots(&self, host: &dyn Host) -> Result<Vec<Slot>, Vec<u8>> {
        let mut slots = Vec::new();
        if let Some(battery) = &self.battery {
            let files = battery.files();
            if !files.is_empty() {
                let slot = battery.slot(files).ok_or_else(|| {
                    let text = host.translate(UNREADABLE.text);
                    [&text[..], b" ", &self.game.path].concat()
                })?;
                slots.push(Slot {
                    emulator: self.game.emulator.clone(),
                    ..slot
                });
            }
        }
        if let Some(states) = &self.states {
            slots.extend(states.slots(self.bank()).into_values());
        }
        Ok(slots)
    }

    /// What the server gets for a slot. Nothing if it cannot be read: an empty save must not take the place of its one.
    pub fn content(&self, slot: &Slot) -> Option<Vec<u8>> {
        if slot.is_battery() {
            return self.battery.as_ref()?.content(&slot.files);
        }
        let file = slot.files.first()?;
        state(file).exists.then(|| read_bytes(to_path(file)))
    }

    /// Keeps a copy of a save that will be replaced or removed.
    pub fn back_up(&self, host: &dyn Host, slot: &Slot) -> Done {
        let is_there = |file: &&Vec<u8>| state(file).exists;
        let digits = |byte: &u8| byte.is_ascii_digit();
        let date: Vec<u8> = host.local_time().into_iter().filter(digits).collect();
        let (day, hour) = date.split_at(date.len().min(8));
        let folder = [
            &host.folder()[..],
            b"/save-backups/",
            &self.game.system,
            b"/",
            day,
            b"-",
            hour,
        ]
        .concat();
        for file in slot.files.iter().filter(is_there) {
            let copy = combine(&folder, file_name(file));
            if host.disk().copy(file, &copy).is_err() {
                let text = host.translate(NOT_BACKED_UP.text);
                return Err([&text[..], b" ", file].concat());
            }
        }
        Ok(())
    }

    /// Removes what the server removed.
    pub fn remove(&self, host: &dyn Host, slot: &Slot) -> Done {
        self.back_up(host, slot)?;
        for file in &slot.files {
            let _ = host.disk().remove(file);
        }
        Ok(())
    }

    /// Downloads a save next to its place, then puts it there: the one of this device stays until the new one is whole.
    pub fn download(&self, download: &Download, slot: &[u8], here: Option<&Slot>) -> Done {
        let host = download.client.host;
        let stop = |label: Label| host.translate(label.text);
        let (folder, waiting, state) = if is_battery_slot(slot) {
            let battery = self.battery.as_ref().ok_or_else(|| stop(NO_LOCATION))?;
            let name = [b".", &battery.stem[..], b".romm-part"].concat();
            let waiting = [&battery.folder[..], b"/", &name].concat();
            (&battery.folder[..], waiting, None)
        } else {
            let file = self.states.as_ref().and_then(|states| states.file(slot));
            let file = file.ok_or_else(|| [&stop(UNKNOWN_SLOT)[..], b" ", slot].concat())?;
            (&[][..], [&file[..], b".romm-part"].concat(), Some(file))
        };
        if let Some(here) = here {
            self.back_up(host, here)?;
        }
        let disk = host.disk();
        let _ = disk.create_folder(state.as_deref().map_or(folder, parent));
        let result = download.fetch(&waiting).and_then(|()| match &state {
            Some(file) => disk
                .rename(&waiting, file, true)
                .map_err(|_| stop(STATE_NOT_WRITTEN)),
            None => self
                .battery
                .as_ref()
                .and_then(|battery| battery.place(host, &waiting, download.file_name))
                .ok_or_else(|| stop(NOT_WRITTEN)),
        });
        let _ = disk.remove(&waiting);
        result
    }
}

/// A save of the server
pub struct Download<'a> {
    pub client: &'a Client<'a>,
    pub config: &'a Config,
    pub cancel: Cancel<'a>,
    pub session: i64,
    pub number: i64,
    pub file_name: &'a [u8],
}

impl Download<'_> {
    fn fetch(&self, file: &[u8]) -> Done {
        let device = &self.config.credentials.device_id;
        let query = Query {
            path: &save_content_request(self.number, device, self.session),
            file,
            ..Query::default()
        };
        let reply = self.client.ask(&query, self.cancel, None);
        self.client.host.disk().forget(file);
        if reply.is_ok() {
            Ok(())
        } else {
            Err(reply.detail())
        }
    }
}

impl Battery {
    fn save(&self) -> Save<'_> {
        let extensions = self.rule.extensions.iter();
        Save {
            stem: &self.stem,
            extensions: extensions.map(|text| text.as_bytes()).collect(),
            is_folder: self.rule.is_folder,
        }
    }

    /// The folder that the names of an archive are in
    fn root(&self) -> Vec<u8> {
        if self.rule.is_folder {
            combine(&self.folder, &self.stem)
        } else {
            self.folder.clone()
        }
    }

    /// The files of the save, sorted. An empty file is not a save, but it can be a part of one that is a folder.
    fn files(&self) -> Vec<Vec<u8>> {
        let mut files = Vec::new();
        if self.rule.is_folder {
            walk(&self.root(), false, None, &mut |item| {
                if !item.is_folder && !is_foreign_copy(file_name(&item.path)) {
                    files.push(item.path.clone());
                }
            });
        } else {
            for extension in self.rule.extensions {
                let file = combine(&self.folder, &[&self.stem, extension.as_bytes()].concat());
                if state(&file).is_file && size(&file) > 0 {
                    files.push(file);
                }
            }
        }
        files.sort_unstable();
        files
    }

    fn is_one_file(&self, files: &[Vec<u8>]) -> bool {
        files.len() == 1 && !self.rule.is_folder
    }

    fn content(&self, files: &[Vec<u8>]) -> Option<Vec<u8>> {
        if self.is_one_file(files) {
            let bytes = fs::read(to_path(&files[0])).ok()?;
            return (!bytes.is_empty()).then_some(bytes);
        }
        let files = members(&self.root(), files);
        let paths = files.iter().map(|(name, path)| (&name[..], to_path(path)));
        pack(paths.collect())
    }

    fn slot(&self, files: Vec<Vec<u8>>) -> Option<Slot> {
        let content = self.content(&files)?;
        let hash = if self.is_one_file(&files) {
            md5_file(&files[0])
        } else {
            zip_hash(members(&self.root(), &files))
        };
        let newest = files.iter().map(|file| modified(file)).max();
        Some(Slot {
            name: BATTERY_SLOT.to_vec(),
            file_name: battery_file_name(&files[0], files.len(), self.rule.is_folder, &self.stem),
            hash,
            updated_at: utc(newest.unwrap_or(0)),
            size: content.len().try_into().unwrap_or(i64::MAX),
            files,
            ..Slot::default()
        })
    }

    /// Puts a file of the server in its place. No name of an archive can leave the folder of the save.
    fn place(&self, host: &dyn Host, file: &[u8], server_name: &[u8]) -> Option<()> {
        let disk = host.disk();
        if !is_archive(server_name) {
            let name = self.save().single(server_name)?;
            let to = combine(&self.folder, &name);
            let is_there = state(file).exists; // to rename nothing is not an error
            return is_there.then(|| disk.rename(file, &to, true).ok())?;
        }
        let archive = Archive::open(to_path(file)).ok()?;
        let (save, root) = (self.save(), self.root());
        let _ = disk.create_folder(&root);
        for entry in archive.entries() {
            let Some(name) = save.member(&entry.name) else {
                continue;
            };
            let to = combine(&root, &name);
            let _ = disk.create_folder(parent(&to));
            let waiting = [&to[..], b".romm-part"].concat();
            let result = archive
                .extract(entry, to_path(&waiting))
                .and_then(|()| disk.rename(&waiting, &to, true));
            if result.is_err() {
                let _ = disk.remove(&waiting);
                return None;
            }
        }
        Some(())
    }
}

impl States {
    /// The states of the game, by the names of their slots.
    fn slots(&self, emulator: &[u8]) -> BTreeMap<Vec<u8>, Slot> {
        let layout = &self.layout;
        let (file, image) = if layout.autosave {
            (&layout.autosave_file[..], &layout.autosave_image[..])
        } else {
            (&b""[..], &b""[..])
        };
        let patterns = Patterns {
            file: &layout.file,
            image: &layout.image,
            autosave_file: file,
            autosave_image: image,
            rom_group: layout.rom_group,
            slot_group: layout.slot_group,
            extra_group: layout.extra_group,
        };
        let mut slots = BTreeMap::new();
        for item in list(&self.folder, None) {
            let name = file_name(&item.path);
            if item.is_folder || is_hidden(&item.path) || is_foreign_copy(name) {
                continue;
            }
            let Some(found) = State::read(&patterns, name) else {
                continue;
            };
            let size = size(&item.path);
            if found.game != self.game || size == 0 {
                continue;
            }
            let slot = match found.slot {
                Some(number @ 0..) => number.to_string(),
                _ => "auto".to_owned(),
            };
            let files = [Some(item.path.clone()), self.screenshot(&slot, &item.path)];
            let slot = Slot {
                name: state_slot(slot.as_bytes()),
                file_name: name.to_vec(),
                emulator: emulator.to_vec(),
                hash: md5_file(&item.path),
                updated_at: utc(modified(&item.path)),
                size: size.try_into().unwrap_or(i64::MAX),
                files: files.into_iter().flatten().collect(),
            };
            slots.insert(slot.name.clone(), slot);
        }
        slots
    }

    fn screenshot(&self, slot: &str, file: &[u8]) -> Option<Vec<u8>> {
        let layout = &self.layout;
        let image = state_screenshot(
            &self.folder,
            &layout.image,
            &layout.autosave_image,
            &layout.file,
            &layout.autosave_file,
            &self.game,
            slot.as_bytes(),
        );
        let other = [file, b".png"].concat();
        [image, other].into_iter().find(|file| state(file).exists)
    }

    /// The file for a slot of the server.
    fn file(&self, slot: &[u8]) -> Option<Vec<u8>> {
        let layout = &self.layout;
        let slot = state_slot_name(slot)?;
        let file = state_file(
            &self.folder,
            &layout.file,
            &layout.autosave_file,
            &self.game,
            slot,
        );
        (!file.is_empty()).then_some(file)
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::romm_saves::stored_zip;
    use crate::romm_server::fake::FakeHost;

    fn layout(core: &str, folder: &str) -> Layout {
        Layout {
            emulator: b"libretro".to_vec(),
            core: core.into(),
            directory: folder.into(),
            file: b"{{romfilename}}.state{{slot}}".to_vec(),
            autosave_file: b"{{romfilename}}.state.auto".to_vec(),
            autosave: true,
            ..Layout::default()
        }
    }

    fn place(host: &FakeHost, emulator: &str, name: &str, layouts: Vec<Layout>) -> Place {
        let game = Game {
            path: format!("/roms/{name}.zip").into(),
            system: b"snes".to_vec(),
            emulator: emulator.into(),
            core: b"genesisplusgx".to_vec(),
            layouts,
            ..Game::default()
        };
        Place::of(host, game).unwrap()
    }

    fn slots(host: &FakeHost, place: &Place) -> Vec<String> {
        let text = |bytes: &[u8]| String::from_utf8_lossy(bytes).replace(&*host.text_folder(), "");
        let describe = |slot: Slot| {
            let files: Vec<_> = slot.files.iter().map(|file| text(file)).collect();
            let (name, file) = (text(&slot.name), text(&slot.file_name));
            let emulator = text(&slot.emulator);
            format!("{name} {file} {emulator} {} {}", slot.size, files.join(" "))
        };
        let slots = place.slots(host).unwrap();
        slots.into_iter().map(describe).collect()
    }

    /// Downloads a save as the server would give it.
    fn get(host: &FakeHost, place: &Place, slot: &str, name: &str, body: &[u8]) -> Done {
        host.answer(200, "");
        host.answers.lock().unwrap().back_mut().unwrap().body = body.to_vec();
        let config = Config::load(host);
        let client = config.client(host);
        let download = Download {
            client: &client,
            config: &config,
            cancel: None,
            session: 0,
            number: 3,
            file_name: name.as_bytes(),
        };
        let here = place.slots(host)?;
        let here = here.iter().find(|here| here.name == slot.as_bytes());
        place.download(&download, slot.as_bytes(), here)
    }

    #[test]
    fn what_this_device_has() {
        let host = FakeHost::paired("save-slots", &[]);
        let unknown = Game {
            path: b"/roms/Game.zip".to_vec(),
            emulator: b"redream".to_vec(),
            ..Game::default()
        };
        assert!(Place::of(&host, unknown).is_none());
        assert!(Place::of(&host, Game::default()).is_none());

        // the last layout of this core, as before the port
        let layouts = ["other", "genesisplusgx", "genesisplusgx"];
        let folders = ["a", "b", "states/{{system}}"];
        let layouts = layouts.iter().zip(folders);
        let layouts = layouts.map(|(core, folder)| layout(core, folder)).collect();
        let game = place(&host, "libretro", "Game", layouts);
        assert!(game.can_hold(b"battery") && game.can_hold(b"state-1") && !game.can_hold(b"x"));
        assert!(slots(&host, &game).is_empty());

        host.write("saves/snes/Game.srm", "save");
        host.write("saves/snes/Game.sav", "");
        host.write("saves/snes/Other.srm", "other");
        host.write("saves/states/snes/Game.state", "zero");
        host.write("saves/states/snes/Game.state.png", "image");
        host.write("saves/states/snes/Game.state.auto", "auto");
        host.write("saves/states/snes/Game.state12", "");
        host.write("saves/states/snes/Game.state3.romm-part", "part");
        host.write("saves/states/snes/Other.state1", "other");
        assert_eq!(
            slots(&host, &game),
            [
                "battery Game.srm libretro 4 /saves/snes/Game.srm",
                "state-0 Game.state genesis_plus_gx 4 /saves/states/snes/Game.state /saves/states/snes/Game.state.png",
                "state-auto Game.state.auto genesis_plus_gx 4 /saves/states/snes/Game.state.auto",
            ]
        );
        let found = game.slots(&host).unwrap();
        assert_eq!(found[0].hash, "43781db5c40ecc39fd718685594f0956");
        assert!(found[0].updated_at.ends_with('Z') && found[0].screenshot().is_none());
        assert!(found[1].screenshot().is_some() && found[2].screenshot().is_none());
        assert_eq!(game.content(&found[1]).unwrap(), b"zero");

        // the server makes its hash from the files of the archive
        host.write("saves/snes/Game.rtc", "clock");
        let found = game.slots(&host).unwrap().remove(0);
        assert_eq!(
            (&found.file_name[..], found.files.len()),
            (&b"Game.zip"[..], 2)
        );
        let files = members(&host.path("saves/snes"), &found.files);
        assert_eq!(found.hash, zip_hash(files));
        let content = game.content(&found).unwrap();
        assert!(content.starts_with(b"PK") && found.size == content.len() as i64);

        // without them
        fs::remove_file(to_path(&found.files[0])).unwrap();
        assert!(game.content(&found).is_none());
        fs::remove_dir_all(&host.folder).unwrap();
    }

    #[test]
    fn a_save_that_is_a_folder() {
        let host = FakeHost::paired("save-folder", &[]);
        // Windows refuses the names that end with a dot
        let end = if cfg!(windows) { "x" } else { "..." };
        for name in ["Game", &format!("Game{end}"), "..Game"] {
            let game = place(&host, "mame", name, Vec::new());
            let file = format!("saves/mame/nvram/{name}/sub..{end}/nv{end}");
            host.write(&file, "nvram");
            host.write(&format!("saves/mame/nvram/{name}/empty"), "");
            host.write(&format!("saves/mame/nvram/{name}/x.tmp"), "left");
            let found = game.slots(&host).unwrap().remove(0);
            assert_eq!((found.files.len(), found.hash.len()), (2, 32));
            let content = game.content(&found).unwrap();
            host.write(&file, "changed");
            get(&host, &game, "battery", "save.zip", &content).unwrap();
            assert_eq!(read_bytes(to_path(&host.path(&file))), b"nvram");
        }
        assert!(!game_left(&host, "romm-part"));

        // never outside of the folder
        let game = place(&host, "mame", "Game", Vec::new());
        let names: [&[u8]; 3] = [b"../outside", b"/outside", b"inside"];
        let files: Vec<_> = names.iter().map(|name| (*name, b"bad".to_vec())).collect();
        let content = stored_zip(&files).unwrap();
        get(&host, &game, "battery", "save.zip", &content).unwrap();
        assert!(!game_left(&host, "outside") && game_left(&host, "Game/inside"));
        // this emulator has no save in one file
        let result = get(&host, &game, "battery", "save.srm", b"x");
        assert_eq!(result.unwrap_err(), b"unable to write the save");
        let result = get(&host, &game, "state-1", "x", b"x");
        assert_eq!(result.unwrap_err(), b"unknown save slot state-1");
        fs::remove_dir_all(&host.folder).unwrap();
    }

    fn game_left(host: &FakeHost, name: &str) -> bool {
        host.files("saves").iter().any(|file| file.contains(name))
    }

    #[test]
    fn what_comes_from_the_server() {
        let host = FakeHost::paired("save-download", &[]);
        let game = place(&host, "libretro", "Game", vec![layout("x", "states")]);
        get(&host, &game, "battery", "x.SRM", b"first").unwrap();
        get(&host, &game, "state-1", "x", b"state").unwrap();
        assert!(host.files("save-backups").is_empty());
        get(&host, &game, "battery", "strange", b"second").unwrap();
        get(&host, &game, "state-1", "x", b"new state").unwrap();
        get(&host, &game, "state-auto", "x", b"auto").unwrap();
        assert_eq!(
            host.files("saves"),
            [
                "saves/snes/Game.srm: second",
                "saves/states/Game.state.auto: auto",
                "saves/states/Game.state1: new state"
            ]
        );
        assert_eq!(
            host.files("save-backups"),
            [
                "save-backups/snes/20261231-100005/Game.srm: first",
                "save-backups/snes/20261231-100005/Game.state1: state",
            ]
        );
        assert_eq!(host.asked()[0], "/api/saves/3/content");

        // the old save stays when the new one is damaged, or does not come
        let files: [(&[u8], _); 2] = [(b"a.srm", b"third".to_vec()), (b"b.rtc", b"clock".to_vec())];
        let mut content = stored_zip(&files).unwrap();
        get(&host, &game, "battery", "x.zip", &content).unwrap();
        let place = content
            .windows(5)
            .position(|part| part == b"third")
            .unwrap();
        content[place] = b'T';
        for body in [&content[..], b"not an archive"] {
            let result = get(&host, &game, "battery", "x.zip", body);
            assert_eq!(result.unwrap_err(), b"unable to write the save");
        }
        host.answer(500, "broken");
        let found = game.slots(&host).unwrap();
        let config = Config::load(&host);
        let client = config.client(&host);
        let download = Download {
            client: &client,
            config: &config,
            cancel: None,
            session: 0,
            number: 3,
            file_name: b"x.srm",
        };
        let result = game.download(&download, b"battery", found.first());
        assert_eq!(result.unwrap_err(), b"broken");
        assert_eq!(
            host.files("saves/snes"),
            ["saves/snes/Game.rtc: clock", "saves/snes/Game.srm: third"]
        );

        // what the server removed
        game.remove(&host, &found[0]).unwrap();
        assert!(host.files("saves/snes").is_empty());
        fs::remove_dir_all(host.folder.join("save-backups")).unwrap();
        host.write("save-backups", "a file is there");
        assert_eq!(
            String::from_utf8(game.remove(&host, &found[1]).unwrap_err()).unwrap(),
            format!(
                "unable to back up the save {}/saves/states/Game.state1",
                host.text_folder()
            )
        );
        assert!(game_left(&host, "Game.state1"));
        fs::remove_dir_all(&host.folder).unwrap();
    }
}
