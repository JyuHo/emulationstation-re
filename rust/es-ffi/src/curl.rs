//! The few functions of libcurl that ES uses.

use std::ffi::{c_char, c_int, c_long, c_void, CStr, CString};
use std::ptr;

#[repr(C)]
pub struct CurlHandle([u8; 0]);

#[repr(C)]
pub struct CurlMulti([u8; 0]);

#[repr(C)]
struct CurlList([u8; 0]);

#[repr(C)]
union Data {
    whatever: *mut c_void,
    result: c_int,
}

#[repr(C)]
struct CurlMessage {
    kind: c_int,
    handle: *mut CurlHandle,
    data: Data,
}

#[link(name = "curl")]
extern "C" {
    fn curl_easy_init() -> *mut CurlHandle;
    fn curl_easy_setopt(handle: *mut CurlHandle, option: c_int, ...) -> c_int;
    fn curl_easy_getinfo(handle: *mut CurlHandle, info: c_int, ...) -> c_int;
    fn curl_easy_strerror(code: c_int) -> *const c_char;
    fn curl_easy_cleanup(handle: *mut CurlHandle);
    fn curl_slist_append(list: *mut CurlList, text: *const c_char) -> *mut CurlList;
    fn curl_slist_free_all(list: *mut CurlList);
    fn curl_multi_init() -> *mut CurlMulti;
    fn curl_multi_add_handle(multi: *mut CurlMulti, handle: *mut CurlHandle) -> c_int;
    fn curl_multi_remove_handle(multi: *mut CurlMulti, handle: *mut CurlHandle) -> c_int;
    fn curl_multi_perform(multi: *mut CurlMulti, running: *mut c_int) -> c_int;
    fn curl_multi_info_read(multi: *mut CurlMulti, left: *mut c_int) -> *mut CurlMessage;
    fn curl_multi_strerror(code: c_int) -> *const c_char;
}

const OK: c_int = 0;
const CALL_AGAIN: c_int = -1; // CURLM_CALL_MULTI_PERFORM
const DONE: c_int = 1; // CURLMSG_DONE
const RESPONSE_CODE: c_int = 0x20_0002;
const CONTENT_LENGTH: c_int = 0x60_000F;

/// The options of `curl_easy_setopt`, with the kind of value that each one takes.
#[derive(Clone, Copy)]
#[repr(i32)]
pub enum Number {
    Post = 47,
    FollowLocation = 52,
    VerifyPeer = 64,
    MaxRedirections = 68,
    VerifyHost = 81,
    BufferSize = 98,
    ConnectTimeout = 156,
    TlsOptions = 216,
}

#[derive(Clone, Copy)]
#[repr(i32)]
pub enum Words {
    Url = 10002,
    Agent = 10018,
    CookiesToRead = 10031,
    CookiesToWrite = 10082,
    Encoding = 10102,
    RedirectionProtocols = 10319,
}

const POST_SIZE: c_int = 30120;
const POST_CONTENT: c_int = 10165; // copied by curl
const HEADERS: c_int = 10023;
const WRITE_FUNCTION: c_int = 20011;
const WRITE_DATA: c_int = 10001;
const HEADER_FUNCTION: c_int = 20079;
const HEADER_DATA: c_int = 10029;

/// What curl calls with a piece of the answer: it takes all of it, or the request stops.
pub type Receive =
    unsafe extern "C" fn(data: *const u8, size: usize, count: usize, out: *mut c_void) -> usize;

/// The text of an error of curl.
fn say(text: *const c_char) -> &'static [u8] {
    if text.is_null() {
        return b"";
    }
    // SAFETY: curl gives constant texts
    unsafe { CStr::from_ptr(text) }.to_bytes()
}

type Answer = Result<(), &'static [u8]>;

fn check(code: c_int) -> Answer {
    if code == OK {
        return Ok(());
    }
    // SAFETY: any code is accepted
    Err(say(unsafe { curl_easy_strerror(code) }))
}

fn check_multi(code: c_int) -> Answer {
    if code == OK || code == CALL_AGAIN {
        return Ok(());
    }
    // SAFETY: any code is accepted
    Err(say(unsafe { curl_multi_strerror(code) }))
}

/// `text` for curl, up to its first zero.
fn words(text: &[u8]) -> CString {
    let end = text.iter().position(|byte| *byte == 0);
    CString::new(&text[..end.unwrap_or(text.len())]).unwrap_or_default()
}

/// A request, with the headers that curl reads until its end.
pub struct Easy {
    handle: *mut CurlHandle,
    headers: *mut CurlList,
}

impl Easy {
    pub fn new() -> Option<Self> {
        // SAFETY: nothing is asked
        let handle = unsafe { curl_easy_init() };
        let easy = (!handle.is_null()).then_some(Self {
            handle,
            headers: ptr::null_mut(),
        })?;
        if cfg!(windows) {
            // the certificates of Windows: curl brings none
            const NATIVE_CA: c_long = 1 << 4;
            let _ = easy.set(Number::TlsOptions, NATIVE_CA);
        }
        Some(easy)
    }

    /// Only to know which request it is.
    pub fn id(&self) -> usize {
        self.handle as usize
    }

    pub fn set(&self, option: Number, value: c_long) -> Answer {
        // SAFETY: the options of `Number` take a long
        check(unsafe { curl_easy_setopt(self.handle, option as c_int, value) })
    }

    pub fn set_words(&self, option: Words, value: &[u8]) -> Answer {
        // SAFETY: the options of `Words` take a text, that curl copies
        check(unsafe { curl_easy_setopt(self.handle, option as c_int, words(value).as_ptr()) })
    }

    pub fn set_headers<'a>(&mut self, headers: impl Iterator<Item = &'a [u8]>) -> Answer {
        for header in headers {
            // SAFETY: curl copies the text, and gives nothing if it cannot
            let list = unsafe { curl_slist_append(self.headers, words(header).as_ptr()) };
            if !list.is_null() {
                self.headers = list;
            }
        }
        // SAFETY: the list is freed after the handle
        check(unsafe { curl_easy_setopt(self.handle, HEADERS, self.headers) })
    }

    pub fn post(&self, content: &[u8]) -> Answer {
        self.set(Number::Post, 1)?;
        // SAFETY: the size is a curl_off_t; curl copies the content, which is as long as the size says
        unsafe {
            check(curl_easy_setopt(
                self.handle,
                POST_SIZE,
                content.len() as i64,
            ))?;
            check(curl_easy_setopt(
                self.handle,
                POST_CONTENT,
                content.as_ptr(),
            ))
        }
    }

    /// # Safety
    /// The functions accept `out` until the request is dropped.
    pub unsafe fn receive(&self, content: Receive, header: Receive, out: *mut c_void) -> Answer {
        // SAFETY: the functions have the shape that curl wants, and accept `out`
        unsafe {
            check(curl_easy_setopt(self.handle, WRITE_FUNCTION, content))?;
            check(curl_easy_setopt(self.handle, WRITE_DATA, out))?;
            check(curl_easy_setopt(self.handle, HEADER_FUNCTION, header))?;
            check(curl_easy_setopt(self.handle, HEADER_DATA, out))
        }
    }

    /// The size of the answer, or -1.
    pub fn content_length(&self) -> i64 {
        let mut length: i64 = -1;
        // SAFETY: this information is a curl_off_t
        unsafe { curl_easy_getinfo(self.handle, CONTENT_LENGTH, &raw mut length) };
        length
    }

    #[allow(clippy::useless_conversion)] // c_long is an i32 on Windows
    pub fn response_code(&self) -> i64 {
        let mut code: c_long = 0;
        // SAFETY: this information is a long
        unsafe { curl_easy_getinfo(self.handle, RESPONSE_CODE, &raw mut code) };
        i64::from(code)
    }
}

impl Drop for Easy {
    fn drop(&mut self) {
        // SAFETY: both are ours, and the headers go last
        unsafe {
            curl_easy_cleanup(self.handle);
            curl_slist_free_all(self.headers);
        }
    }
}

/// All the requests that move together.
pub struct Multi(*mut CurlMulti);

// SAFETY: curl accepts to be called from any thread, by one at a time: `Multi` is not `Sync`
unsafe impl Send for Multi {}

impl Multi {
    pub fn new() -> Self {
        // SAFETY: nothing is asked; the other functions refuse a null pointer
        Self(unsafe { curl_multi_init() })
    }

    pub fn add(&mut self, request: &Easy) -> Answer {
        // SAFETY: both are valid
        check_multi(unsafe { curl_multi_add_handle(self.0, request.handle) })
    }

    pub fn remove(&mut self, request: &Easy) -> Answer {
        // SAFETY: both are valid
        check_multi(unsafe { curl_multi_remove_handle(self.0, request.handle) })
    }

    /// Reads and sends what can be without waiting. The functions of the requests are called.
    pub fn perform(&mut self) -> Answer {
        let mut running = 0;
        // SAFETY: the requests are valid until they are removed
        check_multi(unsafe { curl_multi_perform(self.0, &raw mut running) })
    }

    /// A request that has ended, by its `id`, and how.
    pub fn ended(&mut self) -> Option<(usize, Answer)> {
        loop {
            let mut left = 0;
            // SAFETY: the message is valid until the next call, and a result comes with DONE
            let message = unsafe { curl_multi_info_read(self.0, &raw mut left).as_ref() }?;
            if message.kind == DONE {
                // SAFETY: as above
                let result = unsafe { message.data.result };
                return Some((message.handle as usize, check(result)));
            }
        }
    }
}
