//! The remaining rules of the interface settings and of the save of the metadata page: the themes of the list, the
//! reset of a theme, the subsets that a view change drops, the files of a page that are outside the gamelist, and the
//! values that it copies or converts when it saves them. C++ keeps the settings, the files, the games and the dialog.

use crate::case;
use crate::genre::Genres;
use crate::metadata::{self, Host, Id, Kind};
use crate::metadata_editor;
use crate::option_menus;
use crate::text;
use crate::theme_page;
use std::collections::BTreeSet;

/// The places of the themes in their order: capital letters do not count. Two names that only differ by their case
/// keep the order in which they were given.
pub fn theme_order(names: &[&[u8]]) -> Vec<usize> {
    let lowered: Vec<Vec<u8>> = names.iter().map(|name| case::lower(name)).collect();
    let mut order: Vec<usize> = (0..names.len()).collect();
    order.sort_by(|left, right| lowered[*left].cmp(&lowered[*right]));
    order
}

/// Empties the settings of the old theme, with its subsets, then asks for the view of every system to be reset to
/// automatic. The options that a system chooses for its view stay: they do not belong to the theme.
pub fn reset_theme_change(
    settings: &[&[u8]],
    system_count: usize,
    mut empty: impl FnMut(&[u8]),
    mut reset_view: impl FnMut(usize),
) {
    theme_page::reset_theme(settings, &mut empty);
    for index in 0..system_count {
        reset_view(index);
    }
}

/// Empties the subsets of the theme of a system when its view changed, and nothing otherwise. `settings` are the
/// names of all the settings. True when the view changed.
pub fn clear_subsets(
    current_mode: &[u8],
    selected_mode: &[u8],
    theme_folder: &[u8],
    settings: &[&[u8]],
    mut empty: impl FnMut(&[u8]),
) -> bool {
    if !option_menus::clears_subsets(current_mode, selected_mode) {
        return false;
    }
    let prefix = option_menus::subset_prefix(theme_folder);
    for name in settings
        .iter()
        .filter(|name| text::starts_with(name, &prefix))
    {
        empty(name);
    }
    true
}

/// A row of the metadata page, as the save sees it.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MetadataRow<'a> {
    pub id: usize,
    /// What the editor shows.
    pub shown: &'a [u8],
    /// The value as the game stores it, without resolving its relative path: what a change is compared to.
    pub stored: &'a [u8],
    /// The value that `MetaDataList::get` gives: its relative path is resolved against the root of the system.
    pub resolved: &'a [u8],
}

/// The values of the linked files that are outside the folder of the gamelist and that the game does not have yet,
/// sorted and without duplicates as the set of C++ keeps them. `root`: the folder of the gamelist.
pub fn outside_files(rows: &[MetadataRow], root: &[u8], host: &impl Host) -> Vec<Vec<u8>> {
    let mut outside = BTreeSet::new();
    for row in rows {
        let Some(field) = metadata::from_number(row.id) else {
            continue;
        };
        if field.kind != Kind::Path {
            continue;
        }
        let value = metadata_editor::kept(field, row.shown, host);
        if value.is_empty() {
            continue;
        }
        let path = host.resolve(value, root);
        if path != row.resolved && !text::starts_with(&path, root) {
            outside.insert(value.to_vec());
        }
    }
    outside.into_iter().collect()
}

/// The English names of the genres of a comma list of ids, or nothing without the loaded genres.
pub fn genre_from_ids(genres: Option<&Genres>, ids: &[u8]) -> Vec<u8> {
    genres.map_or_else(Vec::new, |genres| genres.unlocalized_string_from_ids(ids))
}

/// Sets the changed rows of the metadata page. A linked file selected to be copied is given to `copy_of`, which
/// copies it and returns the path to keep, or the original path if it cannot be copied. The names of the genres are
/// written before their ids.
pub fn keep(
    rows: &[MetadataRow],
    root: &[u8],
    files_to_copy: &[&[u8]],
    host: &impl Host,
    genres: Option<&Genres>,
    mut set: impl FnMut(Id, &[u8]),
    mut copy_of: impl FnMut(Id, &[u8], &[u8]) -> Vec<u8>,
) {
    for row in rows {
        let Some(field) = metadata::from_number(row.id) else {
            continue;
        };
        if !metadata_editor::is_changed(field, row.stored, row.shown, host) {
            continue;
        }
        let value = metadata_editor::kept(field, row.shown, host);
        let is_copied = field.kind == Kind::Path && files_to_copy.iter().any(|file| *file == value);
        if field.id == Id::GenreIds {
            let names = genre_from_ids(genres, value);
            set(Id::Genre, &names);
        }
        let saved = if is_copied {
            copy_of(field.id, value, root)
        } else {
            value.to_vec()
        };
        set(field.id, &saved);
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::metadata::find;

    struct TestHost;

    impl Host for TestHost {
        fn home(&self) -> &[u8] {
            b"/home/me"
        }

        fn resolve(&self, path: &[u8], folder: &[u8]) -> Vec<u8> {
            if let Some(rest) = path.strip_prefix(b"./") {
                crate::path::normalize(&[folder, b"/", rest].concat()).into_owned()
            } else if let Some(rest) = path.strip_prefix(b"~/") {
                [b"/home/me/", rest].concat()
            } else {
                path.to_vec()
            }
        }

        fn exists(&self, _: &[u8]) -> bool {
            true
        }

        fn time(&self, text: &[u8]) -> i64 {
            match text {
                b"not-a-date-time" | b"" | b"19700101T090000" => 0,
                _ => text
                    .iter()
                    .take(8)
                    .fold(0, |sum, digit| sum * 10 + i64::from(digit - b'0')),
            }
        }

        fn date(&self, _: i64) -> Vec<u8> {
            Vec::new()
        }
    }

    fn order(names: &[&[u8]]) -> Vec<Vec<u8>> {
        theme_order(names)
            .into_iter()
            .map(|place| names[place].to_vec())
            .collect()
    }

    #[test]
    fn themes_are_sorted_without_regard_to_case() {
        let names: [&[u8]; 7] = [
            b"zelda",
            b"Alpha",
            b"BETA",
            b"beta",
            b"Animal",
            b"\xff\xfe",
            b"Caf\xc3\xa9",
        ];
        assert_eq!(
            order(&names),
            [
                b"Alpha".to_vec(),
                b"Animal".to_vec(),
                b"BETA".to_vec(),
                b"beta".to_vec(),
                b"Caf\xc3\xa9".to_vec(),
                b"zelda".to_vec(),
                b"\xff\xfe".to_vec(),
            ]
        );
        assert_eq!(
            order(&[b"a\0B", b"a\0a", b"A\0C"]),
            [b"a\0a", b"a\0B", b"A\0C"]
        );
        assert!(order(&[]).is_empty());
    }

    #[test]
    fn a_theme_change_empties_the_theme_and_resets_the_views() {
        let settings: [&[u8]; 12] = [
            b"GamelistViewStyle",
            b"DefaultGridSize",
            b"ThemeRegionName",
            b"ThemeColorSet",
            b"ThemeIconSet",
            b"ThemeMenu",
            b"ThemeSystemView",
            b"ThemeGamelistView",
            b"subset.logos",
            b"Volume",
            b"snes.ShowTags",
            b"subset.snes.logos",
        ];
        let mut emptied = Vec::new();
        let mut views = Vec::new();
        reset_theme_change(
            &settings,
            3,
            |name| emptied.push(name.to_vec()),
            |system| views.push(system),
        );
        assert_eq!(emptied.len(), 10);
        assert!(emptied.contains(&b"subset.logos".to_vec()));
        assert!(emptied.contains(&b"subset.snes.logos".to_vec()));
        assert!(!emptied.contains(&b"Volume".to_vec()));
        assert!(!emptied.contains(&b"snes.ShowTags".to_vec()));
        assert_eq!(views, [0, 1, 2]);

        emptied.clear();
        views.clear();
        reset_theme_change(
            &[b"subset."],
            0,
            |name| emptied.push(name.to_vec()),
            |system| views.push(system),
        );
        assert_eq!(emptied.len(), 9);
        assert!(views.is_empty());
    }

    #[test]
    fn a_view_change_empties_only_the_subsets_of_its_theme() {
        let settings: [&[u8]; 6] = [
            b"subset.snes.a",
            b"subset.snes.",
            b"subset.snes2.a",
            b"subset.nes.a",
            b"subset.snes.a\0tail",
            b"subset.snesx",
        ];
        let mut emptied = Vec::new();
        assert!(!clear_subsets(
            b"",
            b"automatic",
            b"snes",
            &settings,
            |name| emptied.push(name.to_vec())
        ));
        assert!(emptied.is_empty());

        assert!(clear_subsets(
            b"basic",
            b"automatic",
            b"snes",
            &settings,
            |name| emptied.push(name.to_vec())
        ));
        assert_eq!(
            emptied,
            [
                b"subset.snes.a".to_vec(),
                b"subset.snes.".to_vec(),
                b"subset.snes.a\0tail".to_vec(),
            ]
        );

        emptied.clear();
        assert!(clear_subsets(
            b"detailed",
            b"grid",
            b"snes\0x",
            &[
                b"subset.snes",
                b"subset.snes\0x.",
                b"subset.snes2",
                b"subset.snes\0x.other",
            ],
            |name| emptied.push(name.to_vec())
        ));
        // The prefix has a zero: it ends there, as the C++ comparison does
        assert_eq!(
            emptied,
            [
                b"subset.snes".to_vec(),
                b"subset.snes\0x.".to_vec(),
                b"subset.snes\0x.other".to_vec(),
            ]
        );
    }

    fn row<'a>(id: Id, shown: &'a [u8], stored: &'a [u8], resolved: &'a [u8]) -> MetadataRow<'a> {
        MetadataRow {
            id: id as usize,
            shown,
            stored,
            resolved,
        }
    }

    #[test]
    fn linked_files_outside_the_gamelist_are_found() {
        let rows = [
            row(
                Id::Image,
                b"./good.png",
                b"./good.png",
                b"/roms/snes/good.png",
            ),
            row(Id::Image, b"./old.png", b"./old.png", b"/roms/snes/old.png"),
            row(
                Id::Image,
                b"./../other.png",
                b"./old.png",
                b"/roms/snes/old.png",
            ),
            row(
                Id::Image,
                b"./../other.png",
                b"./old.png",
                b"/roms/snes/old.png",
            ),
            row(
                Id::Image,
                b"/roms/snes2/x.png",
                b"./old.png",
                b"/roms/snes/x.png",
            ),
            row(Id::Image, b"", b"./old.png", b"/roms/snes/old.png"),
            row(Id::Name, b"../../x.png", b"x", b"x"),
            row(
                Id::Image,
                b"/etc/\xff\0.png",
                b"./old.png",
                b"/roms/snes/old.png",
            ),
            row(
                Id::Video,
                b"~/clip.mp4",
                b"./old.mp4",
                b"/roms/snes/old.mp4",
            ),
            row(Id::ReleaseDate, b"../../x", b"", b""),
        ];
        let outside = outside_files(&rows, b"/roms/snes", &TestHost);
        assert_eq!(
            outside,
            [
                b"./../other.png".to_vec(),
                b"/etc/\xff\0.png".to_vec(),
                b"~/clip.mp4".to_vec(),
            ]
        );

        // Without a folder, the root is empty and every path starts with it
        assert!(
            outside_files(&[row(Id::Image, b"/etc/x", b"", b"/etc/x")], b"", &TestHost).is_empty()
        );
        assert!(outside_files(&[], b"/roms/snes", &TestHost).is_empty());
    }

    #[test]
    fn a_save_copies_and_converts_what_was_changed() {
        let file =
            std::env::temp_dir().join(format!("es-ui-theme-meta-{}.xml", std::process::id()));
        std::fs::write(
            &file,
            "<genres><genre><id>1</id><nom_en>Action</nom_en></genre>
            <genre><id>3</id><nom_en>Race</nom_en><parent>1</parent></genre></genres>",
        )
        .unwrap();
        let genres = Genres::read(&file).unwrap();
        std::fs::remove_file(&file).unwrap();

        let rows = [
            row(Id::GenreIds, b"3,1", b"1", b"1"),
            row(
                Id::Image,
                b"./../outside.png",
                b"./old.png",
                b"/roms/snes/old.png",
            ),
            row(
                Id::Image,
                b"./gone.png",
                b"./old.png",
                b"/roms/snes/old.png",
            ),
            row(
                Id::Image,
                b"./same.png",
                b"./same.png",
                b"/roms/snes/same.png",
            ),
            row(Id::Rating, b"0.5", b"0.500000", b"0.5"),
            row(Id::ReleaseDate, b"19700101T090000", b"not-a-date-time", b""),
            row(
                Id::ReleaseDate,
                b"19950801T000000",
                b"19940801",
                b"19940801",
            ),
            row(Id::Name, b"copy", b"old", b"old"),
            row(
                Id::Image,
                b"./\xff\0.png",
                b"./old.png",
                b"/roms/snes/old.png",
            ),
        ];
        let files: [&[u8]; 4] = [b"./../outside.png", b"./gone.png", b"./same.png", b"copy"];
        let mut operations: Vec<(Id, Vec<u8>)> = Vec::new();
        let mut copies: Vec<(Id, Vec<u8>, Vec<u8>)> = Vec::new();
        keep(
            &rows,
            b"/roms/snes",
            &files,
            &TestHost,
            Some(&genres),
            |id, value| operations.push((id, value.to_vec())),
            |id, path, root| {
                copies.push((id, path.to_vec(), root.to_vec()));
                if path == b"./../outside.png" {
                    b"/roms/snes/copy.png".to_vec()
                } else {
                    path.to_vec()
                }
            },
        );
        assert_eq!(
            operations,
            [
                (Id::Genre, b"Action / Race, Action".to_vec()),
                (Id::GenreIds, b"3,1".to_vec()),
                (Id::Image, b"/roms/snes/copy.png".to_vec()),
                (Id::Image, b"./gone.png".to_vec()),
                (Id::ReleaseDate, b"19950801T000000".to_vec()),
                (Id::Name, b"copy".to_vec()),
                (Id::Image, b"./\xff\0.png".to_vec()),
            ]
        );
        assert_eq!(
            copies,
            [
                (
                    Id::Image,
                    b"./../outside.png".to_vec(),
                    b"/roms/snes".to_vec()
                ),
                (Id::Image, b"./gone.png".to_vec(), b"/roms/snes".to_vec()),
            ]
        );

        // Without the genres, the names are empty, as with an empty map
        let mut without = Vec::new();
        keep(
            &rows[..1],
            b"/roms/snes",
            &[],
            &TestHost,
            None,
            |id, value| without.push((id, value.to_vec())),
            |_, path, _| path.to_vec(),
        );
        assert_eq!(
            without,
            [(Id::Genre, Vec::new()), (Id::GenreIds, b"3,1".to_vec())]
        );

        // An unknown id is ignored
        let mut unknown = Vec::new();
        keep(
            &[MetadataRow {
                id: 99,
                shown: b"a",
                stored: b"b",
                resolved: b"",
            }],
            b"",
            &[],
            &TestHost,
            None,
            |id, value| unknown.push((id, value.to_vec())),
            |_, path, _| path.to_vec(),
        );
        assert!(unknown.is_empty());
    }

    #[test]
    fn genre_names_need_the_loaded_genres() {
        let genres = {
            let file = std::env::temp_dir().join(format!(
                "es-ui-theme-meta-genres-{}.xml",
                std::process::id()
            ));
            std::fs::write(
                &file,
                "<genres><genre><id>1</id><nom_en>Action</nom_en></genre></genres>",
            )
            .unwrap();
            let genres = Genres::read(&file).unwrap();
            std::fs::remove_file(&file).unwrap();
            genres
        };
        assert_eq!(genre_from_ids(Some(&genres), b"1,2"), b"Action");
        assert_eq!(genre_from_ids(Some(&genres), b""), b"");
        assert!(genre_from_ids(None, b"1").is_empty());
        assert_eq!(find(b"genres").unwrap().id, Id::GenreIds);
    }
}
