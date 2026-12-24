//! The genres of games, and how to find them by one of their names.

use crate::xml::{self, Node};
use crate::{case, numbers, text};
use std::collections::{BTreeSet, HashMap};
use std::path::Path;

/// The names of a genre in the file, in the order of `Genre::names`.
const LANGUAGES: [&[u8]; 6] = [
    b"nom_en", b"nom_fr", b"nom_de", b"nom_es", b"nom_pt", b"nom_ja",
];

pub struct Genre {
    pub id: i32,
    /// 0 if it has none.
    pub parent_id: i32,
    /// Those that are unknown are empty.
    pub names: [Vec<u8>; LANGUAGES.len()],
    other_names: Vec<Vec<u8>>,
}

pub struct Genres {
    pub list: Vec<Genre>,
    /// The ids of all the names, in capitals.
    ids: HashMap<Vec<u8>, i32>,
}

fn upper(name: &[u8]) -> Vec<u8> {
    let mut name = name.to_vec();
    let length = case::make_upper(&mut name);
    name.truncate(length);
    name
}

impl Genre {
    /// Nothing if the genre has no id.
    fn new(node: Node) -> Option<Self> {
        let mut genre = Genre {
            id: 0,
            parent_id: 0,
            names: Default::default(),
            other_names: Vec::new(),
        };
        for child in node.children() {
            let value = child.text();
            match child.name() {
                b"id" => genre.id = numbers::to_integer(value),
                b"parent" => genre.parent_id = numbers::to_integer(value),
                b"altname" => genre.other_names.push(value.into()),
                name => {
                    if let Some(index) = LANGUAGES.iter().position(|other| *other == name) {
                        genre.names[index] = value.into();
                    }
                }
            }
        }
        (genre.id != 0).then_some(genre)
    }
}

impl Genres {
    /// Reads `genres.xml`.
    pub fn read(path: &Path) -> Result<Self, String> {
        let mut list = Vec::new();
        xml::read_file(path, "genres", |genres| {
            list.extend(genres.elements(b"genre").filter_map(Genre::new));
        })?;
        let ids = ids_of_names(&list);
        Ok(Genres { list, ids })
    }

    pub fn get(&self, id: i32) -> Option<&Genre> {
        self.list.iter().find(|genre| genre.id == id)
    }

    /// The genre with this name, or with the first known part of `one / other`.
    pub fn find(&self, name: &[u8]) -> Option<i32> {
        let name = upper(name);
        self.ids.get(&name).copied().or_else(|| {
            let mut parts = name.split(|byte| *byte == b'/');
            parts.find_map(|part| self.ids.get(text::trim(part)).copied())
        })
    }

    /// All the genres of a text, separated by `,`. For `genre / part`, the part is searched if both are
    /// unknown together, then the genre.
    pub fn find_all(&self, names: &[u8]) -> BTreeSet<i32> {
        let names = upper(names);
        if let Some(id) = self.ids.get(&names) {
            return BTreeSet::from([*id]);
        }
        let find = |name: &[u8]| self.ids.get(text::trim(name)).copied();
        let genres = names.split(|byte| *byte == b',');
        genres
            .filter_map(|genre| {
                let mut parts = genre.rsplit(|byte| *byte == b'/');
                find(genre).or_else(|| parts.find_map(find))
            })
            .collect()
    }
}

fn ids_of_names(list: &[Genre]) -> HashMap<Vec<u8>, i32> {
    let mut ids = HashMap::new();
    let mut parts = Vec::new();
    for genre in list {
        let parent = list
            .iter()
            .find(|parent| genre.parent_id != 0 && parent.id == genre.parent_id);
        for (index, name) in genre.names.iter().enumerate() {
            if name.is_empty() {
                continue;
            }
            let name = upper(name);
            if let Some(parent) = parent {
                let full_name = [&upper(&parent.names[index]), &b" / "[..], &name].concat();
                ids.insert(full_name, genre.id);
                parts.push((name, genre.id));
            } else {
                ids.insert(name, genre.id);
            }
        }
        for name in &genre.other_names {
            ids.insert(upper(name), genre.id);
        }
    }
    // the name of a part alone, if nothing else has it
    for (name, id) in parts {
        ids.entry(name).or_insert(id);
    }
    ids
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn genres() {
        let file = std::env::temp_dir().join(format!("es-genre-{}", std::process::id()));
        std::fs::write(
            &file,
            "<genres><genre><id>1</id><nom_en>Action</nom_en><nom_fr>Action</nom_fr></genre>
            <genre><id>3</id><nom_en>Race</nom_en><nom_fr>Course</nom_fr><parent>1</parent><altname>Racing</altname></genre>
            <genre><id>2</id><nom_en>Sport</nom_en><nom_es>Fútbol</nom_es></genre><genre><nom_en>None</nom_en></genre></genres>",
        )
        .unwrap();
        let genres = Genres::read(&file).unwrap();
        std::fs::remove_file(&file).unwrap();

        assert_eq!(genres.list.len(), 3);
        assert_eq!(genres.list[1].parent_id, 1);
        assert_eq!(genres.list[1].names[1], b"Course");
        for (name, id) in [
            ("ACTION", Some(1)),
            ("action / race", Some(3)),
            ("Course", Some(3)),
            ("racing", Some(3)),
            ("fÚtbol", Some(2)),
            ("Other / Sport", Some(2)),
            ("None", None),
            ("", None),
        ] {
            assert_eq!(genres.find(name.as_bytes()), id, "{name}");
        }
        for (names, ids) in [
            ("Sport, Action / Race", &[2, 3][..]),
            ("Action/Race", &[3]),
            ("Action/Other,x", &[1]),
            ("x", &[]),
        ] {
            assert!(genres.find_all(names.as_bytes()).iter().eq(ids), "{names}");
        }
        assert!(Genres::read(&file).is_err());
    }
}
