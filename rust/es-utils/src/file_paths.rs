//! The path and the names of a game. Bytes are kept as they are: a name can be empty, or not be UTF-8.

use crate::game_tree::{Id, GAME};
use crate::library::{Games, Services, System, SystemId};
use crate::metadata::Id as Field;
use crate::path;

impl<S: Services> Games<'_, S> {
    /// Its own path, or else the folder of the games of its system
    pub fn path(&self, game: Id) -> Vec<u8> {
        let own = self.library.read().tree.path(game).to_vec();
        if !own.is_empty() {
            return own;
        }
        let system = self.library.system_of(self.library.source(game));
        let folder = self.library.system(system, |it| it.start_path.clone());
        folder.unwrap_or_default()
    }

    /// The name of its file without the extension, that arcade games have translated
    pub fn display_name(&self, game: Id) -> Vec<u8> {
        let path = self.path(game);
        let stem = path::stem(&path);
        let system = self.library.system_of(self.library.source(game));
        if self.library.system(system, |it| it.is_arcade) == Some(true) {
            self.services.arcade_name(stem)
        } else {
            stem.to_vec()
        }
    }

    /// The name that the lists show
    pub fn name(&self, game: Id) -> Vec<u8> {
        let source = self.library.source(game);
        match self.library.system_of(source) {
            Some(system) if self.services.shows_file_names(system) => self.display_name(source),
            _ => self.field(source, Field::Name),
        }
    }

    /// A field of the game, with the whole path of a file
    pub fn field(&self, game: Id, id: Field) -> Vec<u8> {
        let state = self.library.state(game);
        state.map_or(Vec::new(), |state| state.whole(id, self.services))
    }

    fn system_name(&self, system: Option<SystemId>) -> Vec<u8> {
        let name = self.library.system(system, |it| it.name.clone());
        name.unwrap_or_default()
    }

    /// The name of a game in the settings: `<system>["<file>"]`, without `=` nor `#` in the name of the file
    pub fn configuration_name(&self, game: Id) -> Vec<u8> {
        let path = self.path(game);
        let mut file = path::file_name(&path).to_vec();
        file.retain(|byte| !matches!(byte, b'=' | b'#'));
        let system = self.library.system_of(self.library.source(game));
        [&self.system_name(system), &b"[\""[..], &file, b"\"]"].concat()
    }

    /// The names of the folders that lead to a game, from the one of its system. Those of a folder have its own name too
    pub fn breadcrumb(&self, game: Id) -> Vec<u8> {
        let parent = |id| self.library.read().tree.parent(id);
        let root = |system| self.library.system(system, |it: &System| it.root).flatten();
        let group = |system| self.services.group(system);

        let system = self.library.system_of(game);
        let top = root(system.and_then(group).or(system));
        let top = top.and_then(|top| root(self.library.system_of(top)));
        let collections = self.services.collections_name();

        let mut names: Vec<Vec<u8>> = Vec::new();
        let is_game = self.library.kind(game) == GAME;
        let mut folder = if is_game { parent(game) } else { Some(game) };
        while let Some(current) = folder {
            let Some(system) = self.library.system_of(current) else {
                break;
            };
            let is_collection = self.library.system(Some(system), |it| it.is_collection);
            if Some(current) == top && is_collection != Some(true) {
                break;
            }
            let name = self.system_name(Some(system));
            if name == collections {
                break;
            }
            // the folder that shows a system in its group
            let is_shown = || group(system).is_some_and(|it| parent(current) == root(Some(it)));
            if self.services.is_in_group(system) && name != b"windows_installers" && is_shown() {
                break;
            }
            names.push(self.name(current));
            folder = parent(current);
        }
        join(names.iter().rev())
    }
}

/// An empty name at the start has no separator.
fn join<'a>(names: impl Iterator<Item = &'a Vec<u8>>) -> Vec<u8> {
    let mut text = Vec::new();
    for name in names {
        if !text.is_empty() {
            text.extend_from_slice(b" > ");
        }
        text.extend_from_slice(name);
    }
    text
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::game_tree::FOLDER;
    use crate::library::tests::Shown;

    fn folder(shown: &Shown, system: SystemId, parent: Id, name: &[u8]) -> Id {
        let id = shown.entry(system, Some(parent), FOLDER, b"/f");
        let fields = shown.library.fields(id).unwrap();
        fields.set(Field::Name, name, b"");
        id
    }

    #[test]
    fn the_folders_that_lead_to_a_game() {
        let shown = Shown::default();
        let snes = shown.system("snes");
        let action = folder(&shown, snes.0, snes.1, b"Action");
        let deep = folder(&shown, snes.0, action, b"a\0\xff");
        let game = shown.game((snes.0, deep), "a.zip");
        let games = shown.games();
        assert_eq!(games.breadcrumb(snes.1), b"");
        assert_eq!(games.breadcrumb(action), b"Action");
        assert_eq!(games.breadcrumb(deep), b"Action > a\0\xff");
        assert_eq!(games.breadcrumb(game), b"Action > a\0\xff");

        let unnamed = folder(&shown, snes.0, snes.1, b"");
        let inside = folder(&shown, snes.0, unnamed, b"b");
        let last = folder(&shown, snes.0, inside, b"");
        assert_eq!(games.breadcrumb(last), b"b > ");
    }

    #[test]
    fn a_group_is_not_in_the_folders() {
        let mut shown = Shown::default();
        let (arcade, mame) = (shown.system("arcade"), shown.system("mame"));
        let windows = shown.system("windows_installers");
        shown.groups = [(mame.0, arcade.0), (windows.0, arcade.0)].into();
        let shows = folder(&shown, mame.0, arcade.1, b"mame");
        let inside = folder(&shown, mame.0, shows, b"old");
        let installers = folder(&shown, windows.0, arcade.1, b"installers");
        let games = shown.games();
        assert_eq!(games.breadcrumb(shows), b"");
        assert_eq!(games.breadcrumb(inside), b"old");
        assert_eq!(games.breadcrumb(installers), b"installers");
    }

    #[test]
    fn a_collection_shows_its_folder() {
        let shown = Shown::default();
        let snes = shown.system("snes");
        let all = shown.add(System {
            name: b"all".to_vec(),
            is_collection: true,
            ..System::default()
        });
        shown.set(all.1, Field::Name, "All games");
        let copy = shown.copy(all, shown.game(snes, "a.zip"));
        assert_eq!(shown.games().breadcrumb(copy), b"All games");

        let bundle = shown.add(System {
            name: b"collections".to_vec(),
            is_collection: true,
            ..System::default()
        });
        let mine = folder(&shown, all.0, bundle.1, b"Mine");
        assert_eq!(shown.games().breadcrumb(mine), b"Mine");
    }

    #[test]
    fn names() {
        let mut shown = Shown::default();
        let (snes, mame) = (
            shown.system("snes"),
            shown.add(System {
                name: b"mame".to_vec(),
                start_path: b"/r/mame".to_vec(),
                is_arcade: true,
                ..System::default()
            }),
        );
        let game = shown.game(snes, "a=b#c (USA).zip");
        let rom = shown.game(mame, "kof98.zip");
        let copy = shown.copy(snes, rom);
        shown.set(game, Field::Name, "Mine");
        let games = shown.games();
        assert_eq!(games.configuration_name(game), b"snes[\"abc (USA).zip\"]");
        assert_eq!(games.configuration_name(copy), b"mame[\"kof98.zip\"]");
        assert_eq!(games.display_name(game), b"a=b#c (USA)");
        assert_eq!(games.display_name(copy), b"MAME:kof98");
        assert_eq!(games.name(game), b"Mine");
        assert_eq!(games.name(copy), b"kof98.zip");

        shown.file_names = vec![snes.0];
        assert_eq!(shown.games().name(game), b"a=b#c (USA)");
        assert_eq!(shown.games().name(copy), b"kof98.zip");
        shown.file_names = vec![mame.0];
        assert_eq!(shown.games().name(copy), b"MAME:kof98");
    }

    #[test]
    fn a_game_without_a_path_has_the_one_of_its_system() {
        let shown = Shown::default();
        let (snes, gb) = (shown.system("snes"), shown.system("gb"));
        let empty = shown.entry(snes.0, Some(snes.1), GAME, b"");
        assert_eq!(shown.games().path(empty), b"/r/snes");
        let copy = shown.copy(gb, empty);
        assert_eq!(shown.games().path(copy), b"/r/snes");
        shown.library.remove_system(snes.0);
        assert_eq!(shown.games().path(empty), b"");
        assert_eq!(shown.games().configuration_name(empty), b"[\"\"]");
    }
}
