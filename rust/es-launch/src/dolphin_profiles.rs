// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

//! The profiles of pads that the player saved in Dolphin. A profile is for a pad, that it names in each of its lines:
//! it can be used for another pad of the same name.

use crate::config::load;
use crate::dolphin_pads::Device;
use crate::files::{list, split_name};
use es_utils::ini::Ini;
use es_utils::text::replace;
use std::path::Path;

/// "evdev/0/Pad" for Batocera, "SDL/0/Pad" for ES: how the pad is read, its number and its name
fn parse(device: &[u8]) -> Option<(&[u8], i32, &[u8])> {
    let mut parts = device.splitn(3, |c| *c == b'/');
    let (source, number, name) = (parts.next()?, parts.next()?, parts.next()?);
    let is_number = number.iter().all(u8::is_ascii_digit);
    let number = std::str::from_utf8(number).ok().filter(|_| is_number)?;
    (!name.is_empty()).then_some((source, number.parse().ok()?, name))
}

fn is_same_name(name: &[u8], other: &[u8]) -> bool {
    let dot = |c: &u8| if *c == b',' { b'.' } else { *c };
    name.iter().map(dot).eq(other.iter().map(dot))
}

/// Copies the profile of this pad, else that of another one with the same name. False when there is none.
pub fn apply(ini: &mut Ini, section: &str, folder: &Path, device: &Device) -> bool {
    let files = list(folder).filter(|file| split_name(file).1 == b".ini" && file.is_file());
    let mut files: Vec<_> = files.collect();
    files.sort();
    let profiles = files.iter().map(|file| load(file)).filter_map(|profile| {
        let saved = profile.get(b"Profile", b"Device")?.to_vec();
        let (_, number, name) = parse(&saved)?;
        let is_same = is_same_name(name, &device.name);
        is_same.then_some((number, saved, profile))
    });
    let mut profiles: Vec<_> = profiles.collect();
    // the first one in the order of the names, after the one that has the same number
    let same = profiles
        .iter()
        .position(|(number, ..)| *number == device.number);
    if profiles.is_empty() {
        return false;
    }
    let (_, saved, profile) = profiles.swap_remove(same.unwrap_or(0));
    let Some((source, number, name)) = parse(&saved) else {
        return false;
    };

    let (section, new) = (section.as_bytes(), device.text());
    let number = number.to_string();
    let old =
        [source, b"evdev", b"SDL"].map(|source| [source, number.as_bytes(), name].join(&b'/'));
    for (key, value) in profile
        .entries(b"Profile")
        .filter(|(key, _)| *key != b"Device")
    {
        let mut value = value.to_vec();
        for old in &old {
            let mut replaced = Vec::new();
            replace(&value, old, &new, |part| replaced.extend(part));
            value = replaced;
        }
        ini.set(section, key, &value);
    }
    ini.set(section, b"Device", &new);
    true
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_device_has_three_parts() {
        assert_eq!(
            parse(b"evdev/12/a/b"),
            Some((&b"evdev"[..], 12, &b"a/b"[..]))
        );
        for text in [
            "",
            "SDL/1",
            "SDL/1/",
            "SDL//a",
            "SDL/-1/a",
            "SDL/99999999999/a",
        ] {
            assert_eq!(parse(text.as_bytes()), None, "{text}");
        }
    }
}
