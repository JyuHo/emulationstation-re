//! The versions of the games (regions, revisions, clones of arcade games): which game is the parent of which, and the one
//! that the lists show for all of them.

use crate::game_flags;
use crate::game_name;
use crate::game_tree::{Id, GAME};
use crate::game_versions::{self, Listed};
use crate::language;
use crate::library::{Games, Services, SystemId};
use crate::metadata::Id as Field;
use crate::path;
use std::collections::HashMap;
use std::sync::PoisonError;

/// The parents that were found in a system
pub(crate) struct Versions {
    /// How many changes the library had
    changes: u32,
    parents: HashMap<Id, Id>,
    children: HashMap<Id, Vec<Id>>,
}

/// What tells the parent of a game
#[derive(Default)]
struct Clues {
    path: Vec<u8>,
    parent: Vec<u8>,
    clone_of: Vec<u8>,
    folder: Vec<u8>,
    extensions: Vec<Vec<u8>>,
}

impl<S: Services> Games<'_, S> {
    fn clues(&self, game: Id) -> Clues {
        let path = self.path(game);
        let parent = self.field(game, Field::ParentGame);
        let mut clues = Clues {
            path,
            parent,
            ..Clues::default()
        };
        let system = self.library.system_of(game);
        let is_arcade = self.library.system(system, |it| it.is_arcade);
        if !clues.parent.is_empty() || is_arcade != Some(true) {
            return clues;
        }
        clues.clone_of = self.services.clone_of(path::stem(&clues.path));
        if !clues.clone_of.is_empty() {
            let source = self.library.system_of(self.library.source(game));
            let found = self
                .library
                .system(source, |it| (it.start_path.clone(), it.extensions.clone()));
            (clues.folder, clues.extensions) = found.unwrap_or_default();
        }
        clues
    }

    fn find_versions(&self, root: Id, changes: u32) -> Versions {
        let games = self.library.read().tree.walk(root, GAME, true).all();
        let clues: Vec<Clues> = games.iter().map(|game| self.clues(*game)).collect();
        let clues = clues.iter().map(|clues| game_versions::Game {
            path: &clues.path,
            parent: &clues.parent,
            clone_of: &clues.clone_of,
            folder: &clues.folder,
            extensions: clues.extensions.iter().map(Vec::as_slice).collect(),
        });
        let places = game_versions::parents(&clues.collect::<Vec<_>>());

        let mut versions = Versions {
            changes,
            parents: HashMap::new(),
            children: HashMap::new(),
        };
        for (game, place) in games.iter().zip(places) {
            if let Some(parent) = place.map(|place| games[place]) {
                versions.parents.insert(*game, parent);
                versions.children.entry(parent).or_default().push(*game);
            }
        }
        versions
    }

    /// Reads the versions of the games of the system that shows this one, if they are grouped.
    fn versions<R>(&self, game: Id, read: impl FnOnce(&Versions) -> Option<R>) -> Option<R> {
        if !self.services.groups_versions() {
            return None;
        }
        let system: SystemId = self.library.system_of(game)?;
        let root = self.library.system(Some(system), |it| it.root)??;
        // the library can change during the search: what it finds is then searched again the next time
        let changes = self.library.changes();
        let mut known = self
            .library
            .versions
            .lock()
            .unwrap_or_else(PoisonError::into_inner);
        let is_right = known.get(&system).is_some_and(|it| it.changes == changes);
        if !is_right {
            known.insert(system, self.find_versions(root, changes));
        }
        read(known.get(&system)?)
    }

    pub fn parent_game(&self, game: Id) -> Option<Id> {
        self.versions(game, |it| it.parents.get(&game).copied())
    }

    /// The versions that have this game as their parent, in the order of the folders
    pub fn child_games(&self, game: Id) -> Vec<Id> {
        let children = self.versions(game, |it| it.children.get(&game).cloned());
        children.unwrap_or_default()
    }

    /// The game whose medias can stand for the missing ones
    pub fn media_parent(&self, game: Id) -> Option<Id> {
        let is_game = self.library.kind(game) == GAME;
        is_game
            .then(|| self.parent_game(self.library.source(game)))
            .flatten()
    }

    /// The parent of the group of a game, that can be the game itself
    pub fn group_parent(&self, game: Id) -> Id {
        let source = self.library.source(game);
        self.parent_game(source).unwrap_or(source)
    }

    /// The version that the player chose, or the parent. Nothing for a game without versions.
    fn chosen(&self, parent: Id) -> Option<Id> {
        let children = self.child_games(parent);
        if children.is_empty() {
            return None;
        }
        let path = self.field(parent, Field::DefaultVersion);
        let mut children = children.into_iter();
        let chosen = children.find(|child| !path.is_empty() && self.path(*child) == path);
        Some(chosen.unwrap_or(parent))
    }

    /// Whether a list shows this game for its group: it is the parent, or the version that the player chose.
    pub fn has_versions(&self, game: Id) -> bool {
        if self.library.kind(game) != GAME {
            return false;
        }
        let source = self.library.source(game);
        let parent = self.group_parent(game);
        let chosen = self.chosen(parent);
        chosen.is_some_and(|chosen| source == parent || source == chosen)
    }

    /// The version that starts, for the game that a list shows
    pub fn default_version(&self, game: Id) -> Id {
        if !self.has_versions(game) {
            return game;
        }
        let chosen = self.chosen(self.group_parent(game));
        let is_other = |chosen: &Id| *chosen != self.library.source(game);
        chosen.filter(is_other).unwrap_or(game)
    }

    /// Nothing chooses the parent.
    pub fn set_default_version(&self, game: Id, version: Option<Id>) {
        let parent = self.group_parent(game);
        let source = version.map(|version| self.library.source(version));
        let source = source.filter(|source| *source != parent);
        let path = source.map_or(Vec::new(), |source| self.path(source));
        if self.field(parent, Field::DefaultVersion) != path {
            if let Some(fields) = self.library.fields(parent) {
                fields.set(Field::DefaultVersion, &path, self.services.home());
            }
        }
    }

    /// Whether ES asks for a version each time that a game starts
    pub fn asks_version(&self, game: Id) -> bool {
        let system = self.library.system_of(self.library.source(game));
        let name = self.library.system(system, |it| it.name.clone());
        name.is_some_and(|name| self.services.asks_version(&name))
    }

    /// Whether what the cursor is on stands for this game
    pub fn is_entry_of(&self, cursor: Id, game: Id) -> bool {
        self.library.source(cursor) == self.library.source(game)
            || self.has_versions(cursor) && self.group_parent(cursor) == self.group_parent(game)
    }

    /// The parent and its versions. The one that the player chose comes first, so that a single press takes it.
    pub fn versions_of(&self, game: Id) -> Vec<Id> {
        let parent = self.group_parent(game);
        let mut versions = vec![parent];
        versions.extend(self.child_games(parent));
        let chosen = self.library.source(self.default_version(parent));
        if let Some(place) = versions.iter().position(|version| *version == chosen) {
            versions[..=place].rotate_right(1);
        }
        versions
    }

    /// The extensions of the games that can be the parent of this one
    pub fn parent_extensions(&self, game: Id) -> Vec<Vec<u8>> {
        let system = self.library.system_of(self.library.source(game));
        let extensions = self.library.system(system, |it| it.extensions.clone());
        extensions.unwrap_or_default()
    }

    /// The name of a version in its menu
    pub fn label(&self, version: Id) -> Vec<u8> {
        let name = self.field(version, Field::Name);
        if name.is_empty() {
            self.display_name(version)
        } else {
            name
        }
    }

    /// What the menu of the versions shows of one: favorite, flag, states and achievements
    pub fn badges(&self, version: Id) -> Vec<u8> {
        let field = |id| self.field(version, id);
        let mut badges = Vec::new();
        if game_flags::is_favorite(&field(Field::Favorite)) {
            badges.push("\u{F006}".to_owned());
        }

        self.services.detect_language(version);
        let language = self.services.language();
        let (spoken, region) = (field(Field::Language), field(Field::Region));
        badges.push(game_name::flag(&language::flag(
            &spoken, &region, &language,
        )));

        if self.services.has_states(version) {
            badges.push("\u{F0C7}".to_owned());
        }
        let system = self.library.system_of(self.library.source(version));
        if game_flags::has_cheevos(&field(Field::CheevosId))
            && system.is_some_and(|system| self.services.has_achievements(system))
        {
            badges.push("\u{F091}".to_owned());
        }
        badges.retain(|badge| !badge.is_empty());
        badges.join("  ").into_bytes()
    }

    /// The games of a list that another version stands for
    pub fn hidden_versions(&self, items: &[Id], is_collection: bool) -> Vec<Id> {
        if !self.services.groups_versions() {
            return Vec::new();
        }
        let mut versions = Vec::new();
        let mut listed = Vec::new();
        let mut defaults: HashMap<Id, Id> = HashMap::new();
        for item in items {
            if self.library.kind(*item) != GAME {
                continue;
            }
            let source = self.library.source(*item);
            let parent = self.group_parent(source);
            if parent == source && self.child_games(source).is_empty() {
                continue;
            }
            let default = defaults
                .entry(parent)
                .or_insert_with(|| self.library.source(self.default_version(parent)));
            versions.push(source);
            listed.push(Listed {
                version: source.number(),
                parent: parent.number(),
                default: default.number(),
            });
        }
        let are_hidden = game_versions::hidden(&listed, is_collection);
        let versions = versions.into_iter().zip(are_hidden);
        let hidden = versions.filter_map(|(version, is_hidden)| is_hidden.then_some(version));
        hidden.collect()
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::game_tree::FOLDER;
    use crate::library::tests::Shown;
    use crate::library::System;

    /// A system with a game, its two versions and a game that has none
    fn kart() -> (Shown, (SystemId, Id), [Id; 4]) {
        let shown = Shown::default();
        let snes = shown.system("snes");
        let games = ["usa.zip", "eur.zip", "jap.zip", "zelda.zip"].map(|it| shown.game(snes, it));
        shown.set(games[1], Field::ParentGame, "/r/snes/usa.zip");
        shown.set(games[2], Field::ParentGame, "/r/snes/usa.zip");
        (shown, snes, games)
    }

    #[test]
    fn a_group_is_shown_by_the_version_that_the_player_chose() {
        let (shown, _, [usa, eur, jap, zelda]) = kart();
        let games = shown.games();
        assert_eq!(games.parent_game(eur), Some(usa));
        assert_eq!(games.parent_game(usa), None);
        assert_eq!(games.child_games(usa), [eur, jap]);
        assert_eq!(
            (games.group_parent(jap), games.group_parent(zelda)),
            (usa, zelda)
        );
        assert!(games.has_versions(usa) && !games.has_versions(eur) && !games.has_versions(zelda));
        assert_eq!(games.default_version(usa), usa);
        assert_eq!(games.versions_of(eur), [usa, eur, jap]);

        games.set_default_version(eur, Some(jap));
        assert_eq!(games.field(usa, Field::DefaultVersion), b"/r/snes/jap.zip");
        assert!(games.has_versions(usa) && games.has_versions(jap) && !games.has_versions(eur));
        assert_eq!(games.default_version(usa), jap);
        assert_eq!(games.default_version(jap), jap);
        assert_eq!(games.default_version(eur), eur);
        assert_eq!(games.versions_of(usa), [jap, usa, eur]);
        assert!(games.is_entry_of(jap, eur) && games.is_entry_of(eur, eur));
        assert!(!games.is_entry_of(eur, jap) && !games.is_entry_of(jap, zelda));

        games.set_default_version(jap, Some(usa));
        assert_eq!(games.field(usa, Field::DefaultVersion), b"");
        games.set_default_version(jap, Some(eur));
        games.set_default_version(jap, None);
        assert_eq!(games.field(usa, Field::DefaultVersion), b"");
    }

    #[test]
    fn the_parents_are_searched_again_after_a_change() {
        let (mut shown, snes, [usa, eur, jap, zelda]) = kart();
        assert_eq!(shown.games().parent_game(eur), Some(usa));
        shown.set(eur, Field::ParentGame, "");
        assert_eq!(shown.games().parent_game(eur), None);
        assert_eq!(shown.games().child_games(usa), [jap]);

        shown.library.write().tree.remove(usa);
        assert_eq!(shown.games().parent_game(jap), Some(usa));
        shown.library.forget_versions();
        assert_eq!(shown.games().parent_game(jap), None);

        shown.set(jap, Field::ParentGame, "/r/snes/zelda.zip");
        assert_eq!(shown.games().parent_game(jap), Some(zelda));
        shown.is_alone = true;
        assert_eq!(shown.games().parent_game(jap), None);
        assert!(shown.games().child_games(zelda).is_empty());
        shown.is_alone = false;
        shown.library.remove_system(snes.0);
        assert_eq!(shown.games().parent_game(jap), None);
    }

    #[test]
    fn a_collection_has_the_versions_of_the_system() {
        let (shown, _, [usa, eur, jap, zelda]) = kart();
        let all = shown.system("all");
        let copies = [jap, eur, zelda, usa].map(|game| shown.copy(all, game));
        let games = shown.games();
        assert_eq!(games.media_parent(copies[0]), Some(usa));
        assert_eq!(games.media_parent(all.1), None);
        assert_eq!(games.group_parent(copies[1]), usa);
        assert!(games.has_versions(copies[3]) && !games.has_versions(copies[1]));
        games.set_default_version(copies[3], Some(copies[0]));
        assert_eq!(games.default_version(copies[3]), jap);
        assert_eq!(games.default_version(copies[0]), copies[0]);
        assert!(games.is_entry_of(copies[0], usa));

        assert_eq!(games.hidden_versions(&copies, true), [eur, usa]);
        assert_eq!(games.hidden_versions(&copies[1..3], true), []);
        assert_eq!(games.hidden_versions(&copies[1..3], false), [eur]);
        assert_eq!(games.hidden_versions(&[all.1, zelda], false), []);

        shown.set(jap, Field::ParentGame, "");
        games.set_default_version(usa, Some(eur));
        assert_eq!(games.hidden_versions(&[usa, eur], false), [usa]);
    }

    #[test]
    fn the_clones_of_arcade_games() {
        let mut shown = Shown::default();
        let mame = shown.add(System {
            name: b"mame".to_vec(),
            start_path: b"/r/mame".to_vec(),
            extensions: vec![b".zip".to_vec(), b".7z".to_vec()],
            is_arcade: true,
            ..System::default()
        });
        let snes = shown.system("snes");
        let [sf2, sf2ce, given] =
            ["sf2.7z", "sf2ce.zip", "given.zip"].map(|it| shown.game(mame, it));
        let other = shown.game(snes, "sf2ce.zip");
        shown.game(snes, "sf2.zip");
        shown.clones = ["sf2ce", "given"]
            .map(|it| (it.into(), b"sf2".to_vec()))
            .into();
        shown.set(given, Field::ParentGame, "/r/mame/gone.zip");
        let games = shown.games();
        assert_eq!(games.parent_game(sf2ce), Some(sf2));
        assert_eq!(games.parent_game(given), None);
        assert_eq!(games.parent_game(other), None);
        assert_eq!(
            games.parent_extensions(shown.copy(snes, sf2)),
            [&b".zip"[..], b".7z"]
        );
    }

    #[test]
    fn what_the_menu_shows_of_a_version() {
        let (mut shown, snes, [usa, eur, ..]) = kart();
        shown.set(usa, Field::Name, "");
        assert_eq!(shown.games().label(usa), b"usa");
        assert_eq!(shown.games().label(eur), b"eur.zip");

        for (id, value) in [
            (Field::Favorite, "true"),
            (Field::Language, "fr"),
            (Field::Region, "eu"),
            (Field::CheevosId, "42"),
        ] {
            shown.set(eur, id, value);
        }
        let badges = |shown: &Shown, game| String::from_utf8(shown.games().badges(game)).unwrap();
        assert_eq!(badges(&shown, eur), "\u{F006}  \u{F307}");
        assert_eq!(*shown.detected.borrow(), [eur]);
        shown.with_states = vec![eur];
        shown.with_achievements = vec![snes.0];
        assert_eq!(
            badges(&shown, eur),
            "\u{F006}  \u{F307}  \u{F0C7}  \u{F091}"
        );
        assert!(!badges(&shown, usa).contains(['\u{F006}', '\u{F0C7}', '\u{F091}']));

        shown.asking = b"snes".to_vec();
        assert!(shown.games().asks_version(eur));
        shown.asking = b"gb".to_vec();
        assert!(!shown.games().asks_version(eur));
    }

    #[test]
    fn a_folder_has_no_versions() {
        let (shown, snes, [usa, ..]) = kart();
        let folder = shown.entry(snes.0, Some(snes.1), FOLDER, b"/r/snes/f");
        shown.set(folder, Field::ParentGame, "/r/snes/usa.zip");
        assert!(!shown.games().has_versions(folder));
        assert_eq!(shown.games().media_parent(folder), None);
        assert_eq!(shown.games().child_games(usa).len(), 2);
    }
}
