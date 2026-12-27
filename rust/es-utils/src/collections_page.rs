//! The page of the collections: what is in its lists, and what it writes in the settings.

use crate::collections::Kind;
use crate::settings_page::{tr, Label};

/// Whether the systems are in groups, by their manufacturers.
pub fn is_by_maker(order: &[u8], has_makers: bool) -> bool {
    has_makers && matches!(order, b"manufacturer" | b"subgroup")
}

/// An automatic collection.
#[derive(Clone, Copy, Debug)]
pub struct Collection {
    pub kind: Kind,
    /// Even without games
    pub is_always_shown: bool,
    pub has_games: bool,
}

/// The ones of the list, each with the title of the group that it starts.
pub fn shown(collections: &[Collection]) -> Vec<(usize, Option<Label>)> {
    let (mut genres, mut arcade) = (Some(tr("PER GENRE")), Some(tr("ARCADE SYSTEMS")));
    let group = |collection: &Collection| match collection.kind {
        _ if collection.is_always_shown => Some(None),
        Kind::Genre(_) => Some(genres.take()),
        Kind::ArcadeSystem if collection.has_games => Some(arcade.take()),
        _ => None,
    };
    let groups = collections.iter().map(group).enumerate();
    groups
        .filter_map(|(place, group)| Some((place, group?)))
        .collect()
}

/// The systems of a group that can leave it, in order. There is none if the group itself is not shown.
pub fn grouped<'a>(
    group: &[u8],
    is_system: bool,
    mut systems: Vec<&'a [u8]>,
    hides_unique: bool,
) -> Vec<&'a [u8]> {
    systems.retain(|system| *system != group);
    if hides_unique && !is_system && systems.len() == 1 {
        return Vec::new();
    }
    systems.sort_unstable();
    systems
}

/// A setting that is a list of names, once the user has chosen some of the `listed` ones. It keeps the names that were
/// not in the list, such as the ones of a disk that is not there. Nothing if it stays the same.
pub fn after(setting: &[u8], separator: u8, listed: &[&[u8]], chosen: &[&[u8]]) -> Option<Vec<u8>> {
    let old = setting.split(|byte| *byte == separator);
    let old: Vec<&[u8]> = old.filter(|name| !name.is_empty()).collect();
    let kept = old.iter().filter(|name| !listed.contains(name));
    let new: Vec<&[u8]> = chosen.iter().chain(kept).copied().collect();
    let is_same =
        new.iter().all(|name| old.contains(name)) && old.iter().all(|name| new.contains(name));
    (!is_same).then(|| new.join(&separator))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn makers() {
        assert!(is_by_maker(b"subgroup", true) && !is_by_maker(b"subgroup", false));
        assert!(!is_by_maker(b"alpha", true) && !is_by_maker(b"", true));
    }

    #[test]
    fn the_groups_have_one_title() {
        let collection = |kind, is_always_shown, has_games| Collection {
            kind,
            is_always_shown,
            has_games,
        };
        let shown = shown(&[
            collection(Kind::AllGames, true, false),
            collection(Kind::Other, false, true),
            collection(Kind::ArcadeSystem, false, false),
            collection(Kind::Genre(1), false, false),
            collection(Kind::ArcadeSystem, false, true),
            collection(Kind::Genre(2), false, false),
        ]);
        let genres = Some(tr("PER GENRE"));
        let arcade = Some(tr("ARCADE SYSTEMS"));
        assert_eq!(shown, [(0, None), (3, genres), (4, arcade), (5, None)]);
    }

    #[test]
    fn groups_of_systems() {
        let systems = || vec![&b"sg1000"[..], b"sega", b"gg"];
        assert_eq!(
            grouped(b"sega", false, systems(), true),
            [&b"gg"[..], b"sg1000"]
        );
        assert!(grouped(b"small", false, vec![b"gb"], true).is_empty());
        assert_eq!(grouped(b"small", false, vec![b"gb"], false), [b"gb"]);
        assert_eq!(grouped(b"gb", true, vec![b"gb", b"gbc"], true), [b"gbc"]);
    }

    #[test]
    fn what_is_not_in_the_list_stays() {
        let listed = [&b"nes"[..], b"snes", b"gb"];
        assert_eq!(after(b"gb;gone", b';', &listed, &[b"gb"]), None);
        assert_eq!(after(b"gone;gb;nes", b';', &listed, &[b"nes", b"gb"]), None);
        let new = after(b"gone;gb", b';', &listed, &[b"nes"]);
        assert_eq!(new.as_deref(), Some(&b"nes;gone"[..]));
        assert_eq!(after(b"gb", b';', &listed, &[]).as_deref(), Some(&b""[..]));
        assert_eq!(after(b"", b';', &listed, &[]), None);
    }
}
