//! Installing an update of EmulationStation-RE: the helper of the system and whether a newer release is worth telling.

use crate::release::compare;
use crate::text::trim;
use std::cmp::Ordering;

/// Whether the update helper can install an update on this platform.
pub fn can_install(platform: &[u8], has_pkexec: bool) -> bool {
    !platform.is_empty() && platform != b"not-packaged" && platform != b"unsupported" && has_pkexec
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
