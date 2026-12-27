//! Cuts a condition: `test ? yes : no`.

use super::{is_space, Quotes};
use crate::text::trim;

pub struct Condition<'a> {
    /// The whole text, if it is not a condition
    pub test: &'a [u8],
    /// Each part can be a condition too
    pub parts: Option<Box<(Condition<'a>, Condition<'a>)>>,
    /// The condition in the text. Empty if it is not complete
    pub whole: &'a [u8],
}

impl<'a> Condition<'a> {
    fn incomplete(test: &'a [u8]) -> Self {
        Condition {
            test,
            parts: None,
            whole: &[],
        }
    }
}

/// The first condition of a text.
pub fn parse(text: &[u8]) -> Condition<'_> {
    let mut quotes = Quotes::default();
    let mark = text
        .iter()
        .position(|byte| quotes.is_code(*byte) && *byte == b'?');
    let Some(mark) = mark else {
        return Condition::incomplete(text);
    };

    let start = test_start(text, mark);
    let test = trim(&text[start..mark]);
    let Some(colon) = part_end(text, mark + 1, false).filter(|end| text[*end] == b':') else {
        return Condition::incomplete(test);
    };

    let no_start = colon + 1;
    let (no, end) = match part_end(text, no_start, true) {
        // one more `:` than there are `?`: the old rule is to take everything
        Some(end) if text[end] == b':' => (&text[no_start..], colon),
        end => {
            let end = end.unwrap_or(text.len());
            (&text[no_start..end], end)
        }
    };
    let yes = trim(&text[mark + 1..colon]);
    Condition {
        test,
        parts: Some(Box::new((parse(yes), parse(trim(no))))),
        whole: trim(&text[start..end]),
    }
}

/// Goes back from the `?` to the parenthesis the condition is in, or to the start of the text.
fn test_start(text: &[u8], mark: usize) -> usize {
    let mut at = mark.saturating_sub(1);
    while at > 0 && is_space(text[at]) {
        at -= 1;
    }

    let mut quotes = Quotes::default();
    let mut depth = 0;
    let mut in_parentheses = false; // the test ends with a parenthesis: it is what is in it
    while at > 0 {
        let byte = text[at];
        if quotes.is_code(byte) {
            if byte == b'(' {
                depth -= 1;
                if depth < 0 || (depth == 0 && in_parentheses) {
                    break;
                }
            } else if byte == b')' {
                in_parentheses |= depth == 0;
                depth += 1;
            }
        }
        at -= 1;
        if text[at] == b'(' && depth == 0 {
            return at + 1;
        }
    }
    at
}

/// The `:` that ends a part, leaving those of the conditions in it. The last part also ends at a `)` that
/// was opened before it.
fn part_end(text: &[u8], start: usize, last: bool) -> Option<usize> {
    let mut quotes = Quotes::default();
    let (mut depth, mut conditions) = (0, 0);
    for (at, byte) in text.iter().enumerate().skip(start) {
        if !quotes.is_code(*byte) {
            continue;
        }
        match byte {
            b'(' => depth += 1,
            b')' => {
                depth -= 1;
                if last && depth < 0 {
                    return Some(at);
                }
            }
            b'?' if depth == 0 => conditions += 1,
            b':' if depth == 0 && conditions == 0 => return Some(at),
            b':' if depth == 0 => conditions -= 1,
            _ => {}
        }
    }
    None
}
