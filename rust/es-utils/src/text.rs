//! Cutting and replacing text. Text is bytes, usually UTF-8: file names do not have to be.
//!
//! The functions that build a text give it piece by piece to `out`, and the ones that find several
//! texts give them one by one, so that the caller stores them as it likes.

const BLANKS: &[u8] = b" \t\r\n";

/// What the shell would interpret in a word.
const SHELL_SPECIAL: &[u8] = b"\\ \t'\"!$^&*(){}[]?;<>`|#~";

/// Position of `what` in `text`, from `start` on.
pub(crate) fn find(text: &[u8], what: &[u8], start: usize) -> Option<usize> {
    let first = *what.first()?;
    let last_start = text.len().checked_sub(what.len())?;
    let mut position = start;
    while position <= last_start {
        position += text[position..=last_start]
            .iter()
            .position(|b| *b == first)?;
        if text[position..].starts_with(what) {
            return Some(position);
        }
        position += 1;
    }
    None
}

fn find_byte(text: &[u8], byte: u8, start: usize) -> Option<usize> {
    let position = text.get(start..)?.iter().position(|b| *b == byte)?;
    Some(start + position)
}

/// True when `text` starts with `start`. Both end at their first zero byte, as in C.
pub fn starts_with(text: &[u8], start: &[u8]) -> bool {
    if start.contains(&0) {
        return until_zero(text) == until_zero(start);
    }
    text.starts_with(start)
}

/// The part before the first zero byte, where C stops reading.
pub fn until_zero(text: &[u8]) -> &[u8] {
    &text[..find_byte(text, 0, 0).unwrap_or(text.len())]
}

/// `text` without the blanks around it.
pub fn trim(text: &[u8]) -> &[u8] {
    let is_text = |byte: &u8| !BLANKS.contains(byte);
    let Some(start) = text.iter().position(is_text) else {
        return &[];
    };
    let end = text
        .iter()
        .rposition(is_text)
        .map_or(start, |last| last + 1);
    &text[start..end]
}

/// Without the spaces and tabs around it, nor the end of a line of Windows
pub fn trim_line(mut text: &[u8]) -> &[u8] {
    while let [b' ' | b'\t', rest @ ..] = text {
        text = rest;
    }
    while let [rest @ .., b' ' | b'\t' | b'\r'] = text {
        text = rest;
    }
    text
}

pub fn replace(text: &[u8], what: &[u8], with: &[u8], mut out: impl FnMut(&[u8])) {
    let mut start = 0;
    while let Some(found) = find(text, what, start) {
        out(&text[start..found]);
        out(with);
        start = found + what.len();
    }
    out(&text[start..]);
}

/// `text` as one word for the shell, in single quotes.
pub fn shell_quote(text: &[u8], mut out: impl FnMut(&[u8])) {
    out(b"'");
    replace(text, b"'", b"'\\''", &mut out);
    out(b"'");
}

/// `text` as one word for the shell, with backslashes: a plain path stays readable.
pub fn shell_escape(text: &[u8], mut out: impl FnMut(&[u8])) {
    let mut start = 0;
    for (i, byte) in text.iter().enumerate() {
        if *byte == b'\n' {
            out(&text[start..i]);
            out(b"'\n'"); // a backslash before a newline would join the lines
            start = i + 1;
        } else if SHELL_SPECIAL.contains(byte) {
            out(&text[start..i]);
            out(b"\\");
            start = i;
        }
    }
    out(&text[start..]);
}

/// `text` without what is in parentheses or brackets, nested ones included, then trimmed.
pub fn remove_parenthesis(text: &[u8]) -> Vec<u8> {
    let mut text = text.to_vec();
    loop {
        let mut done = true;
        for (open, close) in [(b'(', b')'), (b'[', b']')] {
            let Some(end) = find_byte(&text, close, 0) else {
                continue;
            };
            if let Some(start) = text[..end].iter().rposition(|b| *b == open) {
                text.drain(start..=end);
                done = false;
            }
        }
        if done {
            return trim(&text).to_vec();
        }
    }
}

/// `html` without its tags, then trimmed. A `<` that is never closed is kept.
pub fn remove_html_tags(html: &[u8]) -> Vec<u8> {
    let mut text = Vec::with_capacity(html.len());
    let mut start = 0;
    while let Some(open) = find_byte(html, b'<', start) {
        let Some(close) = find_byte(html, b'>', open) else {
            break;
        };
        text.extend_from_slice(&html[start..open]);
        start = close + 1;
    }
    text.extend_from_slice(&html[start..]);
    trim(&text).to_vec()
}

/// The parts of `text` between the separators. An empty text has none.
pub fn split(text: &[u8], separator: u8, skip_empty: bool, mut found: impl FnMut(&[u8])) {
    if text.is_empty() {
        return;
    }
    for part in until_zero(text).split(|byte| *byte == separator) {
        if !skip_empty || !part.is_empty() {
            found(part);
        }
    }
}

/// Like `split` with several separators, but nothing is given after a separator that ends the text.
pub fn split_any(text: &[u8], separators: &[u8], skip_empty: bool, mut found: impl FnMut(&[u8])) {
    let mut parts = text.split(|byte| separators.contains(byte)).peekable();
    while let Some(part) = parts.next() {
        let ends_text = parts.peek().is_none();
        if !part.is_empty() || !(skip_empty || ends_text) {
            found(part);
        }
    }
}

/// The texts between `open` and `close`, with them if `keep` is set. Empty ones are left out.
pub fn extract(text: &[u8], open: &[u8], close: &[u8], keep: bool, mut found: impl FnMut(&[u8])) {
    let mut position = 0;
    while let Some(start) = find(text, open, position) {
        let inside = start + open.len();
        let Some(end) = find(text, close, inside) else {
            return;
        };
        position = end + close.len();

        let part = if keep {
            &text[start..position]
        } else {
            &text[inside..end]
        };
        if !part.is_empty() {
            found(part);
        }
    }
}

/// The `%d` and `%%` of a translated template, filled with the numbers in order.
pub fn format_ints(template: &[u8], values: &[i32]) -> Vec<u8> {
    let mut numbers = values.iter().map(i32::to_string);
    let mut out = Vec::with_capacity(template.len() + 16);
    let mut at = 0;
    while at < template.len() {
        if template[at] == b'%' && at + 1 < template.len() {
            match template[at + 1] {
                b'%' => {
                    out.push(b'%');
                    at += 2;
                    continue;
                }
                b'd' => {
                    if let Some(number) = numbers.next() {
                        out.extend_from_slice(number.as_bytes());
                    } else {
                        out.extend_from_slice(b"%d");
                    }
                    at += 2;
                    continue;
                }
                _ => {}
            }
        }
        out.push(template[at]);
        at += 1;
    }
    out
}

#[cfg(test)]
mod tests {
    use super::*;

    fn text(write: impl FnOnce(&mut dyn FnMut(&[u8]))) -> String {
        let mut all = Vec::new();
        write(&mut |piece| all.extend_from_slice(piece));
        String::from_utf8(all).unwrap()
    }

    fn list(write: impl FnOnce(&mut dyn FnMut(&[u8]))) -> Vec<String> {
        let mut all = Vec::new();
        write(&mut |part| all.push(String::from_utf8(part.to_vec()).unwrap()));
        all
    }

    #[test]
    fn trimming() {
        assert_eq!(trim(b" \t a b \r\n"), b"a b");
        assert_eq!(trim(b" \n"), b"");
        assert_eq!(trim(b""), b"");
        assert_eq!(trim(b"x"), b"x");
    }

    #[test]
    fn replacing() {
        let of = |t: &str, a: &str, b: &str| {
            text(|out| replace(t.as_bytes(), a.as_bytes(), b.as_bytes(), out))
        };
        assert_eq!(of("a.b.c", ".", "--"), "a--b--c");
        assert_eq!(of("aaa", "aa", "a"), "aa");
        assert_eq!(of("abc", "", "x"), "abc");
        assert_eq!(of("", "a", "x"), "");
        assert_eq!(of("ababac", "abac", ""), "ab");
    }

    #[test]
    fn shell_words() {
        assert_eq!(text(|out| shell_quote(b"it's", out)), "'it'\\''s'");
        assert_eq!(text(|out| shell_escape(b"a b\n$c", out)), "a\\ b'\n'\\$c");
    }

    #[test]
    fn removing() {
        assert_eq!(remove_parenthesis(b"Game (USA) [!]"), b"Game");
        assert_eq!(remove_parenthesis(b"a (b (c) d) e"), b"a  e");
        assert_eq!(remove_parenthesis(b") a (b)"), b") a (b)");
        assert_eq!(remove_html_tags(b"<p>a <b>b</b></p> 1 < 2"), b"a b 1 < 2");
    }

    #[test]
    fn splitting() {
        assert_eq!(
            list(|f| split(b"a,,b,", b',', false, f)),
            ["a", "", "b", ""]
        );
        assert_eq!(list(|f| split(b"a,,b,", b',', true, f)), ["a", "b"]);
        assert!(list(|f| split(b"", b',', false, f)).is_empty());
        assert_eq!(
            list(|f| split_any(b"a;,b,", b",;", false, f)),
            ["a", "", "b"]
        );
        assert_eq!(list(|f| split_any(b"a;,b,", b",;", true, f)), ["a", "b"]);
    }

    #[test]
    fn extracting() {
        assert_eq!(
            list(|f| extract(b"${a} ${} ${b", b"${", b"}", false, f)),
            ["a"]
        );
        assert_eq!(
            list(|f| extract(b"<a><b>", b"<", b">", true, f)),
            ["<a>", "<b>"]
        );
        assert!(list(|f| extract(b"abc", b"", b"c", false, f)).is_empty());
    }

    #[test]
    fn filling_templates() {
        assert_eq!(format_ints(b"100%% of %d", &[7]), b"100% of 7");
        assert_eq!(format_ints(b"%d %d", &[7]), b"7 %d");
        assert_eq!(format_ints(b"%s", &[7]), b"%s");
    }
}
