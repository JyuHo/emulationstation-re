//! Installing an update of EmulationStation-RE: the helper of the system and whether a newer release is worth telling.

use crate::release::compare;
use crate::text::trim;
use std::cmp::Ordering;

/// Whether the update helper can install an update on this platform.
pub fn can_install(platform: &[u8], has_pkexec: bool) -> bool {
    !platform.is_empty() && platform != b"not-packaged" && platform != b"unsupported" && has_pkexec
}

/// The channel that the setting asks for: only "beta" differs from "stable".
pub fn channel(choice: &[u8]) -> &'static [u8] {
    if choice == b"beta" {
        b"beta"
    } else {
        b"stable"
    }
}

/// A part of a name that goes in an address or a file name, without anything that could leave it.
pub fn is_safe_part(text: &[u8]) -> bool {
    !text.is_empty()
        && !text.iter().any(|byte| b"\\/?# \t\r\n".contains(byte))
        && !text.windows(2).any(|pair| pair == b"..")
}

/// The platform of an installation made by the Windows installer.
pub fn windows_platform(has_uninstaller: bool) -> &'static [u8] {
    if has_uninstaller {
        b"windows-x86_64"
    } else {
        b"not-packaged"
    }
}

/// Whether the Windows installer can update this platform.
pub fn windows_can_install(platform: &[u8]) -> bool {
    platform == b"windows-x86_64"
}

/// The shell command that tells whether a program is in $PATH.
pub fn in_path_command(program: &[u8]) -> Vec<u8> {
    [b"command -v ", program, b" >/dev/null 2>&1"].concat()
}

/// The exit code that a wait status gives, or -1 when the process was not ended by an exit.
pub fn exit_code(status: i32) -> i32 {
    if (status & 0x7f) == 0 {
        (status >> 8) & 0xff
    } else {
        -1
    }
}

/// Why ES cannot install an update of itself.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum BlockReason {
    None,
    /// ES was not installed from a package.
    NotPackaged,
    /// The release has no package for this system.
    NoPackage,
    /// The update helper needs pkexec.
    NeedPkexec,
}

/// What stops ES from installing a release, if anything. The helper is only asked when it matters.
pub fn block_reason_with(
    platform: &[u8],
    has_package: bool,
    can_install_helper: impl FnOnce() -> bool,
) -> BlockReason {
    if platform == b"not-packaged" {
        BlockReason::NotPackaged
    } else if platform.is_empty() || platform == b"unsupported" || !has_package {
        BlockReason::NoPackage
    } else if !can_install_helper() {
        BlockReason::NeedPkexec
    } else {
        BlockReason::None
    }
}

/// Whether ES cannot install a release, with whether the helper is there already known.
pub fn block_reason(platform: &[u8], has_package: bool, can_install_helper: bool) -> BlockReason {
    block_reason_with(platform, has_package, || can_install_helper)
}

/// The command that asks the helper which platform this computer is.
pub fn platform_command(helper: &[u8]) -> Vec<u8> {
    [helper, b" platform 2>/dev/null"].concat()
}

/// The command that asks the helper to install the release of a channel.
pub fn install_command(helper: &[u8], channel: &[u8]) -> Vec<u8> {
    [b"pkexec ", helper, b" install ", channel, b" 2>&1"].concat()
}

/// The first line of the answer that has something besides blanks, trimmed.
pub fn platform(output: &[u8]) -> Vec<u8> {
    let mut lines = output.split(|byte| *byte == b'\n').map(trim);
    lines
        .find(|line| !line.is_empty())
        .unwrap_or_default()
        .to_vec()
}

/// pkexec: 126 when the authorization was refused, 127 when it could not authenticate.
pub fn unauthorized(code: i32) -> bool {
    code == 126 || code == 127
}

/// Whether the release is newer than the version in use and was not already told.
pub fn should_notify(release_version: &[u8], current: &[u8], notified: &[u8]) -> bool {
    !release_version.is_empty()
        && release_version != notified
        && compare(release_version, current) == Ordering::Greater
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn channels_and_names() {
        assert_eq!(channel(b"beta"), b"beta");
        assert_eq!(channel(b"stable"), b"stable");
        assert_eq!(channel(b""), b"stable");
        assert_eq!(channel(b"BETA"), b"stable");
        for safe in [
            "v1.2.3",
            "emulationstation-re_1.2.0_arm64.deb",
            "a.b",
            "-",
            "x",
        ] {
            assert!(is_safe_part(safe.as_bytes()), "{safe}");
        }
        for unsafe_text in [
            "", "..", "a..b", "a/b", "a\\b", "a?b", "a#b", "a b", "a\tb", "a\rb", "a\nb",
        ] {
            assert!(!is_safe_part(unsafe_text.as_bytes()), "{unsafe_text:?}");
        }
        assert_eq!(windows_platform(true), b"windows-x86_64");
        assert_eq!(windows_platform(false), b"not-packaged");
        assert!(windows_can_install(b"windows-x86_64"));
        assert!(!windows_can_install(b"not-packaged"));
        assert!(!windows_can_install(b"linux-x86_64"));
        assert!(!windows_can_install(b"windows-x86_64 "));
        assert_eq!(
            in_path_command(b"pkexec"),
            b"command -v pkexec >/dev/null 2>&1"
        );
        assert_eq!(
            in_path_command(b"a b;c"),
            b"command -v a b;c >/dev/null 2>&1"
        );
        assert_eq!(exit_code(0), 0);
        assert_eq!(exit_code(1 << 8), 1);
        assert_eq!(exit_code(127 << 8), 127);
        assert_eq!(exit_code(255 << 8), 255);
        assert_eq!(exit_code(9), -1);
        assert_eq!(exit_code(-1), -1);
    }

    #[test]
    fn can_install_updates() {
        assert!(can_install(b"linux-x86_64", true));
        assert!(!can_install(b"linux-x86_64", false));
        assert!(!can_install(b"", true));
        assert!(!can_install(b"not-packaged", true));
        assert!(!can_install(b"unsupported", true));
    }

    #[test]
    fn helper_commands() {
        assert_eq!(
            platform_command(b"/usr/libexec/es-re-update"),
            b"/usr/libexec/es-re-update platform 2>/dev/null"
        );
        assert_eq!(
            install_command(b"/usr/libexec/es-re-update", b"beta"),
            b"pkexec /usr/libexec/es-re-update install beta 2>&1"
        );
        assert_eq!(platform(b"\n  linux-x86_64 \nsecond\n"), b"linux-x86_64");
        assert_eq!(platform(b"  \n\t\n"), b"");
        assert_eq!(platform(b""), b"");
        assert_eq!(platform(b" linux-arm64\r\n"), b"linux-arm64");
        assert!(unauthorized(126));
        assert!(unauthorized(127));
        assert!(!unauthorized(0));
        assert!(!unauthorized(1));
    }

    #[test]
    fn newer_release_to_tell() {
        assert!(should_notify(b"4.0.2", b"4.0.1", b""));
        assert!(!should_notify(b"4.0.2", b"4.0.2", b""));
        assert!(!should_notify(b"4.0.1", b"4.0.2", b""));
        assert!(!should_notify(b"4.0.2", b"4.0.1", b"4.0.2"));
        assert!(!should_notify(b"", b"4.0.1", b""));
        assert!(should_notify(b"4.0.3-beta.1", b"4.0.3-beta.0", b"4.0.2"));
    }

    #[test]
    fn what_stops_an_update() {
        assert_eq!(block_reason(b"linux-x86_64", true, true), BlockReason::None);
        assert_eq!(
            block_reason(b"linux-x86_64", true, false),
            BlockReason::NeedPkexec
        );
        assert_eq!(
            block_reason(b"linux-x86_64", false, true),
            BlockReason::NoPackage
        );
        assert_eq!(block_reason(b"", true, true), BlockReason::NoPackage);
        assert_eq!(
            block_reason(b"unsupported", true, true),
            BlockReason::NoPackage
        );
        // The first reason is kept when several stop the update
        assert_eq!(
            block_reason(b"not-packaged", false, false),
            BlockReason::NotPackaged
        );
        assert_eq!(
            block_reason(b"windows-x86_64", false, false),
            BlockReason::NoPackage
        );

        let mut asked = false;
        assert_eq!(
            block_reason_with(b"not-packaged", true, || {
                asked = true;
                false
            }),
            BlockReason::NotPackaged
        );
        assert!(!asked);
        assert_eq!(
            block_reason_with(b"linux-x86_64", false, || {
                asked = true;
                false
            }),
            BlockReason::NoPackage
        );
        assert!(!asked);
        assert_eq!(
            block_reason_with(b"linux-x86_64", true, || {
                asked = true;
                false
            }),
            BlockReason::NeedPkexec
        );
        assert!(asked);
    }
}
