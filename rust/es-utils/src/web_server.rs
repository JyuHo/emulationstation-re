//! A small web server (HTTP/1.1): the connections, the requests and the answers. `web_site.rs` has the pages of ES.

use std::fs::File;
use std::io::{self, BufRead, BufReader, Read, Seek, SeekFrom, Write};
use std::net::{IpAddr, Ipv4Addr, SocketAddr, TcpListener, TcpStream};
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::{Arc, Condvar, Mutex, PoisonError};
use std::thread::{self, JoinHandle};
use std::time::{Duration, Instant};

/// Without anything to read or to write for that long, a connection is closed.
const PATIENCE: Duration = Duration::from_secs(5);
/// A connection that waits looks this often if the server stops: Windows does not wake it.
const LOOK: Duration = Duration::from_millis(250);
/// For one connection.
const MOST_REQUESTS: usize = 100;
const MOST_CONNECTIONS: usize = 32;
/// The first line and the headers of a request.
const LONGEST_HEAD: u64 = 64 * 1024;

#[derive(Debug, Default, PartialEq, Eq)]
pub struct Request {
    /// `HEAD` is given as `GET`: the server only sends the headers.
    pub method: String,
    pub path: Vec<u8>,
    pub address: String,
    query: Vec<(Vec<u8>, Vec<u8>)>,
    headers: Vec<(String, Vec<u8>)>,
}

impl Request {
    /// An empty text if it is not there.
    pub fn header(&self, name: &str) -> &[u8] {
        let mut headers = self.headers.iter();
        let found = headers.find(|(key, _)| key.eq_ignore_ascii_case(name));
        found.map_or(b"", |(_, value)| value)
    }

    /// A value after the `?` of the address. An empty text if it is not there.
    pub fn parameter(&self, name: &str) -> &[u8] {
        let mut query = self.query.iter();
        let found = query.find(|(key, _)| key == name.as_bytes());
        found.map_or(b"", |(_, value)| value)
    }

    fn has(&self, header: &str, word: &str) -> bool {
        let value = String::from_utf8_lossy(self.header(header)).to_ascii_lowercase();
        value.split(',').any(|part| part.trim() == word)
    }
}

#[derive(Debug)]
pub enum Content {
    Bytes(Vec<u8>),
    /// With its size.
    File(File, u64),
}

#[derive(Debug)]
pub struct Answer {
    pub status: u16,
    pub headers: Vec<(&'static str, Vec<u8>)>,
    pub content: Content,
}

impl Answer {
    pub fn new(status: u16, content_type: &str, content: impl Into<Vec<u8>>) -> Self {
        Answer {
            status,
            headers: vec![("Content-Type", content_type.as_bytes().to_vec())],
            content: Content::Bytes(content.into()),
        }
    }

    pub fn empty(status: u16) -> Self {
        Answer {
            status,
            headers: Vec::new(),
            content: Content::Bytes(Vec::new()),
        }
    }

    pub fn redirect(address: &str) -> Self {
        Self::empty(302).with("Location", address)
    }

    pub fn with(mut self, header: &'static str, value: impl Into<Vec<u8>>) -> Self {
        self.headers.push((header, value.into()));
        self
    }
}

pub trait Site: Send + Sync + 'static {
    /// Can be called by several threads at the same time.
    fn answer(&self, request: &Request, body: &mut dyn Read) -> Answer;
}

fn hexadecimal(digits: &[u8]) -> Option<u8> {
    let &[high, low] = digits else { return None };
    let digit = |byte: u8| char::from(byte).to_digit(16);
    u8::try_from(digit(high)? * 16 + digit(low)?).ok()
}

/// Reads the `%20` of an address, and the `+` of its parameters.
fn decode(text: &[u8], is_parameter: bool) -> Vec<u8> {
    let mut decoded = Vec::with_capacity(text.len());
    let mut rest = text;
    while let [first, after @ ..] = rest {
        rest = after;
        match first {
            b'%' => match after.get(..2).and_then(hexadecimal) {
                Some(byte) => {
                    decoded.push(byte);
                    rest = &after[2..];
                }
                None => decoded.push(b'%'),
            },
            b'+' if is_parameter => decoded.push(b' '),
            _ => decoded.push(*first),
        }
    }
    decoded
}

fn cut(text: &[u8], separator: u8) -> Option<(&[u8], &[u8])> {
    let place = text.iter().position(|byte| *byte == separator)?;
    Some((&text[..place], &text[place + 1..]))
}

/// Reads the address of a page and what follows its `?`.
fn read_target(request: &mut Request, target: &[u8]) {
    let (path, query) = cut(target, b'?').unwrap_or((target, b""));
    request.path = decode(path, false);
    for part in query
        .split(|byte| *byte == b'&')
        .filter(|part| !part.is_empty())
    {
        let (name, value) = cut(part, b'=').unwrap_or((part, b""));
        request
            .query
            .push((decode(name, true), decode(value, true)));
    }
}

/// Why a request cannot be answered.
enum Failure {
    /// The connection is over.
    Closed,
    /// The status to give before it is closed.
    Refused(u16),
}

impl From<io::Error> for Failure {
    fn from(_: io::Error) -> Self {
        Failure::Closed
    }
}

/// A line of the head of a request, without its end.
fn read_line(input: &mut dyn BufRead) -> Result<Vec<u8>, Failure> {
    let mut line = Vec::new();
    input.read_until(b'\n', &mut line)?;
    if line.pop() != Some(b'\n') {
        // the end of the connection, or of what a head can have
        let is_over = line.is_empty();
        return Err(if is_over {
            Failure::Closed
        } else {
            Failure::Refused(431)
        });
    }
    if line.last() == Some(&b'\r') {
        line.pop();
    }
    Ok(line)
}

/// Reads the first line and the headers. Also says if the connection stays open for another request.
fn read_head(input: &mut dyn BufRead) -> Result<(Request, bool), Failure> {
    const BAD: Failure = Failure::Refused(400);
    let mut input = input.take(LONGEST_HEAD);
    let line = read_line(&mut input)?;
    let mut words = line.split(|byte| *byte == b' ');
    let (Some(method), Some(target), Some(version), None) =
        (words.next(), words.next(), words.next(), words.next())
    else {
        return Err(BAD);
    };
    let is_old = version == b"HTTP/1.0";
    if !(is_old || version == b"HTTP/1.1") || !target.starts_with(b"/") {
        return Err(BAD);
    }
    let mut request = Request {
        method: String::from_utf8_lossy(method).into_owned(),
        ..Request::default()
    };
    read_target(&mut request, target);
    loop {
        let line = read_line(&mut input)?;
        if line.is_empty() {
            break;
        }
        let (name, value) = cut(&line, b':').ok_or(BAD)?;
        let name = String::from_utf8_lossy(name).into_owned();
        request.headers.push((name, value.trim_ascii().to_vec()));
    }
    let stays = if is_old {
        request.has("Connection", "keep-alive")
    } else {
        !request.has("Connection", "close")
    };
    Ok((request, stays))
}

/// The body of a request, that is read as the page needs it.
struct Body<'a> {
    input: &'a mut dyn BufRead,
    /// What is left of it, or of its piece.
    left: u64,
    /// In pieces, each after its size.
    is_chunked: bool,
    has_started: bool,
}

impl<'a> Body<'a> {
    fn new(request: &Request, input: &'a mut dyn BufRead) -> Result<Self, Failure> {
        let is_chunked = request.has("Transfer-Encoding", "chunked");
        let length = request.header("Content-Length");
        // with both, two servers could read two different requests
        if is_chunked && !length.is_empty() {
            return Err(Failure::Refused(400));
        }
        let left = if length.is_empty() {
            0
        } else {
            let is_number = length.iter().all(u8::is_ascii_digit);
            let length = std::str::from_utf8(length).ok().filter(|_| is_number);
            let length = length.and_then(|length| length.parse().ok());
            length.ok_or(Failure::Refused(400))?
        };
        Ok(Body {
            input,
            left,
            is_chunked,
            has_started: false,
        })
    }

    /// Reads the size of the next piece. After the last one, there is nothing left.
    fn next_piece(&mut self) -> io::Result<()> {
        let line = |input: &mut dyn BufRead| {
            let line = read_line(&mut input.take(LONGEST_HEAD));
            line.map_err(|_| io::Error::from(io::ErrorKind::InvalidData))
        };
        if self.has_started && !line(self.input)?.is_empty() {
            return Err(io::ErrorKind::InvalidData.into());
        }
        self.has_started = true;
        let size = line(self.input)?;
        let size = size.split(|byte| *byte == b';').next().unwrap_or_default();
        let size = std::str::from_utf8(size.trim_ascii()).unwrap_or_default();
        let is_number = !size.is_empty() && size.bytes().all(|byte| byte.is_ascii_hexdigit());
        let size = u64::from_str_radix(size, 16).ok().filter(|_| is_number);
        self.left = size.ok_or(io::ErrorKind::InvalidData)?;
        if self.left == 0 {
            self.is_chunked = false;
            while !line(self.input)?.is_empty() {} // headers after the body
        }
        Ok(())
    }

    /// Reads what the page did not: the browser only looks at the answer once it has sent everything. False if it
    /// stopped before the end.
    fn finish(&mut self) -> bool {
        let read = io::copy(self, &mut io::sink());
        read.is_ok() && self.left == 0 && !self.is_chunked
    }
}

impl Read for Body<'_> {
    fn read(&mut self, out: &mut [u8]) -> io::Result<usize> {
        if out.is_empty() {
            return Ok(0);
        }
        if self.left == 0 && self.is_chunked {
            self.next_piece()?;
        }
        if self.left == 0 {
            return Ok(0);
        }
        let most = usize::try_from(self.left).unwrap_or(usize::MAX);
        let most = most.min(out.len());
        let count = self.input.read(&mut out[..most])?;
        if count == 0 {
            return Err(io::ErrorKind::UnexpectedEof.into()); // it was longer
        }
        self.left -= count as u64;
        Ok(count)
    }
}

fn reason(status: u16) -> &'static str {
    match status {
        200 => "OK",
        201 => "Created",
        204 => "No Content",
        206 => "Partial Content",
        302 => "Found",
        400 => "Bad Request",
        401 => "Unauthorized",
        403 => "Forbidden",
        404 => "Not Found",
        409 => "Conflict",
        416 => "Range Not Satisfiable",
        431 => "Request Header Fields Too Large",
        _ => "Internal Server Error",
    }
}

/// The part of a file that a player of videos asks for: its start and its size. `Err` if it is not in the file.
/// Several parts at the same time are not known: the whole file is given, as the standard allows.
fn range(header: &[u8], size: u64) -> Result<Option<(u64, u64)>, ()> {
    let Some(range) = header.strip_prefix(b"bytes=") else {
        return Ok(None);
    };
    let Some((first, last)) = cut(range, b'-') else {
        return Ok(None);
    };
    let number = |text: &[u8]| {
        let is_number = !text.is_empty() && text.iter().all(u8::is_ascii_digit);
        let text = std::str::from_utf8(text).ok().filter(|_| is_number)?;
        text.parse::<u64>().ok()
    };
    let (start, end) = match (number(first), number(last)) {
        (Some(start), Some(last)) if start <= last => (start, last.saturating_add(1).min(size)),
        (Some(start), None) if last.is_empty() => (start, size),
        // the end of the file
        (None, Some(count)) if first.is_empty() => (size.saturating_sub(count), size),
        _ => return Ok(None),
    };
    if start < end {
        Ok(Some((start, end - start)))
    } else {
        Err(())
    }
}

/// Sends an answer. `request`: nothing if it could not be read.
fn send(
    output: &mut dyn Write,
    request: Option<&Request>,
    is_head: bool,
    answer: Answer,
    stays: bool,
) -> io::Result<()> {
    let Answer {
        mut status,
        mut headers,
        content,
    } = answer;
    let size = match &content {
        Content::Bytes(bytes) => bytes.len() as u64,
        Content::File(_, size) => *size,
    };
    let (mut start, mut length) = (0, size);
    if status == 200 && size > 0 {
        headers.push(("Accept-Ranges", b"bytes".to_vec()));
        let asked = request.map_or(&b""[..], |request| request.header("Range"));
        match range(asked, size) {
            Ok(None) => {}
            Ok(Some(part)) => {
                (start, length) = part;
                status = 206;
                let last = start + length - 1;
                let value = format!("bytes {start}-{last}/{size}");
                headers.push(("Content-Range", value.into_bytes()));
            }
            Err(()) => {
                length = 0;
                status = 416;
                headers.push(("Content-Range", format!("bytes */{size}").into_bytes()));
            }
        }
    }

    let mut head = format!("HTTP/1.1 {status} {}\r\n", reason(status)).into_bytes();
    for (name, value) in &headers {
        head.extend_from_slice(name.as_bytes());
        head.extend_from_slice(b": ");
        let value = value.iter().filter(|byte| !matches!(byte, b'\r' | b'\n'));
        head.extend(value);
        head.extend_from_slice(b"\r\n");
    }
    // an answer without content cannot have a length
    let has_content = status != 204;
    if has_content {
        head.extend_from_slice(format!("Content-Length: {length}\r\n").as_bytes());
    }
    let connection = if stays { "keep-alive" } else { "close" };
    head.extend_from_slice(format!("Connection: {connection}\r\n\r\n").as_bytes());
    output.write_all(&head)?;
    if is_head || !has_content || length == 0 {
        return output.flush();
    }

    match content {
        Content::Bytes(bytes) => {
            let part = |place: u64| usize::try_from(place).unwrap_or(usize::MAX);
            let end = part(start + length).min(bytes.len());
            output.write_all(bytes.get(part(start)..end).unwrap_or_default())?;
        }
        Content::File(mut file, _) => {
            file.seek(SeekFrom::Start(start))?;
            if io::copy(&mut file.take(length), output)? != length {
                return Err(io::ErrorKind::UnexpectedEof.into()); // the file was cut meanwhile
            }
        }
    }
    output.flush()
}

/// Answers the requests of a connection.
fn talk(input: &mut dyn BufRead, output: &mut dyn Write, address: IpAddr, site: &dyn Site) {
    for count in 1..=MOST_REQUESTS {
        let (mut request, mut stays) = match read_head(input) {
            Ok(head) => head,
            Err(Failure::Closed) => return,
            Err(Failure::Refused(status)) => {
                let _ = send(output, None, false, Answer::empty(status), false);
                return;
            }
        };
        stays &= count < MOST_REQUESTS;
        request.address = address.to_string();
        let is_head = request.method == "HEAD";
        if is_head {
            "GET".clone_into(&mut request.method);
        }
        if request.has("Expect", "100-continue")
            && output.write_all(b"HTTP/1.1 100 Continue\r\n\r\n").is_err()
        {
            return;
        }
        let answer = match Body::new(&request, input) {
            Ok(mut body) => {
                let answer = site.answer(&request, &mut body);
                stays &= body.finish();
                answer
            }
            Err(_) => {
                stays = false;
                Answer::empty(400)
            }
        };
        if send(output, Some(&request), is_head, answer, stays).is_err() || !stays {
            return;
        }
    }
}

/// What a connection receives, until the server stops.
struct Input<'a> {
    stream: &'a TcpStream,
    stops: &'a AtomicBool,
}

impl Read for Input<'_> {
    fn read(&mut self, out: &mut [u8]) -> io::Result<usize> {
        let start = Instant::now();
        loop {
            let read = self.stream.read(out);
            let waits = read.as_ref().is_err_and(|error| {
                matches!(
                    error.kind(),
                    io::ErrorKind::WouldBlock | io::ErrorKind::TimedOut
                )
            });
            if !waits || start.elapsed() >= PATIENCE || self.stops.load(Ordering::SeqCst) {
                return read;
            }
        }
    }
}

/// The open connections, to close them with the server.
#[derive(Default)]
struct Connections {
    open: Mutex<Vec<(u64, TcpStream)>>,
    one_closed: Condvar,
}

impl Connections {
    fn lock(&self) -> std::sync::MutexGuard<'_, Vec<(u64, TcpStream)>> {
        self.open.lock().unwrap_or_else(PoisonError::into_inner)
    }

    fn add(&self, id: u64, stream: TcpStream) {
        let is_full = |open: &mut Vec<_>| open.len() >= MOST_CONNECTIONS;
        let open = self.one_closed.wait_while(self.lock(), is_full);
        open.unwrap_or_else(PoisonError::into_inner)
            .push((id, stream));
    }

    fn remove(&self, id: u64) {
        self.lock().retain(|(other, _)| *other != id);
        self.one_closed.notify_all();
    }

    fn close(&self) {
        for (_, stream) in self.lock().iter() {
            let _ = stream.shutdown(std::net::Shutdown::Both);
        }
        let open = self
            .one_closed
            .wait_while(self.lock(), |open| !open.is_empty());
        drop(open);
    }
}

/// A server that runs until it is dropped.
pub struct Server {
    address: SocketAddr,
    stops: Arc<AtomicBool>,
    thread: Option<JoinHandle<()>>,
}

impl Server {
    /// `is_public`: the other computers of the network can also connect. With 0, the port is any free one.
    pub fn start(is_public: bool, port: u16, site: Arc<dyn Site>) -> io::Result<Self> {
        let ip = if is_public {
            Ipv4Addr::UNSPECIFIED
        } else {
            Ipv4Addr::LOCALHOST
        };
        let listener = TcpListener::bind((ip, port))?;
        let address = listener.local_addr()?;
        let stops = Arc::new(AtomicBool::new(false));
        let should_stop = Arc::clone(&stops);
        let thread = thread::Builder::new()
            .name("web server".into())
            .spawn(move || listen(&listener, &should_stop, &site))?;
        Ok(Server {
            address,
            stops,
            thread: Some(thread),
        })
    }

    pub fn port(&self) -> u16 {
        self.address.port()
    }
}

impl Drop for Server {
    fn drop(&mut self) {
        self.stops.store(true, Ordering::SeqCst);
        // the thread waits for a connection
        let _ = TcpStream::connect_timeout(
            &(Ipv4Addr::LOCALHOST, self.port()).into(),
            Duration::from_secs(1),
        );
        if let Some(thread) = self.thread.take() {
            let _ = thread.join();
        }
    }
}

fn listen(listener: &TcpListener, stops: &Arc<AtomicBool>, site: &Arc<dyn Site>) {
    let connections = Arc::new(Connections::default());
    for id in 0.. {
        let connection = listener.accept();
        if stops.load(Ordering::SeqCst) {
            break;
        }
        let Ok((stream, address)) = connection else {
            thread::sleep(Duration::from_millis(10)); // too many open files: some will close
            continue;
        };
        let prepare = || {
            stream.set_read_timeout(Some(LOOK))?;
            stream.set_write_timeout(Some(PATIENCE))?;
            stream.set_nodelay(true)?;
            stream.try_clone()
        };
        let Ok(copy) = prepare() else { continue };
        connections.add(id, copy);
        let (open, site) = (Arc::clone(&connections), Arc::clone(site));
        let stops = Arc::clone(stops);
        let started = thread::Builder::new()
            .name("web page".into())
            .spawn(move || {
                let mut output = &stream;
                let mut input = BufReader::new(Input {
                    stream: &stream,
                    stops: &stops,
                });
                talk(&mut input, &mut output, address.ip(), &*site);
                open.remove(id);
            });
        if started.is_err() {
            connections.remove(id);
        }
    }
    connections.close();
}

/// A request for the tests of the pages. It says that it is for this computer.
#[cfg(test)]
pub fn made_up(method: &str, target: &str, address: &str) -> Request {
    let mut request = Request {
        method: method.to_owned(),
        address: address.to_owned(),
        headers: vec![("Host".to_owned(), b"localhost:1234".to_vec())],
        ..Request::default()
    };
    read_target(&mut request, target.as_bytes());
    request
}

#[cfg(test)]
mod tests {
    use super::*;

    /// Gives what it was asked.
    struct Mirror;

    impl Site for Mirror {
        fn answer(&self, request: &Request, body: &mut dyn Read) -> Answer {
            let mut content = format!(
                "{} {} {}|",
                request.method,
                String::from_utf8_lossy(&request.path),
                String::from_utf8_lossy(request.parameter("a"))
            )
            .into_bytes();
            if request.path == b"/refused" {
                return Answer::empty(403);
            }
            match body.read_to_end(&mut content) {
                Ok(_) => Answer::new(200, "text/plain", content),
                Err(_) => Answer::empty(400),
            }
        }
    }

    fn ask(text: &str) -> String {
        let mut output = Vec::new();
        let address = Ipv4Addr::LOCALHOST.into();
        talk(&mut text.as_bytes(), &mut output, address, &Mirror);
        String::from_utf8(output).unwrap()
    }

    fn contents(answers: &str) -> Vec<&str> {
        let parts = answers.split("HTTP/1.1 ").skip(1);
        let content = |answer: &'_ str| answer.find("\r\n\r\n").map(|place| place + 4);
        parts.map(|part| &part[content(part).unwrap()..]).collect()
    }

    #[test]
    fn requests() {
        let get = ask("GET /a%20b%2?c=1&a=x+y%26 HTTP/1.1\r\nHost: es\r\n\r\n");
        assert!(get.starts_with("HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\n"));
        assert!(get.contains("\r\nContent-Length: 16\r\nConnection: keep-alive\r\n"));
        assert_eq!(contents(&get), ["GET /a b%2 x y&|"]);

        let two = "POST /1 HTTP/1.1\r\ncontent-length: 3\r\n\r\nabcGET /2 HTTP/1.1\r\nConnection: Close\r\n\r\nGET /3 HTTP/1.1\r\n\r\n";
        assert_eq!(contents(&ask(two)), ["POST /1 |abc", "GET /2 |"]);

        // what a page does not read is not the next request
        let refused =
            "POST /refused HTTP/1.1\r\nContent-Length: 4\r\n\r\nGET GET /2 HTTP/1.1\r\n\r\n";
        let refused = ask(refused);
        assert!(refused.starts_with("HTTP/1.1 403 Forbidden\r\n"));
        assert_eq!(contents(&refused), ["", "GET /2 |"]);

        let pieces = "POST /1 HTTP/1.1\r\nTransfer-Encoding: chunked\r\n\r\n3\r\nabc\r\nA;x=1\r\n0123456789\r\n0\r\nx: y\r\n\r\nGET /2 HTTP/1.1\r\n\r\n";
        let pieces = ask(pieces);
        assert_eq!(contents(&pieces), ["POST /1 |abc0123456789", "GET /2 |"]);

        let head = ask("HEAD /1 HTTP/1.0\r\n\r\n");
        assert!(head.contains("Content-Length: 8\r\nConnection: close\r\n"));
        assert_eq!(contents(&head), [""]);

        let waits = "PUT /1 HTTP/1.1\r\nExpect: 100-continue\r\nContent-Length: 1\r\n\r\na";
        assert_eq!(contents(&ask(waits)), ["", "PUT /1 |a"]);
    }

    #[test]
    fn bad_requests() {
        let status = |text: &str| ask(text).get(9..12).map(str::to_owned);
        assert_eq!(status(""), None);
        for bad in [
            "GET /\r\n\r\n",
            "GET / HTTP/2\r\n\r\n",
            "GET a HTTP/1.1\r\n\r\n",
            "GET / HTTP/1.1\r\nno colon\r\n\r\n",
            "POST / HTTP/1.1\r\nContent-Length: +1\r\n\r\na",
            "POST / HTTP/1.1\r\nContent-Length: 1\r\nTransfer-Encoding: chunked\r\n\r\n0\r\n\r\n",
            "POST / HTTP/1.1\r\nTransfer-Encoding: chunked\r\n\r\nz\r\n\r\n",
            "POST / HTTP/1.1\r\nTransfer-Encoding: chunked\r\n\r\n1\r\nabc\r\n0\r\n\r\n",
            "POST / HTTP/1.1\r\nContent-Length: 9\r\n\r\na",
        ] {
            assert_eq!(status(bad).as_deref(), Some("400"), "{bad}");
        }
        let long = format!("GET /{} HTTP/1.1\r\n\r\n", "a".repeat(70_000));
        assert_eq!(status(&long).as_deref(), Some("431"));
    }

    #[test]
    fn ranges() {
        assert_eq!(range(b"", 9), Ok(None));
        assert_eq!(range(b"bytes=0-", 9), Ok(Some((0, 9))));
        assert_eq!(range(b"bytes=2-3", 9), Ok(Some((2, 2))));
        assert_eq!(range(b"bytes=2-99", 9), Ok(Some((2, 7))));
        assert_eq!(range(b"bytes=-2", 9), Ok(Some((7, 2))));
        assert_eq!(range(b"bytes=9-", 9), Err(()));
        assert_eq!(range(b"bytes=0-1,3-4", 9), Ok(None));
        assert_eq!(range(b"bytes=3-2", 9), Ok(None));
        let part = ask("GET /1 HTTP/1.1\r\nRange: bytes=4-5\r\n\r\n");
        assert!(part.starts_with("HTTP/1.1 206 Partial Content\r\n"));
        assert!(part.contains("Content-Range: bytes 4-5/8\r\n"));
        assert_eq!(contents(&part), ["/1"]);
    }

    #[test]
    fn connections() {
        let server = Server::start(false, 0, Arc::new(Mirror)).unwrap();
        let connect = || TcpStream::connect((Ipv4Addr::LOCALHOST, server.port())).unwrap();
        let _silent = connect();
        let mut stream = connect();
        stream.write_all(b"GET /1 HTTP/1.0\r\n\r\n").unwrap();
        let mut answer = String::new();
        stream.read_to_string(&mut answer).unwrap();
        assert_eq!(contents(&answer), ["GET /1 |"]);
        let started = Instant::now();
        drop(server); // does not wait for the silent one
        assert!(started.elapsed() < Duration::from_secs(4));
    }
}
