//! External storage requests: what REQUEST_MERGE and REQUEST_FORMAT say, the texts of their
//! prompts, the queue and the action of each button.
//!
//! The threads, the message boxes, ApiSystem, the notifications and the reload callback stay in
//! C++. Here is the state machine: it parses the requests, queues them, builds the texts through
//! the callback of the caller and gives back what the host must do next.
//!
//! The old code split a request with `Utils::String::split(currentTask, ':')`, which reads the
//! text up to the first zero byte, keeps empty parts and returns no part for an empty text.
//! [`crate::text::split`] does the same and is used here.
//!
//! When the old code was called with an empty line while a prompt or an operation was pending,
//! it could start the next request concurrently (its `processNext` call was skipped only when
//! the line was not empty). That reentrancy was never intended and is not kept: an empty line
//! does nothing while a request is being handled. Calls that do not match the current step
//! (a button that does not exist, or the result of another operation) also do nothing.
//!
//! Cleanup lines that follow each other are skipped in a loop instead of the old recursion
//! through `processNext`, so a long queue cannot exhaust the stack.

use crate::text;
use std::collections::VecDeque;

/// A text that the host translates, as the old `_("...")` calls did.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
pub enum Message {
    GameDriveDetected,
    Device,
    Model,
    Size,
    Mount,
    MergePrompt,
    MergeFutureBoots,
    NewDriveDetected,
    FormatPrompt,
    FormatErases,
    NotAvailable,
    NoIgnoreThisTime,
    NoIgnoreForever,
    YesMergeDrive,
    Yes,
    No,
    YesFormatMerge,
    NoIgnore,
    AreYouSure,
    MergeFailed,
    FormatFailed,
    CheckLogs,
    Ok,
    MergeRequested,
    StartingFormat,
    AddingIgnore,
    ReloadedGames,
}

/// What a request line asks to do.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Request {
    /// A line that is ignored (a cleanup step).
    Cleanup,
    Merge {
        device_name: Vec<u8>,
        device_model: Vec<u8>,
        device_size: Vec<u8>,
        mount_point: Vec<u8>,
        /// Empty when the request has no sixth part or when that part is empty.
        unique_id: Vec<u8>,
    },
    Format {
        device_name: Vec<u8>,
        /// `None` when the part is missing or empty: the message then uses "N/A".
        device_model: Option<Vec<u8>>,
        /// `None` when the part is missing or empty: the message then uses "N/A".
        device_size: Option<Vec<u8>>,
        /// Empty when the request has no fifth part or when that part is empty.
        unique_id: Vec<u8>,
    },
}

/// What pressing a button of a prompt does.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum ButtonEffect {
    /// Stop the request and process the next one (ignore this time, no, ignore, or OK).
    Dismiss,
    /// Show "Adding drive to ignore list..." and ignore the device for ever.
    IgnoreForever,
    /// Show "Merge requested... Please wait." and merge the drive.
    Merge,
    /// Show the "ARE YOU SURE?" confirmation.
    ConfirmFormat,
    /// Show "Starting format process..." and prepare the drive.
    Format,
}

/// A button of a prompt, with its translated label.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Button {
    pub label: Vec<u8>,
    pub effect: ButtonEffect,
}

/// A message box to show. The host calls [`WindowStorage::choose`] with the place of the button.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Prompt {
    pub message: Vec<u8>,
    pub buttons: Vec<Button>,
}

/// A background operation that C++ runs.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Operation {
    Merge { mount_point: Vec<u8> },
    Format { device_name: Vec<u8> },
    Ignore { unique_id: Vec<u8> },
}

/// What the host must do after a call to the state machine.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Step {
    /// Nothing to do.
    None,
    /// Show a message box and wait for [`WindowStorage::choose`].
    Prompt(Prompt),
    /// Display the notification, then run the operation in the background and report its result.
    Start {
        notification: Vec<u8>,
        operation: Operation,
    },
    /// Call the reload callback, then display the notification.
    Reload { notification: Vec<u8> },
}

/// The parts of a request line, split as `Utils::String::split(line, ':')` does.
fn split_parts(line: &[u8]) -> Vec<Vec<u8>> {
    let mut parts = Vec::new();
    text::split(line, b':', false, |part| parts.push(part.to_vec()));
    parts
}

/// Parses one storage request line.
pub fn parse_request(line: &[u8]) -> Request {
    let parts = split_parts(line);
    let Some(kind) = parts.first() else {
        return Request::Cleanup;
    };

    if kind == b"REQUEST_MERGE" && parts.len() >= 5 {
        let unique_id = if parts.len() > 5 && !parts[5].is_empty() {
            parts[5].clone()
        } else {
            Vec::new()
        };
        Request::Merge {
            device_name: parts[1].clone(),
            device_model: parts[2].clone(),
            device_size: parts[3].clone(),
            mount_point: parts[4].clone(),
            unique_id,
        }
    } else if kind == b"REQUEST_FORMAT" && parts.len() >= 2 {
        let device_model = if parts.len() > 2 && !parts[2].is_empty() {
            Some(parts[2].clone())
        } else {
            None
        };
        let device_size = if parts.len() > 3 && !parts[3].is_empty() {
            Some(parts[3].clone())
        } else {
            None
        };
        let unique_id = if parts.len() > 4 && !parts[4].is_empty() {
            parts[4].clone()
        } else {
            Vec::new()
        };
        Request::Format {
            device_name: parts[1].clone(),
            device_model,
            device_size,
            unique_id,
        }
    } else {
        Request::Cleanup
    }
}

/// Builds the message of a merge request, calling the translation callback in the old order.
fn merge_message(
    device_name: &[u8],
    device_model: &[u8],
    device_size: &[u8],
    mount_point: &[u8],
    say: &mut impl FnMut(Message) -> Vec<u8>,
) -> Vec<u8> {
    let mut message = Vec::new();
    message.extend(say(Message::GameDriveDetected));
    message.extend(b"\n\n");
    message.extend(say(Message::Device));
    message.extend(b": ");
    message.extend(device_name);
    message.extend(b"\n");
    message.extend(say(Message::Model));
    message.extend(b": ");
    message.extend(device_model);
    message.extend(b"\n");
    message.extend(say(Message::Size));
    message.extend(b": ");
    message.extend(device_size);
    message.extend(b"\n");
    message.extend(say(Message::Mount));
    message.extend(b": ");
    message.extend(mount_point);
    message.extend(b"\n\n");
    message.extend(say(Message::MergePrompt));
    message.extend(b"\n");
    message.extend(say(Message::MergeFutureBoots));
    message
}

fn format_message(
    device_name: &[u8],
    device_model: &[u8],
    device_size: &[u8],
    say: &mut impl FnMut(Message) -> Vec<u8>,
) -> Vec<u8> {
    let mut message = Vec::new();
    message.extend(say(Message::NewDriveDetected));
    message.extend(b"\n\n");
    message.extend(say(Message::Device));
    message.extend(b": ");
    message.extend(device_name);
    message.extend(b"\n");
    message.extend(say(Message::Model));
    message.extend(b": ");
    message.extend(device_model);
    message.extend(b"\n");
    message.extend(say(Message::Size));
    message.extend(b": ");
    message.extend(device_size);
    message.extend(b"\n\n");
    message.extend(say(Message::FormatPrompt));
    message.extend(b"\n");
    message.extend(say(Message::FormatErases));
    message
}

fn merge_prompt(
    device_name: &[u8],
    device_model: &[u8],
    device_size: &[u8],
    mount_point: &[u8],
    unique_id: &[u8],
    say: &mut impl FnMut(Message) -> Vec<u8>,
) -> Prompt {
    let message = merge_message(device_name, device_model, device_size, mount_point, say);
    let mut buttons = Vec::new();
    if unique_id.is_empty() {
        buttons.push(Button {
            label: say(Message::Yes),
            effect: ButtonEffect::Merge,
        });
        buttons.push(Button {
            label: say(Message::No),
            effect: ButtonEffect::Dismiss,
        });
    } else {
        buttons.push(Button {
            label: say(Message::NoIgnoreThisTime),
            effect: ButtonEffect::Dismiss,
        });
        buttons.push(Button {
            label: say(Message::NoIgnoreForever),
            effect: ButtonEffect::IgnoreForever,
        });
        buttons.push(Button {
            label: say(Message::YesMergeDrive),
            effect: ButtonEffect::Merge,
        });
    }
    Prompt { message, buttons }
}

fn format_prompt(
    device_name: &[u8],
    device_model: Option<&[u8]>,
    device_size: Option<&[u8]>,
    unique_id: &[u8],
    say: &mut impl FnMut(Message) -> Vec<u8>,
) -> Prompt {
    // The old code resolved the two fallbacks before building the message.
    let model = match device_model {
        Some(model) => model.to_vec(),
        None => say(Message::NotAvailable),
    };
    let size = match device_size {
        Some(size) => size.to_vec(),
        None => say(Message::NotAvailable),
    };
    let message = format_message(device_name, &model, &size, say);

    let mut buttons = Vec::new();
    if unique_id.is_empty() {
        buttons.push(Button {
            label: say(Message::NoIgnore),
            effect: ButtonEffect::Dismiss,
        });
        buttons.push(Button {
            label: say(Message::YesFormatMerge),
            effect: ButtonEffect::ConfirmFormat,
        });
    } else {
        buttons.push(Button {
            label: say(Message::NoIgnoreThisTime),
            effect: ButtonEffect::Dismiss,
        });
        buttons.push(Button {
            label: say(Message::NoIgnoreForever),
            effect: ButtonEffect::IgnoreForever,
        });
        buttons.push(Button {
            label: say(Message::YesFormatMerge),
            effect: ButtonEffect::ConfirmFormat,
        });
    }
    Prompt { message, buttons }
}

fn confirm_format_prompt(say: &mut impl FnMut(Message) -> Vec<u8>) -> Prompt {
    Prompt {
        message: say(Message::AreYouSure),
        buttons: vec![
            Button {
                label: say(Message::No),
                effect: ButtonEffect::Dismiss,
            },
            Button {
                label: say(Message::Yes),
                effect: ButtonEffect::Format,
            },
        ],
    }
}

fn failure_prompt(kind: Message, say: &mut impl FnMut(Message) -> Vec<u8>) -> Prompt {
    let mut message = say(kind);
    message.extend(b"\n");
    message.extend(say(Message::CheckLogs));
    Prompt {
        message,
        buttons: vec![Button {
            label: say(Message::Ok),
            effect: ButtonEffect::Dismiss,
        }],
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
enum OperationKind {
    Merge,
    Format,
    Ignore,
}

#[derive(Clone, Debug, PartialEq, Eq)]
enum Wait {
    Idle,
    Prompt(Vec<ButtonEffect>),
    Operation(OperationKind),
}

/// The queue and the state of the storage requests.
pub struct WindowStorage {
    queue: VecDeque<Vec<u8>>,
    processing: bool,
    need_reload: bool,
    has_reload_callback: bool,
    wait: Wait,
    current: Option<Request>,
}

impl Default for WindowStorage {
    fn default() -> Self {
        Self::new()
    }
}

impl WindowStorage {
    pub fn new() -> Self {
        Self {
            queue: VecDeque::new(),
            processing: false,
            need_reload: false,
            has_reload_callback: false,
            wait: Wait::Idle,
            current: None,
        }
    }

    /// Whether the C++ Window has a reload callback (the old `mReloadGamelistsCallback` test).
    pub fn set_has_reload_callback(&mut self, has_callback: bool) {
        self.has_reload_callback = has_callback;
    }

    pub fn is_processing(&self) -> bool {
        self.processing
    }

    pub fn queue_size(&self) -> usize {
        self.queue.len()
    }

    pub fn needs_reload(&self) -> bool {
        self.need_reload
    }

    /// Takes a request line (empty does nothing) and returns what to do next.
    pub fn process(&mut self, line: &[u8], say: &mut impl FnMut(Message) -> Vec<u8>) -> Step {
        if !line.is_empty() {
            self.queue.push_back(line.to_vec());
            if self.processing {
                return Step::None;
            }
        }
        if self.processing || self.wait != Wait::Idle || self.queue.is_empty() {
            return Step::None;
        }
        self.advance(say)
    }

    /// Presses a button of the current prompt. An unknown button does nothing.
    pub fn choose(&mut self, button: usize, say: &mut impl FnMut(Message) -> Vec<u8>) -> Step {
        let Wait::Prompt(effects) = &self.wait else {
            return Step::None;
        };
        let Some(&effect) = effects.get(button) else {
            return Step::None;
        };

        match effect {
            ButtonEffect::Dismiss => self.advance(say),
            ButtonEffect::IgnoreForever => {
                let unique_id = match self.current.as_ref() {
                    Some(Request::Merge { unique_id, .. })
                    | Some(Request::Format { unique_id, .. }) => unique_id.clone(),
                    _ => return Step::None,
                };
                self.wait = Wait::Operation(OperationKind::Ignore);
                let notification = say(Message::AddingIgnore);
                Step::Start {
                    notification,
                    operation: Operation::Ignore { unique_id },
                }
            }
            ButtonEffect::Merge => {
                let mount_point = match self.current.as_ref() {
                    Some(Request::Merge { mount_point, .. }) => mount_point.clone(),
                    _ => return Step::None,
                };
                // The old code displayed the notification, then set the reload flag.
                let notification = say(Message::MergeRequested);
                self.need_reload = true;
                self.wait = Wait::Operation(OperationKind::Merge);
                Step::Start {
                    notification,
                    operation: Operation::Merge { mount_point },
                }
            }
            ButtonEffect::ConfirmFormat => {
                if !matches!(self.current, Some(Request::Format { .. })) {
                    return Step::None;
                }
                let prompt = confirm_format_prompt(say);
                self.wait = Wait::Prompt(prompt.buttons.iter().map(|b| b.effect).collect());
                Step::Prompt(prompt)
            }
            ButtonEffect::Format => {
                let device_name = match self.current.as_ref() {
                    Some(Request::Format { device_name, .. }) => device_name.clone(),
                    _ => return Step::None,
                };
                let notification = say(Message::StartingFormat);
                self.need_reload = true;
                self.wait = Wait::Operation(OperationKind::Format);
                Step::Start {
                    notification,
                    operation: Operation::Format { device_name },
                }
            }
        }
    }

    /// The background merge finished. Ignored when a merge is not running.
    pub fn complete_merge(
        &mut self,
        success: bool,
        say: &mut impl FnMut(Message) -> Vec<u8>,
    ) -> Step {
        if self.wait != Wait::Operation(OperationKind::Merge) {
            return Step::None;
        }
        if success {
            return self.advance(say);
        }
        let prompt = failure_prompt(Message::MergeFailed, say);
        self.wait = Wait::Prompt(prompt.buttons.iter().map(|b| b.effect).collect());
        Step::Prompt(prompt)
    }

    /// The background format finished. Ignored when a format is not running.
    pub fn complete_format(
        &mut self,
        success: bool,
        say: &mut impl FnMut(Message) -> Vec<u8>,
    ) -> Step {
        if self.wait != Wait::Operation(OperationKind::Format) {
            return Step::None;
        }
        if success {
            return self.advance(say);
        }
        let prompt = failure_prompt(Message::FormatFailed, say);
        self.wait = Wait::Prompt(prompt.buttons.iter().map(|b| b.effect).collect());
        Step::Prompt(prompt)
    }

    /// The background ignore finished (its result is not used, as in the old code). Ignored when
    /// an ignore is not running.
    pub fn complete_ignore(&mut self, say: &mut impl FnMut(Message) -> Vec<u8>) -> Step {
        if self.wait != Wait::Operation(OperationKind::Ignore) {
            return Step::None;
        }
        self.advance(say)
    }

    /// Finishes the current request and starts the next one, until a prompt or the end of the
    /// queue. Cleanup lines are skipped here; the old code recursed through `processNext`.
    fn advance(&mut self, say: &mut impl FnMut(Message) -> Vec<u8>) -> Step {
        self.current = None;
        self.wait = Wait::Idle;
        loop {
            let Some(task) = self.queue.pop_front() else {
                self.processing = false;
                if self.need_reload && self.has_reload_callback {
                    let notification = say(Message::ReloadedGames);
                    self.need_reload = false;
                    return Step::Reload { notification };
                }
                return Step::None;
            };

            self.processing = true;
            let request = parse_request(&task);
            match request {
                Request::Cleanup => continue,
                Request::Merge {
                    ref device_name,
                    ref device_model,
                    ref device_size,
                    ref mount_point,
                    ref unique_id,
                } => {
                    let prompt = merge_prompt(
                        device_name,
                        device_model,
                        device_size,
                        mount_point,
                        unique_id,
                        say,
                    );
                    self.wait = Wait::Prompt(prompt.buttons.iter().map(|b| b.effect).collect());
                    self.current = Some(request);
                    return Step::Prompt(prompt);
                }
                Request::Format {
                    ref device_name,
                    ref device_model,
                    ref device_size,
                    ref unique_id,
                } => {
                    let prompt = format_prompt(
                        device_name,
                        device_model.as_deref(),
                        device_size.as_deref(),
                        unique_id,
                        say,
                    );
                    self.wait = Wait::Prompt(prompt.buttons.iter().map(|b| b.effect).collect());
                    self.current = Some(request);
                    return Step::Prompt(prompt);
                }
            }
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::collections::HashMap;

    fn text_of(message: Message) -> &'static [u8] {
        match message {
            Message::GameDriveDetected => b"GAME DRIVE DETECTED",
            Message::Device => b"DEVICE",
            Message::Model => b"MODEL",
            Message::Size => b"SIZE",
            Message::Mount => b"MOUNT",
            Message::MergePrompt => b"Merge games from this drive partition now?",
            Message::MergeFutureBoots => b"(This will also apply on future boots)",
            Message::NewDriveDetected => b"NEW DRIVE DETECTED",
            Message::FormatPrompt => b"Format and prepare this drive for game storage?",
            Message::FormatErases => b"(ALL EXISTING DATA WILL BE ERASED)",
            Message::NotAvailable => b"N/A",
            Message::NoIgnoreThisTime => b"NO, IGNORE THIS TIME",
            Message::NoIgnoreForever => b"NO, IGNORE FOREVER",
            Message::YesMergeDrive => b"YES, MERGE DRIVE",
            Message::Yes => b"YES",
            Message::No => b"NO",
            Message::YesFormatMerge => b"YES, FORMAT & MERGE",
            Message::NoIgnore => b"NO, IGNORE",
            Message::AreYouSure => b"ARE YOU SURE?",
            Message::MergeFailed => b"MERGE FAILED",
            Message::FormatFailed => b"FORMAT FAILED",
            Message::CheckLogs => b"Please check the logs.",
            Message::Ok => b"OK",
            Message::MergeRequested => b"Merge requested... Please wait.",
            Message::StartingFormat => b"Starting format process...",
            Message::AddingIgnore => b"Adding drive to ignore list...",
            Message::ReloadedGames => b"Reloaded the games list...",
        }
    }

    fn say(message: Message) -> Vec<u8> {
        text_of(message).to_vec()
    }

    #[test]
    fn parses_merge_requests() {
        assert_eq!(
            parse_request(b"REQUEST_MERGE:USB:Model:16G:/media/usb:uid:extra"),
            Request::Merge {
                device_name: b"USB".to_vec(),
                device_model: b"Model".to_vec(),
                device_size: b"16G".to_vec(),
                mount_point: b"/media/usb".to_vec(),
                unique_id: b"uid".to_vec(),
            }
        );
        assert_eq!(
            parse_request(b"REQUEST_MERGE:USB:Model:16G:/media/usb"),
            Request::Merge {
                device_name: b"USB".to_vec(),
                device_model: b"Model".to_vec(),
                device_size: b"16G".to_vec(),
                mount_point: b"/media/usb".to_vec(),
                unique_id: Vec::new(),
            }
        );
        assert_eq!(
            parse_request(b"REQUEST_MERGE:USB:Model:16G:/media/usb:"),
            Request::Merge {
                device_name: b"USB".to_vec(),
                device_model: b"Model".to_vec(),
                device_size: b"16G".to_vec(),
                mount_point: b"/media/usb".to_vec(),
                unique_id: Vec::new(),
            }
        );
        assert_eq!(
            parse_request(b"REQUEST_MERGE:USB:Model:16G:/media/usb::ignored"),
            Request::Merge {
                device_name: b"USB".to_vec(),
                device_model: b"Model".to_vec(),
                device_size: b"16G".to_vec(),
                mount_point: b"/media/usb".to_vec(),
                unique_id: Vec::new(),
            }
        );
        assert_eq!(
            parse_request(b"REQUEST_MERGE::::"),
            Request::Merge {
                device_name: Vec::new(),
                device_model: Vec::new(),
                device_size: Vec::new(),
                mount_point: Vec::new(),
                unique_id: Vec::new(),
            }
        );
        for line in [
            &b""[..],
            b"REQUEST_MERGE",
            b"REQUEST_MERGE:a:b:c",
            b"REQUEST_MERGE:a:b:c:d:e:f:g",
            b"request_merge:a:b:c:d:e",
            b"REQUEST_MERGE :a:b:c:d:e",
        ] {
            let request = parse_request(line);
            if line == b"REQUEST_MERGE:a:b:c:d:e:f:g" {
                assert!(matches!(
                    request,
                    Request::Merge { ref unique_id, .. } if unique_id == b"e"
                ));
            } else {
                assert_eq!(request, Request::Cleanup, "{line:?}");
            }
        }
    }

    #[test]
    fn parses_format_requests() {
        assert_eq!(
            parse_request(b"REQUEST_FORMAT:USB:Model:16G:uid:extra"),
            Request::Format {
                device_name: b"USB".to_vec(),
                device_model: Some(b"Model".to_vec()),
                device_size: Some(b"16G".to_vec()),
                unique_id: b"uid".to_vec(),
            }
        );
        assert_eq!(
            parse_request(b"REQUEST_FORMAT:USB::16G"),
            Request::Format {
                device_name: b"USB".to_vec(),
                device_model: None,
                device_size: Some(b"16G".to_vec()),
                unique_id: Vec::new(),
            }
        );
        assert_eq!(
            parse_request(b"REQUEST_FORMAT:USB:Model:"),
            Request::Format {
                device_name: b"USB".to_vec(),
                device_model: Some(b"Model".to_vec()),
                device_size: None,
                unique_id: Vec::new(),
            }
        );
        assert_eq!(
            parse_request(b"REQUEST_FORMAT:USB:::"),
            Request::Format {
                device_name: b"USB".to_vec(),
                device_model: None,
                device_size: None,
                unique_id: Vec::new(),
            }
        );
        assert_eq!(
            parse_request(b"REQUEST_FORMAT:USB:Model:16G:"),
            Request::Format {
                device_name: b"USB".to_vec(),
                device_model: Some(b"Model".to_vec()),
                device_size: Some(b"16G".to_vec()),
                unique_id: Vec::new(),
            }
        );
        assert_eq!(
            parse_request(b"REQUEST_FORMAT:USB:Model:16G::ignored"),
            Request::Format {
                device_name: b"USB".to_vec(),
                device_model: Some(b"Model".to_vec()),
                device_size: Some(b"16G".to_vec()),
                unique_id: Vec::new(),
            }
        );
        assert_eq!(
            parse_request(b"REQUEST_FORMAT:"),
            Request::Format {
                device_name: Vec::new(),
                device_model: None,
                device_size: None,
                unique_id: Vec::new(),
            }
        );
        for line in [
            &b""[..],
            b"REQUEST_FORMAT",
            b"request_format:USB",
            b"REQUEST_FORMAT_USB",
        ] {
            assert_eq!(parse_request(line), Request::Cleanup, "{line:?}");
        }
    }

    #[test]
    fn split_stops_at_zero_and_keeps_bytes() {
        assert_eq!(
            parse_request(b"REQUEST_FORMAT:a\xffb:m\xc3\xa9:sz:u\x00id"),
            Request::Format {
                device_name: b"a\xffb".to_vec(),
                device_model: Some(b"m\xc3\xa9".to_vec()),
                device_size: Some(b"sz".to_vec()),
                unique_id: b"u".to_vec(),
            }
        );
        assert_eq!(
            parse_request(b"REQUEST_FORMAT\x00:ignored"),
            Request::Cleanup
        );
        assert_eq!(parse_request(b"\x00"), Request::Cleanup);
        assert_eq!(
            parse_request(b"REQUEST_FORMAT:\x00"),
            Request::Format {
                device_name: Vec::new(),
                device_model: None,
                device_size: None,
                unique_id: Vec::new(),
            }
        );
    }

    #[test]
    fn builds_exact_texts() {
        let mut recorded = Vec::new();
        let mut record = |message| {
            recorded.push(message);
            say(message)
        };
        let prompt = merge_prompt(b"USB", b"Model", b"16G", b"/mnt", b"uid", &mut record);
        assert_eq!(
            prompt.message,
            b"GAME DRIVE DETECTED\n\nDEVICE: USB\nMODEL: Model\nSIZE: 16G\nMOUNT: /mnt\n\n\
              Merge games from this drive partition now?\n(This will also apply on future boots)"
                .to_vec()
        );
        assert_eq!(
            prompt.buttons,
            vec![
                Button {
                    label: b"NO, IGNORE THIS TIME".to_vec(),
                    effect: ButtonEffect::Dismiss,
                },
                Button {
                    label: b"NO, IGNORE FOREVER".to_vec(),
                    effect: ButtonEffect::IgnoreForever,
                },
                Button {
                    label: b"YES, MERGE DRIVE".to_vec(),
                    effect: ButtonEffect::Merge,
                },
            ]
        );
        assert_eq!(
            recorded,
            vec![
                Message::GameDriveDetected,
                Message::Device,
                Message::Model,
                Message::Size,
                Message::Mount,
                Message::MergePrompt,
                Message::MergeFutureBoots,
                Message::NoIgnoreThisTime,
                Message::NoIgnoreForever,
                Message::YesMergeDrive,
            ]
        );

        let prompt = merge_prompt(b"", b"", b"", b"", b"", &mut |m| say(m));
        assert_eq!(
            prompt.message,
            b"GAME DRIVE DETECTED\n\nDEVICE: \nMODEL: \nSIZE: \nMOUNT: \n\n\
              Merge games from this drive partition now?\n(This will also apply on future boots)"
                .to_vec()
        );
        assert_eq!(
            prompt.buttons,
            vec![
                Button {
                    label: b"YES".to_vec(),
                    effect: ButtonEffect::Merge,
                },
                Button {
                    label: b"NO".to_vec(),
                    effect: ButtonEffect::Dismiss,
                },
            ]
        );

        let prompt = format_prompt(b"USB", None, None, b"uid", &mut |m| say(m));
        assert_eq!(
            prompt.message,
            b"NEW DRIVE DETECTED\n\nDEVICE: USB\nMODEL: N/A\nSIZE: N/A\n\n\
              Format and prepare this drive for game storage?\n(ALL EXISTING DATA WILL BE ERASED)"
                .to_vec()
        );
        assert_eq!(
            prompt.buttons,
            vec![
                Button {
                    label: b"NO, IGNORE THIS TIME".to_vec(),
                    effect: ButtonEffect::Dismiss,
                },
                Button {
                    label: b"NO, IGNORE FOREVER".to_vec(),
                    effect: ButtonEffect::IgnoreForever,
                },
                Button {
                    label: b"YES, FORMAT & MERGE".to_vec(),
                    effect: ButtonEffect::ConfirmFormat,
                },
            ]
        );

        let prompt = format_prompt(b"USB", None, Some(b"16G"), b"", &mut |m| say(m));
        assert_eq!(
            prompt.buttons,
            vec![
                Button {
                    label: b"NO, IGNORE".to_vec(),
                    effect: ButtonEffect::Dismiss,
                },
                Button {
                    label: b"YES, FORMAT & MERGE".to_vec(),
                    effect: ButtonEffect::ConfirmFormat,
                },
            ]
        );
        assert!(prompt.message.windows(7).any(|w| w == b"MODEL: "));
        assert!(prompt.message.windows(14).any(|w| w == b"MODEL: N/A\nSIZ"));

        let confirm = confirm_format_prompt(&mut |m| say(m));
        assert_eq!(confirm.message, b"ARE YOU SURE?".to_vec());
        assert_eq!(
            confirm.buttons,
            vec![
                Button {
                    label: b"NO".to_vec(),
                    effect: ButtonEffect::Dismiss,
                },
                Button {
                    label: b"YES".to_vec(),
                    effect: ButtonEffect::Format,
                },
            ]
        );
        let failed = failure_prompt(Message::MergeFailed, &mut |m| say(m));
        assert_eq!(
            failed.message,
            b"MERGE FAILED\nPlease check the logs.".to_vec()
        );
        assert_eq!(
            failed.buttons,
            vec![Button {
                label: b"OK".to_vec(),
                effect: ButtonEffect::Dismiss,
            }]
        );
    }

    #[test]
    fn format_fallback_order_and_count() {
        let mut seen = Vec::new();
        let _ = format_prompt(b"USB", None, None, b"", &mut |m| {
            seen.push(m);
            say(m)
        });
        let position = |needle| seen.iter().position(|m| *m == needle).unwrap();
        assert_eq!(
            seen.iter().filter(|m| **m == Message::NotAvailable).count(),
            2
        );
        assert!(position(Message::NotAvailable) < position(Message::NewDriveDetected));
    }

    #[test]
    fn merge_unique_flow_success_and_reload() {
        let mut state = WindowStorage::new();
        state.set_has_reload_callback(true);
        let step = state.process(b"REQUEST_MERGE:USB:Model:16G:/mnt:uid", &mut |m| say(m));
        assert!(matches!(step, Step::Prompt(_)));
        assert!(state.is_processing());
        assert_eq!(state.queue_size(), 0);
        assert!(!state.needs_reload());

        let step = state.choose(2, &mut |m| say(m));
        assert_eq!(
            step,
            Step::Start {
                notification: b"Merge requested... Please wait.".to_vec(),
                operation: Operation::Merge {
                    mount_point: b"/mnt".to_vec(),
                },
            }
        );
        assert!(state.needs_reload());

        let step = state.complete_merge(true, &mut |m| say(m));
        assert_eq!(
            step,
            Step::Reload {
                notification: b"Reloaded the games list...".to_vec(),
            }
        );
        assert!(!state.is_processing());
        assert!(!state.needs_reload());
        assert_eq!(state.complete_merge(true, &mut |m| say(m)), Step::None);
    }

    #[test]
    fn merge_ignore_forever_and_failure_flow() {
        let mut state = WindowStorage::new();
        state.set_has_reload_callback(true);
        let _ = state.process(b"REQUEST_MERGE:U:M:S:/m:uid", &mut |m| say(m));
        let step = state.choose(1, &mut |m| say(m));
        assert_eq!(
            step,
            Step::Start {
                notification: b"Adding drive to ignore list...".to_vec(),
                operation: Operation::Ignore {
                    unique_id: b"uid".to_vec(),
                },
            }
        );
        assert!(!state.needs_reload());
        assert_eq!(state.complete_ignore(&mut |m| say(m)), Step::None);
        assert!(!state.is_processing());

        let _ = state.process(b"REQUEST_MERGE:U:M:S:/m", &mut |m| say(m));
        let step = state.choose(0, &mut |m| say(m));
        assert!(matches!(
            step,
            Step::Start {
                operation: Operation::Merge { .. },
                ..
            }
        ));
        let step = state.complete_merge(false, &mut |m| say(m));
        assert_eq!(
            step,
            Step::Prompt(Prompt {
                message: b"MERGE FAILED\nPlease check the logs.".to_vec(),
                buttons: vec![Button {
                    label: b"OK".to_vec(),
                    effect: ButtonEffect::Dismiss,
                }],
            })
        );
        assert!(state.is_processing());
        let step = state.choose(0, &mut |m| say(m));
        assert_eq!(
            step,
            Step::Reload {
                notification: b"Reloaded the games list...".to_vec(),
            }
        );
    }

    #[test]
    fn format_confirm_and_failure_flow() {
        let mut state = WindowStorage::new();
        state.set_has_reload_callback(true);
        let _ = state.process(b"REQUEST_FORMAT:USB::16G:uid", &mut |m| say(m));
        let step = state.choose(2, &mut |m| say(m));
        assert_eq!(
            step,
            Step::Prompt(Prompt {
                message: b"ARE YOU SURE?".to_vec(),
                buttons: vec![
                    Button {
                        label: b"NO".to_vec(),
                        effect: ButtonEffect::Dismiss,
                    },
                    Button {
                        label: b"YES".to_vec(),
                        effect: ButtonEffect::Format,
                    },
                ],
            })
        );
        assert!(!state.needs_reload());
        let step = state.choose(1, &mut |m| say(m));
        assert_eq!(
            step,
            Step::Start {
                notification: b"Starting format process...".to_vec(),
                operation: Operation::Format {
                    device_name: b"USB".to_vec(),
                },
            }
        );
        assert!(state.needs_reload());
        let step = state.complete_format(false, &mut |m| say(m));
        assert_eq!(
            step,
            Step::Prompt(Prompt {
                message: b"FORMAT FAILED\nPlease check the logs.".to_vec(),
                buttons: vec![Button {
                    label: b"OK".to_vec(),
                    effect: ButtonEffect::Dismiss,
                }],
            })
        );
        let step = state.choose(0, &mut |m| say(m));
        assert_eq!(
            step,
            Step::Reload {
                notification: b"Reloaded the games list...".to_vec(),
            }
        );
    }

    #[test]
    fn format_direct_confirm_no_and_success() {
        let mut state = WindowStorage::new();
        state.set_has_reload_callback(true);
        let step = state.process(b"REQUEST_FORMAT:USB:M:S", &mut |m| say(m));
        let Step::Prompt(prompt) = step else {
            panic!("expected prompt");
        };
        assert_eq!(prompt.buttons.len(), 2);
        assert_eq!(prompt.buttons[0].effect, ButtonEffect::Dismiss);
        assert_eq!(prompt.buttons[1].effect, ButtonEffect::ConfirmFormat);
        let step = state.choose(0, &mut |m| say(m));
        assert_eq!(step, Step::None);
        assert!(!state.is_processing());

        let _ = state.process(b"REQUEST_FORMAT:USB:M:S", &mut |m| say(m));
        let _ = state.choose(1, &mut |m| say(m));
        let step = state.choose(0, &mut |m| say(m));
        assert_eq!(step, Step::None);
        assert!(!state.needs_reload());

        let _ = state.process(b"REQUEST_FORMAT:USB:M:S", &mut |m| say(m));
        let _ = state.choose(1, &mut |m| say(m));
        let _ = state.choose(1, &mut |m| say(m));
        let step = state.complete_format(true, &mut |m| say(m));
        assert_eq!(
            step,
            Step::Reload {
                notification: b"Reloaded the games list...".to_vec(),
            }
        );
    }

    #[test]
    fn fifo_and_cleanup_during_processing() {
        let mut state = WindowStorage::new();
        state.set_has_reload_callback(true);
        let step = state.process(b"REQUEST_MERGE:A:M:S:/a", &mut |m| say(m));
        assert!(matches!(step, Step::Prompt(_)));
        assert_eq!(
            state.process(b"REQUEST_MERGE:B:M:S:/b", &mut |m| say(m)),
            Step::None
        );
        assert_eq!(state.process(b"not a request", &mut |m| say(m)), Step::None);
        assert_eq!(
            state.process(b"REQUEST_FORMAT:C:M:S", &mut |m| say(m)),
            Step::None
        );
        assert_eq!(state.queue_size(), 3);
        assert!(state.is_processing());

        // Dismiss A, skip the cleanup, then show B (same order as the old queue).
        let step = state.choose(1, &mut |m| say(m));
        let Step::Prompt(prompt) = step else {
            panic!("expected prompt for B");
        };
        assert!(prompt.message.windows(10).any(|w| w == b"DEVICE: B\n"));
        assert_eq!(state.queue_size(), 2);

        // Save B, then C is next after the cleanup in between already removed.
        let _ = state.choose(0, &mut |m| say(m));
        let Step::Prompt(prompt) = state.complete_merge(true, &mut |m| say(m)) else {
            panic!("expected prompt for C");
        };
        assert!(prompt.message.windows(10).any(|w| w == b"DEVICE: C\n"));
        assert_eq!(state.queue_size(), 0);
    }

    #[test]
    fn reload_without_callback_keeps_flag() {
        let mut state = WindowStorage::new();
        let _ = state.process(b"REQUEST_MERGE:U:M:S:/m", &mut |m| say(m));
        let _ = state.choose(0, &mut |m| say(m));
        let step = state.complete_merge(true, &mut |m| say(m));
        assert_eq!(step, Step::None);
        assert!(!state.is_processing());
        assert!(state.needs_reload());

        // A later request sees the pending reload when the callback exists.
        state.set_has_reload_callback(true);
        assert_eq!(
            state.process(b"not a request", &mut |m| say(m)),
            Step::Reload {
                notification: b"Reloaded the games list...".to_vec(),
            }
        );
        assert!(!state.needs_reload());
    }

    #[test]
    fn unexpected_calls_do_nothing() {
        let mut state = WindowStorage::new();
        assert_eq!(state.choose(0, &mut |m| say(m)), Step::None);
        assert_eq!(state.complete_merge(true, &mut |m| say(m)), Step::None);
        assert_eq!(state.complete_format(true, &mut |m| say(m)), Step::None);
        assert_eq!(state.complete_ignore(&mut |m| say(m)), Step::None);
        assert_eq!(state.process(b"", &mut |m| say(m)), Step::None);

        let _ = state.process(b"REQUEST_MERGE:U:M:S:/m", &mut |m| say(m));
        assert_eq!(state.choose(9, &mut |m| say(m)), Step::None);
        assert!(matches!(
            state.choose(0, &mut |m| say(m)),
            Step::Start { .. }
        ));
        let _ = state.complete_merge(false, &mut |m| say(m));
        assert_eq!(state.choose(7, &mut |m| say(m)), Step::None);
        // Empty line while a prompt is pending does not start anything concurrently.
        assert_eq!(state.process(b"", &mut |m| say(m)), Step::None);
        assert_eq!(state.complete_ignore(&mut |m| say(m)), Step::None);
        assert_eq!(state.complete_format(true, &mut |m| say(m)), Step::None);
    }

    #[test]
    fn no_reload_without_changes() {
        let mut state = WindowStorage::new();
        state.set_has_reload_callback(true);
        let step = state.process(b"REQUEST_MERGE:U:M:S:/m", &mut |m| say(m));
        assert!(matches!(step, Step::Prompt(_)));
        let step = state.choose(1, &mut |m| say(m));
        assert_eq!(step, Step::None);
        assert!(!state.needs_reload());
        assert!(!state.is_processing());
    }

    #[test]
    fn translation_receives_bytes_and_can_be_custom() {
        let translations: HashMap<Message, Vec<u8>> = HashMap::new();
        let mut custom = |message| {
            translations.get(&message).cloned().unwrap_or_else(|| {
                format!("[{}]", String::from_utf8_lossy(text_of(message))).into_bytes()
            })
        };
        let prompt = merge_prompt(b"\xff\x00", b"m", b"s", b"/x", b"u", &mut custom);
        assert!(prompt
            .message
            .starts_with(b"[GAME DRIVE DETECTED]\n\n[DEVICE]: \xff\x00\n"));

        let mut state = WindowStorage::new();
        let Step::Prompt(prompt) = state.process(b"REQUEST_MERGE:\xff:m:s:/x:u", &mut |m| {
            format!("<{}>", String::from_utf8_lossy(text_of(m))).into_bytes()
        }) else {
            panic!("expected prompt");
        };
        assert!(prompt
            .message
            .starts_with(b"<GAME DRIVE DETECTED>\n\n<DEVICE>: \xff\n"));
        let Step::Start { notification, .. } = state.choose(2, &mut |m| {
            format!("<{}>", String::from_utf8_lossy(text_of(m))).into_bytes()
        }) else {
            panic!("expected start");
        };
        assert_eq!(notification, b"<Merge requested... Please wait.>".to_vec());
    }
}
