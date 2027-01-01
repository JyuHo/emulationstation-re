//! Pictures read from the web: where a URL is kept on the disk, when its copy is too old, and the state of its
//! download.

use crate::{crc32, path};

/// What can be done with the disk, given by C++ for its cache.
pub trait Files {
    fn exists(&self, path: &[u8]) -> bool;
    /// The date of the file, in seconds since 1970. 0 if it cannot be read.
    fn changed(&self, path: &[u8]) -> i64;
    fn remove(&self, path: &[u8]);
}

/// The rectangle checked to see whether the component can be on screen.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct ClipArea {
    pub x: f32,
    pub y: f32,
    pub width: f32,
    pub height: f32,
}

/// The area around the component: half of its width and half of its height, the height margin as an `int`.
/// Sizes outside the range of an `int` are undefined in C++ and guarded by the casts of Rust.
pub fn clip_area(x: f32, y: f32, width: f32, height: f32) -> ClipArea {
    let x_margin = width / 2.0;
    let y_margin = (height / 2.0) as i32;
    ClipArea {
        x: x - x_margin,
        y: y - y_margin as f32,
        width: width + 2.0 * x_margin,
        height: height + y_margin.wrapping_mul(2) as f32,
    }
}

/// What `set_image` asks the component to do.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Choice {
    /// Not an http or https address: the caller keeps its own handling of local images.
    NotRemote,
    /// The address has no host or no path, and is left out.
    Ignore,
    /// The copy in the cache is recent enough: `local_file` is the image to show.
    Local,
    /// A download is to be started from `url_to_load` to `local_file`.
    Queued,
}

/// The part of a URL that is kept in its cache path.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Url {
    pub protocol: Vec<u8>,
    pub host: Vec<u8>,
    pub path: Vec<u8>,
    pub query: Vec<u8>,
}

fn lower(bytes: &[u8]) -> Vec<u8> {
    bytes.iter().map(u8::to_ascii_lowercase).collect()
}

/// Splits a URL as the old code did: the protocol and host are lower case, the path and query are kept as they are.
pub fn parse(url: &[u8]) -> Url {
    let mut result = Url {
        protocol: Vec::new(),
        host: Vec::new(),
        path: Vec::new(),
        query: Vec::new(),
    };
    let separator = url.windows(3).position(|window| window == b"://");
    let Some(separator) = separator else {
        result.protocol = lower(url);
        return result;
    };
    result.protocol = lower(&url[..separator]);
    let rest = &url[separator + 3..];
    let path_start = rest
        .iter()
        .position(|byte| *byte == b'/')
        .unwrap_or(rest.len());
    result.host = lower(&rest[..path_start]);
    let tail = &rest[path_start..];
    match tail.iter().position(|byte| *byte == b'?') {
        Some(query_start) => {
            result.path = tail[..query_start].to_vec();
            result.query = tail[query_start + 1..].to_vec();
        }
        None => result.path = tail.to_vec(),
    }
    result
}

/// The file in the cache for an address, or None if the address has no host or no path.
pub fn cache_file(url: &[u8], cache_root: &[u8]) -> Option<Vec<u8>> {
    let parsed = parse(url);
    if parsed.host.is_empty() || parsed.path.is_empty() {
        return None;
    }
    let path = parsed.path.strip_prefix(b"/").unwrap_or(&parsed.path);
    let mut local = Vec::with_capacity(cache_root.len() + 6 + parsed.host.len() + path.len() + 12);
    local.extend_from_slice(cache_root);
    local.extend_from_slice(b"/tmp/");
    local.extend_from_slice(&parsed.host);
    local.push(b'/');
    local.extend_from_slice(path);
    if !parsed.query.is_empty() {
        local.extend_from_slice(format!("-{:08X}", crc32::update(0, &parsed.query)).as_bytes());
    }
    Some(local)
}

pub struct WebImage {
    keep_in_cache_duration: f64,
    wait_loaded: bool,
    url_to_load: Vec<u8>,
    local_file: Vec<u8>,
}

impl WebImage {
    pub fn new(keep_in_cache_duration: f64) -> Self {
        Self {
            keep_in_cache_duration,
            wait_loaded: false,
            url_to_load: Vec::new(),
            local_file: Vec::new(),
        }
    }

    pub fn keep_in_cache_duration(&self) -> f64 {
        self.keep_in_cache_duration
    }

    pub fn wait_loaded(&self) -> bool {
        self.wait_loaded
    }

    pub fn set_wait_loaded(&mut self, wait_loaded: bool) {
        self.wait_loaded = wait_loaded;
    }

    pub fn local_file(&self) -> &[u8] {
        &self.local_file
    }

    pub fn url_to_load(&self) -> &[u8] {
        &self.url_to_load
    }

    /// The address waits for its download when it has a URL and a cache file.
    pub fn has_pending(&self) -> bool {
        !self.url_to_load.is_empty() && !self.local_file.is_empty()
    }

    /// Gives the URL to download, and forgets it, as the old component did when it started its request.
    pub fn take_url_to_load(&mut self) -> Vec<u8> {
        std::mem::take(&mut self.url_to_load)
    }

    /// Chooses what to do with an address. `now` is in seconds since 1970.
    pub fn set_image(
        &mut self,
        address: &[u8],
        cache_root: &[u8],
        now: i64,
        files: &impl Files,
    ) -> Choice {
        self.wait_loaded = true;
        if !address.starts_with(b"http://") && !address.starts_with(b"https://") {
            self.url_to_load.clear();
            return Choice::NotRemote;
        }
        let Some(local_file) = cache_file(address, cache_root) else {
            return Choice::Ignore;
        };
        if files.exists(&local_file) {
            let mut keep_local = true;
            if self.keep_in_cache_duration == 0.0 {
                keep_local = false;
                files.remove(&local_file);
            } else if self.keep_in_cache_duration > 0.0 {
                let changed = files.changed(&local_file);
                let duration = now as f64 - changed as f64;
                if duration > self.keep_in_cache_duration {
                    keep_local = false;
                    files.remove(&local_file);
                }
            }
            if keep_local {
                self.local_file = local_file;
                self.url_to_load.clear();
                return Choice::Local;
            }
        }
        self.local_file = local_file;
        self.url_to_load = address.to_vec();
        Choice::Queued
    }

    /// After a download ended: whether its file can be shown.
    pub fn request_ready(&self, success: bool, files: &impl Files) -> bool {
        success && files.exists(&self.local_file)
    }

    /// When the image has no lasting copy, removes its file and the empty folders above it under `cache_root/tmp`.
    pub fn cleanup(&self, cache_root: &[u8], files: &impl Files) {
        if self.keep_in_cache_duration != 0.0 || !files.exists(&self.local_file) {
            return;
        }
        files.remove(&self.local_file);
        let mut root_bytes = cache_root.to_vec();
        root_bytes.extend_from_slice(b"/tmp");
        let root = path::generic(&root_bytes).into_owned();
        let normalized = path::generic(&self.local_file).into_owned();
        let mut file = path::parent(&normalized).to_vec();
        while !file.is_empty() && file != root && file != self.local_file {
            files.remove(&file);
            file = path::parent(&file).to_vec();
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::cell::RefCell;
    use std::collections::BTreeMap;

    #[derive(Default)]
    struct Fake {
        files: RefCell<BTreeMap<Vec<u8>, i64>>,
        removed: RefCell<Vec<Vec<u8>>>,
    }

    impl Fake {
        fn add(&self, path: &[u8], changed: i64) {
            self.files.borrow_mut().insert(path.to_vec(), changed);
        }
    }

    impl Files for Fake {
        fn exists(&self, path: &[u8]) -> bool {
            self.files.borrow().contains_key(path)
        }

        fn changed(&self, path: &[u8]) -> i64 {
            self.files.borrow().get(path).copied().unwrap_or(0)
        }

        fn remove(&self, path: &[u8]) {
            self.removed.borrow_mut().push(path.to_vec());
            self.files.borrow_mut().remove(path);
        }
    }

    #[test]
    fn parses_addresses_and_builds_the_cache_name() {
        let parsed = parse(b"HTTPS://Example.COM/a/Pic.png?token=XyZ");
        assert_eq!(parsed.protocol, b"https");
        assert_eq!(parsed.host, b"example.com");
        assert_eq!(parsed.path, b"/a/Pic.png");
        assert_eq!(parsed.query, b"token=XyZ");
        assert_eq!(
            cache_file(b"http://Host/Dir/File.jpg?x=1", b"/cache"),
            Some(
                [
                    b"/cache/tmp/host/Dir/File.jpg-".as_slice(),
                    format!("{:08X}", crate::crc32::update(0, b"x=1")).as_bytes()
                ]
                .concat()
            )
        );
        assert_eq!(
            cache_file(b"http://host/", b"/cache").unwrap(),
            b"/cache/tmp/host/"
        );
        assert_eq!(cache_file(b"http://host", b"/cache"), None);
        assert_eq!(
            cache_file(b"other://host/path", b"/cache").unwrap(),
            b"/cache/tmp/host/path"
        );
        assert_eq!(parse(b"no delimiter").host, b"");
    }

    #[test]
    fn uses_keeps_or_forgets_the_cached_picture() {
        let files = Fake::default();
        files.add(b"cache/tmp/host/pic", 100);
        let mut image = WebImage::new(10.0);
        let address = b"http://host/pic";

        // Fresh enough: the cached picture is shown and becomes the one of the component
        image.url_to_load = b"/old".to_vec();
        image.local_file = b"/oldfile".to_vec();
        assert_eq!(
            image.set_image(address, b"cache", 110, &files),
            Choice::Local
        );
        assert!(image.wait_loaded());
        assert_eq!(image.local_file(), b"cache/tmp/host/pic");
        assert!(image.url_to_load().is_empty());
        assert!(!image.has_pending());
        assert!(files.removed.borrow().is_empty());

        // Too old: it is removed and queued
        assert_eq!(
            image.set_image(address, b"cache", 111, &files),
            Choice::Queued
        );
        assert!(files
            .removed
            .borrow()
            .contains(&b"cache/tmp/host/pic".to_vec()));
        assert_eq!(image.local_file(), b"cache/tmp/host/pic");
        assert_eq!(image.url_to_load(), address);
        assert!(image.has_pending());
        assert_eq!(image.take_url_to_load(), address);
        assert!(!image.has_pending());

        // A copy that does not expire immediately is deleted and queued
        files.add(b"cache/tmp/host/pic", 100);
        let mut transient = WebImage::new(0.0);
        assert_eq!(
            transient.set_image(address, b"cache", 100, &files),
            Choice::Queued
        );

        // A missing file is queued; a non-http address is left to the caller
        assert_eq!(
            transient.set_image(b"http://host/missing", b"cache", 100, &files),
            Choice::Queued
        );
        assert_eq!(
            transient.set_image(b"/local/file", b"cache", 100, &files),
            Choice::NotRemote
        );
        assert!(transient.url_to_load().is_empty());
        assert_eq!(
            transient.set_image(b"http://host", b"cache", 100, &files),
            Choice::Ignore
        );
    }

    #[test]
    fn remembers_the_cached_picture_of_the_new_address() {
        let files = Fake::default();
        files.add(b"cache/tmp/host/one.png", 100);
        files.add(b"cache/tmp/host/two.png", 100);
        let mut image = WebImage::new(-1.0);
        for (address, local) in [
            (&b"http://host/one.png"[..], &b"cache/tmp/host/one.png"[..]),
            (&b"http://host/two.png"[..], &b"cache/tmp/host/two.png"[..]),
        ] {
            assert_eq!(
                image.set_image(address, b"cache", 100, &files),
                Choice::Local
            );
            assert_eq!(image.local_file(), local);
            assert!(!image.has_pending());
        }
    }

    #[test]
    fn removes_the_folders_of_a_transient_picture() {
        let files = Fake::default();
        files.add(b"/cache/tmp/host/a/b/pic", 10);
        let mut image = WebImage::new(0.0);
        image.local_file = b"/cache/tmp/host/a/b/pic".to_vec();
        image.cleanup(b"/cache", &files);
        let removed = files.removed.borrow();
        assert_eq!(
            *removed,
            vec![
                b"/cache/tmp/host/a/b/pic".to_vec(),
                b"/cache/tmp/host/a/b".to_vec(),
                b"/cache/tmp/host/a".to_vec(),
                b"/cache/tmp/host".to_vec(),
            ]
        );
        // A lasting copy is not removed
        let files = Fake::default();
        files.add(b"/cache/tmp/host/pic", 10);
        let mut image = WebImage::new(-1.0);
        image.local_file = b"/cache/tmp/host/pic".to_vec();
        image.cleanup(b"/cache", &files);
        assert!(files.removed.borrow().is_empty());
        assert!(!image.wait_loaded());
    }

    #[test]
    fn a_request_is_ready_when_its_file_exists() {
        let files = Fake::default();
        let mut image = WebImage::new(-1.0);
        assert!(!image.wait_loaded());
        image.set_wait_loaded(true);
        assert!(image.wait_loaded());
        assert_eq!(
            image.set_image(b"http://host/pic", b"/cache", 0, &files),
            Choice::Queued
        );
        assert!(!image.request_ready(false, &files));
        assert!(!image.request_ready(true, &files));
        files.add(b"/cache/tmp/host/pic", 1);
        assert!(image.request_ready(true, &files));
    }

    #[test]
    fn clip_area_around_the_component() {
        assert_eq!(
            clip_area(100.0, 50.0, 40.0, 30.0),
            ClipArea {
                x: 80.0,
                y: 35.0,
                width: 80.0,
                height: 60.0,
            }
        );
        // 99 / 2 = 49.5, truncated to 49 for the vertical margin
        assert_eq!(
            clip_area(0.0, 0.0, 41.0, 99.0),
            ClipArea {
                x: -20.5,
                y: -49.0,
                width: 82.0,
                height: 197.0,
            }
        );
        assert_eq!(
            clip_area(10.0, 20.0, 0.0, 0.0),
            ClipArea {
                x: 10.0,
                y: 20.0,
                width: 0.0,
                height: 0.0,
            }
        );
    }
}
