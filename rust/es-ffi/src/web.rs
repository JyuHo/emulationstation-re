//! The web server of ES. The program gives what needs its systems, its games or the screen.

use crate::text::{append_to_vec, Append, Text};
use es_utils::web_files::Root;
use es_utils::web_server::{Answer, Content, Server};
use es_utils::web_site::{self, Asked, Folders, Page, Pages, ReplyType};
use std::ffi::c_void;
use std::sync::Arc;

/// `EsWebAsked` of `es_rust_web.h`.
#[repr(C)]
pub struct WebAsked {
    system: Text,
    game: Text,
    media: Text,
    body: Text,
    content_type: Text,
    wants_paths: bool,
}

/// `EsWebHost` of `es_rust_web.h`.
#[repr(C)]
#[derive(Clone, Copy)]
pub struct WebHost {
    context: *mut c_void,
    is_public: unsafe extern "C" fn(*mut c_void) -> bool,
    password: unsafe extern "C" fn(*mut c_void, *mut c_void, Append),
    folders: unsafe extern "C" fn(*mut c_void, *mut Folders),
    resource: unsafe extern "C" fn(*mut c_void, Text, *mut c_void, Append) -> bool,
    answer: unsafe extern "C" fn(*mut c_void, Page, &WebAsked, *mut Answer),
    log: unsafe extern "C" fn(*mut c_void, bool, Text),
}

// SAFETY: `es_web_start` asks for functions that any thread can call
unsafe impl Send for WebHost {}
// SAFETY: see above
unsafe impl Sync for WebHost {}

// SAFETY of the calls: the functions only use what they are given before they return
impl web_site::Host for WebHost {
    fn is_public(&self) -> bool {
        // SAFETY: see above
        unsafe { (self.is_public)(self.context) }
    }

    fn password(&self) -> Vec<u8> {
        let mut password: Vec<u8> = Vec::new();
        let out = (&raw mut password).cast();
        // SAFETY: see above
        unsafe { (self.password)(self.context, out, append_to_vec) };
        password
    }

    fn roots(&self) -> Folders {
        let mut folders = Folders::default();
        // SAFETY: see above
        unsafe { (self.folders)(self.context, &raw mut folders) };
        folders
    }

    fn resource(&self, path: &[u8]) -> Option<Vec<u8>> {
        let mut content: Vec<u8> = Vec::new();
        let out = (&raw mut content).cast();
        // SAFETY: see above
        let found = unsafe { (self.resource)(self.context, path.into(), out, append_to_vec) };
        found.then_some(content)
    }

    fn answer(&self, page: Page, asked: &Asked) -> Answer {
        let asked = WebAsked {
            system: asked.system.into(),
            game: asked.game.into(),
            media: asked.media.into(),
            body: asked.body.into(),
            content_type: asked.content_type.into(),
            wants_paths: asked.wants_paths,
        };
        let mut answer = Answer::empty(200);
        // SAFETY: see above
        unsafe { (self.answer)(self.context, page, &asked, &raw mut answer) };
        answer
    }

    fn log(&self, is_warning: bool, text: &str) {
        // SAFETY: see above
        unsafe { (self.log)(self.context, is_warning, text.as_bytes().into()) }
    }
}

/// Starts the web server. `is_public`: for the other computers too. With 0, the port is any free one.
/// Null if the port is taken.
///
/// # Safety
/// The functions of the host can be called by any thread until `es_web_stop`.
#[no_mangle]
pub unsafe extern "C" fn es_web_start(is_public: bool, port: u16, host: &WebHost) -> *mut Server {
    let site = Arc::new(Pages::new(*host));
    let server = Server::start(is_public, port, site);
    server.map_or(std::ptr::null_mut(), |server| {
        Box::into_raw(Box::new(server))
    })
}

#[no_mangle]
pub extern "C" fn es_web_port(server: &Server) -> u16 {
    server.port()
}

/// Waits for the pages that are being answered.
///
/// # Safety
/// The server comes from `es_web_start`, and is not used after.
#[no_mangle]
pub unsafe extern "C" fn es_web_stop(server: *mut Server) {
    if !server.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(server) });
    }
}

/// Adds a folder to the file manager: the one of a system, that is only given with its name, or another one.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_web_add_folder(
    folders: &mut Folders,
    id: Text,
    name: Text,
    path: Text,
) {
    // SAFETY: guaranteed by the caller
    let [id, name, path] = unsafe { [id.get(), name.get(), path.get()] }.map(<[u8]>::to_vec);
    if id.is_empty() {
        folders.systems.push((name, path));
    } else {
        folders.others.push(Root { id, name, path });
    }
}

/// Answers a page. Without it, the answer is empty, with the status 200.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_web_reply(
    answer: &mut Answer,
    status: u16,
    content_type: Text,
    content: Text,
) {
    // SAFETY: guaranteed by the caller
    let (content_type, content) = unsafe { (content_type.get(), content.get()) };
    *answer = Answer::new(status, &String::from_utf8_lossy(content_type), content);
}

/// Answers a page with the content of a file, whose name tells the type.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_web_reply_file(answer: &mut Answer, name: Text, content: Text) {
    // SAFETY: guaranteed by the caller
    let (name, content) = unsafe { (name.get(), content.get()) };
    *answer = Answer::empty(200).with("Content-Type", web_site::content_type(name));
    answer.content = Content::Bytes(content.to_vec());
}

/// Whether ES is idle: no game runs and no background action is working.
#[no_mangle]
pub extern "C" fn es_web_is_idle(
    running_game_empty: bool,
    scraper_running: bool,
    content_installer_running: bool,
    hasher_running: bool,
) -> bool {
    web_site::is_idle(
        running_game_empty,
        scraper_running,
        content_installer_running,
        hasher_running,
    )
}

/// The type of a reply: 0 JSON, 1 HTML, 2 text.
#[no_mangle]
pub extern "C" fn es_web_reply_type(answer: &mut Answer, status: u16, kind: u8, content: Text) {
    let kind = match kind {
        0 => ReplyType::Json,
        1 => ReplyType::Html,
        _ => ReplyType::Text,
    };
    // SAFETY: guaranteed by the caller
    let content = unsafe { content.get() };
    *answer = Answer::new(status, web_site::reply_content_type(kind), content);
}
