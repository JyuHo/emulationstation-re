//! A running game on Windows. Its programs are in a "job": those that the emulator starts are in it too, even once it has
//! ended.
#![allow(unsafe_code)]

use crate::os::OsStrExt;
use crate::shell_line::{self, Step};
use std::ffi::{c_void, OsStr};
use std::fs::File;
use std::io;
use std::mem::size_of_val;
use std::os::windows::io::{AsRawHandle, FromRawHandle, OwnedHandle};
use std::os::windows::process::CommandExt;
use std::path::{Path, PathBuf};
use std::process::{Child, Command, Stdio};
use std::ptr::{null, null_mut};
use std::sync::atomic::{AtomicBool, Ordering};
use std::time::{Duration, Instant};

type Handle = *mut c_void;
type OnWindow = extern "system" fn(window: Handle, search: *mut c_void) -> i32;

#[link(name = "kernel32")]
extern "system" {
    fn CreateJobObjectW(security: *const c_void, name: *const u16) -> Handle;
    fn AssignProcessToJobObject(job: Handle, process: Handle) -> i32;
    fn TerminateJobObject(job: Handle, code: u32) -> i32;
    fn QueryInformationJobObject(
        job: Handle,
        class: i32,
        data: *mut c_void,
        length: u32,
        written: *mut u32,
    ) -> i32;
    fn OpenProcess(access: u32, inherit: i32, id: u32) -> Handle;
    fn WaitForSingleObject(object: Handle, milliseconds: u32) -> u32;
    fn GetCurrentThreadId() -> u32;
}

#[link(name = "user32")]
extern "system" {
    fn EnumWindows(on_window: OnWindow, data: *mut c_void) -> i32;
    fn GetWindowThreadProcessId(window: Handle, process: *mut u32) -> u32;
    fn GetWindow(window: Handle, which: u32) -> Handle;
    fn IsWindowVisible(window: Handle) -> i32;
    fn PostMessageW(window: Handle, message: u32, first: usize, second: isize) -> i32;
    fn AllowSetForegroundWindow(process: u32) -> i32;
    fn GetForegroundWindow() -> Handle;
    fn SetForegroundWindow(window: Handle) -> i32;
    fn AttachThreadInput(id_attach: u32, id_attach_to: u32, attach: i32) -> i32;
    fn IsIconic(window: Handle) -> i32;
    fn ShowWindow(window: Handle, command: i32) -> i32;
}

#[link(name = "ntdll")]
extern "system" {
    fn NtSuspendProcess(process: Handle) -> i32;
    fn NtResumeProcess(process: Handle) -> i32;
}

/// What a game has to save before it is killed
const TIME_TO_CLOSE: Duration = Duration::from_secs(5);
const TIME_TO_DIE: Duration = Duration::from_secs(2);
/// How many programs of a game are followed
const MOST_PROCESSES: usize = 512;

/// The program that runs a script, by the end of its name. Windows runs `.exe`, `.com`, `.bat` and `.cmd` by itself.
const INTERPRETERS: [(&str, &[&str]); 2] = [
    (
        "ps1",
        &[
            "powershell",
            "-NoProfile",
            "-ExecutionPolicy",
            "Bypass",
            "-File",
        ],
    ),
    ("py", &["py"]),
];

/// The paths of ES have `/`: some programs of Windows do not know it in the name of the file to run
fn native(path: &[u8]) -> PathBuf {
    Path::new(OsStr::from_bytes(path)).components().collect()
}

fn command(step: &Step, folder: &[u8]) -> Command {
    let program = native(&step.words[0]);
    let extension = program.extension().unwrap_or_default();
    let mut interpreters = INTERPRETERS.iter();
    let interpreter = interpreters.find(|(end, _)| extension.eq_ignore_ascii_case(end));
    let mut command = match interpreter {
        Some((_, words)) => {
            let mut command = Command::new(words[0]);
            command.args(&words[1..]).arg(&program);
            command
        }
        None => Command::new(&program),
    };
    command.args(step.words[1..].iter().map(|word| OsStr::from_bytes(word)));
    let variables = step.variables.iter();
    command
        .envs(variables.map(|(name, value)| (OsStr::from_bytes(name), OsStr::from_bytes(value))));
    // the programs of Windows often search their files where they start
    let own = program.parent().filter(|_| program.is_absolute());
    if !folder.is_empty() {
        command.current_dir(native(folder));
    } else if let Some(own) = own {
        command.current_dir(own);
    }
    command.stdin(Stdio::null());
    command
}

/// A file of the log, or nothing without one
fn output(file: &Path) -> Stdio {
    let file = (!file.as_os_str().is_empty()).then(|| File::create(file).ok());
    file.flatten().map_or_else(Stdio::null, Stdio::from)
}

/// ES runs one game at a time
static IS_IN_FRONT: AtomicBool = AtomicBool::new(false);

/// Whether the player is in the game, and not in ES nor in another program
pub fn is_in_front() -> bool {
    IS_IN_FRONT.load(Ordering::Relaxed)
}

impl Drop for Game {
    fn drop(&mut self) {
        IS_IN_FRONT.store(false, Ordering::Relaxed);
    }
}

pub struct Game {
    job: OwnedHandle,
    process: Child,
    /// The game is over when all its programs have ended, not only the first one
    waits_for_all: bool,
    /// When what is left of it is killed. None until ES closes it
    end: Option<Instant>,
    is_paused: bool,
    /// Its window has been in front: after that, ES can be there on purpose
    was_in_front: bool,
}

impl Game {
    /// Runs a line of `es_systems.cfg`, of the launcher or of a script. The files are those of the log, or empty.
    pub fn start(line: &[u8], logs: [&Path; 2], waits_for_all: bool) -> io::Result<Self> {
        const CREATE_SUSPENDED: u32 = 0x4;
        const CREATE_NO_WINDOW: u32 = 0x0800_0000; // the black one of the console
        const ANY_PROCESS: u32 = u32::MAX;

        let variable = |name: &[u8]| {
            let value = std::env::var_os(OsStr::from_bytes(name))?;
            Some(value.as_bytes().to_vec())
        };
        let line = shell_line::parse(line, variable)
            .ok_or_else(|| io::Error::other("only a shell can run this command"))?;
        let (last, before) = line.steps.split_last().ok_or(io::ErrorKind::InvalidInput)?;
        for step in before {
            // the game starts even when it fails
            let mut command = command(step, &line.folder);
            let _ = command.creation_flags(CREATE_NO_WINDOW).status();
        }

        // SAFETY: a job has no name, and the usual rights
        let job = unsafe { CreateJobObjectW(null(), null()) };
        if job.is_null() {
            return Err(io::Error::last_os_error());
        }
        // SAFETY: this handle is new, and nothing else has it
        let job = unsafe { OwnedHandle::from_raw_handle(job) };

        let [out, errors] = logs.map(output);
        let mut command = command(last, &line.folder);
        let command = command.stdout(out).stderr(errors);
        // asleep until it is in the job: what it starts is in it too
        let process = command
            .creation_flags(CREATE_SUSPENDED | CREATE_NO_WINDOW)
            .spawn()?;
        let mut game = Self {
            job,
            process,
            waits_for_all,
            end: None,
            is_paused: false,
            was_in_front: false,
        };
        let process = game.process.as_raw_handle();
        // SAFETY: the two handles live as long as the game
        let result = unsafe {
            AllowSetForegroundWindow(ANY_PROCESS); // ES has the focus: it gives it to the game
            if AssignProcessToJobObject(game.job.as_raw_handle(), process) == 0 {
                Err(io::Error::last_os_error())
            } else {
                match NtResumeProcess(process) {
                    0.. => Ok(()),
                    status => Err(io::Error::other(format!("it does not start ({status:#x})"))),
                }
            }
        };
        if result.is_err() {
            let _ = game.process.kill();
        }
        result.map(|()| game)
    }

    fn processes(&self) -> Vec<u32> {
        const PROCESS_LIST: i32 = 3;
        // two numbers of 32 bits, the second one is the length of the list, then the list
        let mut data = [0_usize; MOST_PROCESSES + 1];
        let length = u32::try_from(size_of_val(&data)).unwrap_or(0);
        // SAFETY: the data has this length. When the list is longer, Windows gives its start.
        unsafe {
            QueryInformationJobObject(
                self.job.as_raw_handle(),
                PROCESS_LIST,
                data.as_mut_ptr().cast(),
                length,
                null_mut(),
            );
        }
        let count = data[0] >> 32;
        let ids = data[1..].iter().take(count);
        ids.filter_map(|id| u32::try_from(*id).ok()).collect()
    }

    /// Waits a little. True once the game is over.
    pub fn wait(&mut self, milliseconds: u32) -> bool {
        // SAFETY: the process lives as long as the game
        unsafe { WaitForSingleObject(self.process.as_raw_handle(), milliseconds) };
        let has_ended = !matches!(self.process.try_wait(), Ok(None));
        self.look_in_front(has_ended);
        if let Some(end) = self.end {
            if self.processes().is_empty() {
                return true;
            }
            let is_late = Instant::now() >= end;
            if is_late {
                // SAFETY: the job lives as long as the game
                unsafe { TerminateJobObject(self.job.as_raw_handle(), 1) };
            }
            if has_ended {
                std::thread::sleep(Duration::from_millis(milliseconds.into()));
            }
            // Windows ends them a little later: ES takes the screen back once they are gone
            return is_late && Instant::now() >= end + TIME_TO_DIE;
        }
        if has_ended && self.waits_for_all && !self.processes().is_empty() {
            std::thread::sleep(Duration::from_millis(milliseconds.into()));
            return false;
        }
        has_ended
    }

    /// Windows leaves the window of the game behind ES when the player has pressed a key since the start
    fn look_in_front(&mut self, has_ended: bool) {
        // SAFETY: Windows gives a window, or null that has no process
        let foreground = unsafe { GetForegroundWindow() };
        let front = unsafe { process_of(foreground) };
        let processes = self.processes();
        IS_IN_FRONT.store(processes.contains(&front), Ordering::Relaxed);
        let main = main_windows(processes);
        self.was_in_front |= !foreground.is_null() && main.contains(&foreground);
        if self.was_in_front || has_ended {
            return;
        }
        let own = std::process::id();
        // ES gives the focus to the game while its window is shown; with HideWindow it has no window any more
        let es_is_visible = !main_windows(vec![own]).is_empty();
        if front == own || !es_is_visible {
            bring_to_front(&main, foreground);
        }
    }

    /// Asks the game to close, as the player does with the cross of its window. What is left after five seconds is killed.
    pub fn close(&mut self) {
        const CLOSE: u32 = 0x10;
        self.pause(false); // it could not answer
        self.end = Some(Instant::now() + TIME_TO_CLOSE);
        for window in main_windows(self.processes()) {
            // SAFETY: if the window is closed in between, the call fails
            unsafe { PostMessageW(window, CLOSE, 0, 0) };
        }
    }

    /// Stops all its programs where they are, or lets them go on
    pub fn pause(&mut self, is_paused: bool) {
        const SUSPEND_RESUME: u32 = 0x800;
        if std::mem::replace(&mut self.is_paused, is_paused) == is_paused {
            return; // Windows counts the pauses, and an emulator can have its own ones
        }
        for id in self.processes() {
            // SAFETY: the handle is new, and closed at the end of the loop
            unsafe {
                let process = OpenProcess(SUSPEND_RESUME, 0, id);
                if process.is_null() {
                    continue;
                }
                let process = OwnedHandle::from_raw_handle(process);
                if is_paused {
                    NtSuspendProcess(process.as_raw_handle());
                } else {
                    NtResumeProcess(process.as_raw_handle());
                }
            }
        }
    }

    /// Of its first program, once it has ended
    pub fn code(&mut self) -> i32 {
        let status = self.process.try_wait().ok().flatten();
        status.and_then(|status| status.code()).unwrap_or(1)
    }
}

struct Search {
    processes: Vec<u32>,
    found: Vec<Handle>,
}

/// Those of these processes that the player sees, the one in front first. The other ones belong to them.
fn main_windows(processes: Vec<u32>) -> Vec<Handle> {
    let mut search = Search {
        processes,
        found: Vec::new(),
    };
    // SAFETY: `add_window` only uses the search during the call
    unsafe { EnumWindows(add_window, (&raw mut search).cast()) };
    search.found
}

/// 0 without a window
unsafe fn process_of(window: Handle) -> u32 {
    let mut process = 0;
    // SAFETY: the caller has this window from Windows. If it is closed in between, the call fails.
    unsafe { GetWindowThreadProcessId(window, &mut process) };
    process
}

/// Raises the first of these windows that accepts it, restoring it first if it is minimized
fn raise_windows(windows: &[Handle]) -> bool {
    const SW_RESTORE: i32 = 9;
    for &window in windows {
        // SAFETY: if the window is closed in between, the calls fail
        let raised = unsafe {
            if IsIconic(window) != 0 {
                ShowWindow(window, SW_RESTORE);
            }
            SetForegroundWindow(window) != 0
        };
        if raised {
            return true;
        }
    }
    false
}

/// Raises a window of the game. Windows refuses a change of the foreground window from a program in the background,
/// so the thread of the foreground window is joined for a second try, only when the direct one failed.
fn bring_to_front(windows: &[Handle], foreground: Handle) {
    if windows.is_empty() || raise_windows(windows) {
        return;
    }
    // SAFETY: the id of the calling thread, needed by AttachThreadInput
    let own = unsafe { GetCurrentThreadId() };
    // SAFETY: a window that Windows gave us has a thread; 0 without one
    let front_thread = if foreground.is_null() {
        0
    } else {
        unsafe { GetWindowThreadProcessId(foreground, null_mut()) }
    };
    if front_thread == 0 || front_thread == own {
        return;
    }
    // SAFETY: both are thread ids; joining fails without changing anything
    if unsafe { AttachThreadInput(own, front_thread, 1) } == 0 {
        return;
    }
    raise_windows(windows);
    // SAFETY: the same two thread ids as above
    unsafe { AttachThreadInput(own, front_thread, 0) };
}

extern "system" fn add_window(window: Handle, search: *mut c_void) -> i32 {
    const OWNER: u32 = 4;
    // SAFETY: `main_windows` gives its search, and Windows gives a window. If it is closed in between, the calls fail.
    unsafe {
        let search = &mut *search.cast::<Search>();
        let is_main = IsWindowVisible(window) != 0 && GetWindow(window, OWNER).is_null();
        if is_main && search.processes.contains(&process_of(window)) {
            search.found.push(window);
        }
    }
    1 // the next one
}

#[cfg(test)]
mod tests {
    use super::*;

    fn wait(game: &mut Game) {
        let start = Instant::now();
        while !game.wait(20) {
            assert!(start.elapsed() < Duration::from_secs(20));
        }
    }

    #[test]
    fn a_program_and_its_output() {
        let folder = std::env::temp_dir().join(format!("es-game-é {}", std::process::id()));
        std::fs::create_dir_all(&folder).unwrap();
        let script = folder.join("a b.bat");
        std::fs::write(&script, "@echo %~1 %A%\r\n@echo error>&2\r\n@exit 3\r\n").unwrap();
        let line = format!("A='x y' '{}' 'it is'", script.display());
        let logs = [folder.join("out"), folder.join("errors")];
        let mut game = Game::start(line.as_bytes(), [&logs[0], &logs[1]], true).unwrap();
        wait(&mut game);
        assert_eq!(game.code(), 3);
        let [out, errors] = logs.map(|file| std::fs::read_to_string(file).unwrap());
        assert_eq!((out.trim(), errors.trim()), ("it is x y", "error"));
        std::fs::remove_dir_all(folder).unwrap();
    }

    #[test]
    fn a_game_that_does_not_answer_is_killed() {
        let empty = Path::new("");
        // it goes on without its first program
        let line = b"cmd.exe /c 'start /b ping -n 60 127.0.0.1'";
        let mut game = Game::start(line, [empty; 2], true).unwrap();
        std::thread::sleep(Duration::from_millis(500));
        assert!(!game.wait(20) && !game.processes().is_empty());
        game.pause(true);
        game.close();
        let start = Instant::now();
        wait(&mut game);
        assert!(start.elapsed() >= Duration::from_secs(4));

        assert!(Game::start(b"C:/none/none.exe", [empty; 2], true).is_err());
        assert!(Game::start(b"a | b", [empty; 2], true).is_err());
    }
}
