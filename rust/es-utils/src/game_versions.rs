//! The versions of a game (regions, revisions, hacks, clones of arcade games), that the lists show as one game.

use std::collections::HashMap;

/// A game of a system, with what tells its parent.
#[derive(Default)]
pub struct Game<'a> {
    pub path: &'a [u8],
    /// The path that the user or the list of games gives. Empty if there is none.
    pub parent: &'a [u8],
    /// Of an arcade game, without folder nor extension.
    pub clone_of: &'a [u8],
    /// Of the system of an arcade game: a list can have the games of several systems.
    pub folder: &'a [u8],
    pub extensions: Vec<&'a [u8]>,
}

/// The place in the list of the parent of each game. A parent that is given but is not found counts: the arcade games
/// are only looked at without it.
pub fn parents(games: &[Game]) -> Vec<Option<usize>> {
    let mut places = HashMap::with_capacity(games.len());
    for (place, game) in games.iter().enumerate() {
        places.entry(game.path).or_insert(place);
    }
    let find = |game: &Game| match (game.parent, game.clone_of) {
        (b"", b"") => None,
        (b"", name) => game.extensions.iter().find_map(|extension| {
            let path = [game.folder, b"/", name, extension].concat();
            places.get(&path[..]).copied()
        }),
        (parent, _) => places.get(parent).copied(),
    };
    let games = games.iter().enumerate();
    games
        .map(|(place, game)| find(game).filter(|parent| *parent != place))
        .collect()
}

/// A game in a list, with the numbers of the games of its group.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct Listed {
    pub version: usize,
    pub parent: usize,
    /// The version that the user prefers, or the parent.
    pub default: usize,
}

/// Which games of a list are hidden, since another one stands for their group: the default version if it is there,
/// else the parent. The list of a system hides the versions that are not with their parent, as its folder shows the
/// group. A collection shows the first of them, as it can have any of them.
pub fn hidden(list: &[Listed], is_collection: bool) -> Vec<bool> {
    #[derive(Clone, Copy)]
    struct Group {
        first: usize,
        has_parent: bool,
        has_default: bool,
    }
    let mut groups: HashMap<usize, Group> = HashMap::new();
    for game in list {
        let group = groups.entry(game.parent).or_insert(Group {
            first: game.version,
            has_parent: false,
            has_default: false,
        });
        group.has_parent |= game.version == game.parent;
        group.has_default |= game.version == game.default;
    }
    let is_hidden = |game: &Listed| {
        let group = groups[&game.parent];
        let shown = if group.has_default && (is_collection || group.has_parent) {
            Some(game.default)
        } else if group.has_parent {
            Some(game.parent)
        } else {
            is_collection.then_some(group.first)
        };
        shown != Some(game.version)
    };
    list.iter().map(is_hidden).collect()
}

#[cfg(test)]
mod tests {
    use super::*;

    fn game<'a>(path: &'a str, parent: &'a str, clone_of: &'a str) -> Game<'a> {
        Game {
            path: path.as_bytes(),
            parent: parent.as_bytes(),
            clone_of: clone_of.as_bytes(),
            folder: b"/r",
            extensions: vec![b".zip", b".7z"],
        }
    }

    #[test]
    fn parent_of_each_game() {
        let games = [
            game("/r/sf2.7z", "", ""),
            game("/r/sf2ce.zip", "", "sf2"),
            game("/r/hack.zip", "/r/sf2ce.zip", "sf2"),
            game("/r/lost.zip", "/r/other.zip", "sf2"),
            game("/r/self.zip", "/r/self.zip", ""),
            game("/r/alone.zip", "", "missing"),
        ];
        let found = parents(&games);
        assert_eq!(found, [None, Some(0), Some(1), None, None, None]);
    }

    #[test]
    fn one_game_for_each_group() {
        let listed = |version, default| Listed {
            version,
            parent: 1,
            default,
        };
        let all = [listed(1, 3), listed(2, 3), listed(3, 3)];
        assert_eq!(hidden(&all, false), [true, true, false]);
        // the default version is not in the list
        assert_eq!(hidden(&all[..2], false), [false, true]);
        // the parent is not in the list
        assert_eq!(hidden(&all[1..], false), [true, true]);
        assert_eq!(hidden(&all[1..], true), [true, false]);
        let others = [listed(2, 1), listed(3, 1)];
        assert_eq!(hidden(&others, true), [false, true]);
        assert_eq!(hidden(&others, false), [true, true]);
    }
}
