//! What the scrapers need from the rest of ES.

use crate::change::Changer;
use crate::genre::Genres;
use crate::host::{Level, Request, Sent};
use crate::scraper_result::DateHost;

/// What ES itself gives to the sites: its name, its keys, or the ones of the player.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Given {
    /// The name of ES and its version
    Program,
    ScreenScraperLogin,
    GamesDbKey,
    HfsDbLogin,
    /// The language of ES: `fr_FR`
    Language,
    CacheFolder,
}

pub trait Host: DateHost + Sync {
    fn log(&self, level: Level, text: &[u8]);
    /// A setting of the player
    fn is_on(&self, name: &str) -> bool;
    fn number(&self, name: &str) -> i32;
    fn text(&self, name: &str) -> Vec<u8>;
    fn given(&self, what: Given) -> Vec<u8>;
    fn translate(&self, text: &str) -> Vec<u8>;
    fn genres(&self) -> Option<&Genres>;
    /// The name of an arcade game from the one of its file
    fn arcade_name(&self, stem: &[u8]) -> Vec<u8>;
    /// In milliseconds
    fn now(&self) -> i64;
    /// In seconds
    fn time(&self) -> i64;
    fn sleep(&self, milliseconds: u32);
    fn send<'a>(&'a self, request: &Request) -> Box<dyn Sent + 'a>;
    /// Makes a picture smaller, in its file. The largest sizes: 0 if they are free.
    fn resize(&self, file: &[u8], width: i32, height: i32);

    /// To change the files that the rest of ES can look for.
    fn disk(&self) -> Changer<'_> {
        Changer { cache: None }
    }
}

#[cfg(test)]
pub(crate) mod fake {
    use super::*;
    use crate::disk::to_path;
    use crate::http::{IN_PROGRESS, SUCCESS};
    use std::collections::{HashMap, VecDeque};
    use std::path::PathBuf;
    use std::sync::atomic::{AtomicI64, Ordering};
    use std::sync::Mutex;

    #[derive(Clone, Default)]
    pub struct Answer {
        pub status: i32,
        pub body: &'static str,
        pub headers: &'static [(&'static str, &'static str)],
    }

    /// Each answer is there at the second look.
    pub struct FakeHost {
        pub answers: Mutex<VecDeque<Answer>>,
        /// The requests, the lines of the log and the pictures, as they came
        pub events: Mutex<Vec<String>>,
        pub settings: HashMap<&'static str, i32>,
        pub texts: HashMap<&'static str, &'static str>,
        pub folder: PathBuf,
        /// The folder of `Given::CacheFolder`
        pub cache: String,
        pub clock: AtomicI64,
    }

    struct FakeSent<'a> {
        answer: Answer,
        looks: Mutex<u32>,
        host: &'a FakeHost,
    }

    impl Sent for FakeSent<'_> {
        fn status(&self) -> i32 {
            let mut looks = self.looks.lock().unwrap();
            *looks += 1;
            if *looks > 1 {
                self.answer.status
            } else {
                IN_PROGRESS
            }
        }
        fn percent(&self) -> i32 {
            50
        }
        fn position(&self) -> i64 {
            0
        }
        fn content(&self) -> Vec<u8> {
            self.answer.body.into()
        }
        fn error(&self) -> Vec<u8> {
            self.answer.body.into()
        }
        fn header(&self, name: &[u8]) -> Vec<u8> {
            let mut headers = self.answer.headers.iter();
            headers
                .find(|(other, _)| other.as_bytes() == name)
                .map_or_else(Vec::new, |(_, value)| value.as_bytes().to_vec())
        }
    }

    impl Drop for FakeSent<'_> {
        fn drop(&mut self) {
            self.host.note("closed");
        }
    }

    impl FakeHost {
        pub fn new(name: &str, settings: &[(&'static str, i32)], answers: &[Answer]) -> Self {
            let folder = std::env::temp_dir().join(format!("es-{name}-{}", std::process::id()));
            // with "/" on Windows too, as the folders of ES
            let folder = PathBuf::from(folder.to_str().unwrap().replace('\\', "/"));
            let _ = std::fs::remove_dir_all(&folder);
            std::fs::create_dir_all(&folder).unwrap();
            FakeHost {
                answers: Mutex::new(answers.iter().cloned().collect()),
                settings: settings.iter().copied().collect(),
                texts: HashMap::new(),
                folder,
                cache: String::new(),
                events: Mutex::default(),
                clock: AtomicI64::default(),
            }
        }

        fn note(&self, text: &str) {
            let folder = self.folder.to_str().unwrap();
            self.events.lock().unwrap().push(text.replace(folder, "~"));
        }

        /// A file of its folder, with "/" on Windows too
        pub fn file(&self, name: &str) -> String {
            format!("{}/{name}", self.folder.to_str().unwrap())
        }

        pub fn take_events(&self) -> Vec<String> {
            std::mem::take(&mut self.events.lock().unwrap())
        }
    }

    impl Drop for FakeHost {
        fn drop(&mut self) {
            let _ = std::fs::remove_dir_all(&self.folder);
        }
    }

    impl DateHost for FakeHost {
        fn date(&self, text: &[u8], _format: &[u8]) -> (Vec<u8>, bool) {
            (text.to_vec(), !text.is_empty())
        }
    }

    impl Host for FakeHost {
        fn text(&self, name: &str) -> Vec<u8> {
            let text = self.texts.get(name).copied().unwrap_or_default();
            text.as_bytes().to_vec()
        }
        fn given(&self, what: Given) -> Vec<u8> {
            match what {
                Given::CacheFolder => self.cache.clone().into_bytes(),
                _ => format!("{what:?}").into_bytes(),
            }
        }
        fn translate(&self, text: &str) -> Vec<u8> {
            format!("[{text}]").into_bytes()
        }
        fn genres(&self) -> Option<&Genres> {
            None
        }
        fn arcade_name(&self, stem: &[u8]) -> Vec<u8> {
            stem.to_ascii_uppercase()
        }
        fn time(&self) -> i64 {
            self.now() / 1000
        }
        fn sleep(&self, milliseconds: u32) {
            let milliseconds = i64::from(milliseconds);
            self.clock.fetch_add(milliseconds, Ordering::Relaxed);
        }
        fn log(&self, level: Level, text: &[u8]) {
            self.note(&format!("{level:?} {}", String::from_utf8_lossy(text)));
        }
        fn is_on(&self, name: &str) -> bool {
            self.number(name) != 0
        }
        fn number(&self, name: &str) -> i32 {
            self.settings.get(name).copied().unwrap_or(0)
        }
        fn now(&self) -> i64 {
            self.clock.load(Ordering::Relaxed)
        }
        fn send<'a>(&'a self, request: &Request) -> Box<dyn Sent + 'a> {
            let mut text = format!("get {}", String::from_utf8_lossy(request.address));
            for header in &request.headers {
                text += &format!(" [{}]", String::from_utf8_lossy(header));
            }
            self.note(&text);
            let answer = self.answers.lock().unwrap().pop_front().unwrap();
            if !request.file.is_empty() && answer.status == SUCCESS {
                std::fs::write(to_path(request.file), answer.body).unwrap();
            }
            Box::new(FakeSent {
                answer,
                looks: Mutex::new(0),
                host: self,
            })
        }
        fn resize(&self, file: &[u8], width: i32, height: i32) {
            let file = String::from_utf8_lossy(file);
            self.note(&format!("resize {file} {width}x{height}"));
        }
    }
}
