//! What the pages and dialogs of `RomM` say, and how the lists of switches keep their choices.

use crate::case;
use crate::romm_page::Pairing;
use crate::settings_page::{tr, Label};
use crate::theme_page::Shown;
use std::collections::BTreeSet;

/// Takes the pieces of a text, one after the other: some are translated.
pub type Out<'a> = &'a mut dyn FnMut(Shown);

fn say(out: Out, label: Label) {
    out(label.into());
}

fn put(out: Out, text: &[u8]) {
    out(Shown {
        text,
        is_translated: false,
    });
}

fn number(value: i32) -> Vec<u8> {
    value.to_string().into_bytes()
}

/// How the account of a device is shown in the settings and in the list of services.
pub fn account_text(is_paired: bool, username: &[u8], out: Out) {
    if !is_paired {
        say(out, tr("NOT PAIRED"));
    } else if username.is_empty() {
        say(out, tr("PAIRED"));
    } else {
        say(out, tr("PAIRED AS"));
        put(out, b" ");
        put(out, username);
    }
}

/// The state of a synchronization: nothing when it has not run yet.
pub fn sync_text(state: &[u8], out: Out) {
    if state.is_empty() {
        say(out, tr("NOT SYNCHRONIZED"));
    } else {
        put(out, state);
    }
}

/// How many games a list has.
pub fn games_text(count: usize, out: Out) {
    put(out, count.to_string().as_bytes());
    put(out, b" ");
    say(out, tr("GAMES"));
}

/// The description of a collection switch: its games, then whether it is smart.
pub fn switch_description(count: usize, is_smart: bool, out: Out) {
    games_text(count, out);
    if is_smart {
        put(out, b" - ");
        say(out, tr("SMART COLLECTION"));
    }
}

/// What the box of a BIOS download says when it is done.
pub fn bios_result(downloaded: i32, not_available: i32, failed: i32, out: Out) {
    say(out, tr("BIOS FILES DOWNLOADED FROM ROMM"));
    put(out, b": ");
    put(out, &number(downloaded));
    if not_available > 0 {
        put(out, b"\n");
        say(out, tr("MISSING BIOS FILES NOT ON ROMM"));
        put(out, b": ");
        put(out, &number(not_available));
    }
    if failed > 0 {
        put(out, b"\n");
        say(out, tr("FAILED DOWNLOADS"));
        put(out, b": ");
        put(out, &number(failed));
    }
}

/// The question before downloading all the firmware of the server.
pub fn bios_all_question(count: usize, out: Out) {
    put(out, count.to_string().as_bytes());
    put(out, b" ");
    say(out, tr("FIRMWARE FILES"));
    put(out, b"\n");
    say(out, tr("DOWNLOAD THEM TO THE BIOS FOLDER?"));
}

/// The notification after BIOS files were downloaded.
pub fn bios_downloaded_notification(count: i32, out: Out) {
    say(out, tr("BIOS FILES DOWNLOADED FROM ROMM"));
    put(out, b" (");
    put(out, &number(count));
    put(out, b")");
}

/// What is shown while a BIOS or firmware file is downloaded.
pub fn bios_progress(file: &[u8], is_firmware: bool, out: Out) {
    say(
        out,
        if is_firmware {
            tr("FIRMWARE FROM ROMM")
        } else {
            tr("BIOS FROM ROMM")
        },
    );
    put(out, b"\r\n");
    put(out, file);
}

/// What the box of a save conflict says.
pub fn save_conflict_text(
    game_name: &[u8],
    count: i32,
    remote_date: &[u8],
    local_date: &[u8],
    out: Out,
) {
    say(out, tr("SAVE CONFLICT"));
    put(out, b"\n");
    put(out, game_name);
    put(out, b"\n");
    if count > 1 {
        put(out, &number(count));
        put(out, b" ");
        say(out, tr("SAVE SLOTS"));
    } else {
        say(out, tr("THIS GAME WAS SAVED ON ANOTHER DEVICE."));
    }
    if !remote_date.is_empty() {
        put(out, b"\n");
        say(out, tr("CLOUD"));
        put(out, b": ");
        put(out, remote_date);
    }
    if !local_date.is_empty() {
        put(out, b"\n");
        say(out, tr("THIS DEVICE"));
        put(out, b": ");
        put(out, local_date);
    }
}

/// Why the saves could not be synchronized: what the worker said, or the generic sentence.
pub fn save_error_text(message: &[u8], out: Out) {
    if message.is_empty() {
        say(out, tr("THE SAVES COULD NOT BE SYNCHRONIZED."));
    } else {
        put(out, message);
    }
}

/// What the connection test says: the version and the pairing support, or why the server cannot
/// be reached.
pub fn connection_text(
    reachable: bool,
    version: &[u8],
    supports_pairing: bool,
    error: &[u8],
    out: Out,
) {
    if !reachable {
        say(out, tr("UNABLE TO REACH THE ROMM SERVER"));
        put(out, b"\n");
        put(out, error);
        return;
    }
    say(out, tr("ROMM SERVER REACHABLE"));
    put(out, b"\n");
    say(out, tr("VERSION"));
    put(out, b": ");
    if version.is_empty() {
        say(out, tr("UNKNOWN"));
    } else {
        put(out, version);
    }
    put(out, b"\n");
    say(
        out,
        if supports_pairing {
            tr("DEVICE PAIRING IS AVAILABLE")
        } else {
            tr("USE A PAIRING CODE CREATED IN THE ROMM WEB INTERFACE")
        },
    );
}

/// What the pairing window says while it waits for the approval.
pub fn pairing_waiting(url: &[u8], out: Out) {
    say(out, tr("SCAN THE CODE WITH YOUR PHONE, OR OPEN"));
    put(out, b"\n");
    put(out, url);
    put(out, b"\n");
    say(out, tr("WAITING FOR APPROVAL..."));
}

/// Why the pairing failed, after a refusal, an error or the end of its time.
pub fn pairing_failed(error: &[u8], out: Out) {
    say(out, tr("PAIRING FAILED"));
    put(out, b"\n");
    put(out, error);
}

/// The error of a pairing that did not give a paired device. False when it is paired.
pub fn pairing_failure(pairing: Pairing, error: &[u8], out: Out) -> bool {
    match pairing {
        Pairing::Paired => return false,
        Pairing::Denied => say(out, tr("THE PAIRING REQUEST WAS DENIED")),
        Pairing::Failed => put(out, error),
        Pairing::Waits | Pairing::Expired => say(out, tr("THE PAIRING CODE EXPIRED")),
    }
    true
}

/// Whether editing the address of a paired device needs a confirmation.
pub fn server_change_needs_confirm(is_paired: bool, is_same_url: bool) -> bool {
    is_paired && !is_same_url
}

/// Whether the medias of the library must be fetched again after the switch page closes.
pub fn media_should_follow(is_library: bool, has_changed: bool) -> bool {
    is_library && has_changed
}

/// The order of switches sorted by their label, without regard to case.
pub fn switches_order(labels: &[&[u8]]) -> Vec<usize> {
    let lowered: Vec<Vec<u8>> = labels.iter().map(|label| case::lower(label)).collect();
    let mut order: Vec<usize> = (0..labels.len()).collect();
    order.sort_by(|a, b| lowered[*a].cmp(&lowered[*b]));
    order
}

/// The keys of a switch list after the page closes: those that were turned to `wanted` are
/// added, the others are removed. The keys that the page did not show stay.
pub fn switches_with_state(keys: &[&[u8]], states: &[(&[u8], bool)], wanted: bool) -> Vec<Vec<u8>> {
    let mut result: BTreeSet<Vec<u8>> = keys.iter().map(|key| key.to_vec()).collect();
    for (key, is_on) in states {
        if *is_on == wanted {
            result.insert(key.to_vec());
        } else {
            result.remove(*key);
        }
    }
    result.into_iter().collect()
}

/// Where the pairing window is on the screen.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct PairingPlacement {
    pub width: f32,
    pub height: f32,
    pub x: f32,
    pub y: f32,
}

pub fn pairing_placement(
    screen_width: f32,
    screen_height: f32,
    is_small: bool,
) -> PairingPlacement {
    let (width, height) = if is_small {
        (screen_width * 0.95, screen_height * 0.95)
    } else {
        (screen_width * 0.60, screen_height * 0.85)
    };
    PairingPlacement {
        width,
        height,
        x: (screen_width - width) / 2.0,
        y: (screen_height - height) / 2.0,
    }
}

/// The heights of the rows of the pairing window.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct PairingRows {
    pub row0: f32,
    pub row2: f32,
    pub row3: f32,
}

pub fn pairing_rows(
    size_height: f32,
    title_font_height: f32,
    message_font_height: f32,
    buttons_height: f32,
) -> PairingRows {
    let title = title_font_height * 1.5;
    let message = message_font_height * 4.4;
    PairingRows {
        row0: title / size_height,
        row2: message / size_height,
        row3: buttons_height / size_height,
    }
}

/// What is done once a download ends.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum DownloadResult {
    Ok,
    Cancelled,
    Error,
}

pub fn download_result(success: bool, cancelled: bool) -> DownloadResult {
    if success {
        DownloadResult::Ok
    } else if cancelled {
        DownloadResult::Cancelled
    } else {
        DownloadResult::Error
    }
}

/// Whether a token left for another server has to be removed.
pub fn should_clear_token(token: &[u8], paired_url: &[u8], base_url: &[u8]) -> bool {
    !token.is_empty() && !crate::romm_config::is_paired(token, paired_url, base_url)
}

#[cfg(test)]
mod tests {
    use super::*;

    fn text(out: impl FnOnce(Out)) -> Vec<u8> {
        let mut result = Vec::new();
        let mut append = |piece: Shown| result.extend_from_slice(piece.text);
        out(&mut append);
        result
    }

    #[test]
    fn the_account_and_sync_texts() {
        assert_eq!(text(|out| account_text(false, b"ann", out)), b"NOT PAIRED");
        assert_eq!(text(|out| account_text(true, b"", out)), b"PAIRED");
        assert_eq!(
            text(|out| account_text(true, b"ann", out)),
            b"PAIRED AS ann"
        );
        assert_eq!(text(|out| sync_text(b"", out)), b"NOT SYNCHRONIZED");
        assert_eq!(text(|out| sync_text(b"50%", out)), b"50%");
    }

    #[test]
    fn the_games_and_the_switches() {
        assert_eq!(text(|out| games_text(12, out)), b"12 GAMES");
        assert_eq!(
            text(|out| switch_description(3, true, out)),
            b"3 GAMES - SMART COLLECTION"
        );
        assert_eq!(text(|out| switch_description(0, false, out)), b"0 GAMES");

        let labels: [&[u8]; 4] = [&b"Zelda"[..], b"arcade", "Été".as_bytes(), b"nes"];
        let order = switches_order(&labels);
        assert_eq!(
            order.iter().map(|i| labels[*i]).collect::<Vec<_>>(),
            [&b"arcade"[..], b"nes", b"Zelda", "Été".as_bytes()]
        );

        let keys: [&[u8]; 3] = [&b"b"[..], b"a", b"c"];
        let states = [(b"a".as_slice(), true), (b"b", false), (b"d", true)];
        assert_eq!(
            switches_with_state(&keys, &states, true),
            [b"a".to_vec(), b"c".to_vec(), b"d".to_vec()]
        );
        assert_eq!(
            switches_with_state(&keys, &states, false),
            [b"b".to_vec(), b"c".to_vec()]
        );
    }

    #[test]
    fn the_bios_texts() {
        assert_eq!(
            text(|out| bios_result(3, 0, 0, out)),
            b"BIOS FILES DOWNLOADED FROM ROMM: 3"
        );
        assert_eq!(
            text(|out| bios_result(3, 2, 1, out)),
            b"BIOS FILES DOWNLOADED FROM ROMM: 3\nMISSING BIOS FILES NOT ON ROMM: 2\nFAILED DOWNLOADS: 1"
        );
        assert_eq!(
            text(|out| bios_all_question(4, out)),
            b"4 FIRMWARE FILES\nDOWNLOAD THEM TO THE BIOS FOLDER?"
        );
        assert_eq!(
            text(|out| bios_downloaded_notification(2, out)),
            b"BIOS FILES DOWNLOADED FROM ROMM (2)"
        );
        assert_eq!(
            text(|out| bios_progress(b"file.bin", false, out)),
            b"BIOS FROM ROMM\r\nfile.bin"
        );
        assert_eq!(
            text(|out| bios_progress(b"file.bin", true, out)),
            b"FIRMWARE FROM ROMM\r\nfile.bin"
        );
    }

    #[test]
    fn the_save_conflict() {
        assert_eq!(
            text(|out| save_conflict_text(b"Game", 1, b"today", b"", out)),
            b"SAVE CONFLICT\nGame\nTHIS GAME WAS SAVED ON ANOTHER DEVICE.\nCLOUD: today"
        );
        assert_eq!(
            text(|out| save_conflict_text(b"Game", 2, b"", b"yesterday", out)),
            b"SAVE CONFLICT\nGame\n2 SAVE SLOTS\nTHIS DEVICE: yesterday"
        );
        assert_eq!(
            text(|out| save_error_text(b"", out)),
            b"THE SAVES COULD NOT BE SYNCHRONIZED."
        );
        assert_eq!(text(|out| save_error_text(b"disk full", out)), b"disk full");
    }

    #[test]
    fn the_connection_and_the_pairing() {
        assert_eq!(
            text(|out| connection_text(false, b"", false, b"timeout", out)),
            b"UNABLE TO REACH THE ROMM SERVER\ntimeout"
        );
        assert_eq!(
            text(|out| connection_text(true, b"5.1", true, b"", out)),
            b"ROMM SERVER REACHABLE\nVERSION: 5.1\nDEVICE PAIRING IS AVAILABLE"
        );
        assert_eq!(
            text(|out| connection_text(true, b"", false, b"", out)),
            b"ROMM SERVER REACHABLE\nVERSION: UNKNOWN\nUSE A PAIRING CODE CREATED IN THE ROMM WEB INTERFACE"
        );
        assert_eq!(
            text(|out| pairing_waiting(b"https://romm/device", out)),
            b"SCAN THE CODE WITH YOUR PHONE, OR OPEN\nhttps://romm/device\nWAITING FOR APPROVAL..."
        );
        assert_eq!(
            text(|out| pairing_failed(b"no", out)),
            b"PAIRING FAILED\nno"
        );

        assert!(!pairing_failure(
            Pairing::Paired,
            b"",
            &mut |_| unreachable!()
        ));
        assert_eq!(
            text(|out| {
                assert!(pairing_failure(Pairing::Denied, b"", out));
            }),
            b"THE PAIRING REQUEST WAS DENIED"
        );
        assert_eq!(
            text(|out| {
                assert!(pairing_failure(Pairing::Failed, b"oops", out));
            }),
            b"oops"
        );
        assert_eq!(
            text(|out| {
                assert!(pairing_failure(Pairing::Waits, b"", out));
            }),
            b"THE PAIRING CODE EXPIRED"
        );
        assert!(server_change_needs_confirm(true, false));
        assert!(!server_change_needs_confirm(true, true));
        assert!(!server_change_needs_confirm(false, false));
        assert!(media_should_follow(true, true));
        assert!(!media_should_follow(false, true));
        assert!(!media_should_follow(true, false));
    }
    #[test]
    fn romm_pairing_and_download_rules() {
        let normal = pairing_placement(1920.0, 1080.0, false);
        assert_eq!((normal.width, normal.height), (1152.0, 918.0));
        assert_eq!((normal.x, normal.y), (384.0, 81.0));
        let small = pairing_placement(800.0, 480.0, true);
        assert_eq!((small.width, small.height), (760.0, 456.0));
        assert_eq!((small.x, small.y), (20.0, 12.0));
        let rows = pairing_rows(900.0, 20.0, 10.0, 50.0);
        assert_eq!(rows.row0, 30.0 / 900.0);
        assert_eq!(rows.row2, 44.0 / 900.0);
        assert_eq!(rows.row3, 50.0 / 900.0);
        assert_eq!(download_result(true, true), DownloadResult::Ok);
        assert_eq!(download_result(true, false), DownloadResult::Ok);
        assert_eq!(download_result(false, true), DownloadResult::Cancelled);
        assert_eq!(download_result(false, false), DownloadResult::Error);
        assert!(should_clear_token(b"token", b"https://a", b"https://b"));
        assert!(!should_clear_token(b"token", b"https://a", b"https://a"));
        assert!(!should_clear_token(b"", b"https://a", b"https://b"));
    }
}
