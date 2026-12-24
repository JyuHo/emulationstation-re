//! Follows the matches of a running `RetroArch`, to check a definition: `versus <definition> <port>`.

use es_utils::challenge_watch::Memory;
use es_utils::versus::{Referee, Versus};
use std::error::Error;
use std::thread::sleep;
use std::time::{Duration, Instant};

fn main() -> Result<(), Box<dyn Error>> {
    let mut arguments = std::env::args().skip(1);
    let (Some(path), Some(port)) = (arguments.next(), arguments.next()) else {
        return Err("versus <definition> <port>".into());
    };
    let versus = Versus::read(&std::fs::read(path)?)?;
    let duel = versus.duel.ok_or("there is no winner in this game")?;
    let mut memory = Memory::open(port.parse()?)?;
    let mut referee = Referee::new(duel.target);
    let clock = Instant::now();
    loop {
        sleep(Duration::from_millis(50));
        let now = clock.elapsed().as_secs_f64();
        if let Some(event) = memory
            .versus(&duel)
            .and_then(|sample| referee.sample(now, sample))
        {
            println!("{now:.1} {event:?}");
        }
    }
}
