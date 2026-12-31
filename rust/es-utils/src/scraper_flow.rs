//! The flow of a scrape: its progress, its errors, the name of a game and the queue of requests.

/// Where a scrape is: how many games are done, and the part of all of them.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Progress {
    pub current: i32,
    pub percent: i32,
}

/// The progress shown in the notification, from the total of games, the ones waiting and the threads working.
pub fn progress(total: i32, queued: usize, threads: usize) -> Progress {
    let remaining = total + 1 - queued as i32 - threads as i32;
    let remaining = remaining.max(0);
    Progress {
        current: remaining,
        percent: remaining * 100 / (total + 1),
    }
}

/// The thread count to use: at least one worker.
pub fn thread_count(count: i32) -> i32 {
    if count == 0 {
        1
    } else {
        count
    }
}

/// The errors that stop a whole scrape instead of being kept for the end.
pub fn is_fatal_error(status: i32) -> bool {
    // HttpReq::REQ_FILESTREAM_ERROR, REQ_401_FORBIDDEN, REQ_403_BADLOGIN,
    // REQ_426_SERVERMAINTENANCE, REQ_426_BLACKLISTED, REQ_430_TOOMANYSCRAPS,
    // REQ_430_TOOMANYFAILURES.
    matches!(status, 4 | 401 | 403 | 423 | 426 | 430 | 431)
}

/// `[system] name`.
pub fn game_name(system: &[u8], name: &[u8]) -> Vec<u8> {
    [b"[".as_slice(), system, b"] ", name].concat()
}

/// What to do with the request at the head of a search handle.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum SearchHandleStep {
    Wait,
    /// The request failed: keep its error and empty the queue.
    Fail,
    /// Drop the finished request, others are waiting.
    Pop,
    /// Drop the last finished request, and the search is done.
    PopAndDone,
    /// Results are there: drop the queue and the search is done.
    ClearAndDone,
    /// Drop the queue, which failed before, without finishing the search.
    Clear,
    /// The queue is empty: the search is done.
    Done,
}

/// The next step of a search handle. `request_status` is AsyncHandleStatus: 0 in progress, 1 error, 2 done.
pub fn search_handle_step(
    is_finished: bool,
    is_error: bool,
    queued: usize,
    request_status: i32,
    has_results: bool,
) -> SearchHandleStep {
    if is_finished {
        return SearchHandleStep::Wait;
    }
    if queued > 0 {
        return match request_status {
            1 => SearchHandleStep::Fail,
            2 if has_results && is_error => SearchHandleStep::Clear,
            2 if has_results => SearchHandleStep::ClearAndDone,
            2 if queued == 1 && !is_error => SearchHandleStep::PopAndDone,
            2 => SearchHandleStep::Pop,
            _ => SearchHandleStep::Wait,
        };
    }
    if !is_error {
        SearchHandleStep::Done
    } else {
        SearchHandleStep::Wait
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn progress_of_a_scrape() {
        assert_eq!(
            progress(2, 1, 1),
            Progress {
                current: 1,
                percent: 33
            }
        );
        assert_eq!(
            progress(2, 0, 2),
            Progress {
                current: 1,
                percent: 33
            }
        );
        assert_eq!(
            progress(0, 0, 0),
            Progress {
                current: 1,
                percent: 100
            }
        );
        assert_eq!(
            progress(1, 2, 2),
            Progress {
                current: 0,
                percent: 0
            }
        );
        assert_eq!(thread_count(0), 1);
        assert_eq!(thread_count(4), 4);
        assert_eq!(thread_count(-1), -1);
    }

    #[test]
    fn fatal_errors() {
        for status in [4, 401, 403, 423, 426, 430, 431] {
            assert!(is_fatal_error(status), "{status}");
        }
        for status in [0, 200, 404, 429, 400, 500] {
            assert!(!is_fatal_error(status), "{status}");
        }
    }

    #[test]
    fn names_of_games() {
        assert_eq!(game_name(b"nes", b"Game"), b"[nes] Game");
        assert_eq!(game_name(b"", b""), b"[] ");
    }

    #[test]
    fn steps_of_a_search_handle() {
        assert_eq!(
            search_handle_step(true, false, 1, 1, false),
            SearchHandleStep::Wait
        );
        assert_eq!(
            search_handle_step(false, false, 2, 0, false),
            SearchHandleStep::Wait
        );
        assert_eq!(
            search_handle_step(false, false, 2, 1, true),
            SearchHandleStep::Fail
        );
        assert_eq!(
            search_handle_step(false, false, 2, 2, false),
            SearchHandleStep::Pop
        );
        assert_eq!(
            search_handle_step(false, false, 1, 2, false),
            SearchHandleStep::PopAndDone
        );
        assert_eq!(
            search_handle_step(false, false, 1, 2, true),
            SearchHandleStep::ClearAndDone
        );
        assert_eq!(
            search_handle_step(false, false, 0, 0, false),
            SearchHandleStep::Done
        );
        assert_eq!(
            search_handle_step(false, true, 0, 0, false),
            SearchHandleStep::Wait
        );
        assert_eq!(
            search_handle_step(false, false, 1, 1, false),
            SearchHandleStep::Fail
        );
    }
}
