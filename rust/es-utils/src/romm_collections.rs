//! The collections of the games of `RomM`: what the server tells of them, and their names in ES.

use crate::json_view::View;
use crate::text::trim;

pub struct Collection<'a> {
    /// `c` or `s`, then its number: the smart ones have their own numbers
    pub key: String,
    /// The favorite games of the user
    pub is_favorite: bool,
    /// The other users can share theirs
    pub is_mine: bool,
    pub owner: &'a [u8],
    pub name: &'a [u8],
    pub updated: &'a [u8],
    /// The numbers of its games on the server
    pub games: Vec<i32>,
}

fn collection(item: View, is_smart: bool, user: Option<i64>) -> Option<Collection> {
    let id = item.get("id").whole().filter(|id| *id > 0)?;
    let owner = item.get("user_id").whole();
    let is_favorite = !is_smart && item.get("is_favorite").is_true();
    Some(Collection {
        key: format!("{}{id}", if is_smart { 's' } else { 'c' }),
        is_favorite: is_favorite && user.is_some() && owner == user,
        // When the user is not known, nothing is shown as the one of somebody else
        is_mine: user.is_none() || owner.is_none() || owner == user,
        owner: item.field("owner_username"),
        name: item.field("name"),
        updated: item.field("updated_at"),
        games: item
            .get("rom_ids")
            .items()
            .filter_map(View::integer)
            .collect(),
    })
}

/// The collections of an answer of the server. `user`: the number of the one who is connected.
pub fn read(list: View, is_smart: bool, user: Option<i64>) -> impl Iterator<Item = Collection> {
    list.items()
        .filter_map(move |item| collection(item, is_smart, user))
}

/// The name that is shown. The one of another user has the name of its owner: many are called "Favourites".
pub fn label(name: &[u8], owner: &[u8], is_mine: bool) -> Vec<u8> {
    if is_mine {
        return name.to_vec();
    }
    let owner = if owner.is_empty() { b"shared" } else { owner };
    [name, b" (", owner, b")"].concat()
}

/// The name for a file, and for a setting where commas separate the names
pub fn file_name(name: &[u8]) -> Vec<u8> {
    let is_forbidden = |byte: u8| byte < b' ' || b"/\\:*?\"<>|,".contains(&byte);
    let allowed = |byte: &u8| if is_forbidden(*byte) { b'-' } else { *byte };
    let name: Vec<u8> = name.iter().map(allowed).collect();
    let name = trim(&name);
    let start = name.iter().position(|byte| *byte != b'.');
    name[start.unwrap_or(name.len())..].to_vec()
}

/// The first name that is free: a collection of the user is never replaced.
pub fn free_name(name: &[u8], is_taken: impl Fn(&[u8]) -> bool) -> Vec<u8> {
    let name = if name.is_empty() { b"RomM" } else { name };
    let mut free = name.to_vec();
    let mut number = 1;
    while is_taken(&free) {
        let end = match number {
            1 => " (RomM)".to_string(),
            _ => format!(" (RomM {number})"),
        };
        free = [name, end.as_bytes()].concat();
        number += 1;
    }
    free
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::json::Json;

    const LIST: &str = r#"[
        {"id": 3, "name": "A", "is_favorite": true, "user_id": 7, "rom_ids": [5, "6", 99999999999, 8]},
        {"id": 4, "name": "B", "is_favorite": true, "user_id": 9, "owner_username": "bob"},
        {"id": 0}, {"name": "no number"}, 12, {"id": 5}]"#;

    fn list(is_smart: bool, user: Option<i64>) -> Vec<(String, bool, bool)> {
        let json = Json::parse(LIST.as_bytes()).unwrap();
        read(View::root(&json), is_smart, user)
            .map(|collection| (collection.key, collection.is_favorite, collection.is_mine))
            .collect()
    }

    #[test]
    fn answer_of_the_server() {
        let all = |keys: [&str; 3], states: [(bool, bool); 3]| {
            let list = keys.iter().zip(states);
            list.map(|(key, state)| (key.to_string(), state.0, state.1))
                .collect::<Vec<_>>()
        };
        let mine = [(true, true), (false, false), (false, true)];
        assert_eq!(list(false, Some(7)), all(["c3", "c4", "c5"], mine));
        let mine = [(false, true), (false, false), (false, true)];
        assert_eq!(list(true, Some(7)), all(["s3", "s4", "s5"], mine));
        assert_eq!(
            list(false, None),
            all(["c3", "c4", "c5"], [(false, true); 3])
        );

        let json = Json::parse(LIST.as_bytes()).unwrap();
        let first = read(View::root(&json), false, None).next().unwrap();
        assert_eq!(first.name, b"A");
        assert_eq!(first.games, [5, 8]);
    }

    #[test]
    fn names() {
        assert_eq!(label(b"Best", b"bob", true), b"Best");
        assert_eq!(label(b"Best", b"bob", false), b"Best (bob)");
        assert_eq!(label(b"Best", b"", false), b"Best (shared)");
        assert_eq!(file_name(b" ..a/b,c\n "), b"a-b-c-");
        assert_eq!(file_name(b"..."), b"");
    }

    #[test]
    fn names_already_used() {
        let free = |name: &[u8], taken: &[&[u8]]| free_name(name, |name| taken.contains(&name));
        assert_eq!(free(b"A", &[b"B"]), b"A");
        assert_eq!(free(b"A", &[b"A"]), b"A (RomM)");
        assert_eq!(free(b"A", &[b"A", b"A (RomM)"]), b"A (RomM 2)");
        assert_eq!(free(b"", &[b"RomM"]), b"RomM (RomM)");
    }
}
