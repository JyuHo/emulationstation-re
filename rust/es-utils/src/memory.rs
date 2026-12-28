//! The memory of the machine and of its graphics card.

use std::path::Path;
use std::process::{Command, Stdio};

#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct Usage {
    /// In gigabytes. 0 if it is not known
    pub total: f64,
    pub used: f64,
    pub percent: i32,
}

impl Usage {
    /// From a number of bytes.
    pub fn new(used: f64, total: f64) -> Self {
        const GIGABYTE: f64 = 1024.0 * 1024.0 * 1024.0;
        if total <= 0.0 {
            return Self::default();
        }
        let used = used.clamp(0.0, total);
        Self {
            total: total / GIGABYTE,
            used: used / GIGABYTE,
            percent: (used / total * 100.0).round() as i32,
        }
    }

    pub fn text(&self) -> String {
        format!("{:.1}/{:.1} GB  {}%", self.used, self.total, self.percent)
    }

    /// From the content of `/proc/meminfo`.
    pub fn of_machine(meminfo: &str) -> Self {
        let kilobytes = |name: &str| {
            let line = meminfo
                .lines()
                .find_map(|line| line.strip_prefix(name)?.strip_prefix(':'));
            line.and_then(first_number).unwrap_or(0.0)
        };
        let total = kilobytes("MemTotal");
        let available = match kilobytes("MemAvailable") {
            available if available > 0.0 => available,
            _ => kilobytes("MemFree"),
        };
        Self::new((total - available) * 1024.0, total * 1024.0)
    }

    /// From what `nvidia-smi` answers, in megabytes: the total, a comma, what is used.
    pub fn of_nvidia(answer: &str) -> Self {
        const MEGABYTE: f64 = 1024.0 * 1024.0;
        let numbers = answer.lines().next().and_then(|line| line.split_once(','));
        match numbers.map(|(total, used)| (first_number(total), first_number(used))) {
            Some((Some(total), Some(used))) => Self::new(used * MEGABYTE, total * MEGABYTE),
            _ => Self::default(),
        }
    }

    /// From the total and available bytes of the physical memory that Windows gives.
    pub fn of_windows(total: u64, available: u64) -> Self {
        Self::new(total.saturating_sub(available) as f64, total as f64)
    }
}

#[cfg(windows)]
mod windows {
    #![allow(unsafe_code)]

    use super::Usage;
    use std::mem::size_of;

    // MEMORYSTATUSEX in winbase.h
    #[repr(C)]
    #[allow(dead_code)]
    struct MemoryStatusEx {
        length: u32,
        memory_load: u32,
        total_phys: u64,
        avail_phys: u64,
        total_page_file: u64,
        avail_page_file: u64,
        total_virtual: u64,
        avail_virtual: u64,
        avail_extended_virtual: u64,
    }

    #[link(name = "kernel32")]
    extern "system" {
        fn GlobalMemoryStatusEx(buffer: *mut MemoryStatusEx) -> i32;
    }

    pub fn machine() -> Usage {
        let mut status = MemoryStatusEx {
            length: size_of::<MemoryStatusEx>() as u32,
            memory_load: 0,
            total_phys: 0,
            avail_phys: 0,
            total_page_file: 0,
            avail_page_file: 0,
            total_virtual: 0,
            avail_virtual: 0,
            avail_extended_virtual: 0,
        };
        // SAFETY: the buffer has the size and layout of MEMORYSTATUSEX, and Windows only writes it
        if unsafe { GlobalMemoryStatusEx(&mut status) } == 0 {
            return Usage::default();
        }
        Usage::of_windows(status.total_phys, status.avail_phys)
    }
}

fn first_number(text: &str) -> Option<f64> {
    text.split_whitespace().next()?.parse().ok()
}

#[cfg(windows)]
pub fn read_machine() -> Usage {
    windows::machine()
}

#[cfg(not(windows))]
pub fn read_machine() -> Usage {
    Usage::of_machine(&std::fs::read_to_string("/proc/meminfo").unwrap_or_default())
}

/// The card that has the most memory, for the drivers that write it in `folder` (`/sys/class/drm`).
pub fn read_cards(folder: &Path) -> Usage {
    let usage = |card: i32| {
        let device = folder.join(format!("card{card}/device"));
        let read = |name| first_number(&std::fs::read_to_string(device.join(name)).ok()?);
        Some(Usage::new(
            read("mem_info_vram_used")?,
            read("mem_info_vram_total")?,
        ))
    };
    let largest = |best: Usage, card: Usage| if card.total > best.total { card } else { best };
    (0..8).filter_map(usage).fold(Usage::default(), largest)
}

/// The driver of NVIDIA does not write it in a file. This starts a program: it is slow.
pub fn read_nvidia() -> Usage {
    let program = if cfg!(windows) {
        "nvidia-smi.exe"
    } else {
        "nvidia-smi"
    };
    let mut command = Command::new(program);
    command
        .args([
            "--query-gpu=memory.total,memory.used",
            "--format=csv,noheader,nounits",
        ])
        .stdin(Stdio::null())
        .stderr(Stdio::null());
    #[cfg(windows)]
    {
        use std::os::windows::process::CommandExt;
        const CREATE_NO_WINDOW: u32 = 0x0800_0000;
        command.creation_flags(CREATE_NO_WINDOW);
    }
    let output = command.output();
    output.map_or_else(
        |_| Usage::default(),
        |output| Usage::of_nvidia(&String::from_utf8_lossy(&output.stdout)),
    )
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn machine() {
        let text = "MemTotal:       16777216 kB\nMemFree:  1 kB\nMemAvailable:    4194304 kB\nHugePages_Total:       0\n";
        let usage = Usage::of_machine(text);
        assert_eq!((usage.total, usage.used, usage.percent), (16.0, 12.0, 75));
        assert_eq!(usage.text(), "12.0/16.0 GB  75%");
        assert_eq!(
            Usage::of_machine("MemTotal: 100 kB\nMemFree: 25 kB").percent,
            75
        );
        assert_eq!(Usage::of_machine(""), Usage::default());

        const GIGABYTE: u64 = 1024 * 1024 * 1024;
        let windows = Usage::of_windows(5 * GIGABYTE, 4 * GIGABYTE);
        assert_eq!(
            (windows.total, windows.used, windows.percent),
            (5.0, 1.0, 20)
        );
        assert_eq!(windows.text(), "1.0/5.0 GB  20%");
        assert_eq!(Usage::of_windows(0, 0), Usage::default());
        assert_eq!(Usage::of_windows(GIGABYTE, 2 * GIGABYTE).percent, 0);
    }

    #[test]
    fn cards() {
        assert_eq!(Usage::of_nvidia("8192, 2048\n4096, 1\n").percent, 25);
        assert_eq!(Usage::of_nvidia("[N/A], 2048"), Usage::default());
        assert_eq!(Usage::of_nvidia("8192"), Usage::default());

        let folder = std::env::temp_dir().join(format!("es-memory-{}", std::process::id()));
        for (card, total, used) in [(0, "100", "50"), (3, "400\n", "100\n")] {
            let device = folder.join(format!("card{card}/device"));
            std::fs::create_dir_all(&device).expect("a folder");
            std::fs::write(device.join("mem_info_vram_total"), total).expect("a file");
            std::fs::write(device.join("mem_info_vram_used"), used).expect("a file");
        }
        assert_eq!(read_cards(&folder).percent, 25);
        std::fs::remove_dir_all(&folder).expect("removed");
        assert_eq!(read_cards(&folder), Usage::default());
    }
}
