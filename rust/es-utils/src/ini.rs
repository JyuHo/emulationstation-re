//! INI files as the emulators write them: `[Section]` headers and `Key = Value` lines. Sections, keys and comments
//! keep their order, so what the player changed in the menus of an emulator survives. Names are case-sensitive.

use crate::text::trim_line;

struct Line {
    /// Empty for a comment or a blank line
    key: Vec<u8>,
    /// The whole line for a comment
    value: Vec<u8>,
}

struct Section {
    /// Empty for the lines before the first header
    name: Vec<u8>,
    lines: Vec<Line>,
}

impl Section {
    /// Where a key is. A comment has none, even for an empty key.
    fn position(&self, key: &[u8]) -> Option<usize> {
        let mut lines = self.lines.iter();
        lines.position(|line| !line.key.is_empty() && line.key == key)
    }

    /// After the last key, before the blank lines that separate it from the next section
    fn add(&mut self, key: &[u8], value: &[u8]) {
        let last = self.lines.iter().rposition(|line| !line.key.is_empty());
        let line = Line {
            key: key.to_vec(),
            value: value.to_vec(),
        };
        self.lines.insert(last.map_or(0, |last| last + 1), line);
    }
}

pub struct Ini {
    sections: Vec<Section>,
    separator: Vec<u8>,
}

impl Default for Ini {
    fn default() -> Self {
        Ini {
            sections: Vec::new(),
            separator: b" = ".to_vec(),
        }
    }
}

/// The key and the value of a line, or None for a comment, a blank line or a text without a key
fn key_and_value(line: &[u8]) -> Option<(&[u8], &[u8])> {
    if matches!(line.first(), None | Some(b'#' | b';')) {
        return None;
    }
    let equal = line.iter().position(|&byte| byte == b'=')?;
    let key = trim_line(&line[..equal]);
    (!key.is_empty()).then(|| (key, trim_line(&line[equal + 1..])))
}

impl Ini {
    pub fn parse(text: &[u8]) -> Self {
        let mut ini = Ini::default();
        // PPSSPP writes a byte order mark
        let text = text.strip_prefix(b"\xEF\xBB\xBF").unwrap_or(text);
        if text.is_empty() {
            return ini;
        }

        let mut current = None;
        for line in text
            .strip_suffix(b"\n")
            .unwrap_or(text)
            .split(|&byte| byte == b'\n')
        {
            let line = trim_line(line);
            if let [b'[', name @ .., b']'] = line {
                current = Some(ini.get_or_add(trim_line(name)));
                continue;
            }

            let index = *current.get_or_insert_with(|| ini.get_or_add(b""));
            let section = &mut ini.sections[index];
            let (key, value) = key_and_value(line).unwrap_or((b"", line));
            // a key written twice keeps its last value, as the emulators read it
            match section.position(key) {
                Some(position) => section.lines[position].value = value.to_vec(),
                None => section.lines.push(Line {
                    key: key.to_vec(),
                    value: value.to_vec(),
                }),
            }
        }
        ini
    }

    fn find(&self, name: &[u8]) -> Option<&Section> {
        self.sections.iter().find(|section| section.name == name)
    }

    fn get_or_add(&mut self, name: &[u8]) -> usize {
        if let Some(index) = self
            .sections
            .iter()
            .position(|section| section.name == name)
        {
            return index;
        }
        // the keys before the first header belong to no section: they must stay first
        let index = if name.is_empty() {
            0
        } else {
            self.sections.len()
        };
        let section = Section {
            name: name.to_vec(),
            lines: Vec::new(),
        };
        self.sections.insert(index, section);
        index
    }

    pub fn get(&self, section: &[u8], key: &[u8]) -> Option<&[u8]> {
        let section = self.find(section)?;
        let position = section.position(key)?;
        Some(&section.lines[position].value)
    }

    pub fn has_section(&self, section: &[u8]) -> bool {
        self.find(section).is_some()
    }

    /// The keys and values of a section, in the order of the file
    pub fn entries(&self, section: &[u8]) -> impl Iterator<Item = (&[u8], &[u8])> {
        let lines = self
            .find(section)
            .into_iter()
            .flat_map(|found| &found.lines);
        lines
            .filter(|line| !line.key.is_empty())
            .map(|line| (&line.key[..], &line.value[..]))
    }

    /// Adds the section, empty, when it is missing
    pub fn add_section(&mut self, section: &[u8]) {
        self.get_or_add(section);
    }

    /// Adds the section and the key at the end when they are missing
    pub fn set(&mut self, section: &[u8], key: &[u8], value: &[u8]) {
        if key.is_empty() {
            return;
        }
        let index = self.get_or_add(section);
        let section = &mut self.sections[index];
        if let Some(position) = section.position(key) {
            section.lines[position].value = value.to_vec();
            return;
        }
        section.add(key, value);
    }

    /// Writes the key once more after the last one, for the emulators that read several values. Only the last value is
    /// kept when the file is read again.
    pub fn add(&mut self, section: &[u8], key: &[u8], value: &[u8]) {
        let index = self.get_or_add(section);
        self.sections[index].add(key, value);
    }

    pub fn remove(&mut self, section: &[u8], key: &[u8]) {
        for found in self
            .sections
            .iter_mut()
            .filter(|other| other.name == section)
        {
            found
                .lines
                .retain(|line| line.key.is_empty() || line.key != key);
        }
    }

    pub fn remove_section(&mut self, section: &[u8]) {
        self.sections.retain(|other| other.name != section);
    }

    /// What is written between a key and its value: `=` alone for the emulators that do not trim keys
    pub fn set_separator(&mut self, separator: &[u8]) {
        self.separator = separator.to_vec();
    }

    pub fn to_text(&self) -> Vec<u8> {
        let mut out = Vec::new();
        let mut needs_blank = false;
        for section in &self.sections {
            if !section.name.is_empty() {
                // a blank line between sections, unless the one before already ends with one
                if needs_blank {
                    out.push(b'\n');
                }
                out.extend([b"[", &section.name[..], b"]\n"].concat());
                needs_blank = true;
            }
            for Line { key, value } in &section.lines {
                if !key.is_empty() {
                    out.extend([&key[..], &self.separator].concat());
                }
                out.extend(value);
                out.push(b'\n');
                needs_blank = !(key.is_empty() && value.is_empty());
            }
        }
        out
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn keeps_what_it_does_not_change() {
        let mut ini =
            Ini::parse(b"\xEF\xBB\xBF; c\r\n[A]\nx = 1\ny=2\n\n[B]\n# d\nz = 3 = 4\ntext");
        assert_eq!(ini.get(b"B", b"z"), Some(&b"3 = 4"[..]));
        assert_eq!(ini.get(b"B", b""), None);
        ini.set(b"A", b"w", b"5");
        ini.remove(b"A", b"x");
        ini.set(b"", b"first", b"6");
        let text = b"first = 6\n; c\n\n[A]\ny = 2\nw = 5\n\n[B]\n# d\nz = 3 = 4\ntext\n";
        assert_eq!(ini.to_text(), text);
        assert_eq!(ini.entries(b"A").count(), 2);
    }

    #[test]
    fn a_key_can_have_several_values() {
        let mut ini = Ini::parse(b"[A]\nx = 1\n\n[B]\n");
        ini.add(b"A", b"x", b"2");
        assert_eq!(ini.to_text(), b"[A]\nx = 1\nx = 2\n\n[B]\n");
        ini.remove(b"A", b"x");
        assert_eq!(ini.entries(b"A").count(), 0);
    }

    #[test]
    fn last_value_wins() {
        let ini = Ini::parse(b"[A]\nx=1\n[B]\n[ A ]\nx=2\n= 3\n");
        assert_eq!(ini.get(b"A", b"x"), Some(&b"2"[..]));
        assert_eq!(ini.to_text(), b"[A]\nx = 2\n= 3\n\n[B]\n");
    }
}
