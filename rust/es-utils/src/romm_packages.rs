//! The games of `RomM` that come with packages to install: PS3 (`.pkg`, with `.rap` and `.edat` licenses) and Switch
//! (`.nsp`, `.nsz`).

use crate::case;
use crate::json_view::View;
use crate::path;
use crate::romm::lower_extension;
use crate::romm_files::is_safe;
use crate::romm_record::{addon_folder, id, inside, lower_field, size, Part, Record};

/// The kind of a game on a disc image, with packages to install after its download
pub const WITH_IMAGE: &str = "ps3addons";

/// Whether a package is not a game, from its name
fn is_addon(name: &[u8]) -> bool {
    let name = case::lower(name);
    let marks = [
        "(dlc)",
        "(update",
        "(patch",
        "(unlock key)",
        "add-on",
        "addon",
    ];
    let has = |mark: &str| {
        let mut parts = name.windows(mark.len());
        parts.any(|part| part == mark.as_bytes())
    };
    marks.into_iter().any(has)
}

/// Fills the record of a PS3 game with packages, whatever their categories are, and gives its main file:
/// - with a disc image that the system loads, the packages are updates and add-ons;
/// - else a package is the game. ES shows `<name>.psn`, that `batocera-romm-ps3-install` writes once the packages are
///   installed.
///
/// Nothing for another game.
pub(crate) fn playstation<'a>(
    rom: View<'a>,
    extensions: &[&[u8]],
    record: &mut Record,
) -> Option<View<'a>> {
    let folder = rom.field("full_path");
    let mut image = None;
    let mut games = Vec::new();
    let mut parts = Vec::new();
    for file in rom.get("files").items() {
        let name = file.field("file_name");
        let extension = &lower_extension(name)[..];
        let inside = inside(file.field("full_path"), folder);
        if !matches!(extension, b".pkg" | b".rap" | b".edat") {
            let is_top = inside.is_none_or(|path| !path.contains(&b'/'));
            if is_top && extension != b".psn" && extensions.contains(&extension) {
                image = image.or(Some(file));
            }
            continue;
        }
        let part = Part {
            id: id(file),
            path: inside.unwrap_or(name).to_vec(),
            size: size(file),
        };
        if part.id <= 0 || !is_safe(&part.path) {
            return None;
        }
        if extension == b".pkg" && !part.path.contains(&b'/') {
            games.push(file);
        }
        parts.push(part);
    }
    if parts.is_empty() {
        return None;
    }
    if let Some(image) = image {
        record.kind = WITH_IMAGE;
        record.parts = parts;
        record.file_name = path::file_name(image.field("file_name")).to_vec();
        return Some(image);
    }

    // if all of them look like add-ons, the first one
    let is_game = |file: &&View| !is_addon(file.field("file_name"));
    let main = *games.iter().find(is_game).or(games.first())?;
    let mut name = path::file_name(rom.field("fs_name"));
    if lower_extension(name) == b".pkg" {
        name = &name[..name.len() - 4];
    }
    if name.is_empty() {
        return None;
    }
    record.kind = "psn";
    record.parts = parts;
    record.file_name = [name, b".psn"].concat();
    Some(main)
}

/// Adds the updates and the add-ons of a Switch game, which go to `switch_update/update` and `switch_update/dlc`. The
/// server gives their category, else their title says it.
pub(crate) fn switch(rom: View, record: &mut Record) {
    for file in rom.get("files").items() {
        let id = id(file);
        let name = path::file_name(file.field("file_name"));
        let is_package = matches!(&lower_extension(name)[..], b".nsp" | b".nsz");
        if id <= 0 || id == record.file || !is_package || !is_safe(name) {
            continue;
        }
        if let Some(folder) = addon_folder(&lower_field(file, "category"), name) {
            let size = size(file);
            record.size = record.size.saturating_add(size);
            let path = [folder, b"/", name].concat();
            record.parts.push(Part { id, path, size });
        }
    }
    if !record.parts.is_empty() {
        record.kind = "switchaddons";
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn addons() {
        assert!(is_addon(b"Game (Update 2).pkg") && is_addon(b"Game ADD-ON.pkg"));
        assert!(!is_addon(b"Game.pkg"));
    }
}
