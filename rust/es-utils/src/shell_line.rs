//! Reads a line written for the shell, where there is none: Windows starts the programs itself. ES writes the same lines
//! for all the systems, with `shell_quote` and `shell_escape`.

/// A command: its variables, then the program and its arguments
#[derive(Debug, Default, PartialEq, Eq)]
pub struct Step {
    pub variables: Vec<(Vec<u8>, Vec<u8>)>,
    pub words: Vec<Vec<u8>>,
}

#[derive(Debug, Default, PartialEq, Eq)]
pub struct Line {
    /// Of `cd <folder> &&`, or empty
    pub folder: Vec<u8>,
    /// One after the other. The last one is the game.
    pub steps: Vec<Step>,
}

#[derive(Debug, PartialEq, Eq)]
enum Token {
    /// Its text, and where its first quote is: a variable has none before its `=`
    Word(Vec<u8>, usize),
    End,
    And,
}

/// What only a shell can do, when it is not in quotes
const NOT_READ: &[u8] = b"|<>()&`";
/// What a backslash protects. The other ones are those of the paths of Windows.
const PROTECTED: &[u8] = b"\\ \t'\"!$^&*(){}[]?;<>`|#~";

/// Between two words
const SPACES: &[u8] = b" \t\n";

struct Reader<'a, F> {
    text: &'a [u8],
    variable: F,
}

impl<F: Fn(&[u8]) -> Option<Vec<u8>>> Reader<'_, F> {
    fn next(&mut self) -> Option<u8> {
        let (first, rest) = self.text.split_first()?;
        self.text = rest;
        Some(*first)
    }

    /// `NAME` or `{NAME}`, after its `$`
    fn variable(&mut self, word: &mut Vec<u8>) {
        let is_in_braces = self.text.starts_with(b"{");
        let start = &self.text[usize::from(is_in_braces)..];
        let is_name = |byte: &u8| byte.is_ascii_alphanumeric() || *byte == b'_';
        let length = start.iter().position(|byte| !is_name(byte));
        let (name, rest) = start.split_at(length.unwrap_or(start.len()));
        if name.is_empty() || (is_in_braces && !rest.starts_with(b"}")) {
            word.push(b'$');
            return;
        }
        word.extend((self.variable)(name).unwrap_or_default());
        self.text = &rest[usize::from(is_in_braces)..];
    }

    /// Nothing when the last quote is missing
    fn quotes(&mut self, quote: u8, word: &mut Vec<u8>) -> Option<()> {
        // "\\computer\folder": a shell would remove one of the two first ones
        if quote == b'"' && is_on_network(self.text) {
            word.extend(&self.text[..2]);
            self.text = &self.text[2..];
        }
        loop {
            match self.next()? {
                byte if byte == quote => return Some(()),
                b'$' if quote == b'"' => self.variable(word),
                b'\\' if quote == b'"' => {
                    let is_protected =
                        matches!(self.text.first(), Some(b'"' | b'$' | b'`' | b'\\'));
                    word.push(if is_protected { self.next()? } else { b'\\' });
                }
                byte => word.push(byte),
            }
        }
    }

    fn word(&mut self) -> Option<Token> {
        let mut word = Vec::new();
        let mut first_quote = usize::MAX;
        while let Some(byte) = self.text.first().copied() {
            if SPACES.contains(&byte) || byte == b';' {
                break;
            }
            self.next();
            match byte {
                b'\'' | b'"' => {
                    first_quote = first_quote.min(word.len());
                    self.quotes(byte, &mut word)?;
                }
                b'\\'
                    if self
                        .text
                        .first()
                        .is_some_and(|next| PROTECTED.contains(next)) =>
                {
                    word.push(self.next()?);
                }
                b'$' => self.variable(&mut word),
                _ if NOT_READ.contains(&byte) => return None,
                _ => word.push(byte),
            }
        }
        Some(Token::Word(word, first_quote))
    }

    /// Nothing for what only a shell can do
    fn tokens(mut self) -> Option<Vec<Token>> {
        let mut tokens = Vec::new();
        while let Some(byte) = self.text.first() {
            match byte {
                b';' | b'\n' => {
                    self.next();
                    tokens.push(Token::End);
                }
                byte if SPACES.contains(byte) => {
                    self.next();
                }
                b'&' if self.text.starts_with(b"&&") => {
                    self.text = &self.text[2..];
                    tokens.push(Token::And);
                }
                _ => tokens.push(self.word()?),
            }
        }
        Some(tokens)
    }
}

fn is_on_network(path: &[u8]) -> bool {
    matches!(path, [b'\\', b'\\', first, ..] if first.is_ascii_alphanumeric())
}

/// The name of the variable and its value, for `NAME=value`
fn assignment(word: &[u8], first_quote: usize) -> Option<(Vec<u8>, Vec<u8>)> {
    let end = word.iter().position(|byte| *byte == b'=')?;
    let (name, value) = (&word[..end], &word[end + 1..]);
    let is_name = !name.is_empty()
        && !name[0].is_ascii_digit()
        && name.iter().all(|c| c.is_ascii_alphanumeric() || *c == b'_');
    (is_name && end < first_quote).then(|| (name.into(), value.into()))
}

/// Nothing when only a shell can run it. `variable` gives a variable of the environment.
pub fn parse(line: &[u8], variable: impl Fn(&[u8]) -> Option<Vec<u8>>) -> Option<Line> {
    let reader = Reader {
        text: line,
        variable,
    };
    let mut result = Line::default();
    let mut step = Step::default();
    for token in reader.tokens()? {
        match token {
            // `{ a ; b ; }` is a list of commands
            Token::Word(word, usize::MAX)
                if step == Step::default() && matches!(&word[..], b"{" | b"}") => {}
            Token::Word(word, first_quote) => match assignment(&word, first_quote) {
                Some(variable) if step.words.is_empty() => step.variables.push(variable),
                _ => step.words.push(word),
            },
            Token::End => result.steps.push(std::mem::take(&mut step)),
            Token::And => match &mut std::mem::take(&mut step).words[..] {
                [cd, folder] if cd == b"cd" && result.steps.is_empty() => {
                    result.folder = std::mem::take(folder);
                }
                _ => return None,
            },
        }
    }
    result.steps.push(step);
    result.steps.retain(|step| !step.words.is_empty());
    (!result.steps.is_empty()).then_some(result)
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::text::{shell_escape, shell_quote};

    fn read(line: &[u8]) -> Option<Line> {
        parse(line, |name| {
            (name == b"ES_HOME").then(|| b"C:/ES RE".to_vec())
        })
    }

    #[test]
    fn a_path_of_the_network_stays_whole() {
        for (line, word) in [
            (r#""\\nas\my games\a.exe""#, r"\\nas\my games\a.exe"),
            (r#"--rom="\\nas\a.nes""#, r"--rom=\\nas\a.nes"),
            (r#""a\\b""#, r"a\b"),
            (r#""\\""#, r"\"),
        ] {
            let steps = read(line.as_bytes()).unwrap().steps;
            assert_eq!(steps[0].words, [word.as_bytes()], "{line}");
        }
    }

    fn words(line: &str) -> Vec<String> {
        let mut line = read(line.as_bytes()).unwrap();
        let words = line.steps.pop().unwrap().words.into_iter();
        words.map(|word| String::from_utf8(word).unwrap()).collect()
    }

    #[test]
    fn a_line_of_the_launcher() {
        let line = "cd 'C:/a b' && { A='1 2' B='x' 'C:/before.exe' ; A='1 2' 'C:/it'\\''s.exe' '-L' 'x=y' ; }";
        let variables = vec![(b"A".to_vec(), b"1 2".to_vec())];
        let expected = Line {
            folder: b"C:/a b".to_vec(),
            steps: vec![
                Step {
                    variables: [&variables[..], &[(b"B".to_vec(), b"x".to_vec())]].concat(),
                    words: vec![b"C:/before.exe".to_vec()],
                },
                Step {
                    variables,
                    words: ["C:/it's.exe", "-L", "x=y"].map(Into::into).to_vec(),
                },
            ],
        };
        assert_eq!(read(line.as_bytes()), Some(expected));
    }

    #[test]
    fn a_line_of_a_system() {
        assert_eq!(
            words(
                r#"C:\RetroArch\retroarch.exe -L "C:\my cores\a.dll" ${ES_HOME}/x "$ES_HOME" $ $OTHER{ a"#
            ),
            [
                r"C:\RetroArch\retroarch.exe",
                "-L",
                r"C:\my cores\a.dll",
                "C:/ES RE/x",
                "C:/ES RE",
                "$",
                "{",
                "a"
            ]
        );
        assert_eq!(words("a ''"), ["a", ""]);
    }

    #[test]
    fn what_es_writes_is_read_as_it_was() {
        let name: Vec<u8> = (1..=255).collect();
        let mut line = b"program ".to_vec();
        shell_quote(&name, |part| line.extend(part));
        line.push(b' ');
        shell_escape(&name, |part| line.extend(part));
        let steps = read(&line).unwrap().steps;
        assert_eq!(steps[0].words[1..], [name.clone(), name]);
    }

    #[test]
    fn a_shell_is_needed() {
        for line in [
            "a | b", "a > b", "a & b", "a && b", "(a)", "a `b`", "a 'b", "", "A=1", "&& a",
        ] {
            assert_eq!(read(line.as_bytes()), None, "{line}");
        }
    }
}
