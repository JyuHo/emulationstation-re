//! The BIOS files that the emulators miss, as `batocera-systems` tells them.

/// `INVALID` if the file is there but is not the right one, else `MISSING` or `UNTESTED`.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Missing {
    pub status: Vec<u8>,
    /// `-` if there are several, or none.
    pub md5: Vec<u8>,
    pub path: Vec<u8>,
}

#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct System {
    pub name: Vec<u8>,
    pub files: Vec<Missing>,
}

fn missing(line: &[u8]) -> Option<Missing> {
    let mut words = line.splitn(3, |byte| *byte == b' ').map(<[u8]>::to_vec);
    Some(Missing {
        status: words.next()?,
        md5: words.next()?,
        path: words.next()?,
    })
}

/// Reads the answer of the script: `> system`, then `status md5 path` for each file.
pub fn read(lines: &[&[u8]]) -> Vec<System> {
    let mut systems: Vec<System> = Vec::new();
    for line in lines {
        if let Some(name) = line.strip_prefix(b"> ") {
            systems.push(System {
                name: name.into(),
                files: Vec::new(),
            });
        } else if let (Some(system), Some(file)) = (systems.last_mut(), missing(line)) {
            system.files.push(file);
        }
    }
    systems
}

/// What follows the status of a file.
pub fn after_status(md5: &[u8]) -> Vec<u8> {
    match md5 {
        b"" | b"-" => Vec::new(),
        _ => [b" - MD5: ", md5].concat(),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn reads_the_files_of_each_system() {
        let lines: [&[u8]; 7] = [
            b"MISSING - bios/lost.bin",
            b"> snes",
            b"MISSING - bios/one file.bin",
            b"INVALID 0123 bios/two.bin",
            b"bad line",
            b"> empty",
            b"> snes",
        ];
        let systems = read(&lines);
        let names: Vec<&[u8]> = systems.iter().map(|system| &system.name[..]).collect();
        assert_eq!(names, [b"snes".as_slice(), b"empty", b"snes"]);
        assert_eq!(systems[0].files.len(), 2);
        assert_eq!(systems[0].files[0].path, b"bios/one file.bin");
        assert_eq!(systems[0].files[1].status, b"INVALID");
        assert!(systems[1].files.is_empty());
    }

    #[test]
    fn a_known_sum_follows_the_status() {
        assert_eq!(after_status(b"0123"), b" - MD5: 0123");
        assert_eq!(after_status(b"-"), b"");
        assert_eq!(after_status(b""), b"");
    }
}
