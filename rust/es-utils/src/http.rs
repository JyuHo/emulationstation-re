//! What a web request keeps of the answer. The network itself is in `es-ffi`, that calls libcurl.

use crate::case::lower;
use crate::change::Changer;
use crate::disk::to_path;
use crate::inflate::gunzip;
use crate::text::{extract, find, remove_html_tags, replace, starts_with, trim};
use std::collections::BTreeMap;
use std::fs::{self, File};
use std::io::{self, Write};

/// `HttpReq::Status`, for what is not a status of the server.
pub const IN_PROGRESS: i32 = 0;
pub const IO_ERROR: i32 = 3;
pub const FILE_ERROR: i32 = 4;
pub const SUCCESS: i32 = 200;

/// The name that ES gives to the sites. As `HTTP_REQ_USERAGENT` in C++.
pub const AGENT: &[u8] =
    b"Mozilla/5.0 (Windows NT x.y; Win64; x64; rv:10.0) Gecko/20100101 Firefox/10.0";

/// `text` with only letters, digits and `-_.~`: the other bytes are written as `%20`.
pub fn encode(text: &[u8], mut out: impl FnMut(&[u8])) {
    for byte in text {
        if byte.is_ascii_alphanumeric() || b"-_.~".contains(byte) {
            out(&[*byte]);
        } else {
            out(format!("%{byte:02X}").as_bytes());
        }
    }
}

/// The base64 of a text, for the password of a site.
pub fn base64(text: &[u8]) -> String {
    const DIGITS: &[u8; 64] = b"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    let mut encoded = String::with_capacity(text.len().div_ceil(3) * 4);
    for part in text.chunks(3) {
        let byte = |index| part.get(index).copied().map_or(0, u32::from);
        let bits = (byte(0) << 16) | (byte(1) << 8) | byte(2);
        for index in 0..4 {
            let digit = (bits >> (18 - 6 * index)) & 63;
            encoded.push(if index > part.len() {
                '='
            } else {
                char::from(DIGITS[digit as usize])
            });
        }
    }
    encoded
}

/// The headers of an answer. HTTP/2 writes their names in lower case, HTTP/1 as it likes.
#[derive(Default)]
pub struct Headers(BTreeMap<Vec<u8>, Vec<u8>>);

impl Headers {
    /// Reads a line. After a redirection, the values of the last answer replace the other ones.
    pub fn read(&mut self, line: &[u8]) {
        let line = trim(line);
        if line.is_empty() || starts_with(line, b"HTTP/") {
            return;
        }
        let end = line.iter().position(|byte| *byte == b':');
        let (name, value) = match end {
            Some(end) => (trim(&line[..end]), trim(&line[end + 1..])),
            None => (line, &[][..]),
        };
        self.0.insert(lower(name), value.to_vec());
    }

    pub fn get(&self, name: &[u8]) -> Option<&[u8]> {
        self.0.get(&lower(name)).map(Vec::as_slice)
    }

    /// The content that the server compressed without being asked.
    fn inflate(&self, content: &[u8]) -> Option<Vec<u8>> {
        let encoding = self.get(b"content-encoding")?;
        find(&lower(encoding), b"gzip", 0)?;
        gunzip(content)
    }
}

/// What the page of an error says, on several lines.
fn page_text(page: &[u8]) -> Vec<u8> {
    let mut body = Vec::new();
    extract(page, b"<body", b"</body>", true, |part| {
        if body.is_empty() {
            body = part.to_vec();
        }
    });
    let changes: [(&[u8], &[u8]); 5] = [
        (b"\r", b""),
        (b"\n", b""),
        (b"</p>", b"\r\n"),
        (b"<br>", b"\r\n"),
        (b"<hr>", b"\r\n"),
    ];
    for (what, with) in changes {
        let mut changed = Vec::with_capacity(body.len());
        replace(&body, what, with, |piece| changed.extend_from_slice(piece));
        body = changed;
    }
    remove_html_tags(&body)
}

/// The status that ES gives to a wrong answer, and what to say. `content` is none for a download to a file.
fn refusal(code: i64, content: Option<&[u8]>) -> (i32, Vec<u8>) {
    let short = format!("HTTP status {code}").into_bytes();
    if !(400..=503).contains(&code) {
        return (IO_ERROR, short);
    }
    let content = content.unwrap_or_default();
    let text = if find(content, b"<body", 0).is_none() {
        content.to_vec()
    } else {
        match page_text(content) {
            body if body.is_empty() => body,
            body => [&short, &b"\r\n"[..], &body].concat(),
        }
    };
    let status = i32::try_from(code).ok().filter(|code| *code <= 500);
    let text = if text.is_empty() { short } else { text };
    (status.unwrap_or(IO_ERROR), text)
}

/// A file that is written under another name until it is whole.
struct Download {
    path: Vec<u8>,
    part: Vec<u8>,
    file: Option<File>,
    has_failed: bool,
}

enum Content {
    Memory(Vec<u8>),
    File(Download),
}

/// A request, from its start to its end.
pub struct Transfer {
    changer: Changer<'static>,
    content: Content,
    headers: Headers,
    pub status: i32,
    pub error: Vec<u8>,
    /// The bytes that were written, or -1 without a file.
    pub position: i64,
    /// From 0 to 100, or -1 when the size is not known.
    pub percent: i32,
}

impl Transfer {
    /// The answer goes to the file `path`, or stays in memory if it is empty.
    pub fn new(path: &[u8], changer: Changer<'static>) -> Self {
        let content = if path.is_empty() {
            Content::Memory(Vec::new())
        } else {
            Content::File(Download {
                path: path.to_vec(),
                part: [path, b".tmp"].concat(),
                file: None,
                has_failed: false,
            })
        };
        Self {
            changer,
            content,
            headers: Headers::default(),
            status: IN_PROGRESS,
            error: Vec::new(),
            position: -1,
            percent: -1,
        }
    }

    /// Creates the file, if there is one. The one of before stays until the new one is whole.
    pub fn open(&mut self) -> bool {
        let Content::File(download) = &mut self.content else {
            return true;
        };
        // an error here is an error of the creation too
        let _ = self.changer.remove(&download.part);
        download.file = File::create(to_path(&download.part)).ok();
        if download.file.is_none() {
            self.fail(IO_ERROR, b"IO Error (disk is Readonly ?)");
            return false;
        }
        self.position = 0;
        true
    }

    pub fn fail(&mut self, status: i32, error: &[u8]) {
        self.close();
        self.status = status;
        // a compressed answer that cannot be read is not a text
        let end = error.iter().position(|byte| *byte == 0);
        self.error = error[..end.unwrap_or(error.len())].to_vec();
    }

    fn close(&mut self) {
        if let Content::File(download) = &mut self.content {
            download.file = None;
        }
    }

    pub fn read_header(&mut self, line: &[u8]) {
        self.headers.read(line);
    }

    pub fn header(&self, name: &[u8]) -> &[u8] {
        self.headers.get(name).unwrap_or_default()
    }

    /// Adds a piece of the answer. `total` is its size if the server tells it. False stops the request.
    pub fn write(&mut self, piece: &[u8], total: i64) -> bool {
        let download = match &mut self.content {
            Content::Memory(content) => {
                content.extend_from_slice(piece);
                return true;
            }
            Content::File(download) => download,
        };
        let Some(file) = &mut download.file else {
            return false;
        };
        if file.write_all(piece).is_err() {
            download.file = None;
            download.has_failed = true;
            return false;
        }
        self.position += piece.len() as i64;
        self.percent = if total <= 0 {
            -1
        } else {
            i32::try_from(self.position.saturating_mul(100) / total).unwrap_or(-1)
        };
        true
    }

    /// The end of the request: the status of the server, or why there is none.
    pub fn finish(&mut self, answer: Result<i64, &[u8]>) {
        self.close();
        if matches!(&self.content, Content::File(download) if download.has_failed) {
            return self.fail(FILE_ERROR, b"File stream error (disk full ?)");
        }
        match answer {
            Err(error) => self.fail(IO_ERROR, error),
            Ok(200..=299) => self.accept(),
            Ok(code) => {
                let content = match &self.content {
                    Content::Memory(_) => Some(self.content()),
                    Content::File(_) => None,
                };
                let (status, error) = refusal(code, content.as_deref());
                self.fail(status, &error);
            }
        }
    }

    /// Gives its name to the file.
    fn accept(&mut self) {
        if let Content::File(Download { path, part, .. }) = &self.content {
            let moved = self.changer.rename(part, path, true);
            if moved.or_else(|_| self.changer.copy(part, path)).is_err() {
                return self.fail(IO_ERROR, b"file rename failed");
            }
        }
        self.status = SUCCESS;
    }

    /// The answer. For a file, what is there before it gets its name.
    pub fn content(&self) -> Vec<u8> {
        match &self.content {
            Content::Memory(content) => self
                .headers
                .inflate(content)
                .unwrap_or_else(|| content.clone()),
            Content::File(download) => read(&download.part).unwrap_or_default(),
        }
    }
}

fn read(path: &[u8]) -> io::Result<Vec<u8>> {
    fs::read(to_path(path))
}

/// What is left of a download that did not end is removed.
impl Drop for Transfer {
    fn drop(&mut self) {
        self.close();
        if let Content::File(download) = &self.content {
            // it is not there after a success
            let _ = self.changer.remove(&download.part);
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const NO_CACHE: Changer<'static> = Changer { cache: None };

    fn answer(code: i64, content: &[u8]) -> (i32, String) {
        let mut transfer = Transfer::new(b"", NO_CACHE);
        assert!(transfer.open() && transfer.write(content, 0));
        transfer.finish(Ok(code));
        (
            transfer.status,
            String::from_utf8(transfer.error.clone()).unwrap(),
        )
    }

    #[test]
    fn passwords() {
        for (text, expected) in [
            ("", ""),
            ("a", "YQ=="),
            ("ab", "YWI="),
            ("user:pw", "dXNlcjpwdw=="),
        ] {
            assert_eq!(base64(text.as_bytes()), expected);
        }
        assert_eq!(base64(&[0xFB, 0xFF, 0xFE]), "+//+");
    }

    #[test]
    fn addresses() {
        let mut text = Vec::new();
        encode("Zelda & co/é~".as_bytes(), |piece| {
            text.extend_from_slice(piece)
        });
        assert_eq!(text, b"Zelda%20%26%20co%2F%C3%A9~");
    }

    #[test]
    fn headers() {
        let mut headers = Headers::default();
        for line in [
            "HTTP/2 302\r\n",
            "retry-after: 7\r\n",
            "\r\n",
            "Alone\r\n",
            "Date: a:b \r\n",
        ] {
            headers.read(line.as_bytes());
        }
        headers.read(b"Retry-After: 8\r\n");
        assert_eq!(headers.get(b"Retry-After"), Some(&b"8"[..]));
        assert_eq!(headers.get(b"alone"), Some(&b""[..]));
        assert_eq!(headers.get(b"DATE"), Some(&b"a:b"[..]));
        assert_eq!(headers.get(b"HTTP/2 302"), None);
    }

    #[test]
    fn statuses() {
        assert_eq!(answer(204, b""), (SUCCESS, String::new()));
        assert_eq!(answer(404, b""), (404, "HTTP status 404".into()));
        assert_eq!(answer(404, b"not here"), (404, "not here".into()));
        assert_eq!(answer(404, b"a\0b"), (404, "a".into()));
        assert_eq!(answer(500, b"sorry"), (500, "sorry".into()));
        assert_eq!(answer(503, b"later"), (IO_ERROR, "later".into()));
        assert_eq!(answer(504, b"later"), (IO_ERROR, "HTTP status 504".into()));
        assert_eq!(answer(302, b"there"), (IO_ERROR, "HTTP status 302".into()));
        let page =
            b"<html><head>x</head><body class=a>\n<p>One</p>\r\n<b>two</b><br>three</body></html>";
        let text = "HTTP status 429\r\nOne\r\ntwo\r\nthree";
        assert_eq!(answer(429, page), (429, text.into()));
        assert_eq!(
            answer(429, b"<body></body>"),
            (429, "HTTP status 429".into())
        );
        assert_eq!(answer(429, b"<body>cut"), (429, "HTTP status 429".into()));
    }

    #[test]
    fn files() {
        let folder = std::env::temp_dir().join(format!("es-http-{}", std::process::id()));
        fs::create_dir_all(&folder).unwrap();
        let file = folder.join("picture");
        let path = file.to_str().unwrap().as_bytes();
        let count = || fs::read_dir(&folder).unwrap().count();
        fs::write(&file, "old").unwrap();

        let mut transfer = Transfer::new(path, NO_CACHE);
        assert!(transfer.open() && transfer.write(b"ne", 3));
        assert_eq!((transfer.position, transfer.percent), (2, 66));
        assert_eq!(transfer.content(), b"ne");
        drop(transfer);
        assert_eq!((fs::read(&file).unwrap(), count()), (b"old".to_vec(), 1));

        let mut transfer = Transfer::new(path, NO_CACHE);
        assert!(transfer.open() && transfer.write(b"new", 0));
        assert_eq!((transfer.position, transfer.percent), (3, -1));
        transfer.finish(Ok(200));
        assert_eq!((transfer.status, transfer.content()), (SUCCESS, Vec::new()));
        drop(transfer);
        assert_eq!((fs::read(&file).unwrap(), count()), (b"new".to_vec(), 1));

        let mut transfer = Transfer::new(b"/dev/null/no", NO_CACHE);
        assert!(!transfer.open() && !transfer.write(b"new", 0));
        assert_eq!(transfer.status, IO_ERROR);
        fs::remove_dir_all(&folder).unwrap();
    }
}
