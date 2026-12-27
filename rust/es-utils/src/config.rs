//! The configuration of the system: lines `key=value`, some of them turned off with a `#` or a `;`. Other
//! programs read and write this file too, so what ES does not change stays as it is.

use crate::os;
use crate::replace::{replace, Kind};
use std::collections::{BTreeMap, BTreeSet};
use std::fs;
use std::io;
use std::ops::Bound;
use std::path::{Path, PathBuf};

/// Keys whose line is kept even when the value is the automatic one.
const ALWAYS_WRITTEN: [&[u8]; 1] = [b"audio.device"];

/// What a key is worth when the file does not have it
const FIRST: [(&str, &str); 12] = [
    ("audio.bgmusic", "1"),
    ("global.ai_service_enabled", "0"),
    ("global.netplay_public_announce", "1"),
    ("global.retroachievements", "0"),
    ("global.retroachievements.hardcore", "0"),
    ("global.retroachievements.leaderboards", "0"),
    ("global.retroachievements.screenshot", "0"),
    ("global.retroachievements.verbose", "0"),
    ("kodi.atstartup", "0"),
    ("kodi.enabled", "1"),
    ("system.hostname", "emulationstation"),
    ("wifi.enabled", "0"),
];

fn is_off(line: &[u8]) -> bool {
    line.starts_with(b"#") || line.starts_with(b";")
}

/// The keys and their values, without the empty ones. The last value of a key is the right one.
fn values(text: &[u8]) -> impl Iterator<Item = (&[u8], &[u8])> {
    crate::files::lines(text).filter_map(|line| {
        let equals = line.iter().position(|byte| *byte == b'=')?;
        let (key, value) = (&line[..equals], &line[equals + 1..]);
        (!is_off(line) && !key.is_empty() && !value.is_empty()).then_some((key, value))
    })
}

/// Whether the line gives a value to the key, even if it is turned off.
fn has_key(line: &[u8], key: &[u8]) -> bool {
    let is = |line: &[u8]| {
        line.strip_prefix(key)
            .is_some_and(|rest| rest.starts_with(b"="))
    };
    line.len() > 2 && (is(line) || is_off(line) && is(&line[1..]))
}

/// The text with new values. A key without a value, or with the automatic one, loses its line.
fn with_changes(text: &[u8], changes: &[(&[u8], &[u8])]) -> Vec<u8> {
    let mut lines: Vec<Option<Vec<u8>>> = crate::files::lines(text)
        .map(|line| Some(line.to_vec()))
        .collect();
    for (key, value) in changes {
        let is_automatic = value.is_empty() || *value == b"auto";
        let line = [key, &b"="[..], value].concat();
        let written = (!is_automatic || ALWAYS_WRITTEN.contains(key)).then_some(&line);
        let mut found = false;
        for old in &mut lines {
            if old.as_ref().is_some_and(|old| has_key(old, key)) {
                *old = written.cloned();
                found = true;
            }
        }
        if !found && !is_automatic {
            lines.push(Some(line));
        }
    }
    let mut out = Vec::with_capacity(text.len());
    for line in lines.into_iter().flatten() {
        out.extend(line);
        out.push(b'\n');
    }
    out
}

/// The content of the file, that nobody else can read any more.
pub fn read(path: &Path) -> io::Result<Vec<u8>> {
    let text = fs::read(path)?;
    let _ = os::make_private(path);
    Ok(text)
}

/// Writes the new values in a file that exists.
fn save(path: &Path, changes: &[(&[u8], &[u8])]) -> io::Result<()> {
    let text = with_changes(&read(path)?, changes);
    replace(path, &text, Kind::Private)
}

/// The values of the file, and those that ES changed since it was written
pub struct Config {
    path: PathBuf,
    values: BTreeMap<Vec<u8>, Vec<u8>>,
    changed: BTreeSet<Vec<u8>>,
}

impl Config {
    /// Without values if the file cannot be read: it also gives why.
    pub fn open(path: &Path) -> (Self, io::Result<()>) {
        let text = read(path);
        let mut config = Self {
            path: path.into(),
            values: BTreeMap::new(),
            changed: BTreeSet::new(),
        };
        let result = text.map(|text| {
            for (key, value) in values(&text) {
                config.values.insert(key.into(), value.into());
            }
        });
        (config, result)
    }

    /// Empty if nothing gives it a value.
    pub fn get(&self, key: &[u8]) -> &[u8] {
        if let Some(value) = self.values.get(key) {
            return value;
        }
        let first = FIRST.iter().find(|(name, _)| name.as_bytes() == key);
        first.map_or(b"", |(_, value)| value.as_bytes())
    }

    /// False if the file had this value.
    pub fn set(&mut self, key: &[u8], value: &[u8]) -> bool {
        if self.values.get(key).is_some_and(|old| old == value) {
            return false;
        }
        self.values.insert(key.into(), value.into());
        self.changed.insert(key.into());
        true
    }

    /// The keys of the file, in order
    pub fn keys<'a>(&'a self, start: &'a [u8]) -> impl Iterator<Item = &'a [u8]> {
        let range = (Bound::Included(start), Bound::Unbounded);
        let keys = self.values.range::<[u8], _>(range).map(|(key, _)| &**key);
        keys.take_while(move |key| key.starts_with(start))
    }

    /// Writes what changed, and tells if there was something. After a failure, the next call tries again.
    pub fn save(&mut self) -> io::Result<bool> {
        if self.changed.is_empty() {
            return Ok(false);
        }
        let changes: Vec<_> = self
            .changed
            .iter()
            .map(|key| (&**key, &*self.values[key]))
            .collect();
        save(&self.path, &changes)?;
        self.changed.clear();
        Ok(true)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const TEXT: &[u8] = b"# comment\n\nwifi.enabled=1\n#system.language=fr_FR\n;kodi.enabled=0\n=x\nempty=\nglobal.a=b=c\r\nwifi.enabled=0";

    #[test]
    fn reading() {
        let expected: [(&[u8], &[u8]); 3] = [
            (b"wifi.enabled", b"1"),
            (b"global.a", b"b=c\r"),
            (b"wifi.enabled", b"0"),
        ];
        assert!(values(TEXT).eq(expected));
    }

    #[test]
    fn changing() {
        let change = |text: &[u8], key: &str, value: &str| {
            let text = with_changes(text, &[(key.as_bytes(), value.as_bytes())]);
            String::from_utf8(text).unwrap()
        };
        assert_eq!(change(b"a=1\n#ab=2\n", "ab", "3"), "a=1\nab=3\n");
        assert_eq!(change(b"ab=1\n\nab=2", "ab", "auto"), "\n");
        assert_eq!(change(b"x=1", "ab", "3"), "x=1\nab=3\n");
        assert_eq!(change(b"x=1\n", "ab", ""), "x=1\n");
        assert_eq!(change(b"# ab=1\n", "ab", "2"), "# ab=1\nab=2\n");
        let device = "audio.device";
        assert_eq!(
            change(b"audio.device=x\n", device, "auto"),
            "audio.device=auto\n"
        );
        assert_eq!(change(b"", device, "auto"), "");
        assert_eq!(with_changes(TEXT, &[]), [TEXT, b"\n"].concat());
    }

    #[test]
    fn a_change_is_written_once() {
        let path = std::env::temp_dir().join(format!("es-config-{}.conf", std::process::id()));
        fs::write(&path, "wifi.b=2\nwifi.a=1\nwig=3\n").unwrap();
        let (mut config, result) = Config::open(&path);
        result.unwrap();
        assert!(config.keys(b"wifi").eq([b"wifi.a", b"wifi.b"]));
        assert_eq!(config.keys(b"").count(), 3);
        assert_eq!(
            (config.get(b"kodi.enabled"), config.get(b"x")),
            (&b"1"[..], &b""[..])
        );
        assert!(!config.set(b"wifi.a", b"1"));
        assert!(!config.save().unwrap());
        assert!(config.set(b"kodi.enabled", b"1"));
        assert!(config.save().unwrap() && !config.save().unwrap());
        assert!(fs::read(&path)
            .unwrap()
            .ends_with(b"wig=3\nkodi.enabled=1\n"));

        assert!(config.set(b"wig", b"4"));
        fs::remove_file(&path).unwrap();
        assert!(config.save().is_err() && config.save().is_err());
        assert!(Config::open(&path).1.is_err());
    }

    #[test]
    fn saving() {
        let folder = std::env::temp_dir().join(format!("es-config-{}", std::process::id()));
        fs::create_dir_all(&folder).unwrap();
        let (file, link) = (folder.join("conf"), folder.join("link"));
        assert!(save(&file, &[]).is_err() && !file.exists());
        fs::write(&file, "a=1\n").unwrap();
        fs::write(folder.join("conf.tmp"), "old").unwrap();
        os::symlink("conf", &link).unwrap();

        save(&link, &[(b"password", b"x")]).unwrap();
        assert_eq!(fs::read(&file).unwrap(), b"a=1\npassword=x\n");
        assert!(fs::symlink_metadata(&link).unwrap().is_symlink());
        #[cfg(unix)]
        {
            use std::os::unix::fs::PermissionsExt;
            let rights = fs::metadata(&file).unwrap().permissions().mode();
            assert_eq!(rights & 0o777, 0o600);
        }
        assert_eq!(fs::read_dir(&folder).unwrap().count(), 2);
        fs::remove_dir_all(&folder).unwrap();
    }
}
