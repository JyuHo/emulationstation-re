//! The files `themesettings/<theme>.cfg`: what the user chose for each theme.
//!
//! They have the short names that the older versions of ES know. Each line ends with `\r`.

/// The choices of a theme that have their own setting: their name in the files, and the setting.
const SETTINGS: [(&str, &str); 6] = [
    ("colorset", "ThemeColorSet"),
    ("iconset", "ThemeIconSet"),
    ("menu", "ThemeMenu"),
    ("systemview", "ThemeSystemView"),
    ("gamelistview", "ThemeGamelistView"),
    ("region", "ThemeRegionName"),
];

/// Which settings of the list of games are in the files, with the value that is not written.
const LISTS: [(&str, &str); 2] = [("GamelistViewStyle", "automatic"), ("DefaultGridSize", "")];

pub struct System<'a> {
    pub name: &'a [u8],
    pub theme_folder: &'a [u8],
}

fn own_setting(choice: &[u8]) -> Option<&'static str> {
    SETTINGS
        .iter()
        .find(|(name, _)| name.as_bytes() == choice)
        .map(|(_, setting)| *setting)
}

/// The setting for a choice of a theme.
pub fn setting(choice: &[u8]) -> Vec<u8> {
    match own_setting(choice) {
        Some(setting) => setting.into(),
        None => [b"subset.", choice].concat(),
    }
}

/// The setting for a choice of a theme that is only for some systems.
pub fn system_setting(theme_folder: &[u8], choice: &[u8]) -> Vec<u8> {
    [b"subset.", theme_folder, b".", choice].concat()
}

/// The content of the file, empty if the user chose nothing.
pub fn write(choices: &[&[u8]], systems: &[System], get: impl Fn(&[u8]) -> Vec<u8>) -> Vec<u8> {
    let mut file = Vec::new();
    let mut add = |name: &[u8], setting: &[u8], default: &str| {
        let value = get(setting);
        if !value.is_empty() && value != default.as_bytes() {
            file.extend([name, b"=", &value, b"\r"].concat());
        }
    };

    for choice in choices {
        let setting = setting(choice);
        let name = if own_setting(choice).is_some() {
            choice
        } else {
            &setting[..]
        };
        add(name, &setting, "");
        for system in systems {
            let setting = system_setting(system.theme_folder, choice);
            add(&setting, &setting, "");
        }
    }
    for (name, default) in LISTS {
        add(name.as_bytes(), name.as_bytes(), default);
    }
    for system in systems {
        for end in [".defaultView", ".gridSize"] {
            let name = [system.name, end.as_bytes()].concat();
            add(&name, &name, "");
        }
    }
    file
}

/// Gives the settings of a file, with their values. The names that are not known are left out.
pub fn read(file: &[u8], mut set: impl FnMut(&[u8], &[u8])) {
    for line in file.split(|byte| *byte == b'\r') {
        let Some(equal) = line.iter().position(|byte| *byte == b'=') else {
            continue;
        };
        let (name, value) = (&line[..equal], &line[equal + 1..]);
        if name.is_empty() || value.is_empty() || matches!(name[0], b'#' | b';') {
            continue;
        }
        let has = |part: &str| name.windows(part.len()).any(|at| at == part.as_bytes());
        let is_list = LISTS.iter().any(|(list, _)| list.as_bytes() == name);
        if let Some(setting) = own_setting(name) {
            set(setting.as_bytes(), value);
        } else if is_list || has(".defaultView") || has(".gridSize") || name.starts_with(b"subset.")
        {
            set(name, value);
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const FILE: &str =
        "colorset=dark\rsubset.logos=big\rsubset.snes.logos=small\rGamelistViewStyle=grid\r\
                        snes.defaultView=basic\rsnes.gridSize=3x2\r";

    #[test]
    fn a_file() {
        let get = |name: &[u8]| -> Vec<u8> {
            match std::str::from_utf8(name).unwrap() {
                "ThemeColorSet" => "dark",
                "subset.logos" => "big",
                "subset.snes.logos" => "small",
                "GamelistViewStyle" => "grid",
                "snes.defaultView" => "basic",
                "snes.gridSize" => "3x2",
                _ => "",
            }
            .into()
        };
        let systems = [System {
            name: b"snes",
            theme_folder: b"snes",
        }];
        let file = write(&[b"colorset", b"region", b"logos"], &systems, get);
        assert_eq!(String::from_utf8(file).unwrap(), FILE);

        let mut read_back = Vec::new();
        read(FILE.as_bytes(), |name, value| {
            assert_eq!(get(name), value);
            read_back.push(name.to_vec());
        });
        assert_eq!(read_back.len(), 6);
    }

    #[test]
    fn nothing_chosen() {
        let automatic = |name: &[u8]| {
            if name == b"GamelistViewStyle" {
                b"automatic".to_vec()
            } else {
                Vec::new()
            }
        };
        assert!(write(&[b"menu"], &[], automatic).is_empty());
    }

    #[test]
    fn lines_left_out() {
        let file = b"#menu=a\r;menu=a\rmenu\r=a\rmenu=\rother=a\r\nmenu=a\rmenu=last=one";
        let mut found = Vec::new();
        read(file, |name, value| {
            found.push((name.to_vec(), value.to_vec()))
        });
        assert_eq!(found, [(b"ThemeMenu".to_vec(), b"last=one".to_vec())]);
    }
}
