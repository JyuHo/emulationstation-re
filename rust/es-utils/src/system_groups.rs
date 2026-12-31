//! The systems between them: their groups, the one that comes after another, and what the games of a system add up to.

use crate::compare::compare_ignore_case;
use crate::numbers::to_integer;
use std::collections::{BTreeMap, BTreeSet};

/// A system, for the groups.
#[derive(Clone, Copy, Debug)]
pub struct Member<'a> {
    pub name: &'a [u8],
    /// The system that shows its games, or nothing.
    pub group: &'a [u8],
    pub is_collection: bool,
    /// It shows the games of others.
    pub is_group: bool,
    /// The user does not want it in its group, or does not want this group.
    pub is_ungrouped: bool,
}

/// A system that shows the games of others.
#[derive(Debug, PartialEq, Eq)]
pub struct Group<'a> {
    pub name: &'a [u8],
    /// Its place, if it already is one of the systems.
    pub place: Option<usize>,
    /// Its systems are then on their own.
    pub is_hidden: bool,
    pub systems: Vec<usize>,
}

/// What to do of the systems, by their places.
#[derive(Debug, Default, PartialEq, Eq)]
pub struct Groups<'a> {
    /// Those that are in the group of their own name: they are in none.
    pub parents: Vec<usize>,
    /// The only one of its group, that does not need it.
    pub alone: Vec<usize>,
    /// In the order of their names.
    pub groups: Vec<Group<'a>>,
}

/// `hidden`: the names of the systems that the user hides.
pub fn groups<'a>(systems: &[Member<'a>], hidden: &[&[u8]], hides_alone: bool) -> Groups<'a> {
    let mut found = Groups::default();
    let mut by_name = BTreeMap::<&[u8], Vec<usize>>::new();
    for (place, system) in systems.iter().enumerate() {
        if system.is_collection || system.group.is_empty() || system.is_ungrouped {
            continue;
        }
        if system.name == system.group {
            found.parents.push(place);
        } else if !hidden.contains(&system.name) {
            by_name.entry(system.group).or_default().push(place);
        }
    }

    for (name, members) in by_name {
        let is_known = || {
            let mut names = systems.iter().map(|system| system.name);
            names.any(|known| compare_ignore_case(known, name) == 0)
        };
        if let ([only], true) = (&members[..], hides_alone) {
            if !is_known() {
                found.alone.push(*only);
                continue;
            }
        }
        found.groups.push(Group {
            name,
            place: systems.iter().position(|system| system.name == name),
            is_hidden: hidden.contains(&name),
            systems: members,
        });
    }
    found
}

/// The names of the groups that are not hidden, with those that the user does not want.
pub fn group_names<'a>(systems: &[Member<'a>], hidden: &[&[u8]]) -> BTreeSet<&'a [u8]> {
    let names = systems.iter().map(|system| match system.is_group {
        true => system.name,
        false => system.group,
    });
    names
        .filter(|name| !name.is_empty() && !hidden.contains(name))
        .collect()
}

/// The visible one that comes after a system, or before it: it can be the same one. Nothing if none is visible.
pub fn neighbor(
    count: usize,
    from: usize,
    is_after: bool,
    is_visible: impl FnMut(&usize) -> bool,
) -> Option<usize> {
    let step = |distance: usize| {
        let distance = distance % count;
        (from + if is_after { distance } else { count - distance }) % count
    };
    (1..=count).map(step).find(is_visible)
}

/// The names of the first two games of a system, for the description of its folder in a group: `\n- A\n- B`.
pub fn folder_description_names<'a>(names: impl IntoIterator<Item = &'a [u8]>) -> Vec<u8> {
    let mut names_text = Vec::new();
    for name in names.into_iter().take(2) {
        names_text.extend_from_slice(b"\n- ");
        names_text.extend_from_slice(name);
    }
    names_text
}

/// What a game adds.
pub struct Played<'a> {
    pub is_favorite: bool,
    pub is_hidden: bool,
    pub times: &'a [u8],
    pub seconds: &'a [u8],
    /// The date, as in `gamelist.xml`.
    pub last: &'a [u8],
}

/// What the games of a system add up to.
#[derive(Debug, Default)]
pub struct Totals {
    pub favorites: i32,
    pub hidden: i32,
    /// The games that were played.
    pub played: i32,
    pub times: i32,
    pub seconds: i64,
    /// The last date.
    pub last: Vec<u8>,
    count: usize,
    longest: Option<(i32, usize)>,
    most_often: Option<(i32, usize)>,
}

impl Totals {
    pub fn add(&mut self, game: &Played) {
        let place = self.count;
        self.count += 1;
        self.favorites += i32::from(game.is_favorite);
        self.hidden += i32::from(game.is_hidden);

        // The first one stays when others are equal
        let keep = |best: &mut Option<(i32, usize)>, value: i32| {
            if best.is_none_or(|(most, _)| value > most) {
                *best = Some((value, place));
            }
        };
        let times = to_integer(game.times);
        if times > 0 {
            self.played += 1;
            self.times = self.times.wrapping_add(times);
            keep(&mut self.most_often, times);
        }
        let seconds = to_integer(game.seconds);
        if seconds > 0 {
            self.seconds += i64::from(seconds);
            keep(&mut self.longest, seconds);
        }
        if game.last > &self.last[..] {
            self.last = game.last.to_vec();
        }
    }

    /// The number of the game played for the longest time, or else the most often.
    pub fn most_played(&self) -> Option<usize> {
        self.longest.or(self.most_often).map(|(_, place)| place)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn system(name: &'static str, group: &'static str) -> Member<'static> {
        Member {
            name: name.as_bytes(),
            group: group.as_bytes(),
            is_collection: false,
            is_group: false,
            is_ungrouped: false,
        }
    }

    #[test]
    fn groups_of_systems() {
        let mut systems = vec![
            system("megadrive", "megadrive"),
            system("sega32x", "megadrive"),
            system("cps1", "arcade"),
            system("cps2", "arcade"),
            system("cps3", "arcade"),
            system("doom", "ports"),
            system("snes", ""),
        ];
        systems[3].is_ungrouped = true;
        let hidden = [&b"cps3"[..]];

        let found = groups(&systems, &hidden, true);
        assert_eq!(found.parents, [0]);
        assert_eq!(found.alone, [2, 5]);
        let megadrive = Group {
            name: b"megadrive",
            place: Some(0),
            is_hidden: false,
            systems: vec![1],
        };
        assert_eq!(found.groups, [megadrive]);

        let found = groups(&systems, &[b"arcade"], false);
        let names: Vec<_> = found.groups.iter().map(|group| group.name).collect();
        assert_eq!(names, [&b"arcade"[..], b"megadrive", b"ports"]);
        assert!(found.groups[0].is_hidden && found.groups[0].place.is_none());
        assert_eq!(found.groups[0].systems, [2, 4]);

        let names = group_names(&systems, &[b"arcade"]);
        assert_eq!(Vec::from_iter(names), [&b"megadrive"[..], b"ports"]);
    }

    #[test]
    fn neighbors() {
        let visible = [true, false, true, false];
        let next = |from, is_after| neighbor(4, from, is_after, |place| visible[*place]);
        assert_eq!((next(0, true), next(2, true)), (Some(2), Some(0)));
        assert_eq!((next(0, false), next(2, false)), (Some(2), Some(0)));
        assert_eq!(neighbor(3, 1, true, |place| *place == 1), Some(1));
        assert_eq!(neighbor(3, 1, false, |_| false), None);
        assert_eq!(neighbor(0, 0, true, |_| true), None);
    }

    #[test]
    fn totals() {
        let game = |times: &'static str, seconds: &'static str, last: &'static str| Played {
            is_favorite: times == "2",
            is_hidden: false,
            times: times.as_bytes(),
            seconds: seconds.as_bytes(),
            last: last.as_bytes(),
        };
        let mut totals = Totals::default();
        assert_eq!(totals.most_played(), None);
        totals.add(&game("", "", ""));
        totals.add(&game("2", "", "20240101T000000"));
        totals.add(&game("2", "0", "20230101T000000"));
        assert_eq!(totals.most_played(), Some(1));
        totals.add(&game("1", "60", ""));
        totals.add(&game("-4", "60", ""));
        assert_eq!(totals.most_played(), Some(3));
        assert_eq!(
            (
                totals.favorites,
                totals.played,
                totals.times,
                totals.seconds
            ),
            (2, 3, 5, 120)
        );
        assert_eq!(totals.last, b"20240101T000000");
    }

    #[test]
    fn folder_names() {
        let names = [&b"Alpha"[..], b"Beta", b"Gamma"];
        assert_eq!(folder_description_names(names), b"\n- Alpha\n- Beta");
        assert_eq!(folder_description_names([&b"Only"[..]]), b"\n- Only");
        assert_eq!(folder_description_names([]), b"");
    }
}
