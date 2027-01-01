//! The remaining rules for texts of the interface: plurals, placeholders and joined words.
//! C++ keeps the components, the objects and gettext; it gives the translated texts to the callbacks.

use crate::text::until_zero;

/// A plural text of gettext. The names are the ones of `EsUiPlural` in `es_rust_ui_texts.h`.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Plural {
    StartsInDays,
    DaysLeft,
    PlayersWaiting,
    SecondsToAnswer,
    Accounts,
    Collections,
    Items,
    Games,
    FolderGames,
}

/// The translated texts that C++ gives, as gettext (`_`, `ngettext`, `pgettext`) makes them.
pub trait Texts {
    /// A text of the interface. Only translated when `is_translated` is true.
    fn translate(&mut self, text: &[u8], is_translated: bool) -> Vec<u8>;

    /// `ngettext(singular, plural, count)`, without filling the placeholders.
    fn plural(&mut self, plural: Plural, count: i32) -> Vec<u8>;

    /// `pgettext("joystick", text)`.
    fn joystick(&mut self, text: &[u8]) -> Vec<u8>;

    /// A text of `settings_page.rs`: translated when its flag says so.
    fn label(&mut self, label: crate::settings_page::Label) -> Vec<u8> {
        self.translate(label.text.as_bytes(), label.is_translated)
    }
}

/// An argument of a translated template.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Value<'a> {
    Int(i32),
    Text(&'a [u8]),
}

/// Fills the `%i`, `%d`, `%s` and `%%` of a translated template, in order.
/// `%s` stops at its first zero byte, as `snprintf` does.
pub fn format_template(template: &[u8], values: &[Value]) -> Vec<u8> {
    let mut out = Vec::with_capacity(template.len() + 16);
    let mut used = 0usize;
    let mut at = 0usize;
    while at < template.len() {
        if template[at] != b'%' || at + 1 >= template.len() {
            out.push(template[at]);
            at += 1;
            continue;
        }
        let spec = template[at + 1];
        if spec == b'%' {
            out.push(b'%');
            at += 2;
            continue;
        }
        let value = values.get(used);
        let written = match (spec, value) {
            (b'i' | b'd', Some(Value::Int(number))) => {
                out.extend_from_slice(number.to_string().as_bytes());
                true
            }
            (b's', Some(Value::Text(text))) => {
                out.extend_from_slice(until_zero(text));
                true
            }
            _ => false,
        };
        if written {
            used += 1;
            at += 2;
        } else {
            out.push(b'%');
            at += 1;
        }
    }
    out
}

/// [`format_template`] cut as `snprintf` into a buffer of `capacity` bytes (with its final zero).
pub fn format_limited(template: &[u8], values: &[Value], capacity: usize) -> Vec<u8> {
    let mut out = format_template(template, values);
    let limit = capacity.saturating_sub(1);
    if out.len() > limit {
        out.truncate(limit);
    }
    out
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::settings_page::{raw, tr};

    struct Word {
        translated: bool,
        plural: bool,
        joystick: bool,
    }

    impl Texts for Word {
        fn translate(&mut self, text: &[u8], is_translated: bool) -> Vec<u8> {
            self.translated |= is_translated;
            if is_translated {
                let mut out = b"<".to_vec();
                out.extend_from_slice(text);
                out.push(b'>');
                out
            } else {
                text.to_vec()
            }
        }

        fn plural(&mut self, plural: Plural, count: i32) -> Vec<u8> {
            self.plural = true;
            format!("[{}:{}] %i", plural as u8, count).into_bytes()
        }

        fn joystick(&mut self, text: &[u8]) -> Vec<u8> {
            self.joystick = true;
            text.to_vec()
        }
    }

    #[test]
    fn placeholders_fill_their_values_in_order() {
        assert_eq!(format_template(b"100%%", &[]), b"100%");
        assert_eq!(
            format_template(b"%i and %s!", &[Value::Int(-4), Value::Text(b"you")]),
            b"-4 and you!"
        );
        assert_eq!(
            format_template(b"%d %d", &[Value::Int(1), Value::Int(2)]),
            b"1 2"
        );
        assert_eq!(format_template(b"%i %i", &[Value::Int(7)]), b"7 %i");
        assert_eq!(format_template(b"%s %d", &[Value::Int(7)]), b"%s 7");
        assert_eq!(format_template(b"%x", &[]), b"%x");
        assert_eq!(format_template(b"%", &[]), b"%");
        assert_eq!(format_template(b"%s", &[Value::Text(b"a\0b")]), b"a");
        assert_eq!(format_template(b"%i", &[Value::Text(b"x")]), b"%i");
        assert_eq!(format_template(b"a%sb", &[Value::Text(b"")]), b"ab");
    }

    #[test]
    fn a_limited_template_is_cut_as_snprintf() {
        assert_eq!(format_limited(b"abc", &[], 3), b"ab");
        assert_eq!(format_limited(b"abc", &[], 4), b"abc");
        assert_eq!(format_limited(b"abc", &[], 0), b"");
        assert_eq!(
            format_limited(b"%s%i", &[Value::Text(b"1234"), Value::Int(5)], 5),
            b"1234"
        );
    }

    #[test]
    fn labels_are_translated_only_when_asked() {
        let mut word = Word {
            translated: false,
            plural: false,
            joystick: false,
        };
        assert_eq!(word.label(raw("x")), b"x");
        assert!(!word.translated);
        assert_eq!(word.label(tr("x")), b"<x>");
        assert!(word.translated);
        let mut empty = Word {
            translated: false,
            plural: false,
            joystick: false,
        };
        assert_eq!(empty.label(raw("")), b"");
        assert_eq!(empty.label(tr("")), b"<>");
    }

    #[test]
    fn the_callbacks_are_reachable() {
        let mut word = Word {
            translated: false,
            plural: false,
            joystick: false,
        };
        assert_eq!(word.translate(b"raw", false), b"raw");
        assert_eq!(word.plural(Plural::Items, 2), b"[6:2] %i");
        assert_eq!(word.joystick(b"UP"), b"UP");
        assert!(word.plural && word.joystick && !word.translated);
    }
}
