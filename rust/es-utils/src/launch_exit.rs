//! What the exit code of a game says (`FileData::getMessageFromExitCode`). The messages are translated in C++.

/// The kind of an exit code of the launcher.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Exit {
    Other = 0,
    Unexpected = 1,
    BadArguments = 2,
    InvalidConfiguration = 3,
    UnknownEmulator = 4,
    MissingEmulator = 5,
    MissingCore = 6,
    /// The emulator wrote what happened in `launch_error.log`.
    MessageFile = 7,
}

pub fn exit(code: i32) -> Exit {
    match code {
        200 => Exit::Unexpected,
        201 => Exit::BadArguments,
        202 => Exit::InvalidConfiguration,
        203 => Exit::UnknownEmulator,
        204 => Exit::MissingEmulator,
        205 => Exit::MissingCore,
        250 | 299 => Exit::MessageFile,
        _ => Exit::Other,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn exit_codes() {
        for (code, kind) in [
            (200, Exit::Unexpected),
            (201, Exit::BadArguments),
            (202, Exit::InvalidConfiguration),
            (203, Exit::UnknownEmulator),
            (204, Exit::MissingEmulator),
            (205, Exit::MissingCore),
            (250, Exit::MessageFile),
            (299, Exit::MessageFile),
            (0, Exit::Other),
            (1, Exit::Other),
            (199, Exit::Other),
            (206, Exit::Other),
            (251, Exit::Other),
            (300, Exit::Other),
            (-1, Exit::Other),
        ] {
            assert_eq!(exit(code), kind, "{code}");
        }
    }
}
