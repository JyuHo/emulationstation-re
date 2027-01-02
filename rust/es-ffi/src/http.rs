//! The web requests of ES. They all move together, each time one of them is asked for its status.

use crate::curl::{Easy, Multi, Number, Words};
use crate::disk::changer;
use crate::text::{sink, Append, Text, Texts};
use es_utils::host::{Level, Sent};
use es_utils::http::{self, Transfer, IN_PROGRESS, IO_ERROR};
use std::cell::UnsafeCell;
use std::collections::BTreeMap;
use std::ffi::c_void;
use std::sync::atomic::{AtomicI32, AtomicI64, Ordering};
use std::sync::{LazyLock, Mutex, MutexGuard, PoisonError};

#[repr(C)]
pub struct HttpOptions {
    /// Where to write the answer, or nothing to keep it in memory
    file: Text,
    headers: Texts,
    /// Sent with POST, unless it is empty
    content: Text,
    agent: Text,
    /// The file of the cookies, or nothing
    cookies: Text,
    connect_timeout: i64,
    is_verified: bool,
    is_compressed: bool,
    is_quiet: bool,
    use_cache: bool,
}

impl HttpOptions {
    /// # Safety
    /// The texts are valid during `'a`.
    unsafe fn get<'a>(&self) -> Options<'a> {
        // SAFETY: guaranteed by the caller
        unsafe {
            Options {
                file: self.file.get(),
                headers: self.headers.get(),
                content: self.content.get(),
                agent: self.agent.get(),
                cookies: self.cookies.get(),
                connect_timeout: self.connect_timeout,
                is_verified: self.is_verified,
                is_compressed: self.is_compressed,
                is_quiet: self.is_quiet,
                use_cache: self.use_cache,
            }
        }
    }
}

/// As `HttpOptions`, for Rust.
pub(crate) struct Options<'a> {
    pub file: &'a [u8],
    pub headers: Vec<&'a [u8]>,
    pub content: &'a [u8],
    pub agent: &'a [u8],
    pub cookies: &'a [u8],
    pub connect_timeout: i64,
    pub is_verified: bool,
    pub is_compressed: bool,
    pub is_quiet: bool,
    pub use_cache: bool,
}

/// Tells an error to the log of ES.
type Tell = unsafe extern "C" fn(is_quiet: bool, status: i32, error: Text);

/// The transfer is only used by the thread that has the lock of `ALL`. The numbers are for all the threads.
pub struct HttpRequest {
    transfer: UnsafeCell<Transfer>,
    easy: Option<Easy>,
    is_quiet: bool,
    status: AtomicI32,
    percent: AtomicI32,
    position: AtomicI64,
}

struct All {
    multi: Multi,
    /// By the `id` of their `Easy`. They are removed before they are freed
    requests: BTreeMap<usize, *const HttpRequest>,
}

// SAFETY: the requests are only read by the thread that has the lock, and are valid as long as they are there
unsafe impl Send for All {}

static ALL: LazyLock<Mutex<All>> = LazyLock::new(|| {
    Mutex::new(All {
        multi: Multi::new(),
        requests: BTreeMap::new(),
    })
});

fn all() -> MutexGuard<'static, All> {
    ALL.lock().unwrap_or_else(PoisonError::into_inner)
}

/// An error to tell once the lock is free.
struct Told {
    is_quiet: bool,
    status: i32,
    error: Vec<u8>,
}

/// What `Told` says, for Rust.
type TellFn<'a> = &'a dyn Fn(bool, i32, &[u8]);

fn with_text(tell: Tell) -> impl Fn(bool, i32, &[u8]) {
    move |is_quiet, status, error| {
        // SAFETY: `tell` copies the text
        unsafe { tell(is_quiet, status, error.into()) }
    }
}

fn tell_all(errors: &[Told], tell: TellFn) {
    for told in errors {
        tell(told.is_quiet, told.status, &told.error);
    }
}

impl HttpRequest {
    /// Changes the transfer, then shows its numbers to the other threads.
    ///
    /// # Safety
    /// The caller has the lock of `ALL`, or is the only one to know the request, and does not call this inside `change`.
    unsafe fn change<T>(&self, change: impl FnOnce(&mut Transfer) -> T) -> T {
        // SAFETY: guaranteed by the caller: nobody else uses it
        let transfer = unsafe { &mut *self.transfer.get() };
        let result = change(transfer);
        self.position.store(transfer.position, Ordering::Relaxed);
        self.percent.store(transfer.percent, Ordering::Relaxed);
        // the last one: whoever sees the end sees all the rest
        self.status.store(transfer.status, Ordering::Release);
        result
    }

    /// # Safety
    /// As for `change`.
    unsafe fn finish(&self, answer: Result<i64, &[u8]>) -> Option<Told> {
        // SAFETY: guaranteed by the caller
        unsafe {
            self.change(|transfer| {
                transfer.finish(answer);
                self.told(transfer)
            })
        }
    }

    fn told(&self, transfer: &Transfer) -> Option<Told> {
        (transfer.status != http::SUCCESS).then(|| Told {
            is_quiet: self.is_quiet,
            status: transfer.status,
            error: transfer.error.clone(),
        })
    }
}

/// # Safety
/// `out` is a request that waits for its answer, and curl calls this while `ALL` is locked.
unsafe extern "C" fn receive(
    data: *const u8,
    size: usize,
    count: usize,
    out: *mut c_void,
) -> usize {
    // SAFETY: guaranteed by the caller
    let (request, piece) = unsafe {
        (
            &*out.cast_const().cast::<HttpRequest>(),
            crate::bytes(data, size * count),
        )
    };
    let total = request.easy.as_ref().map_or(-1, Easy::content_length);
    // SAFETY: the thread has the lock
    let goes_on = unsafe { request.change(|transfer| transfer.write(piece, total)) };
    if goes_on {
        piece.len()
    } else {
        usize::from(piece.is_empty()) // any other size stops the request
    }
}

/// # Safety
/// As for `receive`.
unsafe extern "C" fn receive_header(
    data: *const u8,
    size: usize,
    count: usize,
    out: *mut c_void,
) -> usize {
    // SAFETY: guaranteed by the caller
    unsafe {
        let request = &*out.cast_const().cast::<HttpRequest>();
        let line = crate::bytes(data, size * count);
        request.change(|transfer| transfer.read_header(line));
    }
    size * count
}

/// # Safety
/// `request` stays where it is until `easy` is dropped.
unsafe fn prepare(
    easy: &mut Easy,
    url: &[u8],
    options: &Options,
    request: *const HttpRequest,
) -> Result<(), &'static [u8]> {
    let (content, agent, cookies) = (options.content, options.agent, options.cookies);
    easy.set_words(Words::Url, url)?;
    easy.set(Number::BufferSize, 102_400)?;
    if !content.is_empty() {
        easy.post(content)?;
    }
    if !options.headers.is_empty() {
        easy.set_headers(options.headers.iter().copied())?;
    }
    easy.set(Number::VerifyPeer, options.is_verified.into())?;
    if options.is_verified {
        easy.set(Number::VerifyHost, 2)?;
    }
    if options.is_compressed {
        easy.set_words(Words::Encoding, b"")?; // all that curl knows
    }
    easy.set(Number::ConnectTimeout, options.connect_timeout as _)?;
    easy.set(Number::FollowLocation, 1)?;
    easy.set(Number::MaxRedirections, 2)?;
    easy.set_words(Words::RedirectionProtocols, b"http,https")?;
    if !agent.is_empty() {
        easy.set_words(Words::Agent, agent)?;
    }
    if !cookies.is_empty() {
        easy.set_words(Words::CookiesToRead, cookies)?;
        easy.set_words(Words::CookiesToWrite, cookies)?;
    }
    // SAFETY: the functions are for a request, that stays where it is
    unsafe { easy.receive(receive, receive_header, request.cast_mut().cast()) }
}

/// Starts a request. It must be given to `es_http_close`.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_http_open(
    url: Text,
    options: &HttpOptions,
    tell: Tell,
) -> *mut HttpRequest {
    // SAFETY: guaranteed by the caller
    let (url, options) = unsafe { (url.get(), options.get()) };
    open(url, &options, &with_text(tell))
}

/// The result is valid, and must be given to `es_http_close`.
fn open(url: &[u8], options: &Options, tell: TellFn) -> *mut HttpRequest {
    let request = Box::into_raw(Box::new(HttpRequest {
        transfer: UnsafeCell::new(Transfer::new(options.file, changer(options.use_cache))),
        easy: Easy::new(),
        is_quiet: options.is_quiet,
        status: AtomicI32::new(IN_PROGRESS),
        percent: AtomicI32::new(-1),
        position: AtomicI64::new(-1),
    }));
    // SAFETY: it was just created, and nobody else knows it
    let ready = match unsafe { &mut (*request).easy } {
        // SAFETY: the box does not move
        Some(easy) => unsafe { prepare(easy, url, options, request) },
        None => Err(&b"curl_easy_init failed"[..]),
    };

    let mut told = None;
    {
        let mut all = all();
        // SAFETY: the request is valid, and the lock is taken
        let request = unsafe { &*request };
        let result = ready.and_then(|()| {
            // SAFETY: the lock is taken
            let is_open = unsafe { request.change(Transfer::open) };
            match &request.easy {
                Some(easy) if is_open => {
                    all.multi.add(easy)?;
                    all.requests.insert(easy.id(), request);
                }
                _ => {}
            }
            Ok(())
        });
        // SAFETY: the lock is taken
        unsafe {
            request.change(|transfer| {
                if let Err(error) = result {
                    transfer.fail(IO_ERROR, error);
                }
                if transfer.status != IN_PROGRESS {
                    told = request.told(transfer);
                }
            });
        }
    }
    tell_all(told.as_slice(), tell);
    request
}

/// Stops a request if it has not ended, and frees it.
///
/// # Safety
/// `request` comes from `es_http_open`, and is not used any more.
#[no_mangle]
pub unsafe extern "C" fn es_http_close(request: *mut HttpRequest) {
    if request.is_null() {
        return;
    }
    let mut all = all();
    // SAFETY: guaranteed by the caller
    let mut request = unsafe { Box::from_raw(request) };
    if let Some(easy) = request.easy.take() {
        if all.requests.remove(&easy.id()).is_some() {
            // the handle is right: it was added, and is removed once
            let _ = all.multi.remove(&easy);
        }
        // the cookies are written now, by one request at a time
        drop(easy);
    }
    drop(request);
}

/// Moves all the requests, and gives the status of this one.
#[no_mangle]
pub extern "C" fn es_http_status(request: &HttpRequest, tell: Tell) -> i32 {
    status(request, &with_text(tell))
}

fn status(request: &HttpRequest, tell: TellFn) -> i32 {
    let status = request.status.load(Ordering::Acquire);
    if status != IN_PROGRESS {
        return status;
    }
    let mut errors = Vec::new();
    {
        let mut all = all();
        if let Err(error) = all.multi.perform() {
            // SAFETY: the lock is taken
            errors.extend(unsafe { request.finish(Err(error)) });
        }
        while let Some((id, answer)) = all.multi.ended() {
            let Some(request) = all.requests.get(&id) else {
                continue;
            };
            // SAFETY: the requests are valid as long as they are there
            let request = unsafe { &**request };
            let code = || request.easy.as_ref().map_or(0, Easy::response_code);
            // SAFETY: the lock is taken
            errors.extend(unsafe { request.finish(answer.map(|()| code())) });
        }
    }
    tell_all(&errors, tell);
    request.status.load(Ordering::Acquire)
}

/// A request of Rust. It stops when it is dropped.
pub(crate) struct Request(*mut HttpRequest);

// SAFETY: a request belongs to one thread at a time: `Request` is not `Sync`, and what the requests share has a lock
unsafe impl Send for Request {}

impl Request {
    pub fn open(url: &[u8], options: &Options, tell: TellFn) -> Self {
        Request(open(url, options, tell))
    }

    fn get(&self) -> &HttpRequest {
        // SAFETY: `open` gives a valid request, that only `drop` frees
        unsafe { &*self.0 }
    }

    /// As `es_http_status`.
    pub fn status(&self, tell: TellFn) -> i32 {
        status(self.get(), tell)
    }

    pub fn percent(&self) -> i32 {
        es_http_percent(self.get())
    }

    pub fn position(&self) -> i64 {
        es_http_position(self.get())
    }

    pub fn content(&self) -> Vec<u8> {
        let _all = all();
        // SAFETY: the lock is taken
        unsafe { self.get().change(|transfer| transfer.content()) }
    }

    pub fn error(&self) -> Vec<u8> {
        let _all = all();
        // SAFETY: the lock is taken
        unsafe { self.get().change(|transfer| transfer.error.clone()) }
    }

    pub fn header(&self, name: &[u8]) -> Vec<u8> {
        let _all = all();
        // SAFETY: the lock is taken
        unsafe { self.get().change(|transfer| transfer.header(name).to_vec()) }
    }
}

impl Drop for Request {
    fn drop(&mut self) {
        // SAFETY: it comes from `open`, and is not used any more
        unsafe { es_http_close(self.0) }
    }
}

/// Writes a line in the log of ES, that copies it. Any thread can call it.
pub(crate) type Log = unsafe extern "C" fn(Level, Text);

/// A request of Rust, with the log for what goes wrong.
pub(crate) struct Logged(Request, Log);

fn log_error(log: Log) -> impl Fn(bool, i32, &[u8]) {
    move |is_quiet, status, error| {
        let level = if is_quiet { Level::Debug } else { Level::Error };
        let start = format!("HttpReq::onError ({status}) : ");
        let line = [start.as_bytes(), error].concat();
        // SAFETY: the line is valid for the call
        unsafe { log(level, line[..].into()) }
    }
}

impl Logged {
    pub fn open(url: &[u8], options: &Options, log: Log) -> Self {
        Logged(Request::open(url, options, &log_error(log)), log)
    }
}

impl Sent for Logged {
    fn status(&self) -> i32 {
        self.0.status(&log_error(self.1))
    }

    fn percent(&self) -> i32 {
        self.0.percent()
    }

    fn position(&self) -> i64 {
        self.0.position()
    }

    fn content(&self) -> Vec<u8> {
        self.0.content()
    }

    fn error(&self) -> Vec<u8> {
        self.0.error()
    }

    fn header(&self, name: &[u8]) -> Vec<u8> {
        self.0.header(name)
    }
}

/// From 0 to 100, or -1 when it is not known.
#[no_mangle]
pub extern "C" fn es_http_percent(request: &HttpRequest) -> i32 {
    request.percent.load(Ordering::Relaxed)
}

/// The bytes written to the file, or -1 without a file.
#[no_mangle]
pub extern "C" fn es_http_position(request: &HttpRequest) -> i64 {
    request.position.load(Ordering::Relaxed)
}

/// Gives the answer.
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_http_content(request: &HttpRequest, out: *mut c_void, append: Append) {
    // SAFETY: the lock is taken for the time of the copy, then guaranteed by the caller
    unsafe {
        let content = {
            let _all = all();
            request.change(|transfer| transfer.content())
        };
        sink(out, append)(&content);
    }
}

/// Gives what is wrong.
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_http_error(request: &HttpRequest, out: *mut c_void, append: Append) {
    let _all = all();
    // SAFETY: the lock is taken, and `append` only copies the text
    unsafe { request.change(|transfer| sink(out, append)(&transfer.error)) }
}

/// Gives a header of the answer, or nothing.
///
/// # Safety
/// The name is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_http_header(
    request: &HttpRequest,
    name: Text,
    out: *mut c_void,
    append: Append,
) {
    let _all = all();
    // SAFETY: the lock is taken, and `append` only copies the text
    unsafe { request.change(|transfer| sink(out, append)(transfer.header(name.get()))) }
}

/// Writes a text for an address.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_http_encode(text: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { http::encode(text.get(), sink(out, append)) }
}

/// The base64 of a text, for the password of a site.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_http_base64(text: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (text, mut out) = unsafe { (text.get(), sink(out, append)) };
    out(http::base64(text).as_bytes());
}
