//! Web addresses: `https://site/path?key=value&other=value`.

pub struct Uri<'a> {
    /// All that comes before the path. Empty if the address has no `://`.
    site: &'a [u8],
    path: &'a [u8],
    arguments: Vec<(&'a [u8], &'a [u8])>,
}

/// What is before and after the first `byte`.
fn split_at_byte(text: &[u8], byte: u8) -> Option<(&[u8], &[u8])> {
    let index = text.iter().position(|other| *other == byte)?;
    Some((&text[..index], &text[index + 1..]))
}

impl<'a> Uri<'a> {
    /// Arguments without a `=` are left out.
    pub fn new(url: &'a [u8]) -> Self {
        let (address, arguments) = split_at_byte(url, b'?').unwrap_or((url, b""));
        let start = address.windows(3).position(|part| part == b"://");
        let site_start = start.map_or(0, |start| start + 3);
        let slash = address[site_start..].iter().position(|byte| *byte == b'/');
        let site_end = slash.map_or(address.len(), |slash| site_start + slash);
        Uri {
            site: &address[..site_end],
            path: address.get(site_end + 1..).unwrap_or_default(),
            arguments: arguments
                .split(|byte| *byte == b'&')
                .filter_map(|argument| split_at_byte(argument, b'='))
                .collect(),
        }
    }

    /// The first argument with this key.
    pub fn argument(&self, key: &[u8]) -> Option<&'a [u8]> {
        let mut arguments = self.arguments.iter();
        arguments
            .find(|(name, _)| *name == key)
            .map(|(_, value)| *value)
    }

    /// Replaces all the arguments with this key by one, at the end.
    pub fn set_argument(&mut self, key: &'a [u8], value: &'a [u8]) {
        self.arguments.retain(|(name, _)| *name != key);
        self.arguments.push((key, value));
    }

    pub fn write(&self, mut out: impl FnMut(&[u8])) {
        out(self.site);
        out(b"/");
        out(self.path);
        for (index, (key, value)) in self.arguments.iter().enumerate() {
            out(if index == 0 { b"?" } else { b"&" });
            out(key);
            out(b"=");
            out(value);
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn text(uri: &Uri) -> String {
        let mut out = Vec::new();
        uri.write(|piece| out.extend_from_slice(piece));
        String::from_utf8(out).unwrap()
    }

    #[test]
    fn addresses() {
        for (url, expected) in [
            (
                "https://a.fr/b/c.php?x=1&y=2",
                "https://a.fr/b/c.php?x=1&y=2",
            ),
            ("https://a.fr:80", "https://a.fr:80/"),
            ("https://a.fr/?x&y=2&&z=", "https://a.fr/?y=2&z="),
            ("https://a.fr?x=1", "https://a.fr/?x=1"),
            (
                "https://a.fr/b?u=http://c/d?e=f",
                "https://a.fr/b?u=http://c/d?e=f",
            ),
            ("a.fr/b?x=1", "a.fr/b?x=1"),
            ("", "/"),
        ] {
            assert_eq!(text(&Uri::new(url.as_bytes())), expected);
        }
    }

    #[test]
    fn arguments() {
        let mut uri = Uri::new(b"https://a.fr/b?x=1&y=2&x=3");
        assert_eq!(uri.argument(b"x"), Some(&b"1"[..]));
        assert_eq!(uri.argument(b"z"), None);
        uri.set_argument(b"x", b"4");
        assert_eq!(text(&uri), "https://a.fr/b?y=2&x=4");
    }
}
