//! The pure decisions of the workers that fetch the medias of `RomM`: which metadata a fetched media fills, what
//! the on-demand worker does with its request and types, and how a synchronization handles media downloads.

use crate::romm_medias::Media;

/// What a fetched media fills in the metadata of its game.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum ApplyTarget {
    /// Nothing: the game has another image shown, or the media has no field of its own.
    Nothing = 0,
    /// The image shown.
    Image = 1,
    /// The field of the media.
    Metadata = 2,
}

/// `kind` is the media fetched, `image_index` the media that the lists show (or less than 0), `image_only` whether
/// the media has no field of its own, and `has_image` whether the game already has an Image.
pub fn apply_target(kind: i32, image_index: i32, image_only: bool, has_image: bool) -> ApplyTarget {
    if image_index == kind {
        ApplyTarget::Image
    } else if !(image_only || (kind == Media::Cover as i32 && image_index >= 0 && has_image)) {
        ApplyTarget::Metadata
    } else {
        ApplyTarget::Nothing
    }
}

/// What the on-demand worker does with one type of a request.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum WorkerStep {
    /// A shutdown was asked: the worker leaves.
    Stop = 0,
    /// The file is already in the cache.
    Skip = 1,
    Download = 2,
}

/// The stop flag is checked before the cached file.
pub fn worker_step(stopped: bool, file_exists: bool) -> WorkerStep {
    if stopped {
        WorkerStep::Stop
    } else if file_exists {
        WorkerStep::Skip
    } else {
        WorkerStep::Download
    }
}

/// Whether the on-demand worker still downloads a queued request: the server settings are usable and still point to
/// the server that the request was queued for.
pub fn worker_accepts_request(
    usable: bool,
    configured_base_url: &[u8],
    request_base_url: &[u8],
) -> bool {
    usable && configured_base_url == request_base_url
}

/// Whether a download refreshes the game: a success, or a failure while another run put the file in place.
pub fn worker_result(ok: bool, file_exists: bool) -> bool {
    ok || file_exists
}

/// What a synchronization does with one media job before downloading it.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum SyncStart {
    /// The synchronization was cancelled: the remaining jobs stop.
    Stop = 0,
    /// The type was turned off or the projection reached the admitted size.
    Skip = 1,
    Download = 2,
}

/// The cancellation is checked first, then whether the type is still fetched, then the projected budget.
pub fn sync_media_start(cancelled: bool, fetches: bool, projected: u64, admit: u64) -> SyncStart {
    if cancelled {
        SyncStart::Stop
    } else if !fetches || projected >= admit {
        SyncStart::Skip
    } else {
        SyncStart::Download
    }
}

/// Whether the download `done` (from 1) is shown in the status: the first, every tenth and the last.
pub fn sync_media_progress(done: i32, total: i32) -> bool {
    done == 1 || done % 10 == 0 || done == total
}

/// The number of failures that stops the remaining downloads when nothing was fetched.
pub const FAILURE_LIMIT: i32 = 20;

/// Whether the failures reached the limit while nothing was fetched yet.
pub fn sync_media_failures_stop(failures: i32, fetched: i32) -> bool {
    failures >= FAILURE_LIMIT && fetched == 0
}

/// Whether a synchronization that fetched medias marks the changes and notifies the player.
pub fn sync_media_notifies(fetched: i32) -> bool {
    fetched > 0
}

#[cfg(test)]
mod tests {
    use super::*;

    const COVER: i32 = Media::Cover as i32;
    const SHOT: i32 = Media::Screenshot as i32;
    const MANUAL: i32 = Media::Manual as i32;

    #[test]
    fn applies_medias_to_metadata() {
        // The image shown goes to Image, even for an image-only media
        assert_eq!(apply_target(COVER, COVER, false, false), ApplyTarget::Image);
        assert_eq!(apply_target(SHOT, SHOT, true, true), ApplyTarget::Image);
        // A media with a field of its own fills it
        assert_eq!(
            apply_target(MANUAL, COVER, false, false),
            ApplyTarget::Metadata
        );
        assert_eq!(
            apply_target(COVER, MANUAL, false, false),
            ApplyTarget::Metadata
        );
        assert_eq!(apply_target(COVER, -1, false, true), ApplyTarget::Metadata);
        // The cover does not replace another image shown when the game already has one
        assert_eq!(
            apply_target(COVER, MANUAL, false, true),
            ApplyTarget::Nothing
        );
        // An image-only media not shown fills nothing
        assert_eq!(apply_target(SHOT, MANUAL, true, true), ApplyTarget::Nothing);
        assert_eq!(apply_target(SHOT, -1, true, false), ApplyTarget::Nothing);
    }

    #[test]
    fn decides_worker_steps() {
        assert_eq!(worker_step(true, false), WorkerStep::Stop);
        assert_eq!(worker_step(true, true), WorkerStep::Stop);
        assert_eq!(worker_step(false, true), WorkerStep::Skip);
        assert_eq!(worker_step(false, false), WorkerStep::Download);
        assert!(worker_accepts_request(true, b"https://a", b"https://a"));
        assert!(!worker_accepts_request(true, b"https://a", b"https://b"));
        assert!(!worker_accepts_request(false, b"https://a", b"https://a"));
        assert!(worker_result(true, false));
        assert!(worker_result(false, true));
        assert!(!worker_result(false, false));
    }

    #[test]
    fn decides_sync_media_steps() {
        assert_eq!(sync_media_start(true, true, 0, 100), SyncStart::Stop);
        assert_eq!(sync_media_start(false, false, 0, 100), SyncStart::Skip);
        assert_eq!(sync_media_start(false, true, 100, 100), SyncStart::Skip);
        assert_eq!(sync_media_start(false, true, 99, 100), SyncStart::Download);
        assert!(sync_media_progress(1, 50));
        assert!(!sync_media_progress(2, 50));
        assert!(sync_media_progress(10, 50));
        assert!(sync_media_progress(20, 50));
        assert!(sync_media_progress(50, 50));
        assert!(!sync_media_progress(49, 50));
        assert_eq!(FAILURE_LIMIT, 20);
        assert!(!sync_media_failures_stop(19, 0));
        assert!(sync_media_failures_stop(20, 0));
        assert!(!sync_media_failures_stop(20, 1));
        assert!(!sync_media_notifies(0));
        assert!(sync_media_notifies(1));
    }
}
