//! What the scrapers need from the rest of ES.

use crate::change::Changer;
use crate::host::{Level, Request, Sent};

pub trait Host: Sync {
    fn log(&self, level: Level, text: &[u8]);
    /// A setting of the player
    fn is_on(&self, name: &str) -> bool;
    fn number(&self, name: &str) -> i32;
    /// In milliseconds
    fn now(&self) -> i64;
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
        pub folder: PathBuf,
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
                folder,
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

    impl Host for FakeHost {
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
