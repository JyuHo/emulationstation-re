//! Finds the calls of functions: `upper(name)`, or `name.upper()`, which is the same.

use super::{contains, is_name, is_space, Quotes};
use crate::{case, text::trim};

const OPERATORS: &[u8] = b" &|><=!+-*^/?:";

pub struct Call<'a> {
    /// In lowercase
    pub name: Vec<u8>,
    pub arguments: Vec<&'a [u8]>,
    pub whole: &'a [u8],
}

/// The calls, the last one first. A call in an argument is not in the list: it is found when the argument is
/// evaluated.
pub fn find_calls(text: &[u8]) -> Vec<Call<'_>> {
    let mut calls: Vec<Call> = Vec::new();
    let mut quotes = Quotes::default();
    let mut name_start = 0;
    let mut i = 0;
    while i < text.len() {
        let byte = text[i];
        if quotes.toggle(byte) {
            // the quotes are not in a name, but do not end it either
        } else if byte == b'(' && !quotes.inside() && i != name_start {
            let mut call = Call {
                name: lower(&text[name_start..i]),
                arguments: Vec::new(),
                whole: &[],
            };
            if name_start > 0 && text[name_start - 1] == b'.' {
                let object = object_before(&text[..name_start - 1]);
                if !object.is_empty() {
                    call.arguments.push(object);
                    name_start -= object.len() + 1;
                }
            }

            let Some(end) = read_arguments(text, i + 1, &mut quotes, &mut call.arguments) else {
                break;
            };
            call.whole = &text[name_start..=end];
            calls.retain(|inner| !contains(call.whole, inner.whole));
            calls.push(call);
            i = end;
        } else if !is_name(byte) {
            name_start = i + 1;
        }
        i += 1;
    }

    calls.reverse();
    calls
}

fn lower(name: &[u8]) -> Vec<u8> {
    let mut name = name.to_vec();
    let length = case::make_lower(&mut name);
    name.truncate(length);
    name
}

/// Adds the arguments that begin at `start`, and gives the place of the `)` after them. A comma always
/// separates two arguments, even in the parentheses of an argument.
fn read_arguments<'a>(
    text: &'a [u8],
    mut start: usize,
    quotes: &mut Quotes,
    arguments: &mut Vec<&'a [u8]>,
) -> Option<usize> {
    let first = start;
    let mut depth = 0;
    for at in first..text.len() {
        let byte = text[at];
        if !quotes.is_code(byte) {
            continue;
        }
        match byte {
            b',' => {
                arguments.push(trim(&text[start..at]));
                start = at + 1;
            }
            b'(' => depth += 1,
            b')' if depth > 0 => depth -= 1,
            b')' => {
                if at != start || start != first {
                    arguments.push(trim(&text[start..at]));
                }
                return Some(at);
            }
            _ => {}
        }
    }
    None
}

/// What a method applies to: the end of `text`, back to an operator or to the parenthesis it is in.
fn object_before(text: &[u8]) -> &[u8] {
    let Some(mut at) = text.len().checked_sub(1) else {
        return text;
    };
    while at > 0 && is_space(text[at]) {
        at -= 1;
    }

    let mut quotes = Quotes::default();
    let (mut parentheses, mut braces) = (0, 0);
    while at > 0 {
        let byte = text[at];
        if quotes.is_code(byte) {
            match byte {
                b'(' => parentheses -= 1,
                b')' => parentheses += 1,
                b'{' => braces -= 1,
                b'}' => braces += 1,
                _ if parentheses == 0 && braces == 0 && OPERATORS.contains(&byte) => {
                    return &text[at + 1..];
                }
                _ => {}
            }
        }
        at -= 1;
        if text[at] == b'(' && parentheses == 0 {
            return &text[at + 1..];
        }
    }
    text
}
