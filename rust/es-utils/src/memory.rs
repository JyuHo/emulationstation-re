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
}

fn first_number(text: &str) -> Option<f64> {
    text.split_whitespace().next()?.parse().ok()
}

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
    let output = Command::new("nvidia-smi")
        .args([
            "--query-gpu=memory.total,memory.used",
            "--format=csv,noheader,nounits",
        ])
        .stdin(Stdio::null())
        .stderr(Stdio::null())
        .output();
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
