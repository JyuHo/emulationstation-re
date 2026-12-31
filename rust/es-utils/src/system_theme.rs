//! The variables that the theme of a system sees: the global settings, the screen and the system.

use crate::case::{make_lower, make_upper};
use std::collections::BTreeMap;

/// What the variables of a theme depend on.
pub struct Input<'a> {
    pub show_help: bool,
    pub draw_clock: bool,
    pub architecture: &'a [u8],
    pub cheevos: bool,
    pub cheevos_username: &'a [u8],
    pub netplay: bool,
    pub netplay_username: &'a [u8],
    pub screen_width: i32,
    pub screen_height: i32,
    pub screen_ratio: &'a [u8],
    pub screen_vertical: bool,
    pub cheevos_supported: bool,
    pub is_collection: bool,
    pub netplay_supported: bool,
    pub autosave_supported: bool,
    pub sort_by_hardware: bool,
    pub hardware_type: &'a [u8],
    pub manufacturer: &'a [u8],
    pub is_game_system: bool,
    pub collection_show_system_info: bool,
    pub folder_view_mode: &'a [u8],
    pub release_year: i32,
    pub unknown_year: &'a [u8],
}

fn text(value: bool) -> Vec<u8> {
    if value {
        b"true".to_vec()
    } else {
        b"false".to_vec()
    }
}

/// `Utils::String::proper`: an upper case first letter and the rest in lower case.
fn proper(text: &[u8]) -> Vec<u8> {
    if text.len() <= 1 {
        let mut text = text.to_vec();
        let length = make_upper(&mut text);
        text.truncate(length);
        return text;
    }
    let mut first = text[..1].to_vec();
    let length = make_upper(&mut first);
    first.truncate(length);
    let mut rest = text[1..].to_vec();
    let length = make_lower(&mut rest);
    rest.truncate(length);
    first.extend_from_slice(&rest);
    first
}

/// The variables of the theme of a system, sorted by their name.
pub fn variables(input: &Input) -> BTreeMap<Vec<u8>, Vec<u8>> {
    let mut values = BTreeMap::new();
    let mut add = |name: &[u8], value: Vec<u8>| {
        values.insert(name.to_vec(), value);
    };

    add(b"global.help", text(input.show_help));
    add(b"global.clock", text(input.draw_clock));
    add(b"global.architecture", input.architecture.to_vec());
    add(b"global.cheevos", text(input.cheevos));
    add(
        b"global.cheevos.username",
        if input.cheevos {
            input.cheevos_username.to_vec()
        } else {
            Vec::new()
        },
    );
    add(b"global.netplay", text(input.netplay));
    add(
        b"global.netplay.username",
        if input.netplay {
            input.netplay_username.to_vec()
        } else {
            Vec::new()
        },
    );

    add(b"screen.width", input.screen_width.to_string().into_bytes());
    add(
        b"screen.height",
        input.screen_height.to_string().into_bytes(),
    );
    add(b"screen.ratio", input.screen_ratio.to_vec());
    add(b"screen.vertical", text(input.screen_vertical));

    add(
        b"cheevos.username",
        if input.cheevos {
            input.cheevos_username.to_vec()
        } else {
            Vec::new()
        },
    );
    add(
        b"system.cheevos",
        text(input.cheevos && (input.cheevos_supported || input.is_collection)),
    );
    add(
        b"system.netplay",
        text(input.netplay && input.netplay_supported),
    );
    add(b"system.savestates", text(input.autosave_supported));
    add(
        b"system.sortedBy",
        if input.sort_by_hardware {
            proper(input.hardware_type)
        } else {
            input.manufacturer.to_vec()
        },
    );

    let mut show_system_name =
        (!input.is_game_system || input.is_collection) && input.collection_show_system_info;
    if show_system_name && !input.is_game_system && input.folder_view_mode != b"never" {
        show_system_name = false;
    }
    add(b"system.showSystemName", text(show_system_name));

    if input.release_year > 0 {
        let year = input.release_year.to_string().into_bytes();
        add(b"system.releaseYearOrNull", year.clone());
        add(b"system.releaseYear", year);
    } else {
        add(b"system.releaseYear", input.unknown_year.to_vec());
    }
    values
}

#[cfg(test)]
mod tests {
    use super::*;

    fn input<'a>() -> Input<'a> {
        Input {
            show_help: true,
            draw_clock: false,
            architecture: b"x86_64",
            cheevos: true,
            cheevos_username: b"player",
            netplay: false,
            netplay_username: b"nick",
            screen_width: 1920,
            screen_height: 1080,
            screen_ratio: b"1.777778",
            screen_vertical: false,
            cheevos_supported: true,
            is_collection: false,
            netplay_supported: true,
            autosave_supported: false,
            sort_by_hardware: true,
            hardware_type: b"console",
            manufacturer: b"Nintendo",
            is_game_system: true,
            collection_show_system_info: true,
            folder_view_mode: b"auto",
            release_year: 1990,
            unknown_year: b"Inconnue",
        }
    }

    fn get(values: &BTreeMap<Vec<u8>, Vec<u8>>, name: &str) -> String {
        String::from_utf8(values[name.as_bytes()].clone()).unwrap()
    }

    #[test]
    fn global_and_system_variables() {
        let values = variables(&input());
        assert_eq!(get(&values, "global.help"), "true");
        assert_eq!(get(&values, "global.clock"), "false");
        assert_eq!(get(&values, "global.architecture"), "x86_64");
        assert_eq!(get(&values, "global.cheevos"), "true");
        assert_eq!(get(&values, "global.cheevos.username"), "player");
        assert_eq!(get(&values, "global.netplay"), "false");
        assert_eq!(get(&values, "global.netplay.username"), "");
        assert_eq!(get(&values, "screen.width"), "1920");
        assert_eq!(get(&values, "screen.height"), "1080");
        assert_eq!(get(&values, "screen.ratio"), "1.777778");
        assert_eq!(get(&values, "screen.vertical"), "false");
        assert_eq!(get(&values, "cheevos.username"), "player");
        assert_eq!(get(&values, "system.cheevos"), "true");
        assert_eq!(get(&values, "system.netplay"), "false");
        assert_eq!(get(&values, "system.savestates"), "false");
        assert_eq!(get(&values, "system.sortedBy"), "Console");
        assert_eq!(get(&values, "system.showSystemName"), "false");
        assert_eq!(get(&values, "system.releaseYearOrNull"), "1990");
        assert_eq!(get(&values, "system.releaseYear"), "1990");
    }

    #[test]
    fn options_and_unknown_year() {
        let mut item = input();
        item.cheevos = false;
        item.netplay = true;
        item.is_collection = true;
        item.is_game_system = false;
        item.cheevos_supported = false;
        item.sort_by_hardware = false;
        item.release_year = 0;
        let values = variables(&item);
        assert_eq!(get(&values, "cheevos.username"), "");
        assert_eq!(get(&values, "system.cheevos"), "false");
        assert_eq!(get(&values, "system.netplay"), "true");
        assert_eq!(get(&values, "system.sortedBy"), "Nintendo");
        assert_eq!(get(&values, "system.releaseYear"), "Inconnue");
        assert!(!values.contains_key(&b"system.releaseYearOrNull"[..]));
        assert_eq!(get(&values, "system.showSystemName"), "false");

        item.collection_show_system_info = false;
        item.folder_view_mode = b"never";
        assert_eq!(get(&variables(&item), "system.showSystemName"), "false");
        item.is_collection = false;
        item.collection_show_system_info = true;
        assert_eq!(get(&variables(&item), "system.showSystemName"), "true");
        item.folder_view_mode = b"auto";
        assert_eq!(get(&variables(&item), "system.showSystemName"), "false");
        item.is_game_system = true;
        assert_eq!(get(&variables(&item), "system.showSystemName"), "false");
        item.is_game_system = false;
        item.folder_view_mode = b"never";
        assert_eq!(get(&variables(&item), "system.showSystemName"), "true");
    }

    #[test]
    fn proper_names() {
        assert_eq!(proper(b"console"), b"Console");
        assert_eq!(proper(b"handheld-console"), b"Handheld-console");
        assert_eq!(proper(b""), b"");
        assert_eq!(proper(b"A"), b"A");
    }
}
