//! The functions that the expressions of the themes call: `upper("a")`, `upper(text)`, `path.filename()`.

use crate::case;
use crate::numbers;
use crate::path;
use crate::text;

/// What the functions ask of C++: the disk, the time zone, the clock and the translations.
pub trait Services {
    fn exists(&self, path: &[u8]) -> bool;
    fn is_directory(&self, path: &[u8]) -> bool;
    fn file_size(&self, path: &[u8]) -> u64;
    /// How a size in KB or MB is shown, as `Utils::FileSystem::kiloBytesToString` and `megaBytesToString` do.
    fn size_text(&self, size: u64, mega: bool) -> Vec<u8>;
    /// The translated text, as `_` gives it.
    fn translate(&self, text: &[u8]) -> Vec<u8>;
    /// `Utils::Time::stringToTime`
    fn parse_time(&self, text: &[u8], format: &[u8]) -> i64;
    /// `Utils::Time::timeToString`
    fn format_time(&self, time: i64, format: &[u8]) -> Vec<u8>;
    /// `Utils::Time::getElapsedSinceString`
    fn elapsed_since(&self, time: i64) -> Vec<u8>;
    /// `Utils::Time::getSystemDateFormat`
    fn system_date_format(&self) -> Vec<u8>;
    /// `Utils::Time::secondsToString`
    fn seconds_to_string(&self, seconds: i64, as_time: bool) -> Vec<u8>;
    /// `std::to_string` of a float
    fn format_float(&self, value: f32) -> Vec<u8>;
    /// `Settings::ClockMode12`
    fn clock_mode_12(&self) -> bool;
}

fn bool_text(value: bool) -> Vec<u8> {
    if value {
        b"1".to_vec()
    } else {
        b"0".to_vec()
    }
}

/// Like `Utils::addStringQuotes`: quotes a text that is not already quoted with double quotes.
fn add_quotes(value: &[u8]) -> Vec<u8> {
    if value.len() > 1 && value[0] == b'"' && value[value.len() - 1] == b'"' {
        return value.to_vec();
    }
    let mut quoted = Vec::with_capacity(value.len() + 2);
    quoted.push(b'"');
    quoted.extend_from_slice(value);
    quoted.push(b'"');
    quoted
}

/// Like `Utils::removeStringQuotes`.
fn remove_quotes(value: &[u8]) -> &[u8] {
    if value.len() > 1 && value[0] == b'"' && value[value.len() - 1] == b'"' {
        &value[1..value.len() - 1]
    } else {
        value
    }
}

/// `Utils::String::proper`: the first byte in uppercase, the rest in lowercase.
fn proper(value: &[u8]) -> Vec<u8> {
    if value.len() <= 1 {
        return case::upper(value);
    }
    let mut out = case::upper(&value[..1]);
    out.extend(case::lower(&value[1..]));
    out
}

fn to_boolean(value: &[u8]) -> bool {
    matches!(
        value.first().copied(),
        Some(b'1' | b't' | b'T' | b'y' | b'Y')
    )
}

/// Calls the function `name` with the arguments as the expression wrote them. `None` if there is no such
/// function with this number of arguments.
pub fn call(name: &[u8], args: &[&[u8]], services: &impl Services) -> Option<Vec<u8>> {
    let unquote = |at: usize| remove_quotes(args[at]);
    let value = match (name, args.len()) {
        (b"exists", 1) => bool_text(services.exists(unquote(0))),
        (b"isdirectory", 1) => bool_text(services.is_directory(unquote(0))),
        (b"getextension", 1) => {
            let extension = path::extension(unquote(0), true);
            add_quotes(&case::lower(extension))
        }
        (b"filename", 1) => add_quotes(path::file_name(unquote(0))),
        (b"stem", 1) => add_quotes(path::stem(unquote(0))),
        (b"directory", 1) => add_quotes(path::parent(unquote(0))),
        (b"filesize", 1) => services.file_size(unquote(0)).to_string().into_bytes(),
        (b"filesizekb", 1) => {
            let size = services.file_size(unquote(0)) / 1024;
            add_quotes(&services.size_text(size, false))
        }
        (b"filesizemb", 1) => {
            let size = services.file_size(unquote(0)) / 1024 / 1024;
            add_quotes(&services.size_text(size, true))
        }
        (b"firstfile", _) => {
            let mut found = b"\"\"".to_vec();
            for arg in args {
                if services.exists(remove_quotes(arg)) {
                    found = arg.to_vec();
                    break;
                }
            }
            found
        }
        (b"empty", 1) => bool_text(unquote(0).is_empty()),
        (b"lower", 1) => case::lower(args[0]),
        (b"upper", 1) => case::upper(args[0]),
        (b"trim", 1) => add_quotes(text::trim(unquote(0))),
        (b"proper", 1) => add_quotes(&proper(unquote(0))),
        (b"tointeger", 1) => unquote(0).to_vec(),
        (b"toboolean", 1) => bool_text(to_boolean(unquote(0))),
        (b"translate", 1) => add_quotes(&services.translate(unquote(0))),
        (b"contains", 2) => {
            let needle = unquote(1);
            bool_text(needle.is_empty() || text::find(unquote(0), needle, 0).is_some())
        }
        (b"startswith", 2) => bool_text(text::starts_with(unquote(0), unquote(1))),
        (b"endswith", 2) => bool_text(unquote(0).ends_with(unquote(1))),
        (b"inlist", 2) => {
            let list = case::upper(unquote(0));
            let item = case::upper(unquote(1));
            let mut found = false;
            text::split(&list, b',', true, |part| {
                if part == item.as_slice() {
                    found = true;
                }
            });
            bool_text(found)
        }
        (b"translatelist", 1) => {
            let input = unquote(0);
            let upper = case::upper(input);
            let mut count = 0;
            text::split(&upper, b',', true, |_| count += 1);
            let translated = services.translate(input);
            let mut joined = Vec::new();
            for at in 0..count {
                if at > 0 {
                    joined.push(b',');
                }
                joined.extend_from_slice(&translated);
            }
            add_quotes(&joined)
        }
        (b"min", 2) => {
            let left = numbers::to_float(unquote(0));
            let right = numbers::to_float(unquote(1));
            services.format_float(if left < right { left } else { right })
        }
        (b"max", 2) => {
            let left = numbers::to_float(unquote(0));
            let right = numbers::to_float(unquote(1));
            services.format_float(if left > right { left } else { right })
        }
        (b"clamp", 3) => {
            let minimum = numbers::to_float(unquote(0));
            let maximum = numbers::to_float(unquote(1));
            let number = numbers::to_float(unquote(2));
            let below = if number < maximum { number } else { maximum };
            let result = if below > minimum { below } else { minimum };
            services.format_float(result)
        }
        (b"tostring", 1) => add_quotes(args[0]),
        (b"default", 1) => {
            let data = unquote(0);
            let value = if data.is_empty() {
                services.translate(b"Unknown")
            } else if data == b"0" {
                services.translate(b"None")
            } else {
                data.to_vec()
            };
            add_quotes(&value)
        }
        (b"year", 1) => {
            let time = services.parse_time(unquote(0), b"%Y%m%d");
            let value = if time <= 0 {
                Vec::new()
            } else {
                services.format_time(time, b"%Y")
            };
            add_quotes(&value)
        }
        (b"month", 1) => {
            let time = services.parse_time(unquote(0), b"%Y%m%d");
            let value = if time <= 0 {
                Vec::new()
            } else {
                services.format_time(time, b"%m")
            };
            add_quotes(&value)
        }
        (b"day", 1) => {
            let time = services.parse_time(unquote(0), b"%Y%m%d");
            let value = if time <= 0 {
                Vec::new()
            } else {
                services.format_time(time, b"%d")
            };
            add_quotes(&value)
        }
        (b"elapsed", 1) => {
            let time = services.parse_time(unquote(0), b"%Y%m%dT%H%M%S");
            let value = if time <= 0 {
                Vec::new()
            } else {
                services.elapsed_since(time)
            };
            add_quotes(&value)
        }
        (b"date", 1) => {
            let time = services.parse_time(unquote(0), b"%Y%m%d");
            let value = if time <= 0 {
                Vec::new()
            } else {
                let format = services.system_date_format();
                services.format_time(time, &format)
            };
            add_quotes(&value)
        }
        (b"time", 1) => {
            let time = services.parse_time(unquote(0), b"%Y%m%dT%H%M%S");
            let value = if time <= 0 {
                Vec::new()
            } else if services.clock_mode_12() {
                services.format_time(time, b"%I:%M %p")
            } else {
                services.format_time(time, b"%H:%M")
            };
            add_quotes(&value)
        }
        (b"expandseconds", 1) => {
            let seconds = i64::from(numbers::to_integer(unquote(0)));
            let value = if seconds == 0 {
                Vec::new()
            } else {
                services.seconds_to_string(seconds, false)
            };
            add_quotes(&value)
        }
        (b"formatseconds", 1) => {
            let seconds = i64::from(numbers::to_integer(unquote(0)));
            let value = if seconds == 0 {
                Vec::new()
            } else {
                services.seconds_to_string(seconds, true)
            };
            add_quotes(&value)
        }
        _ => return None,
    };
    Some(value)
}

#[cfg(test)]
mod tests {
    use super::*;

    struct Mock;

    impl Services for Mock {
        fn exists(&self, path: &[u8]) -> bool {
            path.len() % 2 == 1
        }
        fn is_directory(&self, path: &[u8]) -> bool {
            path.is_empty()
        }
        fn file_size(&self, path: &[u8]) -> u64 {
            path.len() as u64 * 1_000_000
        }
        fn size_text(&self, size: u64, mega: bool) -> Vec<u8> {
            format!("{size} {}", if mega { "MB" } else { "KB" }).into_bytes()
        }
        fn translate(&self, text: &[u8]) -> Vec<u8> {
            match text {
                b"Unknown" => b"Inconnu".to_vec(),
                b"None" => b"Aucun".to_vec(),
                _ => [b"T:", text].concat(),
            }
        }
        fn parse_time(&self, text: &[u8], format: &[u8]) -> i64 {
            if text == b"bad" {
                return 0;
            }
            match format {
                b"%Y%m%d" => 20261231,
                _ => 20261231 + text.len() as i64,
            }
        }
        fn format_time(&self, time: i64, format: &[u8]) -> Vec<u8> {
            format!("{time}:{}", String::from_utf8_lossy(format)).into_bytes()
        }
        fn elapsed_since(&self, time: i64) -> Vec<u8> {
            format!("{time} ago").into_bytes()
        }
        fn system_date_format(&self) -> Vec<u8> {
            b"%d/%m/%Y".to_vec()
        }
        fn seconds_to_string(&self, seconds: i64, as_time: bool) -> Vec<u8> {
            format!("{seconds} {}", if as_time { "clock" } else { "text" }).into_bytes()
        }
        fn format_float(&self, value: f32) -> Vec<u8> {
            format!("{value:.6}").into_bytes()
        }
        fn clock_mode_12(&self) -> bool {
            false
        }
    }

    fn result(name: &str, args: &[&str]) -> Option<String> {
        let args: Vec<&[u8]> = args.iter().map(|arg| arg.as_bytes()).collect();
        call(name.as_bytes(), &args, &Mock).map(|value| String::from_utf8(value).unwrap())
    }

    #[test]
    fn files_and_paths() {
        assert_eq!(result("exists", &["\"abc\""]).unwrap(), "1");
        assert_eq!(result("exists", &["\"ab\""]).unwrap(), "0");
        assert_eq!(result("isdirectory", &["\"\""]).unwrap(), "1");
        assert_eq!(
            result("getextension", &["\"/a/B.ZIP\""]).unwrap(),
            "\".zip\""
        );
        assert_eq!(result("filename", &["\"/a/b.zip\""]).unwrap(), "\"b.zip\"");
        assert_eq!(result("stem", &["\"/a/b.zip\""]).unwrap(), "\"b\"");
        assert_eq!(result("directory", &["\"/a/b.zip\""]).unwrap(), "\"/a\"");
        assert_eq!(result("filesize", &["\"ab\""]).unwrap(), "2000000");
        assert_eq!(result("filesizekb", &["\"ab\""]).unwrap(), "\"1953 KB\"");
        assert_eq!(result("filesizemb", &["\"abcdefg\""]).unwrap(), "\"6 MB\"");
        assert_eq!(
            result("firstfile", &["\"ab\"", "\"abc\"", "\"a\""]).unwrap(),
            "\"abc\""
        );
        assert_eq!(result("firstfile", &["\"ab\""]).unwrap(), "\"\"");
        assert_eq!(result("firstfile", &[]).unwrap(), "\"\"");
    }

    #[test]
    fn strings() {
        assert_eq!(result("empty", &["\"\""]).unwrap(), "1");
        assert_eq!(result("empty", &["\"a\""]).unwrap(), "0");
        assert_eq!(result("lower", &["\"AB\""]).unwrap(), "\"ab\"");
        assert_eq!(result("upper", &["\"ab\""]).unwrap(), "\"AB\"");
        assert_eq!(result("trim", &["\" a \""]).unwrap(), "\"a\"");
        assert_eq!(result("proper", &["\"hello\""]).unwrap(), "\"Hello\"");
        assert_eq!(result("tointeger", &["\"42\""]).unwrap(), "42");
        assert_eq!(result("toboolean", &["\"yes\""]).unwrap(), "1");
        assert_eq!(result("toboolean", &["\"no\""]).unwrap(), "0");
        assert_eq!(result("translate", &["\"Hello\""]).unwrap(), "\"T:Hello\"");
        assert_eq!(result("contains", &["\"hello\"", "\"ell\""]).unwrap(), "1");
        assert_eq!(result("contains", &["\"hello\"", "\"\""]).unwrap(), "1");
        assert_eq!(result("startswith", &["\"hello\"", "\"he\""]).unwrap(), "1");
        assert_eq!(result("endswith", &["\"hello\"", "\"lo\""]).unwrap(), "1");
        assert_eq!(result("inlist", &["\"a,b\"", "\"B\""]).unwrap(), "1");
        assert_eq!(result("inlist", &["\"a,b\"", "\"c\""]).unwrap(), "0");
        assert_eq!(
            result("translatelist", &["\"a,b\""]).unwrap(),
            "\"T:a,b,T:a,b\""
        );
        assert_eq!(result("tostring", &["abc"]).unwrap(), "\"abc\"");
        assert_eq!(result("tostring", &["\"abc\""]).unwrap(), "\"abc\"");
    }

    #[test]
    fn numbers_and_time() {
        assert_eq!(result("min", &["\"2\"", "\"3\""]).unwrap(), "2.000000");
        assert_eq!(result("max", &["\"2\"", "\"3\""]).unwrap(), "3.000000");
        assert_eq!(result("clamp", &["1", "10", "20"]).unwrap(), "10.000000");
        assert_eq!(result("default", &["\"\""]).unwrap(), "\"Inconnu\"");
        assert_eq!(result("default", &["\"0\""]).unwrap(), "\"Aucun\"");
        assert_eq!(result("default", &["\"x\""]).unwrap(), "\"x\"");
        assert_eq!(
            result("year", &["\"20261231\""]).unwrap(),
            "\"20261231:%Y\""
        );
        assert_eq!(
            result("month", &["\"20261231\""]).unwrap(),
            "\"20261231:%m\""
        );
        assert_eq!(result("day", &["\"20261231\""]).unwrap(), "\"20261231:%d\"");
        assert_eq!(result("year", &["\"bad\""]).unwrap(), "\"\"");
        assert_eq!(
            result("elapsed", &["\"20261231\""]).unwrap(),
            "\"20261239 ago\""
        );
        assert_eq!(
            result("date", &["\"20261231\""]).unwrap(),
            "\"20261231:%d/%m/%Y\""
        );
        assert_eq!(
            result("time", &["\"20261231\""]).unwrap(),
            "\"20261239:%H:%M\""
        );
        assert_eq!(result("expandseconds", &["65"]).unwrap(), "\"65 text\"");
        assert_eq!(result("formatseconds", &["65"]).unwrap(), "\"65 clock\"");
        assert_eq!(result("expandseconds", &["0"]).unwrap(), "\"\"");
    }

    #[test]
    fn unknown_methods_and_counts() {
        assert_eq!(result("unknown", &["1"]), None);
        assert_eq!(result("upper", &[]), None);
        assert_eq!(result("upper", &["1", "2"]), None);
        assert_eq!(result("clamp", &["1", "2"]), None);
    }
}
